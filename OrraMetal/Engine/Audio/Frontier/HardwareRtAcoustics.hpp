#pragma once
// Next-Gen 40-Core Metal Hardware-RT Acoustic Engine
//
// Strictly opt-in (0 bytes / 0 cycles when unused), composable with HrtfAmbisonics
// and PartitionedConvolutionEngine, zero arbitrary hard caps.
//
// Architecture:
//   - Real Metal Hardware RT (MTLPrimitiveAccelerationStructure BLAS +
//     MTLInstanceAccelerationStructure TLAS + raytracing::intersector<triangle_data, instancing>)
//     tracing spherical Fibonacci / stratified acoustic rays from listener & emitters
//     across 1..N configurable bounces (default 4).
//   - 8-Band Octave Acoustic Material Table (125, 250, 500, 1k, 2k, 4k, 8k, 16k Hz)
//     with absorption + scattering + mass-law transmission, directly synthesized from
//     engine::materials::MaterialTraits (stone/wood/cloth/water/metal archetypes).
//   - Lock-free double-buffered AcousticSnapshot for the hard real-time audio thread
//     (0 audio-thread locks, 0 audio-thread heap allocations):
//       * Early Reflection Tap Cloud (delay samples, 3D arrival direction for HrtfAmbisonics,
//         8-band attenuated energy)
//       * Per-band Sabine/Eyring RT60, Cauchy-Crofton Mean Free Path (4V/S), estimated room
//         volume/surface area, outdoor openness & ceiling bounce count
//       * Per-emitter direct-path occlusion & UTD edge-diffraction ratio
//       * Compact synthesized Room Impulse Response (RIR) ready to feed directly into
//         PartitionedConvolutionEngine!

#include "Engine/Audio/Frontier/HardwareRtAcoustics.h"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::audio::frontier {

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Hard Caps)
// ============================================================================

struct HardwareRtAcousticsConfig {
	uint32_t rayCount = 4096u;
	uint32_t maxBounces = 4u;
	uint32_t maxEmitters = 64u;
	uint32_t maxEarlyTaps = 64u;
	uint32_t initialMaterialCapacity = 64u;
	uint32_t diffractionProbeCount = 16u;
	float diffractionProbeRadiusM = 1.75f;
	uint32_t sampleRateHz = 48000u;
	float speedOfSoundMps = 343.0f;
	float rayNearEpsilonM = 0.02f;
	float maxRayDistanceM = 120.0f;
	float earlyReflectionWindowMs = 80.0f;
	float minTapDelayDeltaMs = 1.25f;
	float rirDurationSec = 2.0f;
	uint32_t rirEchogramBins = 128u;
	float airHumidity01 = 0.50f;
	float outdoorSkyAbsorption = 0.999f;
	float minRt60Sec = 0.0f;
	float maxRt60Sec = 12.0f;
	float maxDiffractionLossDb = 28.0f;
	bool directInRir = false;

	[[nodiscard]] static engine::core::ConfigResult<HardwareRtAcousticsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		HardwareRtAcousticsConfig cfg{};
		// Generous lower-bounded validation: zero artificial upper caps so configs override cleanly upward.
		cfg.rayCount = r.requireUintAtLeast( "ray_count", 16u );
		cfg.maxBounces = r.requireUintAtLeast( "max_bounces", 1u );
		cfg.maxEmitters = r.requireUintAtLeast( "max_emitters", 1u );
		cfg.maxEarlyTaps = r.requireUintAtLeast( "max_early_taps", 1u );
		cfg.initialMaterialCapacity = r.requireUintAtLeast( "initial_material_capacity", 1u );
		cfg.diffractionProbeCount = r.requireUintAtLeast( "diffraction_probe_count", 1u );
		cfg.diffractionProbeRadiusM = r.requireFloatAtLeast( "diffraction_probe_radius_m", 0.05f );
		cfg.sampleRateHz = r.requireUintAtLeast( "sample_rate_hz", 8000u );
		cfg.speedOfSoundMps = r.requireFloat( "speed_of_sound_mps", 100.0f, 1500.0f );
		cfg.rayNearEpsilonM = r.requireFloat( "ray_near_epsilon_m", 1.0e-4f, 1.0f );
		cfg.maxRayDistanceM = r.requireFloatAtLeast( "max_ray_distance_m", 1.0f );
		cfg.earlyReflectionWindowMs = r.requireFloatAtLeast( "early_reflection_window_ms", 1.0f );
		cfg.minTapDelayDeltaMs = r.requireFloatAtLeast( "min_tap_delay_delta_ms", 0.05f );
		cfg.rirDurationSec = r.requireFloatAtLeast( "rir_duration_sec", 0.02f );
		cfg.rirEchogramBins = r.requireUintAtLeast( "rir_echogram_bins", 8u );
		cfg.airHumidity01 = r.requireFloat( "air_humidity_01", 0.0f, 1.0f );
		cfg.outdoorSkyAbsorption = r.requireFloat( "outdoor_sky_absorption", 0.5f, 0.99999f );
		cfg.minRt60Sec = r.requireFloatAtLeast( "min_rt60_sec", 0.0f );
		cfg.maxRt60Sec = r.requireFloatAtLeast( "max_rt60_sec", 0.05f );
		cfg.maxDiffractionLossDb = r.requireFloatAtLeast( "max_diffraction_loss_db", 1.0f );
		cfg.directInRir = r.requireBool( "direct_in_rir" );

		if ( r.ok() && cfg.maxRt60Sec <= cfg.minRt60Sec ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_rt60_sec",
					"max_rt60_sec must be strictly greater than min_rt60_sec" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<HardwareRtAcousticsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<HardwareRtAcousticsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const HardwareRtAcousticsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<HardwareRtAcousticsConfig>( "Audio/Frontier/HardwareRtAcoustics" );
	}
};

// ============================================================================
// 8-Band Octave (125 Hz .. 16 kHz) Acoustic Material Mapping from MaterialTraits
// ============================================================================

inline constexpr uint32_t kDefaultAcousticMaterialStone = 0u;
inline constexpr uint32_t kDefaultAcousticMaterialWood = 1u;
inline constexpr uint32_t kDefaultAcousticMaterialCloth = 2u;
inline constexpr uint32_t kDefaultAcousticMaterialWater = 3u;
inline constexpr uint32_t kDefaultAcousticMaterialMetal = 4u;

[[nodiscard]] inline AcousticMaterialGpu acousticMaterialFromTraits(
	const engine::materials::BulkTrait& bulk, const engine::materials::PorousTrait& porous,
	const engine::materials::MechanicalTrait& mech, float wetness01 = 0.0f, float roughness01 = 0.5f,
	uint32_t archetypeFlags = AcousticArchetypeCustom ) noexcept {
	AcousticMaterialGpu mat{};
	const float rho = std::max( 15.0f, bulk.densityKgM3 );
	const float cMat = std::max( 60.0f, bulk.soundSpeedMps );
	const float zRayl =
		std::max( 1.0e3f, bulk.acousticImpedanceRayl > 0.0f ? bulk.acousticImpedanceRayl : rho * cMat );
	const float wet = rt_detail::rtClamp( wetness01, 0.0f, 1.0f );
	const float rough = rt_detail::rtClamp( roughness01, 0.0f, 1.0f );
	const float por = rt_detail::rtClamp( porous.connectedPorosity, 0.0f, 0.96f );

	// Air-solid impedance mismatch absorption floor (Z_air = 413 Rayl).
	constexpr float kAirZ = 413.0f;
	const float rAmp = ( zRayl - kAirZ ) / ( zRayl + kAirZ );
	const float rigidAbsBase = rt_detail::rtClamp( 1.0f - rAmp * rAmp, 0.006f, 0.22f );

	// Membrane / panel flexing increases low-band absorption for lightweight walls/wood/cloth.
	const float panelFlex = rt_detail::rtClamp( 1100.0f / ( rho + 350.0f ), 0.015f, 0.55f );

	// Open-pore viscous absorption (Delany-Bazley style: rises strongly with frequency; wetness
	// seals surface pores and reflects high frequencies!).
	const float openPorosity = por * ( 1.0f - 0.58f * wet );
	const float dampFactor = rt_detail::rtClamp( 1.0f - mech.restitution, 0.08f, 0.98f );

	// Berger mass-law baseline transmission loss (dB / m) at 125 Hz.
	mat.transmissionDbPerM =
		rt_detail::rtClamp( 12.0f + 16.5f * std::log10( std::max( 0.1f, rho / 180.0f ) ), 4.0f, 56.0f );
	mat.impedanceRayl = zRayl;
	mat.archetypeFlags = archetypeFlags;
	mat.pad0 = 0u;

	for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
		// Band 0 = 125 Hz .. Band 7 = 16 kHz.
		const float octFrom125 = float( b );
		const float hiWeight = rt_detail::rtClamp( octFrom125 / 7.0f, 0.0f, 1.0f );
		const float loWeight = std::exp( -octFrom125 * 0.58f );

		const float porousAbs =
			openPorosity * ( 0.16f + 0.84f * std::pow( hiWeight, 0.65f ) ) * ( 0.65f + 0.35f * dampFactor );
		const float panelAbs = panelFlex * 0.22f * loWeight;
		const float viscousSurf = ( 0.008f + 0.026f * rough ) * ( 0.35f + 0.65f * hiWeight );

		mat.absorption[b] =
			rt_detail::rtClamp( rigidAbsBase + porousAbs + panelAbs + viscousSurf, 0.008f, 0.97f );
		mat.scattering[b] = rt_detail::rtClamp(
			0.03f + 0.45f * rough * ( 0.22f + 0.78f * hiWeight ) + 0.18f * por, 0.02f, 0.90f );
	}
	return mat;
}

[[nodiscard]] inline AcousticMaterialGpu
acousticMaterialFromStock( engine::materials::StockKind stock, float wetness01 = 0.0f,
						   uint32_t archetypeFlags = AcousticArchetypeCustom ) noexcept {
	const auto base = engine::materials::detail::stockBaseline( static_cast<uint32_t>( stock ) );
	engine::materials::BulkTrait bulk{};
	bulk.densityKgM3 = base.densityKgM3;
	bulk.bulkModulusPa = std::max( 1.0e7f, base.youngsPa / 1.56f );
	bulk.soundSpeedMps = std::sqrt( bulk.bulkModulusPa / std::max( 1.0f, bulk.densityKgM3 ) );
	bulk.acousticImpedanceRayl = bulk.densityKgM3 * bulk.soundSpeedMps;

	engine::materials::PorousTrait porous{};
	porous.connectedPorosity = base.porosity;
	porous.capillaryPorosity = base.capPorosity;

	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = base.youngsPa;
	mech.restitution = base.restitution;

	return acousticMaterialFromTraits( bulk, porous, mech, wetness01, base.roughness, archetypeFlags );
}

[[nodiscard]] inline AcousticMaterialGpu
acousticMaterialFromArchetype( const engine::materials::MaterialLibrary& lib,
							   engine::materials::MaterialId matId, float wetness01 = 0.0f ) noexcept {
	if ( matId >= lib.count() ) {
		return acousticMaterialFromStock( engine::materials::StockWhin, wetness01, AcousticArchetypeStone );
	}
	const auto& arch = lib.archetype( matId );
	engine::materials::BulkTrait bulk{ 2400.0f, 3.0e10f, 8.5e6f, 3500.0f };
	engine::materials::PorousTrait porous{};
	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = 3.0e10f;
	mech.restitution = 0.25f;
	float roughness = 0.45f;
	uint32_t flags = AcousticArchetypeCustom;

	if ( const auto* b = lib.bulk( matId ) ) {
		bulk = *b;
	}
	if ( const auto* p = lib.porous( matId ) ) {
		porous = *p;
	}
	if ( const auto* m = lib.mechanical( matId ) ) {
		mech = *m;
	}
	if ( const auto* o = lib.optical( matId ) ) {
		roughness = o->albedoRoughness.w;
		if ( o->metallic > 0.5f ) {
			flags |= AcousticArchetypeMetal;
		}
	}
	if ( ( arch.traits & engine::materials::TraitTextile ) != 0u ) {
		flags |= AcousticArchetypeCloth;
		porous.connectedPorosity = std::max( porous.connectedPorosity, 0.78f );
	}
	if ( ( arch.traits & engine::materials::TraitLiquid ) != 0u ) {
		flags |= AcousticArchetypeWater;
		porous.connectedPorosity = 0.0f;
		roughness = std::min( roughness, 0.12f );
	}
	if ( flags == AcousticArchetypeCustom ) {
		flags = ( bulk.densityKgM3 > 1700.0f ) ? AcousticArchetypeStone : AcousticArchetypeWood;
	}
	return acousticMaterialFromTraits( bulk, porous, mech, wetness01, roughness, flags );
}

// Direct 5-archetype MaterialTraits acoustic material constructors.
[[nodiscard]] inline AcousticMaterialGpu makeStoneAcousticMaterial( float wetness01 = 0.0f ) noexcept {
	return acousticMaterialFromStock( engine::materials::StockWhin, wetness01, AcousticArchetypeStone );
}

[[nodiscard]] inline AcousticMaterialGpu makeWoodAcousticMaterial( float wetness01 = 0.0f ) noexcept {
	return acousticMaterialFromStock( engine::materials::StockOak, wetness01, AcousticArchetypeWood );
}

[[nodiscard]] inline AcousticMaterialGpu makeClothAcousticMaterial( float wetness01 = 0.0f ) noexcept {
	engine::materials::BulkTrait bulk{ 230.0f, 1.0e7f, 4.8e4f, 210.0f };
	engine::materials::PorousTrait porous{};
	porous.connectedPorosity = 0.90f;
	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = 1.6e7f;
	mech.restitution = 0.02f;
	return acousticMaterialFromTraits( bulk, porous, mech, wetness01, 0.88f, AcousticArchetypeCloth );
}

[[nodiscard]] inline AcousticMaterialGpu makeWaterAcousticMaterial() noexcept {
	engine::materials::BulkTrait bulk{ 1000.0f, 2.2e9f, 1.48e6f, 1480.0f };
	engine::materials::PorousTrait porous{};
	porous.connectedPorosity = 0.0f;
	engine::materials::MechanicalTrait mech{};
	mech.youngsModulusPa = 2.2e9f;
	mech.restitution = 0.85f;
	return acousticMaterialFromTraits( bulk, porous, mech, 1.0f, 0.04f, AcousticArchetypeWater );
}

[[nodiscard]] inline AcousticMaterialGpu makeMetalAcousticMaterial( float wetness01 = 0.0f ) noexcept {
	return acousticMaterialFromStock( engine::materials::StockIron, wetness01, AcousticArchetypeMetal );
}

// Dynamically growable 8-band acoustic material table (zero arbitrary hard cap).
class AcousticMaterialTable {
	std::vector<AcousticMaterialGpu> materials_{};
	bool dirty_ = true;

public:
	explicit AcousticMaterialTable( uint32_t initialCapacity = 64u ) { resetDefaults( initialCapacity ); }

	void resetDefaults( uint32_t initialCapacity = 64u ) {
		materials_.clear();
		materials_.reserve( std::max<uint32_t>( 8u, initialCapacity ) );
		materials_.push_back( makeStoneAcousticMaterial() ); // 0
		materials_.push_back( makeWoodAcousticMaterial() );	 // 1
		materials_.push_back( makeClothAcousticMaterial() ); // 2
		materials_.push_back( makeWaterAcousticMaterial() ); // 3
		materials_.push_back( makeMetalAcousticMaterial() ); // 4
		dirty_ = true;
	}

	uint32_t registerMaterial( const AcousticMaterialGpu& mat ) {
		const uint32_t id = static_cast<uint32_t>( materials_.size() );
		materials_.push_back( mat );
		dirty_ = true;
		return id;
	}

	void setMaterial( uint32_t id, const AcousticMaterialGpu& mat ) {
		if ( id >= materials_.size() ) {
			materials_.resize( size_t( id ) + 1u, makeStoneAcousticMaterial() );
		}
		materials_[id] = mat;
		dirty_ = true;
	}

	[[nodiscard]] const AcousticMaterialGpu& at( uint32_t id ) const noexcept {
		return materials_[id < materials_.size() ? id : 0u];
	}
	[[nodiscard]] uint32_t size() const noexcept { return static_cast<uint32_t>( materials_.size() ); }
	[[nodiscard]] std::span<const AcousticMaterialGpu> span() const noexcept { return materials_; }
	[[nodiscard]] bool dirty() const noexcept { return dirty_; }
	void clearDirty() noexcept { dirty_ = false; }
};

// ============================================================================
// Listener Frame, Lock-Free Double-Buffered Acoustic Snapshot & RIR Synthesizer
// ============================================================================

struct AcousticListenerFrame {
	simd_float3 positionM{ 0.0f, 0.0f, 1.7f };
	simd_float3 forward{ 1.0f, 0.0f, 0.0f };
	simd_float3 right{ 0.0f, -1.0f, 0.0f }; // Right-handed Z-up: cross(+X, +Z) = -Y
	simd_float3 up{ 0.0f, 0.0f, 1.0f };
};

struct AcousticEarlyTap {
	// Unit arrival direction in listener Ambisonics frame (+X forward, +Y left, +Z up),
	// directly compatible with engine::audio::HrtfAmbisonics::encodeSourceBlock!
	simd_float3 arrivalDir{ 1.0f, 0.0f, 0.0f };
	simd_float3 arrivalDirWorld{ 1.0f, 0.0f, 0.0f };
	float delaySamples = 0.0f;
	float delaySec = 0.0f;
	float distanceM = 0.0f;
	float broadbandGain = 0.0f;
	uint32_t emitterIndex = kAcousticInvalidOffset;
	uint32_t bounceOrder = 1u;
	std::array<float, kAcousticBandCount> bandEnergy{};
};

struct AcousticEmitterResult {
	std::array<float, kAcousticBandCount> directBandGain{};
	std::array<float, kAcousticBandCount> diffractedBandGain{};
	float directOcclusion01 = 0.0f;
	float edgeDiffractionRatio01 = 0.0f;
	float directDistanceM = 0.0f;
	float wallThicknessM = 0.0f;
	uint32_t directHitCount = 0u;
	uint32_t openDiffractionPaths = 0u;
};

struct AcousticSnapshot {
	uint64_t generation = 0u;
	uint32_t sampleRateHz = 48000u;
	uint32_t activeEarlyTapCount = 0u;
	uint32_t activeEmitterCount = 0u;
	uint32_t synthesizedRirLength = 0u;
	uint32_t ceilingBounceCount = 0u;
	uint32_t totalPrimaryRays = 0u;
	uint32_t totalBounceHits = 0u;
	uint32_t earlyTapCandidateCount = 0u;
	uint32_t earlyTapOverflowCount = 0u;
	std::array<float, kAcousticBandCount> rt60Sec{};
	std::array<float, kAcousticBandCount> meanAbsorption{};
	float broadbandRt60Sec = 0.0f;
	float meanFreePathM = 0.0f;
	float estimatedVolumeM3 = 0.0f;
	float estimatedSurfaceAreaM2 = 0.0f;
	float outdoorOpenness01 = 0.0f;

	// Pre-reserved buffers so audio-thread reads perform ZERO allocations!
	std::vector<AcousticEarlyTap> earlyTaps{};
	std::vector<AcousticEmitterResult> emitters{};
	std::vector<float> synthesizedRirMono{};

	void reserveCapacity( uint32_t maxTaps, uint32_t maxEmitters, uint32_t maxRirSamples ) {
		if ( earlyTaps.size() < maxTaps ) {
			earlyTaps.resize( maxTaps );
		}
		if ( emitters.size() < maxEmitters ) {
			emitters.resize( maxEmitters );
		}
		if ( synthesizedRirMono.size() < maxRirSamples ) {
			synthesizedRirMono.resize( maxRirSamples, 0.0f );
		}
	}

	[[nodiscard]] std::span<const AcousticEarlyTap> earlyTapsSpan() const noexcept {
		return std::span<const AcousticEarlyTap>( earlyTaps.data(),
												  std::min<size_t>( activeEarlyTapCount, earlyTaps.size() ) );
	}

	[[nodiscard]] std::span<const AcousticEmitterResult> emittersSpan() const noexcept {
		return std::span<const AcousticEmitterResult>(
			emitters.data(), std::min<size_t>( activeEmitterCount, emitters.size() ) );
	}

	[[nodiscard]] std::span<const float> rirSpan() const noexcept {
		return std::span<const float>( synthesizedRirMono.data(),
									   std::min<size_t>( synthesizedRirLength, synthesizedRirMono.size() ) );
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( AcousticSnapshot ) + earlyTaps.capacity() * sizeof( AcousticEarlyTap ) +
			   emitters.capacity() * sizeof( AcousticEmitterResult ) +
			   synthesizedRirMono.capacity() * sizeof( float );
	}
};

// Lock-free wait-free triple-buffered snapshot exchange (0 audio-thread locks, 0 audio-thread allocs,
// zero torn reads even under back-to-back producer publishes, unified atomic generation!).
class AcousticDoubleBuffer {
	static constexpr uint32_t kIndexMask = 0x3u;
	static constexpr uint32_t kDirtyBit = 0x4u;

	alignas( 128 ) std::array<AcousticSnapshot, 3> buffers_{};
	// Packs (dirtyBit << 2) | middleIndex into a single ARM64 atomic word for strictly wait-free
	// single-operation atomic exchange (ZERO CAS retry loops on either producer or RT consumer!).
	alignas( 128 ) mutable std::atomic<uint32_t> middleState_{ 1u }; // middle = 1, dirty = 0
	alignas( 128 ) std::atomic<uint64_t> publishedGen_{ 0ull };
	alignas( 128 ) uint32_t writerIdx_{ 2u };
	uint64_t producerGen_{ 0ull };
	uint32_t desiredMaxTaps_{ 0u };
	uint32_t desiredMaxEmitters_{ 0u };
	uint32_t desiredMaxRirSamples_{ 0u };
	alignas( 128 ) mutable uint32_t readerIdx_{ 0u };

	void ensureWriterCapacity() {
		auto& w = buffers_[writerIdx_];
		if ( w.earlyTaps.size() < desiredMaxTaps_ || w.emitters.size() < desiredMaxEmitters_ ||
			 w.synthesizedRirMono.size() < desiredMaxRirSamples_ ) {
			w.reserveCapacity( desiredMaxTaps_, desiredMaxEmitters_, desiredMaxRirSamples_ );
		}
	}

public:
	// Single-threaded initialization only (before any RT reader can access this triple buffer):
	// pre-reserves all 3 snapshot slots so initial reads and publishes perform zero reallocations.
	void initializeCapacity( uint32_t maxTaps, uint32_t maxEmitters, uint32_t maxRirSamples ) {
		desiredMaxTaps_ = std::max( desiredMaxTaps_, maxTaps );
		desiredMaxEmitters_ = std::max( desiredMaxEmitters_, maxEmitters );
		desiredMaxRirSamples_ = std::max( desiredMaxRirSamples_, maxRirSamples );
		for ( auto& buf : buffers_ ) {
			buf.reserveCapacity( desiredMaxTaps_, desiredMaxEmitters_, desiredMaxRirSamples_ );
		}
	}

	// Safe to call live on the producer thread during reconfigure() even before the RT reader's
	// first readFrontBuffer(): mutates ONLY the producer-owned inactive back buffer; the other
	// slots grow lazily on the producer side as they cycle back through publish().
	void reserve( uint32_t maxTaps, uint32_t maxEmitters, uint32_t maxRirSamples ) {
		desiredMaxTaps_ = std::max( desiredMaxTaps_, maxTaps );
		desiredMaxEmitters_ = std::max( desiredMaxEmitters_, maxEmitters );
		desiredMaxRirSamples_ = std::max( desiredMaxRirSamples_, maxRirSamples );
		ensureWriterCapacity();
	}

	// Non-RT producer thread acquires its strictly exclusive back buffer to write into.
	[[nodiscard]] AcousticSnapshot& writableBackBuffer() {
		ensureWriterCapacity();
		return buffers_[writerIdx_];
	}

	// Non-RT producer atomically publishes the back buffer as the new middle slot and claims
	// the previous middle slot as its next writable buffer (single wait-free atomic exchange!).
	void publish() noexcept {
		const uint64_t nextGen = ++producerGen_;
		buffers_[writerIdx_].generation = nextGen;
		const uint32_t prev = middleState_.exchange( kDirtyBit | writerIdx_, std::memory_order_acq_rel );
		writerIdx_ = prev & kIndexMask;
		publishedGen_.store( nextGen, std::memory_order_release );
	}

	// Audio-thread lock-free, strictly wait-free (O(1), 0 CAS loops!), zero-allocation snapshot acquisition!
	// Fast path when no new snapshot was published performs 1 acquire load and 0 RMWs.
	[[nodiscard]] const AcousticSnapshot& readFrontBuffer() const noexcept {
		const uint32_t cur = middleState_.load( std::memory_order_acquire );
		if ( ( cur & kDirtyBit ) == 0u ) {
			return buffers_[readerIdx_];
		}
		const uint32_t prev = middleState_.exchange( readerIdx_, std::memory_order_acq_rel );
		readerIdx_ = prev & kIndexMask;
		return buffers_[readerIdx_];
	}

	[[nodiscard]] uint64_t publishedGeneration() const noexcept {
		return publishedGen_.load( std::memory_order_acquire );
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return buffers_[0].memoryBytes() + buffers_[1].memoryBytes() + buffers_[2].memoryBytes() +
			   sizeof( middleState_ ) + sizeof( publishedGen_ ) + sizeof( writerIdx_ ) +
			   sizeof( producerGen_ ) + sizeof( readerIdx_ );
	}
};

namespace detail {

// Simple 2nd-order constant-peak bandpass biquad used to color RIR octave bands cleanly.
struct OctaveBiquad {
	float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
	float s1 = 0.0f, s2 = 0.0f;

	void setBandpass( float centerHz, float sampleRateHz, float q = 1.41421356f ) noexcept {
		const float fc = std::clamp( centerHz, 30.0f, sampleRateHz * 0.44f );
		const float w0 = kAcousticTwoPi * fc / sampleRateHz;
		const float cosW = std::cos( w0 );
		const float sinW = std::sin( w0 );
		const float alpha = sinW / ( 2.0f * q );
		const float invA0 = 1.0f / ( 1.0f + alpha );
		b0 = alpha * invA0;
		b1 = 0.0f;
		b2 = -alpha * invA0;
		a1 = ( -2.0f * cosW ) * invA0;
		a2 = ( 1.0f - alpha ) * invA0;
		s1 = 0.0f;
		s2 = 0.0f;
	}

	[[nodiscard]] float process( float x ) noexcept {
		const float y = b0 * x + s1;
		s1 = b1 * x - a1 * y + s2;
		s2 = b2 * x - a2 * y;
		return y;
	}
};

inline simd_float3 safeNormalize3( simd_float3 v, simd_float3 fallback ) noexcept {
	const float lenSq = simd_length_squared( v );
	if ( !( lenSq > 1.0e-12f && std::isfinite( lenSq ) ) ) {
		return fallback;
	}
	return v * ( 1.0f / std::sqrt( lenSq ) );
}

inline simd_float3 worldToListenerAmbisonicsDir( simd_float3 worldDir,
												 const AcousticListenerFrame& frame ) noexcept {
	const simd_float3 fwd = safeNormalize3( frame.forward, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	const simd_float3 rgt = safeNormalize3( frame.right, simd_make_float3( 0.0f, -1.0f, 0.0f ) );
	const simd_float3 up = safeNormalize3( frame.up, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	// Listener Ambisonics frame: +X = forward, +Y = left (-right), +Z = up.
	const simd_float3 local =
		simd_make_float3( simd_dot( worldDir, fwd ), -simd_dot( worldDir, rgt ), simd_dot( worldDir, up ) );
	return safeNormalize3( local, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
}

// Deterministic reduction of GPU threadgroup stats + candidate taps + emitter results
// into an AcousticSnapshot and compact Room Impulse Response ready for PartitionedConvolutionEngine.
inline void reduceGpuAcousticsToSnapshot( const HardwareRtAcousticsConfig& cfg,
										  const AcousticListenerFrame& listener,
										  std::span<const AcousticGroupStatsGpu> groupStats,
										  std::span<const AcousticEarlyTapGpu> rawTapCandidates,
										  uint32_t validCandidateCount,
										  std::span<const AcousticEmitterTraceOutGpu> rawEmitters,
										  AcousticSnapshot& outSnap,
										  std::vector<uint32_t>* scratchValidIndices = nullptr,
										  uint32_t earlyTapOverflowCount = 0u ) {
	const uint32_t sr = std::max( 8000u, cfg.sampleRateHz );
	const uint32_t maxRirSamples =
		std::max<uint32_t>( 64u, static_cast<uint32_t>( std::ceil( cfg.rirDurationSec * float( sr ) ) ) );
	outSnap.reserveCapacity( cfg.maxEarlyTaps,
							 std::max<uint32_t>( cfg.maxEmitters, uint32_t( rawEmitters.size() ) ),
							 maxRirSamples );
	outSnap.sampleRateHz = sr;
	outSnap.earlyTapCandidateCount = validCandidateCount;
	outSnap.earlyTapOverflowCount = earlyTapOverflowCount;

	// 1. Reduce per-threadgroup statistics deterministically in double precision.
	double hitAbsSum[kAcousticBandCount]{};
	double primaryDistSum = 0.0;
	double primaryDistCubeSum = 0.0;
	double bounceChordSum = 0.0;
	double bounceWeightSum = 0.0;
	uint64_t totalHitCount = 0u;
	uint64_t bounceHitCount = 0u;
	uint64_t primaryHitCount = 0u;
	uint64_t primaryMissCount = 0u;
	uint64_t upwardPrimaryCount = 0u;
	uint64_t ceilingHitCount = 0u;
	uint64_t escapedRayCount = 0u;
	uint64_t totalInteractionCount = 0u;

	for ( const auto& g : groupStats ) {
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			hitAbsSum[b] += double( g.hitAbsorptionSum[b] );
		}
		primaryDistSum += double( g.primaryDistSumM );
		primaryDistCubeSum += double( g.primaryDistCubeSumM3 );
		bounceChordSum += double( g.bounceChordSumM );
		bounceWeightSum += double( g.bounceHitWeightSum );
		totalHitCount += g.totalHitCount;
		bounceHitCount += g.bounceHitCount;
		primaryHitCount += g.primaryHitCount;
		primaryMissCount += g.primaryMissCount;
		upwardPrimaryCount += g.upwardPrimaryCount;
		ceilingHitCount += g.ceilingHitCount;
		escapedRayCount += g.escapedRayCount;
		totalInteractionCount += g.totalInteractionCount;
	}

	const uint64_t totalRays = std::max<uint64_t>( 1u, primaryHitCount + primaryMissCount );
	outSnap.totalPrimaryRays = static_cast<uint32_t>( totalRays );
	outSnap.totalBounceHits = static_cast<uint32_t>( bounceHitCount );
	outSnap.ceilingBounceCount = static_cast<uint32_t>( ceilingHitCount );

	const double escapeRatio = std::clamp( double( escapedRayCount ) / double( totalRays ), 0.0, 1.0 );
	const double primaryMissRatio = std::clamp( double( primaryMissCount ) / double( totalRays ), 0.0, 1.0 );
	const double upwardMissRatio =
		upwardPrimaryCount > 0u
			? std::clamp( 1.0 - double( ceilingHitCount ) / double( upwardPrimaryCount ), 0.0, 1.0 )
			: 1.0;
	outSnap.outdoorOpenness01 = static_cast<float>(
		std::clamp( std::max( escapeRatio, 0.5 * ( primaryMissRatio + upwardMissRatio ) ), 0.0, 1.0 ) );

	// 2. Cauchy-Crofton Mean Free Path (4V/S), Spherical Integral Volume & Per-Band Eyring RT60.
	const bool isOpenSky = ( bounceHitCount == 0u ) || ( escapeRatio >= 0.98 && ceilingHitCount == 0u );
	if ( isOpenSky || totalHitCount == 0u ) {
		outSnap.meanFreePathM = 0.0f;
		outSnap.estimatedVolumeM3 = 0.0f;
		outSnap.estimatedSurfaceAreaM2 = 0.0f;
		outSnap.broadbandRt60Sec = 0.0f;
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			outSnap.meanAbsorption[b] = cfg.outdoorSkyAbsorption;
			outSnap.rt60Sec[b] = 0.0f;
		}
	} else {
		// Exact Cauchy-Crofton chord length from wall-to-wall bounces (b >= 1) -> 4V/S!
		const double mfpM =
			( bounceWeightSum > 0.5 )
				? ( bounceChordSum / bounceWeightSum )
				: ( 2.0 * primaryDistSum / double( std::max<uint64_t>( 1u, primaryHitCount ) ) );
		const double clampedMfp = std::clamp( mfpM, 0.35, double( cfg.maxRayDistanceM ) );
		// Exact spherical-integral enclosed volume V = (4*pi/3) * E[r_0^3] over hitting rays.
		const double enclosedFrac = 1.0 - primaryMissRatio;
		const double volM3 = ( 4.0 * double( kAcousticPi ) / 3.0 ) *
							 ( primaryDistCubeSum / double( std::max<uint64_t>( 1u, primaryHitCount ) ) ) *
							 enclosedFrac;
		const double surfM2 = ( clampedMfp > 1.0e-4 ) ? ( 4.0 * volM3 / clampedMfp ) : 0.0;

		outSnap.meanFreePathM = static_cast<float>( clampedMfp );
		outSnap.estimatedVolumeM3 = static_cast<float>( std::max( 0.0, volM3 ) );
		outSnap.estimatedSurfaceAreaM2 = static_cast<float>( std::max( 0.0, surfM2 ) );

		// Eyring's formula with exact ISO 9613-1 air attenuation (Nepers/m):
		//   T60(f) = (6 * ln(10) * l_bar) / (c * (-ln(1 - alpha_eff(f)) + m_air(f) * l_bar))
		constexpr double kSixLn10 = 13.815510557964274; // 6 * ln(10)
		constexpr double kDbToNp = 0.23025850929940457; // ln(10) / 10
		const double humScale = std::clamp( 1.35 - 0.70 * double( cfg.airHumidity01 ), 0.65, 1.35 );
		const double denomInteractions = double( std::max<uint64_t>( 1u, totalInteractionCount ) );
		const double c = double( std::max( 100.0f, cfg.speedOfSoundMps ) );

		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			const double effAlpha =
				std::clamp( ( hitAbsSum[b] + double( escapedRayCount ) * double( cfg.outdoorSkyAbsorption ) ) /
								denomInteractions,
							0.005, 0.9995 );
			outSnap.meanAbsorption[b] = static_cast<float>( effAlpha );

			const double mAirNpPerM = double( kAcousticAirAbsorptionDbPerM[b] ) * humScale * kDbToNp;
			const double eyringDenom =
				-std::log( std::max( 1.0e-4, 1.0 - effAlpha ) ) + mAirNpPerM * clampedMfp;
			double t60 =
				( eyringDenom > 1.0e-6 ) ? ( ( kSixLn10 * clampedMfp ) / ( c * eyringDenom ) ) : cfg.maxRt60Sec;
			// Smooth open-space damping when rays predominantly escape to open sky.
			t60 *= std::clamp( 1.0 - 0.85 * escapeRatio, 0.0, 1.0 );
			outSnap.rt60Sec[b] =
				static_cast<float>( std::clamp( t60, double( cfg.minRt60Sec ), double( cfg.maxRt60Sec ) ) );
		}
		// ISO 3382 mid-frequency broadband RT60 average (500 Hz & 1 kHz = bands 2 & 3).
		outSnap.broadbandRt60Sec = 0.5f * ( outSnap.rt60Sec[2] + outSnap.rt60Sec[3] );
	}

	// 3. Copy & cluster Early Reflection Tap Cloud (sorted by delay, angular+temporal deduplication).
	// Reuses caller-owned scratch buffer when supplied -> ZERO steady-state heap allocations!
	const uint32_t candCount =
		std::min<uint32_t>( validCandidateCount, static_cast<uint32_t>( rawTapCandidates.size() ) );
	std::vector<uint32_t> localFallbackIndices;
	std::vector<uint32_t>& validIndices =
		( scratchValidIndices != nullptr ) ? *scratchValidIndices : localFallbackIndices;
	validIndices.clear();
	if ( validIndices.capacity() < candCount ) {
		validIndices.reserve( candCount );
	}
	for ( uint32_t i = 0u; i < candCount; ++i ) {
		if ( rawTapCandidates[i].valid != 0u ) {
			validIndices.push_back( i );
		}
	}
	std::sort( validIndices.begin(), validIndices.end(), [&]( uint32_t a, uint32_t b ) {
		return rawTapCandidates[a].arrivalDirAndDelaySec.w < rawTapCandidates[b].arrivalDirAndDelaySec.w;
	} );

	const float minDeltaSec = cfg.minTapDelayDeltaMs * 0.001f;
	uint32_t outTapCount = 0u;
	for ( uint32_t idx : validIndices ) {
		const auto& raw = rawTapCandidates[idx];
		const float delaySec = raw.arrivalDirAndDelaySec.w;
		const simd_float3 worldDir =
			safeNormalize3( simd_make_float3( raw.arrivalDirAndDelaySec.x, raw.arrivalDirAndDelaySec.y,
											  raw.arrivalDirAndDelaySec.z ),
							simd_make_float3( 1.0f, 0.0f, 0.0f ) );

		// Merge nearby taps in similar direction & delay window to prevent comb-filtering artifacts.
		bool merged = false;
		for ( uint32_t j = outTapCount; j > 0u; --j ) {
			auto& existing = outSnap.earlyTaps[j - 1u];
			if ( delaySec - existing.delaySec > minDeltaSec ) {
				break;
			}
			if ( existing.emitterIndex == raw.emitterIndex &&
				 simd_dot( existing.arrivalDirWorld, worldDir ) > 0.85f ) {
				// Sum inverse-PDF Monte Carlo tap energies so total acoustic energy is strictly conserved!
				float sumE = 0.0f;
				for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
					existing.bandEnergy[b] += std::max( 0.0f, raw.bandEnergy[b] );
					sumE += existing.bandEnergy[b];
				}
				existing.broadbandGain = std::sqrt( std::max( 0.0f, sumE * 0.125f ) );
				merged = true;
				break;
			}
		}
		if ( merged ) {
			continue;
		}
		if ( outTapCount >= cfg.maxEarlyTaps ) {
			break;
		}

		AcousticEarlyTap tap{};
		tap.arrivalDirWorld = worldDir;
		tap.arrivalDir = worldToListenerAmbisonicsDir( worldDir, listener );
		tap.delaySec = delaySec;
		tap.delaySamples = delaySec * float( sr );
		tap.distanceM = raw.distanceM;
		tap.emitterIndex = raw.emitterIndex;
		tap.bounceOrder = raw.bounceOrder;
		float sumE = 0.0f;
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			tap.bandEnergy[b] = std::max( 0.0f, raw.bandEnergy[b] );
			sumE += tap.bandEnergy[b];
		}
		tap.broadbandGain = std::sqrt( std::max( 0.0f, sumE * 0.125f ) );
		outSnap.earlyTaps[outTapCount++] = tap;
	}
	outSnap.activeEarlyTapCount = outTapCount;

	// 4. Copy per-emitter Direct-Path Occlusion & UTD Edge-Diffraction results.
	const uint32_t emCount = static_cast<uint32_t>( rawEmitters.size() );
	outSnap.activeEmitterCount = emCount;
	for ( uint32_t e = 0u; e < emCount; ++e ) {
		const auto& src = rawEmitters[e];
		auto& dst = outSnap.emitters[e];
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			dst.directBandGain[b] = src.directBandGain[b];
			dst.diffractedBandGain[b] = src.diffractedBandGain[b];
		}
		dst.directOcclusion01 = src.directOcclusion01;
		dst.edgeDiffractionRatio01 = src.edgeDiffractionRatio01;
		dst.directDistanceM = src.directDistanceM;
		dst.wallThicknessM = src.wallThicknessM;
		dst.directHitCount = src.directHitCount;
		dst.openDiffractionPaths = src.openDiffractionPaths;
	}

	// 5. Synthesize compact Room Impulse Response (RIR) ready for PartitionedConvolutionEngine!
	const float maxBandRt60 = *std::max_element( outSnap.rt60Sec.begin(), outSnap.rt60Sec.end() );
	const float activeDurSec =
		isOpenSky ? 0.02f : std::min( cfg.rirDurationSec, std::max( 0.06f, maxBandRt60 ) );
	const uint32_t rirLen = std::clamp<uint32_t>(
		static_cast<uint32_t>( std::ceil( activeDurSec * float( sr ) ) ), 64u, maxRirSamples );
	outSnap.synthesizedRirLength = rirLen;
	std::fill_n( outSnap.synthesizedRirMono.data(), rirLen, 0.0f );

	if ( cfg.directInRir ) {
		outSnap.synthesizedRirMono[0] = 1.0f;
	}

	// 5a. Inject discrete 8-band spectrally colored HW-RT early reflection taps
	// (fractional-sample linear interpolation through 8 parallel OctaveBiquad bands, 0 heap allocs!).
	if ( outTapCount > 0u ) {
		std::array<OctaveBiquad, kAcousticBandCount> earlyFilters{};
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			earlyFilters[b].setBandpass( kAcousticBandCenterHz[b], float( sr ), 1.41421356f );
		}
		uint32_t maxTapSample = 0u;
		for ( uint32_t t = 0u; t < outTapCount; ++t ) {
			const uint32_t idx0 =
				static_cast<uint32_t>( std::max( 0.0f, std::floor( outSnap.earlyTaps[t].delaySamples ) ) );
			if ( idx0 + 1u < rirLen ) {
				maxTapSample = std::max( maxTapSample, idx0 + 1u );
			}
		}
		const uint32_t ringOutSamples = std::max<uint32_t>( 256u, sr / 32u );
		const uint32_t earlyEnd = std::min<uint32_t>( rirLen, maxTapSample + ringOutSamples );
		uint32_t tapCursor = 0u;
		std::array<float, kAcousticBandCount> nextFracCarry{};
		for ( uint32_t n = 0u; n < earlyEnd; ++n ) {
			std::array<float, kAcousticBandCount> bandExcite = nextFracCarry;
			nextFracCarry.fill( 0.0f );
			while ( tapCursor < outTapCount ) {
				const auto& tap = outSnap.earlyTaps[tapCursor];
				const float pos = std::max( 0.0f, tap.delaySamples );
				const uint32_t idx0 = static_cast<uint32_t>( std::floor( pos ) );
				if ( idx0 > n ) {
					break;
				}
				if ( idx0 == n && idx0 + 1u < rirLen ) {
					const float frac = pos - float( idx0 );
					const float w0 = 1.0f - frac;
					const float w1 = frac;
					const float sign = ( ( tapCursor & 1u ) == 0u ) ? 1.0f : -1.0f;
					for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
						const float amp =
							sign * std::min( 0.65f, std::sqrt( std::max( 0.0f, tap.bandEnergy[b] ) ) );
						bandExcite[b] += amp * w0;
						nextFracCarry[b] += amp * w1;
					}
				}
				++tapCursor;
			}
			float coloredSample = 0.0f;
			for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
				coloredSample += earlyFilters[b].process( bandExcite[b] );
			}
			outSnap.synthesizedRirMono[n] += coloredSample;
		}
	}

	// 5b. Synthesize 8-band frequency-dependent late diffuse velvet-noise tail when enclosed.
	if ( !isOpenSky && maxBandRt60 > 0.02f ) {
		const float mixingTimeSec = std::clamp(
			( 2.5f * outSnap.meanFreePathM ) / std::max( 100.0f, cfg.speedOfSoundMps ), 0.006f, 0.060f );
		const uint32_t mixSample =
			std::min<uint32_t>( rirLen - 1u, static_cast<uint32_t>( mixingTimeSec * float( sr ) ) );
		const float enclosedScale = std::clamp( 1.0f - outSnap.outdoorOpenness01, 0.0f, 1.0f );

		std::array<OctaveBiquad, kAcousticBandCount> filters{};
		std::array<float, kAcousticBandCount> decayRate{};
		for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
			filters[b].setBandpass( kAcousticBandCenterHz[b], float( sr ), 1.41421356f );
			const float rt = std::max( 0.015f, outSnap.rt60Sec[b] );
			// Amplitude decays by 60 dB (-6.907755 Np) over RT60 seconds.
			decayRate[b] = 6.907755278982137f / ( rt * float( sr ) );
		}

		// Velvet-noise grid (deterministic sparse +/-1 impulses, ~2400 impulses/sec -> smooth diffuse cloud).
		const uint32_t gridStep = std::max<uint32_t>( 4u, sr / 2400u );
		const float lateGain = 0.22f * enclosedScale / std::sqrt( float( kAcousticBandCount ) );
		uint32_t rng = 0x51A7F31Bu;
		for ( uint32_t n = mixSample; n < rirLen; ++n ) {
			float excite = 0.0f;
			if ( ( ( n - mixSample ) % gridStep ) == 0u ) {
				rng = rt_detail::rtHashU32( rng + n * 747796405u + 2891336453u );
				excite = ( ( rng & 1u ) == 0u ) ? 1.0f : -1.0f;
			}
			const float fadeIn =
				std::min( 1.0f, float( n - mixSample ) / float( std::max<uint32_t>( 32u, sr / 100u ) ) );
			const float dt = float( n - mixSample );
			float sample = 0.0f;
			for ( uint32_t b = 0u; b < kAcousticBandCount; ++b ) {
				const float bandSig = filters[b].process( excite );
				const float env = std::exp( -decayRate[b] * dt );
				sample += bandSig * env;
			}
			outSnap.synthesizedRirMono[n] += sample * lateGain * fadeIn;
		}
	}
}

} // namespace detail

// ============================================================================
// Memory Footprint Telemetry & Real Metal Hardware-RT Engine
// ============================================================================

struct HardwareRtAcousticsMemoryFootprint {
	size_t blasBytes = 0u;
	size_t tlasBytes = 0u;
	size_t geometryBufferBytes = 0u;
	size_t traceWorkBufferBytes = 0u;
	size_t totalGpuBytes = 0u;
	size_t doubleBufferCpuBytes = 0u;
	size_t materialTableCpuBytes = 0u;
	size_t totalCpuBytes = 0u;
};

#ifdef __OBJC__

struct AcousticMeshHandle {
	uint32_t index = kAcousticInvalidOffset;
	[[nodiscard]] explicit operator bool() const noexcept { return index != kAcousticInvalidOffset; }
};

class HardwareRtAcousticsEngine {
	struct RegisteredMesh {
		id<MTLAccelerationStructure> blas = nil;
		uint32_t vertexOffset = 0u;
		uint32_t vertexCount = 0u;
		uint32_t indexOffset = 0u;
		uint32_t indexCount = 0u;
	};

	struct RegisteredInstance {
		uint32_t meshIndex = 0u;
		simd_float4x4 transform = matrix_identity_float4x4;
		uint32_t materialId = 0u;
		uint32_t triangleMaterialOffset = kAcousticInvalidOffset;
	};

	HardwareRtAcousticsConfig cfg_{};
	id<MTLDevice> device_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLLibrary> library_ = nil;
	id<MTLComputePipelineState> roomKernel_ = nil;
	id<MTLComputePipelineState> directKernel_ = nil;

	AcousticMaterialTable materials_{};
	AcousticDoubleBuffer snapshotBuffer_{};

	// Dynamic scene geometry pools (zero arbitrary hard caps).
	std::vector<simd_float4> cpuVertices_{};
	std::vector<uint32_t> cpuIndices_{};
	std::vector<uint32_t> cpuTriMaterialIds_{};
	std::vector<RegisteredMesh> meshes_{};
	std::vector<RegisteredInstance> instances_{};

	// GPU resources (dynamically grown cleanly as scene / ray budget grows).
	id<MTLBuffer> bufVertices_ = nil;
	id<MTLBuffer> bufIndices_ = nil;
	id<MTLBuffer> bufTriMaterials_ = nil;
	id<MTLBuffer> bufInstancesMeta_ = nil;
	id<MTLBuffer> bufMaterials_ = nil;
	id<MTLBuffer> bufEmitters_ = nil;
	id<MTLBuffer> bufGroupStats_ = nil;
	id<MTLBuffer> bufEarlyTaps_ = nil;
	id<MTLBuffer> bufTapCounter_ = nil;
	id<MTLBuffer> bufEmitterOut_ = nil;
	id<MTLBuffer> bufInstanceDescriptors_ = nil;
	id<MTLAccelerationStructure> tlas_ = nil;

	uint32_t gpuGroupCapacity_ = 0u;
	uint32_t gpuTapCapacity_ = 0u;
	uint32_t dynamicTapCandidateCapacity_ = 0u;
	uint32_t lastEarlyTapOverflowCount_ = 0u;
	uint64_t totalEarlyTapOverflowCount_ = 0ull;
	uint32_t gpuEmitterCapacity_ = 0u;
	uint32_t gpuMaterialCapacity_ = 0u;
	bool geometryBuffersDirty_ = true;
	bool tlasDirty_ = true;
	uint32_t frameCounter_ = 0u;

	// Pre-allocated steady-state scratch buffers (0 per-call heap allocations in traceAndPublish!).
	std::vector<uint32_t> scratchValidTapIndices_{};
	std::vector<__unsafe_unretained id<MTLResource>> scratchBlasResources_{};

	double lastGpuTotalMs_ = 0.0;

	[[nodiscard]] static uint32_t
	computeInitialTapCandidateCapacity( const HardwareRtAcousticsConfig& cfg ) noexcept {
		const uint32_t baseProbeRays = std::max( cfg.maxEarlyTaps * 4u, 256u );
		const uint32_t tapsPerRay = std::min( std::max( 1u, cfg.maxBounces ), kAcousticMaxTapsPerRay );
		return baseProbeRays * tapsPerRay;
	}

	static std::string readShaderText( const std::string& path ) {
		std::ifstream f( path );
		if ( !f.good() ) {
			throw std::runtime_error( "HardwareRtAcousticsEngine: unable to open shader file: " + path );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line == "#pragma once" ) {
				continue;
			}
			out += line;
			out.push_back( '\n' );
		}
		return out;
	}

	static id<MTLLibrary> compileLibraryFromDisk( id<MTLDevice> dev, const std::string& headerPath,
												  const std::string& metalPath ) {
		std::string hdr = readShaderText( headerPath );
		std::string body = readShaderText( metalPath );
		const std::string inc = "#include \"HardwareRtAcoustics.h\"";
		const size_t pos = body.find( inc );
		if ( pos != std::string::npos ) {
			body.replace( pos, inc.size(), hdr );
		} else {
			body = hdr + "\n" + body;
		}
		MTLCompileOptions* opts = [MTLCompileOptions new];
		opts.languageVersion = MTLLanguageVersion3_1;
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
		NSError* err = nil;
		id<MTLLibrary> lib =
			[dev newLibraryWithSource:[NSString stringWithUTF8String:body.c_str()] options:opts error:&err];
		if ( lib == nil ) {
			throw std::runtime_error( std::string( "HardwareRtAcoustics Metal compile failed: " ) +
									  ( err ? err.localizedDescription.UTF8String : "unknown" ) );
		}
		return lib;
	}

	void ensureWorkBuffers( uint32_t rayCount, uint32_t maxTapCandidates, uint32_t emitterCount ) {
		const uint32_t numGroups =
			( std::max( 1u, rayCount ) + kAcousticThreadgroupSize - 1u ) / kAcousticThreadgroupSize;
		if ( numGroups > gpuGroupCapacity_ || bufGroupStats_ == nil ) {
			gpuGroupCapacity_ = numGroups;
			bufGroupStats_ =
				[device_ newBufferWithLength:size_t( gpuGroupCapacity_ ) * sizeof( AcousticGroupStatsGpu )
									 options:MTLResourceStorageModeShared];
		}
		const uint32_t tapCap = std::max( 1u, maxTapCandidates );
		if ( tapCap > gpuTapCapacity_ || bufEarlyTaps_ == nil ) {
			gpuTapCapacity_ = tapCap;
			bufEarlyTaps_ =
				[device_ newBufferWithLength:size_t( gpuTapCapacity_ ) * sizeof( AcousticEarlyTapGpu )
									 options:MTLResourceStorageModeShared];
		}
		if ( scratchValidTapIndices_.capacity() < tapCap ) {
			scratchValidTapIndices_.reserve( tapCap );
		}
		if ( bufTapCounter_ == nil ) {
			bufTapCounter_ =
				[device_ newBufferWithLength:size_t( kAcousticTapCounterWords ) * sizeof( uint32_t )
									 options:MTLResourceStorageModeShared];
		}
		const uint32_t emCap = std::max<uint32_t>( 1u, std::max( cfg_.maxEmitters, emitterCount ) );
		if ( emCap > gpuEmitterCapacity_ || bufEmitters_ == nil || bufEmitterOut_ == nil ) {
			gpuEmitterCapacity_ = emCap;
			bufEmitters_ =
				[device_ newBufferWithLength:size_t( gpuEmitterCapacity_ ) * sizeof( AcousticEmitterGpu )
									 options:MTLResourceStorageModeShared];
			bufEmitterOut_ = [device_
				newBufferWithLength:size_t( gpuEmitterCapacity_ ) * sizeof( AcousticEmitterTraceOutGpu )
							options:MTLResourceStorageModeShared];
		}
		const uint32_t matCount = std::max( 1u, materials_.size() );
		if ( matCount > gpuMaterialCapacity_ || bufMaterials_ == nil ) {
			gpuMaterialCapacity_ = matCount;
			bufMaterials_ =
				[device_ newBufferWithLength:size_t( gpuMaterialCapacity_ ) * sizeof( AcousticMaterialGpu )
									 options:MTLResourceStorageModeShared];
			materials_.setMaterial( 0u, materials_.at( 0u ) ); // mark dirty for upload
		}
		if ( materials_.dirty() ) {
			std::memcpy( bufMaterials_.contents, materials_.span().data(),
						 size_t( materials_.size() ) * sizeof( AcousticMaterialGpu ) );
			materials_.clearDirty();
		}
	}

	void syncGeometryBuffers() {
		if ( !geometryBuffersDirty_ && bufVertices_ != nil && bufIndices_ != nil ) {
			return;
		}
		const size_t vBytes = std::max<size_t>( 1u, cpuVertices_.size() ) * sizeof( simd_float4 );
		const size_t iBytes = std::max<size_t>( 3u, cpuIndices_.size() ) * sizeof( uint32_t );
		const size_t tBytes = std::max<size_t>( 1u, cpuTriMaterialIds_.size() ) * sizeof( uint32_t );
		bufVertices_ = [device_ newBufferWithLength:vBytes options:MTLResourceStorageModeShared];
		bufIndices_ = [device_ newBufferWithLength:iBytes options:MTLResourceStorageModeShared];
		bufTriMaterials_ = [device_ newBufferWithLength:tBytes options:MTLResourceStorageModeShared];
		if ( !cpuVertices_.empty() ) {
			std::memcpy( bufVertices_.contents, cpuVertices_.data(),
						 cpuVertices_.size() * sizeof( simd_float4 ) );
		}
		if ( !cpuIndices_.empty() ) {
			std::memcpy( bufIndices_.contents, cpuIndices_.data(), cpuIndices_.size() * sizeof( uint32_t ) );
		}
		if ( !cpuTriMaterialIds_.empty() ) {
			std::memcpy( bufTriMaterials_.contents, cpuTriMaterialIds_.data(),
						 cpuTriMaterialIds_.size() * sizeof( uint32_t ) );
		}
		geometryBuffersDirty_ = false;
	}

public:
	HardwareRtAcousticsEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> queue, const HardwareRtAcousticsConfig& cfg,
			   id<MTLLibrary> precompiledLib = nil,
			   const std::string& headerPath = "OrraMetal/Engine/Audio/Frontier/HardwareRtAcoustics.h",
			   const std::string& metalPath = "OrraMetal/Engine/Audio/Frontier/HardwareRtAcoustics.metal" ) {
		if ( dev == nil || queue == nil ) {
			throw std::invalid_argument( "HardwareRtAcousticsEngine requires valid Metal device and queue" );
		}
		if ( !dev.supportsRaytracing ) {
			throw std::runtime_error( "Metal device does not support Hardware Raytracing" );
		}
		device_ = dev;
		queue_ = queue;
		cfg_ = cfg;
		materials_.resetDefaults( cfg_.initialMaterialCapacity );

		const uint32_t maxRirSamples = std::max<uint32_t>(
			64u, static_cast<uint32_t>( std::ceil( cfg_.rirDurationSec * float( cfg_.sampleRateHz ) ) ) );
		snapshotBuffer_.initializeCapacity( cfg_.maxEarlyTaps, cfg_.maxEmitters, maxRirSamples );
		dynamicTapCandidateCapacity_ = computeInitialTapCandidateCapacity( cfg_ );
		lastEarlyTapOverflowCount_ = 0u;
		totalEarlyTapOverflowCount_ = 0ull;
		scratchValidTapIndices_.reserve( dynamicTapCandidateCapacity_ );

		library_ = ( precompiledLib != nil ) ? precompiledLib
											 : compileLibraryFromDisk( device_, headerPath, metalPath );

		NSError* err = nil;
		id<MTLFunction> fnRoom = [library_ newFunctionWithName:@"acousticTraceRoomAndEarlyKernel"];
		id<MTLFunction> fnDirect = [library_ newFunctionWithName:@"acousticTraceDirectAndDiffractionKernel"];
		if ( fnRoom == nil || fnDirect == nil ) {
			throw std::runtime_error( "HardwareRtAcousticsEngine: missing Metal kernel entry points" );
		}
		roomKernel_ = [device_ newComputePipelineStateWithFunction:fnRoom error:&err];
		if ( roomKernel_ == nil ) {
			throw std::runtime_error( std::string( "Failed creating roomKernel pipeline: " ) +
									  ( err ? err.localizedDescription.UTF8String : "unknown" ) );
		}
		directKernel_ = [device_ newComputePipelineStateWithFunction:fnDirect error:&err];
		if ( directKernel_ == nil ) {
			throw std::runtime_error( std::string( "Failed creating directKernel pipeline: " ) +
									  ( err ? err.localizedDescription.UTF8String : "unknown" ) );
		}
	}

	void reconfigure( const HardwareRtAcousticsConfig& cfg ) {
		cfg_ = cfg;
		const uint32_t maxRirSamples = std::max<uint32_t>(
			64u, static_cast<uint32_t>( std::ceil( cfg_.rirDurationSec * float( cfg_.sampleRateHz ) ) ) );
		snapshotBuffer_.reserve( cfg_.maxEarlyTaps, cfg_.maxEmitters, maxRirSamples );
		dynamicTapCandidateCapacity_ =
			std::max( dynamicTapCandidateCapacity_, computeInitialTapCandidateCapacity( cfg_ ) );
		if ( scratchValidTapIndices_.capacity() < dynamicTapCandidateCapacity_ ) {
			scratchValidTapIndices_.reserve( dynamicTapCandidateCapacity_ );
		}
	}

	[[nodiscard]] const HardwareRtAcousticsConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] AcousticMaterialTable& materials() noexcept { return materials_; }
	[[nodiscard]] const AcousticMaterialTable& materials() const noexcept { return materials_; }

	// Clear all scene meshes & instances (keeps pipelines and material table intact).
	void clearScene() {
		cpuVertices_.clear();
		cpuIndices_.clear();
		cpuTriMaterialIds_.clear();
		meshes_.clear();
		instances_.clear();
		tlas_ = nil;
		bufVertices_ = nil;
		bufIndices_ = nil;
		bufTriMaterials_ = nil;
		bufInstancesMeta_ = nil;
		bufInstanceDescriptors_ = nil;
		geometryBuffersDirty_ = true;
		tlasDirty_ = true;
		scratchBlasResources_.clear();
	}

	// Register a triangle mesh (positions in meters) for Hardware-RT BLAS construction.
	AcousticMeshHandle addMesh( std::span<const simd_float3> positionsM, std::span<const uint32_t> indices ) {
		if ( positionsM.empty() || indices.size() < 3u || ( indices.size() % 3u ) != 0u ) {
			throw std::invalid_argument( "HardwareRtAcousticsEngine::addMesh requires valid triangles" );
		}
		RegisteredMesh m{};
		m.vertexOffset = static_cast<uint32_t>( cpuVertices_.size() );
		m.vertexCount = static_cast<uint32_t>( positionsM.size() );
		m.indexOffset = static_cast<uint32_t>( cpuIndices_.size() );
		m.indexCount = static_cast<uint32_t>( indices.size() );

		cpuVertices_.reserve( cpuVertices_.size() + positionsM.size() );
		for ( const auto& p : positionsM ) {
			cpuVertices_.push_back( simd_make_float4( p.x, p.y, p.z, 1.0f ) );
		}
		cpuIndices_.insert( cpuIndices_.end(), indices.begin(), indices.end() );

		const uint32_t handleIdx = static_cast<uint32_t>( meshes_.size() );
		meshes_.push_back( m );
		geometryBuffersDirty_ = true;
		tlasDirty_ = true;
		return AcousticMeshHandle{ handleIdx };
	}

	// Add an instanced acoustic geometry element with affine transform and material assignment.
	uint32_t addInstance( AcousticMeshHandle mesh, const simd_float4x4& transform, uint32_t materialId,
						  std::span<const uint32_t> perTriangleMaterialIds = {} ) {
		if ( !mesh || mesh.index >= meshes_.size() ) {
			throw std::invalid_argument( "Invalid AcousticMeshHandle" );
		}
		RegisteredInstance inst{};
		inst.meshIndex = mesh.index;
		inst.transform = transform;
		inst.materialId = materialId;
		if ( !perTriangleMaterialIds.empty() ) {
			const uint32_t triCount = meshes_[mesh.index].indexCount / 3u;
			if ( perTriangleMaterialIds.size() < size_t( triCount ) ) {
				throw std::invalid_argument( "HardwareRtAcousticsEngine::addInstance: perTriangleMaterialIds "
											 "shorter than mesh triangle count" );
			}
			inst.triangleMaterialOffset = static_cast<uint32_t>( cpuTriMaterialIds_.size() );
			cpuTriMaterialIds_.insert( cpuTriMaterialIds_.end(), perTriangleMaterialIds.begin(),
									   perTriangleMaterialIds.begin() + ptrdiff_t( triCount ) );
			geometryBuffersDirty_ = true;
		}
		const uint32_t idx = static_cast<uint32_t>( instances_.size() );
		instances_.push_back( inst );
		tlasDirty_ = true;
		return idx;
	}

	// Build real Metal Hardware-RT BLAS (MTLPrimitiveAccelerationStructure) and
	// TLAS (MTLInstanceAccelerationStructure) on GPU.
	void buildAccelerationStructures() {
		if ( meshes_.empty() || instances_.empty() ) {
			tlas_ = nil;
			tlasDirty_ = false;
			return;
		}
		syncGeometryBuffers();

		// 1. Build missing BLASes (MTLPrimitiveAccelerationStructure).
		struct PendingBlas {
			uint32_t meshIdx = 0u;
			MTLPrimitiveAccelerationStructureDescriptor* desc = nil;
			size_t scratchOffset = 0u;
		};
		std::vector<PendingBlas> pending;
		size_t totalBlasScratch = 0u;

		for ( uint32_t i = 0u; i < meshes_.size(); ++i ) {
			if ( meshes_[i].blas != nil ) {
				continue;
			}
			MTLAccelerationStructureTriangleGeometryDescriptor* geo =
				[MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
			geo.vertexBuffer = bufVertices_;
			geo.vertexBufferOffset = size_t( meshes_[i].vertexOffset ) * sizeof( simd_float4 );
			geo.vertexFormat = MTLAttributeFormatFloat3;
			geo.vertexStride = sizeof( simd_float4 );
			geo.indexBuffer = bufIndices_;
			geo.indexBufferOffset = size_t( meshes_[i].indexOffset ) * sizeof( uint32_t );
			geo.indexType = MTLIndexTypeUInt32;
			geo.triangleCount = meshes_[i].indexCount / 3u;
			geo.opaque = YES;

			MTLPrimitiveAccelerationStructureDescriptor* desc =
				[MTLPrimitiveAccelerationStructureDescriptor descriptor];
			desc.geometryDescriptors = @[ geo ];

			const MTLAccelerationStructureSizes sizes = [device_ accelerationStructureSizesWithDescriptor:desc];
			meshes_[i].blas = [device_ newAccelerationStructureWithSize:sizes.accelerationStructureSize];
			if ( meshes_[i].blas == nil ) {
				throw std::runtime_error( "Failed allocating Metal BLAS acceleration structure" );
			}
			pending.push_back( PendingBlas{ i, desc, totalBlasScratch } );
			totalBlasScratch += ( sizes.buildScratchBufferSize + 255u ) & ~size_t( 255u );
		}

		// 2. Build instance metadata & TLAS descriptor (MTLInstanceAccelerationStructure).
		NSMutableArray<id<MTLAccelerationStructure>>* blasList =
			[NSMutableArray arrayWithCapacity:meshes_.size()];
		for ( const auto& m : meshes_ ) {
			[blasList addObject:m.blas];
		}

		std::vector<MTLAccelerationStructureInstanceDescriptor> instDescs( instances_.size() );
		std::vector<AcousticInstanceMetaGpu> instMeta( instances_.size() );
		for ( size_t i = 0u; i < instances_.size(); ++i ) {
			const auto& src = instances_[i];
			const auto& m = meshes_[src.meshIndex];
			const simd_float4x4& xform = src.transform;

			MTLAccelerationStructureInstanceDescriptor d{};
			d.transformationMatrix =
				MTLPackedFloat4x3( { xform.columns[0].x, xform.columns[0].y, xform.columns[0].z },
								   { xform.columns[1].x, xform.columns[1].y, xform.columns[1].z },
								   { xform.columns[2].x, xform.columns[2].y, xform.columns[2].z },
								   { xform.columns[3].x, xform.columns[3].y, xform.columns[3].z } );
			d.options = MTLAccelerationStructureInstanceOptionOpaque |
						MTLAccelerationStructureInstanceOptionDisableTriangleCulling;
			d.mask = 0xFFu;
			d.intersectionFunctionTableOffset = 0u;
			d.accelerationStructureIndex = src.meshIndex;
			instDescs[i] = d;

			AcousticInstanceMetaGpu meta{};
			meta.row0 = simd_make_float4( xform.columns[0].x, xform.columns[1].x, xform.columns[2].x,
										  xform.columns[3].x );
			meta.row1 = simd_make_float4( xform.columns[0].y, xform.columns[1].y, xform.columns[2].y,
										  xform.columns[3].y );
			meta.row2 = simd_make_float4( xform.columns[0].z, xform.columns[1].z, xform.columns[2].z,
										  xform.columns[3].z );
			meta.materialId = src.materialId;
			meta.vertexOffset = m.vertexOffset;
			meta.indexOffset = m.indexOffset;
			meta.triangleMaterialOffset = src.triangleMaterialOffset;
			instMeta[i] = meta;
		}

		bufInstanceDescriptors_ =
			[device_ newBufferWithBytes:instDescs.data()
								 length:instDescs.size() * sizeof( MTLAccelerationStructureInstanceDescriptor )
								options:MTLResourceStorageModeShared];
		bufInstancesMeta_ = [device_ newBufferWithBytes:instMeta.data()
												 length:instMeta.size() * sizeof( AcousticInstanceMetaGpu )
												options:MTLResourceStorageModeShared];

		MTLInstanceAccelerationStructureDescriptor* tlasDesc =
			[MTLInstanceAccelerationStructureDescriptor descriptor];
		tlasDesc.instancedAccelerationStructures = blasList;
		tlasDesc.instanceCount = instances_.size();
		tlasDesc.instanceDescriptorBuffer = bufInstanceDescriptors_;

		const MTLAccelerationStructureSizes tlasSizes =
			[device_ accelerationStructureSizesWithDescriptor:tlasDesc];
		tlas_ = [device_ newAccelerationStructureWithSize:tlasSizes.accelerationStructureSize];
		if ( tlas_ == nil ) {
			throw std::runtime_error( "Failed allocating Metal TLAS acceleration structure" );
		}

		const size_t scratchLen =
			std::max<size_t>( 256u, std::max( totalBlasScratch, tlasSizes.buildScratchBufferSize ) );
		id<MTLBuffer> scratch = [device_ newBufferWithLength:scratchLen options:MTLResourceStorageModePrivate];

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		if ( !pending.empty() ) {
			id<MTLAccelerationStructureCommandEncoder> blasEnc = [cmd accelerationStructureCommandEncoder];
			for ( const auto& p : pending ) {
				[blasEnc buildAccelerationStructure:meshes_[p.meshIdx].blas
										 descriptor:p.desc
									  scratchBuffer:scratch
								scratchBufferOffset:p.scratchOffset];
			}
			[blasEnc endEncoding];
		}
		id<MTLAccelerationStructureCommandEncoder> tlasEnc = [cmd accelerationStructureCommandEncoder];
		[tlasEnc buildAccelerationStructure:tlas_
								 descriptor:tlasDesc
							  scratchBuffer:scratch
						scratchBufferOffset:0u];
		[tlasEnc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error( std::string( "Metal HW-RT acceleration structure build failed: " ) +
									  ( cmd.error ? cmd.error.localizedDescription.UTF8String : "unknown" ) );
		}
		tlasDirty_ = false;
	}

	// Execute live GPU Hardware-RT acoustics trace & atomically publish lock-free audio-thread snapshot!
	void traceAndPublish( const AcousticListenerFrame& listener,
						  std::span<const AcousticEmitterGpu> emitters = {} ) {
		if ( tlasDirty_ ) {
			buildAccelerationStructures();
		}
		if ( tlas_ == nil ) {
			lastEarlyTapOverflowCount_ = 0u;
			auto& back = snapshotBuffer_.writableBackBuffer();
			detail::reduceGpuAcousticsToSnapshot( cfg_, listener, {}, {}, 0u, {}, back,
												  &scratchValidTapIndices_, 0u );
			snapshotBuffer_.publish();
			return;
		}

		const uint32_t rayCount = std::max( 16u, cfg_.rayCount );
		const uint32_t emitterCount = static_cast<uint32_t>( emitters.size() );
		const uint32_t maxTapCandidates =
			std::max( computeInitialTapCandidateCapacity( cfg_ ), dynamicTapCandidateCapacity_ );
		ensureWorkBuffers( rayCount, maxTapCandidates, emitterCount );

		if ( emitterCount > 0u ) {
			std::memcpy( bufEmitters_.contents, emitters.data(),
						 size_t( emitterCount ) * sizeof( AcousticEmitterGpu ) );
		}
		auto* tapCounterWords = static_cast<uint32_t*>( bufTapCounter_.contents );
		for ( uint32_t w = 0u; w < kAcousticTapCounterWords; ++w ) {
			tapCounterWords[w] = 0u;
		}

		AcousticRayTraceParams params{};
		params.listenerPosAndNearM = simd_make_float4( listener.positionM.x, listener.positionM.y,
													   listener.positionM.z, cfg_.rayNearEpsilonM );
		params.listenerForwardAndMaxDistM = simd_make_float4( listener.forward.x, listener.forward.y,
															  listener.forward.z, cfg_.maxRayDistanceM );
		params.listenerRightAndSoundSpeed =
			simd_make_float4( listener.right.x, listener.right.y, listener.right.z, cfg_.speedOfSoundMps );
		params.listenerUpAndSampleRateHz =
			simd_make_float4( listener.up.x, listener.up.y, listener.up.z, float( cfg_.sampleRateHz ) );
		params.rayCount = rayCount;
		params.maxBounces = cfg_.maxBounces;
		params.emitterCount = emitterCount;
		params.materialCount = materials_.size();
		params.maxEarlyTapCandidates = maxTapCandidates;
		params.sampleSeed = 0x13579BDFu ^ ( frameCounter_++ * 0x9E3779B9u );
		params.diffractionProbeCount = cfg_.diffractionProbeCount;
		params.flags = 0u;
		params.earlyWindowSec = cfg_.earlyReflectionWindowMs * 0.001f;
		params.diffractionProbeRadiusM = cfg_.diffractionProbeRadiusM;
		params.airHumidity01 = cfg_.airHumidity01;
		params.outdoorSkyAbsorption = cfg_.outdoorSkyAbsorption;
		params.maxDiffractionLossDb = cfg_.maxDiffractionLossDb;
		params.rirDurationSec = cfg_.rirDurationSec;
		params.rirEchogramBins = cfg_.rirEchogramBins;
		params.pad0 = 0u;

		// Reuse pre-allocated BLAS residency vector (0 steady-state heap allocations!).
		scratchBlasResources_.clear();
		if ( scratchBlasResources_.capacity() < meshes_.size() ) {
			scratchBlasResources_.reserve( meshes_.size() );
		}
		for ( const auto& m : meshes_ ) {
			if ( m.blas != nil ) {
				scratchBlasResources_.push_back( m.blas );
			}
		}

		const uint32_t numGroups = ( rayCount + kAcousticThreadgroupSize - 1u ) / kAcousticThreadgroupSize;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( !scratchBlasResources_.empty() ) {
			[enc useResources:scratchBlasResources_.data()
						count:scratchBlasResources_.size()
						usage:MTLResourceUsageRead];
		}

		// Pass 1: Multi-bounce spherical Fibonacci Hardware-RT room & early reflection tap trace.
		[enc setComputePipelineState:roomKernel_];
		[enc setAccelerationStructure:tlas_ atBufferIndex:0u];
		[enc setBytes:&params length:sizeof( params ) atIndex:1u];
		[enc setBuffer:bufVertices_ offset:0u atIndex:2u];
		[enc setBuffer:bufIndices_ offset:0u atIndex:3u];
		[enc setBuffer:bufInstancesMeta_ offset:0u atIndex:4u];
		[enc setBuffer:bufTriMaterials_ offset:0u atIndex:5u];
		[enc setBuffer:bufMaterials_ offset:0u atIndex:6u];
		[enc setBuffer:bufEmitters_ offset:0u atIndex:7u];
		[enc setBuffer:bufGroupStats_ offset:0u atIndex:8u];
		[enc setBuffer:bufEarlyTaps_ offset:0u atIndex:9u];
		[enc setBuffer:bufTapCounter_ offset:0u atIndex:10u];
		[enc dispatchThreadgroups:MTLSizeMake( numGroups, 1u, 1u )
			threadsPerThreadgroup:MTLSizeMake( kAcousticThreadgroupSize, 1u, 1u )];

		// Pass 2: Direct-path occlusion & UTD edge-diffraction Hardware-RT trace per emitter.
		if ( emitterCount > 0u ) {
			[enc setComputePipelineState:directKernel_];
			[enc setAccelerationStructure:tlas_ atBufferIndex:0u];
			[enc setBytes:&params length:sizeof( params ) atIndex:1u];
			[enc setBuffer:bufVertices_ offset:0u atIndex:2u];
			[enc setBuffer:bufIndices_ offset:0u atIndex:3u];
			[enc setBuffer:bufInstancesMeta_ offset:0u atIndex:4u];
			[enc setBuffer:bufTriMaterials_ offset:0u atIndex:5u];
			[enc setBuffer:bufMaterials_ offset:0u atIndex:6u];
			[enc setBuffer:bufEmitters_ offset:0u atIndex:7u];
			[enc setBuffer:bufEmitterOut_ offset:0u atIndex:11u];
			const NSUInteger tg = std::min<NSUInteger>( 32u, emitterCount );
			[enc dispatchThreads:MTLSizeMake( emitterCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		}

		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			throw std::runtime_error( std::string( "Metal HW-RT acoustic trace failed: " ) +
									  ( cmd.error ? cmd.error.localizedDescription.UTF8String : "unknown" ) );
		}

		lastGpuTotalMs_ = std::max( 0.0, ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0 );

		const auto* groupPtr = static_cast<const AcousticGroupStatsGpu*>( bufGroupStats_.contents );
		const auto* tapPtr = static_cast<const AcousticEarlyTapGpu*>( bufEarlyTaps_.contents );
		const uint32_t tapCountTotal = tapCounterWords[kAcousticTapCounterTotalIdx];
		const uint32_t gpuTapOverflow = tapCounterWords[kAcousticTapCounterOverflowIdx];
		const uint32_t effectiveOverflow = std::max(
			gpuTapOverflow, ( tapCountTotal > maxTapCandidates ) ? ( tapCountTotal - maxTapCandidates ) : 0u );
		lastEarlyTapOverflowCount_ = effectiveOverflow;
		if ( effectiveOverflow > 0u ) {
			totalEarlyTapOverflowCount_ += effectiveOverflow;
			const uint32_t doubled = ( maxTapCandidates <= ( UINT32_MAX / 2u ) ) ? ( maxTapCandidates * 2u )
																				 : UINT32_MAX;
			dynamicTapCandidateCapacity_ = std::max( doubled, tapCountTotal );
		}
		const uint32_t tapCountRaw = std::min( maxTapCandidates, tapCountTotal );
		const auto* emOutPtr = static_cast<const AcousticEmitterTraceOutGpu*>( bufEmitterOut_.contents );

		auto& back = snapshotBuffer_.writableBackBuffer();
		detail::reduceGpuAcousticsToSnapshot(
			cfg_, listener, std::span<const AcousticGroupStatsGpu>( groupPtr, numGroups ),
			std::span<const AcousticEarlyTapGpu>( tapPtr, maxTapCandidates ), tapCountRaw,
			std::span<const AcousticEmitterTraceOutGpu>( emOutPtr, emitterCount ), back,
			&scratchValidTapIndices_, effectiveOverflow );
		snapshotBuffer_.publish();
	}

	// Audio-thread lock-free, zero-allocation snapshot accessor!
	[[nodiscard]] const AcousticSnapshot& acquireAudioSnapshot() const noexcept {
		return snapshotBuffer_.readFrontBuffer();
	}

	[[nodiscard]] uint64_t publishedGeneration() const noexcept {
		return snapshotBuffer_.publishedGeneration();
	}

	[[nodiscard]] double lastGpuTraceMs() const noexcept { return lastGpuTotalMs_; }
	[[nodiscard]] uint32_t earlyTapCandidateCapacity() const noexcept { return gpuTapCapacity_; }
	[[nodiscard]] uint32_t lastEarlyTapOverflowCount() const noexcept { return lastEarlyTapOverflowCount_; }
	[[nodiscard]] uint64_t totalEarlyTapOverflowCount() const noexcept { return totalEarlyTapOverflowCount_; }

	[[nodiscard]] HardwareRtAcousticsMemoryFootprint memoryFootprint() const noexcept {
		HardwareRtAcousticsMemoryFootprint fp{};
		for ( const auto& m : meshes_ ) {
			if ( m.blas != nil ) {
				fp.blasBytes += m.blas.allocatedSize;
			}
		}
		if ( tlas_ != nil ) {
			fp.tlasBytes = tlas_.allocatedSize;
		}
		auto addBuf = []( id<MTLBuffer> b ) noexcept -> size_t { return b != nil ? b.allocatedSize : 0u; };
		fp.geometryBufferBytes = addBuf( bufVertices_ ) + addBuf( bufIndices_ ) + addBuf( bufTriMaterials_ ) +
								 addBuf( bufInstancesMeta_ ) + addBuf( bufInstanceDescriptors_ );
		fp.traceWorkBufferBytes = addBuf( bufMaterials_ ) + addBuf( bufEmitters_ ) + addBuf( bufGroupStats_ ) +
								  addBuf( bufEarlyTaps_ ) + addBuf( bufTapCounter_ ) + addBuf( bufEmitterOut_ );
		fp.totalGpuBytes = fp.blasBytes + fp.tlasBytes + fp.geometryBufferBytes + fp.traceWorkBufferBytes;
		fp.doubleBufferCpuBytes = snapshotBuffer_.memoryBytes();
		fp.materialTableCpuBytes = size_t( materials_.size() ) * sizeof( AcousticMaterialGpu );
		fp.totalCpuBytes =
			fp.doubleBufferCpuBytes + fp.materialTableCpuBytes +
			cpuVertices_.capacity() * sizeof( simd_float4 ) + cpuIndices_.capacity() * sizeof( uint32_t ) +
			cpuTriMaterialIds_.capacity() * sizeof( uint32_t ) + meshes_.capacity() * sizeof( RegisteredMesh ) +
			instances_.capacity() * sizeof( RegisteredInstance ) +
			scratchValidTapIndices_.capacity() * sizeof( uint32_t ) +
			scratchBlasResources_.capacity() * sizeof( decltype( scratchBlasResources_ )::value_type );
		return fp;
	}
};

#endif // __OBJC__

} // namespace engine::audio::frontier
