#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/Render/MetalEncoding.hpp"
#include "Engine/Render/VFX/VolumetricBeamsAndFluidDecals.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::vfx {

// Strict mirrored configuration schema for
// OrraMetal/Engine/Config/Render/VFX/volumetric_beams_and_fluid_decals_config.json.
struct VolumetricBeamsAndFluidDecalsConfig {
	bool enabled = true;
	uint32_t screenWidth = 1280u;
	uint32_t screenHeight = 720u;

	uint32_t maxVolumetricBeams = 64u;
	uint32_t maxLightningSegments = 2048u;
	uint32_t maxForcefieldDomes = 16u;
	uint32_t maxForcefieldRipples = 64u;
	uint32_t maxPersistentDecals = 512u;
	uint32_t maxShockwaveRings = 32u;
	uint32_t maxThermalHazeVolumes = 32u;

	float beamDefaultHaloScale = 3.5f;
	float beamDefaultCoreFalloff = 2.0f;

	uint32_t lightningSubdivisionDepth = 4u;
	uint32_t lightningMaxForkDepth = 2u;
	float lightningJitterRatio = 0.22f;
	float lightningForkProbability = 0.35f;
	float lightningForkIntensityDecay = 0.55f;
	float lightningForkRadiusDecay = 0.62f;

	float forcefieldDefaultHexScale = 14.0f;
	float forcefieldDefaultFresnelPower = 3.0f;
	float forcefieldRippleWaveNumber = 18.0f;
	float forcefieldRippleAngularFreq = 24.0f;
	float forcefieldRippleDamping = 2.2f;

	float decalDefaultNormalFadeCos = 0.25f;
	float decalDefaultEdgeSoftness = 0.15f;
	float decalBaseEvaporationRatePerS = 0.0015f;
	float decalAmbientTempC = 20.0f;
	float decalRelativeHumidity = 0.50f;

	float shockwaveDefaultRefractionUv = 0.025f;
	float shockwaveFriedlanderDecayB = 1.6f;
	float heatHazeDefaultRefractionUv = 0.008f;

	bool strictZeroAllocSteadyState = true;

	[[nodiscard]] bool operator==( const VolumetricBeamsAndFluidDecalsConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<VolumetricBeamsAndFluidDecalsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		VolumetricBeamsAndFluidDecalsConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );
		cfg.screenWidth = r.requireUint( "screen_width", 16u, 7680u );
		cfg.screenHeight = r.requireUint( "screen_height", 16u, 4320u );

		cfg.maxVolumetricBeams = r.requireUint( "max_volumetric_beams", 0u, 4096u );
		cfg.maxLightningSegments = r.requireUint( "max_lightning_segments", 0u, 65536u );
		cfg.maxForcefieldDomes = r.requireUint( "max_forcefield_domes", 0u, 256u );
		cfg.maxForcefieldRipples = r.requireUint( "max_forcefield_ripples", 0u, 1024u );
		cfg.maxPersistentDecals = r.requireUint( "max_persistent_decals", 0u, 16384u );
		cfg.maxShockwaveRings = r.requireUint( "max_shockwave_rings", 0u, 512u );
		cfg.maxThermalHazeVolumes = r.requireUint( "max_thermal_haze_volumes", 0u, 512u );

		cfg.beamDefaultHaloScale = r.requireFloat( "beam_default_halo_scale", 1.0f, 16.0f );
		cfg.beamDefaultCoreFalloff = r.requireFloat( "beam_default_core_falloff", 0.5f, 8.0f );

		cfg.lightningSubdivisionDepth = r.requireUint( "lightning_subdivision_depth", 1u, 7u );
		cfg.lightningMaxForkDepth = r.requireUint( "lightning_max_fork_depth", 0u, 4u );
		cfg.lightningJitterRatio = r.requireFloat( "lightning_jitter_ratio", 0.0f, 0.75f );
		cfg.lightningForkProbability = r.requireFloat( "lightning_fork_probability", 0.0f, 1.0f );
		cfg.lightningForkIntensityDecay = r.requireFloat( "lightning_fork_intensity_decay", 0.05f, 0.98f );
		cfg.lightningForkRadiusDecay = r.requireFloat( "lightning_fork_radius_decay", 0.10f, 0.98f );

		cfg.forcefieldDefaultHexScale = r.requireFloat( "forcefield_default_hex_scale", 1.0f, 128.0f );
		cfg.forcefieldDefaultFresnelPower = r.requireFloat( "forcefield_default_fresnel_power", 0.5f, 12.0f );
		cfg.forcefieldRippleWaveNumber = r.requireFloat( "forcefield_ripple_wave_number", 0.5f, 200.0f );
		cfg.forcefieldRippleAngularFreq = r.requireFloat( "forcefield_ripple_angular_freq", 0.5f, 200.0f );
		cfg.forcefieldRippleDamping = r.requireFloat( "forcefield_ripple_damping", 0.01f, 50.0f );

		cfg.decalDefaultNormalFadeCos = r.requireFloat( "decal_default_normal_fade_cos", -1.0f, 0.99f );
		cfg.decalDefaultEdgeSoftness = r.requireFloat( "decal_default_edge_softness", 0.001f, 0.5f );
		cfg.decalBaseEvaporationRatePerS = r.requireFloat( "decal_base_evaporation_rate_per_s", 0.0f, 1.0f );
		cfg.decalAmbientTempC = r.requireFloat( "decal_ambient_temp_c", -40.0f, 80.0f );
		cfg.decalRelativeHumidity = r.requireFloat( "decal_relative_humidity", 0.0f, 1.0f );

		cfg.shockwaveDefaultRefractionUv = r.requireFloat( "shockwave_default_refraction_uv", 0.0f, 0.25f );
		cfg.shockwaveFriedlanderDecayB = r.requireFloat( "shockwave_friedlander_decay_b", 0.1f, 10.0f );
		cfg.heatHazeDefaultRefractionUv = r.requireFloat( "heat_haze_default_refraction_uv", 0.0f, 0.15f );

		cfg.strictZeroAllocSteadyState = r.requireBool( "strict_zero_alloc_steady_state" );

		if ( r.ok() && cfg.enabled && cfg.maxLightningSegments > 0u ) {
			const uint32_t minLeaderSegs = 1u << cfg.lightningSubdivisionDepth;
			if ( cfg.maxLightningSegments < minLeaderSegs ) {
				r.fail( engine::core::ConfigErrorCode::RangeViolation, "max_lightning_segments",
						"max_lightning_segments must be >= (1 << lightning_subdivision_depth)" );
			}
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<VolumetricBeamsAndFluidDecalsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<VolumetricBeamsAndFluidDecalsConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const VolumetricBeamsAndFluidDecalsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<VolumetricBeamsAndFluidDecalsConfig>(
			"Render/VFX/VolumetricBeamsAndFluidDecals" );
	}
};

struct VfxCameraParams {
	simd_float3 positionM{ 0.0f, -5.0f, 1.5f };
	simd_float3 forward{ 0.0f, 1.0f, 0.0f };
	simd_float3 right{ 1.0f, 0.0f, 0.0f };
	simd_float3 up{ 0.0f, 0.0f, 1.0f };
	float tanHalfFovY = 0.57735027f;
	float aspectRatio = 16.0f / 9.0f;
	float maxRayDistM = 500.0f;
};

struct BranchedLightningDesc {
	simd_float3 startPosM{ 0.0f, 0.0f, 0.0f };
	simd_float3 endPosM{ 0.0f, 0.0f, 4.0f };
	simd_float3 colorHdr{ 0.55f, 0.80f, 1.0f };
	float baseRadiusM = 0.04f;
	float baseIntensity = 12.0f;
	float lifetimeSec = 0.35f;
	uint32_t seed = 1u;
	uint32_t subdivisionDepthOverride = 0u; // 0 => use config
	uint32_t maxForkDepthOverride = 0xFFFFFFFFu;
};

struct ProjectedDecalDesc {
	simd_float3 centerWorldM{ 0.0f, 0.0f, 0.0f };
	simd_float3 surfaceNormal{ 0.0f, 0.0f, 1.0f };
	simd_float3 tangentHint{ 1.0f, 0.0f, 0.0f };
	simd_float3 halfExtentsM{ 0.5f, 0.5f, 0.25f };
	simd_float3 baseColorRgb{ 1.0f, 1.0f, 1.0f };
	float baseOpacity = 0.95f;
	float roughnessOverride = 0.08f;
	float normalFadeCosMin = -2.0f; // < -1 => use config default
	float edgeSoftness = -1.0f;		// < 0 => use config default
	float initialWetness01 = 1.0f;
	float filmThicknessMm = 0.35f;
	float ambientTempC = 1.0e9f;	// >= 1e8 => use config default
	float relativeHumidity = -1.0f; // < 0 => use config default
	float evaporationRatePerS = -1.0f;
	ProjectedDecalStyle style = kDecalStyleFluidPuddle;
	uint32_t liquidSpeciesKind = engine::physics::thermo::kLiquidSpeciesFreshWater;
	bool useLiquidSpecies = true;
	bool persistentNoEvap = false;
	bool affectRoughness = true;
	bool affectNormal = true;
	uint32_t seed = 1u;
};

struct FieldBusIngestionStats {
	uint32_t depositsIngested = 0u;
	uint32_t pressureImpulsesIngested = 0u;
	uint32_t heatVolumesUpdated = 0u;
};

namespace detail {

[[nodiscard]] inline uint32_t pcgHash32( uint32_t v ) noexcept {
	const uint32_t state = v * 747796405u + 2891336453u;
	const uint32_t word = ( ( state >> ( ( state >> 28u ) + 4u ) ) ^ state ) * 277803737u;
	return ( word >> 22u ) ^ word;
}

[[nodiscard]] inline float randSigned( uint32_t& rng ) noexcept {
	rng = pcgHash32( rng );
	const float u01 = static_cast<float>( rng & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
	return u01 * 2.0f - 1.0f;
}

[[nodiscard]] inline float randUnit01( uint32_t& rng ) noexcept {
	rng = pcgHash32( rng );
	return static_cast<float>( rng & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
}

[[nodiscard]] inline float finiteOr( float v, float fallback ) noexcept {
	return std::isfinite( v ) ? v : fallback;
}

[[nodiscard]] inline simd_float3 safeNormalize3( simd_float3 v, simd_float3 fallback ) noexcept {
	const float lenSq = v.x * v.x + v.y * v.y + v.z * v.z;
	if ( !std::isfinite( lenSq ) || lenSq <= 1.0e-12f ) {
		return fallback;
	}
	const float invLen = 1.0f / std::sqrt( lenSq );
	return simd_make_float3( v.x * invLen, v.y * invLen, v.z * invLen );
}

inline void buildOrthonormalBasis( simd_float3 normalIn, simd_float3 tangentHintIn, simd_float3& outRight,
								   simd_float3& outForward, simd_float3& outNormal ) noexcept {
	outNormal = safeNormalize3( normalIn, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	simd_float3 hint = safeNormalize3( tangentHintIn, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	if ( std::fabs( simd_dot( outNormal, hint ) ) > 0.96f ) {
		hint = ( std::fabs( outNormal.z ) < 0.9f ) ? simd_make_float3( 0.0f, 0.0f, 1.0f )
												   : simd_make_float3( 1.0f, 0.0f, 0.0f );
	}
	outForward = safeNormalize3( simd_cross( outNormal, hint ), simd_make_float3( 0.0f, 1.0f, 0.0f ) );
	outRight = safeNormalize3( simd_cross( outForward, outNormal ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );
}

} // namespace detail

// Zero-allocation O(1) LRU ring pool for persistent OBB projected decals.
class PersistentDecalLruRing {
public:
	PersistentDecalLruRing() noexcept = default;

	void initialize( uint32_t capacity ) {
		release();
		if ( capacity == 0u ) {
			return;
		}
		capacity_ = capacity;
		slots_.assign( capacity, ProjectedDecalGpu{} );
		occupied_.assign( capacity, 0u );
		prev_.assign( capacity, kVfxInvalidIndex );
		next_.assign( capacity, kVfxInvalidIndex );
		generation_.assign( capacity, 0u );
		head_ = kVfxInvalidIndex;
		tail_ = kVfxInvalidIndex;
		activeCount_ = 0u;
		totalSpawned_ = 0ull;
		totalEvicted_ = 0ull;
	}

	void release() noexcept {
		std::vector<ProjectedDecalGpu>().swap( slots_ );
		std::vector<uint8_t>().swap( occupied_ );
		std::vector<uint32_t>().swap( prev_ );
		std::vector<uint32_t>().swap( next_ );
		std::vector<uint16_t>().swap( generation_ );
		capacity_ = 0u;
		head_ = kVfxInvalidIndex;
		tail_ = kVfxInvalidIndex;
		activeCount_ = 0u;
		totalSpawned_ = 0ull;
		totalEvicted_ = 0ull;
	}

	void clear() noexcept {
		for ( uint32_t i = 0u; i < capacity_; ++i ) {
			slots_[i] = ProjectedDecalGpu{};
			occupied_[i] = 0u;
			prev_[i] = kVfxInvalidIndex;
			next_[i] = kVfxInvalidIndex;
		}
		head_ = kVfxInvalidIndex;
		tail_ = kVfxInvalidIndex;
		activeCount_ = 0u;
	}

	// Allocates or LRU-recycles a slot in O(1) with 0 heap allocations.
	[[nodiscard]] uint32_t emplace( const ProjectedDecalGpu& decal ) noexcept {
		if ( capacity_ == 0u ) {
			return kVfxInvalidIndex;
		}
		uint32_t slot = kVfxInvalidIndex;
		if ( activeCount_ < capacity_ ) {
			slot = activeCount_;
			++activeCount_;
			occupied_[slot] = 1u;
			linkAtHead( slot );
		} else {
			slot = tail_;
			++totalEvicted_;
			moveToHead( slot );
		}
		const uint16_t nextGen = static_cast<uint16_t>( generation_[slot] + 1u );
		generation_[slot] = nextGen;
		ProjectedDecalGpu stamped = decal;
		stamped.flags |= kDecalFlagActive;
		stamped.seedAndGeneration =
			( decal.seedAndGeneration & 0xFFFFu ) | ( static_cast<uint32_t>( nextGen ) << 16u );
		slots_[slot] = stamped;
		++totalSpawned_;
		return slot;
	}

	// Refreshes an active slot to MRU head in O(1) with 0 heap allocations.
	bool touch( uint32_t slot ) noexcept {
		if ( slot >= capacity_ || occupied_[slot] == 0u ) {
			return false;
		}
		moveToHead( slot );
		return true;
	}

	void advanceAge( float dtSec ) noexcept {
		if ( !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return;
		}
		for ( uint32_t i = 0u; i < activeCount_; ++i ) {
			if ( occupied_[i] != 0u ) {
				slots_[i].centerAndAgeSec.w += dtSec;
			}
		}
	}

	[[nodiscard]] bool setAge( uint32_t slot, float ageSec ) noexcept {
		if ( slot >= capacity_ || occupied_[slot] == 0u || !std::isfinite( ageSec ) || ageSec < 0.0f ) {
			return false;
		}
		slots_[slot].centerAndAgeSec.w = ageSec;
		return true;
	}

	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }
	[[nodiscard]] uint32_t activeCount() const noexcept { return activeCount_; }
	[[nodiscard]] uint32_t mruSlot() const noexcept { return head_; }
	[[nodiscard]] uint32_t lruSlot() const noexcept { return tail_; }
	[[nodiscard]] uint64_t totalSpawned() const noexcept { return totalSpawned_; }
	[[nodiscard]] uint64_t totalEvicted() const noexcept { return totalEvicted_; }

	[[nodiscard]] std::span<const ProjectedDecalGpu> activeSpan() const noexcept {
		return std::span<const ProjectedDecalGpu>( slots_.data(), static_cast<size_t>( activeCount_ ) );
	}

	[[nodiscard]] const ProjectedDecalGpu* get( uint32_t slot ) const noexcept {
		if ( slot >= capacity_ || occupied_[slot] == 0u ) {
			return nullptr;
		}
		return &slots_[slot];
	}

	[[nodiscard]] size_t allocatedBytes() const noexcept {
		if ( capacity_ == 0u ) {
			return 0u;
		}
		return static_cast<size_t>( capacity_ ) * ( sizeof( ProjectedDecalGpu ) + sizeof( uint8_t ) +
													2u * sizeof( uint32_t ) + sizeof( uint16_t ) );
	}

private:
	void linkAtHead( uint32_t slot ) noexcept {
		prev_[slot] = kVfxInvalidIndex;
		next_[slot] = head_;
		if ( head_ != kVfxInvalidIndex ) {
			prev_[head_] = slot;
		} else {
			tail_ = slot;
		}
		head_ = slot;
	}

	void moveToHead( uint32_t slot ) noexcept {
		if ( slot == head_ ) {
			return;
		}
		const uint32_t p = prev_[slot];
		const uint32_t n = next_[slot];
		if ( p != kVfxInvalidIndex ) {
			next_[p] = n;
		}
		if ( n != kVfxInvalidIndex ) {
			prev_[n] = p;
		} else {
			tail_ = p;
		}
		prev_[slot] = kVfxInvalidIndex;
		next_[slot] = head_;
		if ( head_ != kVfxInvalidIndex ) {
			prev_[head_] = slot;
		} else {
			tail_ = slot;
		}
		head_ = slot;
	}

	std::vector<ProjectedDecalGpu> slots_{};
	std::vector<uint8_t> occupied_{};
	std::vector<uint32_t> prev_{};
	std::vector<uint32_t> next_{};
	std::vector<uint16_t> generation_{};
	uint32_t capacity_{ 0u };
	uint32_t head_{ kVfxInvalidIndex };
	uint32_t tail_{ kVfxInvalidIndex };
	uint32_t activeCount_{ 0u };
	uint64_t totalSpawned_{ 0ull };
	uint64_t totalEvicted_{ 0ull };
};

// Pure C++20 manager for volumetric beams, fractal lightning, hex forcefields,
// persistent species-aged fluid/impact decals, shockwaves, and thermal heat haze.
// Zero allocations during steady-state simulation; zero pool bytes when disabled.
class VolumetricBeamsAndFluidDecalsSystem {
public:
	static constexpr uint32_t kMaxSubdivVertices = 129u; // up to depth 7 => 128 segments
	static constexpr uint32_t kMaxForkStackJobs = 128u;

	VolumetricBeamsAndFluidDecalsSystem() noexcept = default;
	explicit VolumetricBeamsAndFluidDecalsSystem( const VolumetricBeamsAndFluidDecalsConfig& cfg ) {
		initialize( cfg );
	}

	void initialize( const VolumetricBeamsAndFluidDecalsConfig& cfg ) {
		shutdown();
		cfg_ = cfg;
		initialized_ = true;
		simTimeSec_ = 0.0f;
		frameIndex_ = 0u;
		nextBoltId_ = 1u;

		for ( uint32_t i = 0u; i < engine::physics::thermo::kLiquidSpeciesBuiltinCount; ++i ) {
			speciesTable_[i] = engine::physics::thermo::makeBuiltinLiquidSpecies( i );
		}

		if ( !cfg_.enabled ) {
			return;
		}

		beams_.assign( cfg_.maxVolumetricBeams, VolumetricBeamGpu{} );
		lightning_.assign( cfg_.maxLightningSegments, LightningSegmentGpu{} );
		lightningLife_.assign( cfg_.maxLightningSegments, LightningLifeMeta{} );
		domes_.assign( cfg_.maxForcefieldDomes, ForcefieldDomeGpu{} );
		ripples_.assign( cfg_.maxForcefieldRipples, ForcefieldRippleGpu{} );
		decalRing_.initialize( cfg_.maxPersistentDecals );
		shockwaves_.assign( cfg_.maxShockwaveRings, ShockwaveRingGpu{} );
		heatHaze_.assign( cfg_.maxThermalHazeVolumes, ThermalHazeVolumeGpu{} );
	}

	void shutdown() noexcept {
		std::vector<VolumetricBeamGpu>().swap( beams_ );
		std::vector<LightningSegmentGpu>().swap( lightning_ );
		std::vector<LightningLifeMeta>().swap( lightningLife_ );
		std::vector<ForcefieldDomeGpu>().swap( domes_ );
		std::vector<ForcefieldRippleGpu>().swap( ripples_ );
		decalRing_.release();
		std::vector<ShockwaveRingGpu>().swap( shockwaves_ );
		std::vector<ThermalHazeVolumeGpu>().swap( heatHaze_ );
		activeBeamCount_ = 0u;
		activeLightningCount_ = 0u;
		activeDomeCount_ = 0u;
		activeRippleCount_ = 0u;
		activeShockwaveCount_ = 0u;
		activeHeatHazeCount_ = 0u;
		simTimeSec_ = 0.0f;
		frameIndex_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const VolumetricBeamsAndFluidDecalsConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] float simTimeSec() const noexcept { return simTimeSec_; }
	[[nodiscard]] uint32_t frameIndex() const noexcept { return frameIndex_; }

	[[nodiscard]] size_t allocatedPoolBytes() const noexcept {
		return beams_.capacity() * sizeof( VolumetricBeamGpu ) +
			   lightning_.capacity() * sizeof( LightningSegmentGpu ) +
			   lightningLife_.capacity() * sizeof( LightningLifeMeta ) +
			   domes_.capacity() * sizeof( ForcefieldDomeGpu ) +
			   ripples_.capacity() * sizeof( ForcefieldRippleGpu ) + decalRing_.allocatedBytes() +
			   shockwaves_.capacity() * sizeof( ShockwaveRingGpu ) +
			   heatHaze_.capacity() * sizeof( ThermalHazeVolumeGpu );
	}

	void clearDynamicFrameEmitters() noexcept {
		activeBeamCount_ = 0u;
		activeLightningCount_ = 0u;
	}

	// 1. Analytical volumetric capsule / cone beams
	[[nodiscard]] uint32_t addVolumetricBeam( simd_float3 startPosM, float startRadiusM, simd_float3 endPosM,
											  float endRadiusM, simd_float3 colorHdr, float intensity,
											  float haloRadiusScale = -1.0f, float coreFalloffPower = -1.0f,
											  float scatterDensity = 0.65f, float phaseG = 0.35f ) noexcept {
		if ( !isEnabled() || activeBeamCount_ >= beams_.size() ) {
			return kVfxInvalidIndex;
		}
		const float r0 = std::max( detail::finiteOr( startRadiusM, 0.05f ), 1.0e-4f );
		const float r1 = std::max( detail::finiteOr( endRadiusM, r0 ), 1.0e-4f );
		const float halo =
			( haloRadiusScale > 0.0f ) ? std::clamp( haloRadiusScale, 1.0f, 16.0f ) : cfg_.beamDefaultHaloScale;
		const float falloff = ( coreFalloffPower > 0.0f ) ? std::clamp( coreFalloffPower, 0.5f, 8.0f )
														  : cfg_.beamDefaultCoreFalloff;
		const uint32_t idx = activeBeamCount_++;
		VolumetricBeamGpu b{};
		b.startPosAndStartRadius = simd_make_float4( startPosM, r0 );
		b.endPosAndEndRadius = simd_make_float4( endPosM, r1 );
		b.colorAndIntensity =
			simd_make_float4( simd_make_float3( std::max( detail::finiteOr( colorHdr.x, 0.0f ), 0.0f ),
												std::max( detail::finiteOr( colorHdr.y, 0.0f ), 0.0f ),
												std::max( detail::finiteOr( colorHdr.z, 0.0f ), 0.0f ) ),
							  std::max( detail::finiteOr( intensity, 0.0f ), 0.0f ) );
		b.scatterParams =
			simd_make_float4( halo, falloff, std::max( detail::finiteOr( scatterDensity, 0.0f ), 0.0f ),
							  std::clamp( detail::finiteOr( phaseG, 0.0f ), -0.95f, 0.95f ) );
		beams_[idx] = b;
		return idx;
	}

	// 2. Deterministic zero-alloc midpoint-displacement branched fractal lightning generator.
	// Returns number of segments written (leader segments first in exact start->end order, then forks).
	[[nodiscard]] uint32_t spawnBranchedLightning( const BranchedLightningDesc& desc ) noexcept {
		if ( !isEnabled() || lightning_.empty() ) {
			return 0u;
		}
		const uint32_t depth = std::clamp( desc.subdivisionDepthOverride > 0u ? desc.subdivisionDepthOverride
																			  : cfg_.lightningSubdivisionDepth,
										   1u, 7u );
		const uint32_t maxForkDepth = ( desc.maxForkDepthOverride == 0xFFFFFFFFu )
										  ? cfg_.lightningMaxForkDepth
										  : std::min( desc.maxForkDepthOverride, 4u );
		const uint32_t leaderSegCount = 1u << depth;
		if ( activeLightningCount_ + leaderSegCount > lightning_.size() ) {
			return 0u;
		}

		const uint32_t boltId = nextBoltId_++;
		const float baseRadius = std::max( detail::finiteOr( desc.baseRadiusM, 0.03f ), 1.0e-4f );
		const float baseIntensity = std::max( detail::finiteOr( desc.baseIntensity, 1.0f ), 0.0f );
		const float lifeSec = std::max( detail::finiteOr( desc.lifetimeSec, 0.25f ), 0.01f );
		const simd_float3 color =
			simd_make_float3( std::max( detail::finiteOr( desc.colorHdr.x, 0.0f ), 0.0f ),
							  std::max( detail::finiteOr( desc.colorHdr.y, 0.0f ), 0.0f ),
							  std::max( detail::finiteOr( desc.colorHdr.z, 0.0f ), 0.0f ) );

		simd_float3 axisU{};
		simd_float3 axisV{};
		simd_float3 mainDir{};
		detail::buildOrthonormalBasis( desc.endPosM - desc.startPosM, simd_make_float3( 1.0f, 0.0f, 0.0f ),
									   axisU, axisV, mainDir );

		std::array<simd_float3, kMaxSubdivVertices> pts{};
		pts[0] = desc.startPosM;
		pts[leaderSegCount] = desc.endPosM;

		uint32_t rng = desc.seed ^ ( boltId * 0x9E3779B9u ) ^ 0xA5A5A5A5u;
		float jitterAmp = cfg_.lightningJitterRatio;
		for ( uint32_t level = 0u; level < depth; ++level ) {
			const uint32_t step = leaderSegCount >> level;
			const uint32_t halfStep = step >> 1u;
			for ( uint32_t i = 0u; i < leaderSegCount; i += step ) {
				const simd_float3 p0 = pts[i];
				const simd_float3 p1 = pts[i + step];
				const simd_float3 mid = 0.5f * ( p0 + p1 );
				const float spanLen = simd_length( p1 - p0 );
				const float du = detail::randSigned( rng ) * jitterAmp * spanLen;
				const float dv = detail::randSigned( rng ) * jitterAmp * spanLen;
				pts[i + halfStep] = mid + axisU * du + axisV * dv;
			}
			jitterAmp *= 0.62f;
		}

		struct ForkJob {
			simd_float3 startPos;
			simd_float3 endPos;
			float radiusM;
			float intensity;
			uint32_t generation;
			uint32_t parentSegmentIdx;
		};
		std::array<ForkJob, kMaxForkStackJobs> forkQueue{};
		uint32_t forkHead = 0u;
		uint32_t forkTail = 0u;

		const uint32_t startOut = activeLightningCount_;
		for ( uint32_t i = 0u; i < leaderSegCount; ++i ) {
			const uint32_t segIdx = activeLightningCount_++;
			LightningSegmentGpu seg{};
			seg.startPosAndRadius = simd_make_float4( pts[i], baseRadius );
			seg.endPosAndIntensity = simd_make_float4( pts[i + 1u], baseIntensity );
			seg.colorAndAgeNorm = simd_make_float4( color, 0.0f );
			seg.boltId = boltId;
			seg.generation = 0u;
			seg.parentSegmentIdx = ( i == 0u ) ? kVfxInvalidIndex : ( segIdx - 1u );
			seg.flags = kLightningFlagActive | kLightningFlagLeader |
						( ( i + 1u == leaderSegCount ) ? kLightningFlagTerminal : kLightningFlagNone );
			lightning_[segIdx] = seg;
			lightningLife_[segIdx] = LightningLifeMeta{ baseIntensity, 0.0f, lifeSec };

			if ( maxForkDepth > 0u && i > 0u && i + 1u < leaderSegCount && forkTail < kMaxForkStackJobs ) {
				if ( detail::randUnit01( rng ) <= cfg_.lightningForkProbability ) {
					const simd_float3 segDir = detail::safeNormalize3( pts[i + 1u] - pts[i], mainDir );
					const float sideA = detail::randSigned( rng );
					const float sideB = detail::randSigned( rng );
					const simd_float3 forkDir = detail::safeNormalize3(
						segDir * 0.72f + axisU * ( 0.65f * sideA ) + axisV * ( 0.65f * sideB ), mainDir );
					const float remLen = simd_length( desc.endPosM - pts[i] );
					const float forkLen =
						std::max( 0.15f, remLen * ( 0.28f + 0.27f * detail::randUnit01( rng ) ) );
					forkQueue[forkTail++] = ForkJob{
						pts[i],
						pts[i] + forkDir * forkLen,
						baseRadius * cfg_.lightningForkRadiusDecay,
						baseIntensity * cfg_.lightningForkIntensityDecay,
						1u,
						segIdx,
					};
				}
			}
		}

		// Expand queued fractal forks iteratively using pre-allocated stack buffer (0 heap allocs).
		while ( forkHead < forkTail ) {
			const ForkJob job = forkQueue[forkHead++];
			const uint32_t forkSteps = ( job.generation == 1u ) ? 4u : 2u;
			if ( activeLightningCount_ + forkSteps > lightning_.size() ) {
				break;
			}

			simd_float3 fU{};
			simd_float3 fV{};
			simd_float3 fDir{};
			detail::buildOrthonormalBasis( job.endPos - job.startPos, axisU, fU, fV, fDir );

			std::array<simd_float3, 5> fPts{};
			fPts[0] = job.startPos;
			fPts[forkSteps] = job.endPos;
			const uint32_t fDepth = ( forkSteps == 4u ) ? 2u : 1u;
			float fAmp = cfg_.lightningJitterRatio * 0.85f;
			for ( uint32_t lv = 0u; lv < fDepth; ++lv ) {
				const uint32_t st = forkSteps >> lv;
				const uint32_t hst = st >> 1u;
				for ( uint32_t i = 0u; i < forkSteps; i += st ) {
					const simd_float3 mid = 0.5f * ( fPts[i] + fPts[i + st] );
					const float len = simd_length( fPts[i + st] - fPts[i] );
					fPts[i + hst] = mid + fU * ( detail::randSigned( rng ) * fAmp * len ) +
									fV * ( detail::randSigned( rng ) * fAmp * len );
				}
				fAmp *= 0.6f;
			}

			uint32_t prevIdx = job.parentSegmentIdx;
			for ( uint32_t i = 0u; i < forkSteps; ++i ) {
				const uint32_t segIdx = activeLightningCount_++;
				const float taper =
					1.0f - 0.35f * ( static_cast<float>( i ) / static_cast<float>( forkSteps ) );
				LightningSegmentGpu seg{};
				seg.startPosAndRadius = simd_make_float4( fPts[i], job.radiusM * taper );
				seg.endPosAndIntensity = simd_make_float4( fPts[i + 1u], job.intensity * taper );
				seg.colorAndAgeNorm = simd_make_float4( color, 0.0f );
				seg.boltId = boltId;
				seg.generation = job.generation;
				seg.parentSegmentIdx = prevIdx;
				seg.flags = kLightningFlagActive |
							( ( i + 1u == forkSteps ) ? kLightningFlagTerminal : kLightningFlagNone );
				lightning_[segIdx] = seg;
				lightningLife_[segIdx] =
					LightningLifeMeta{ job.intensity * taper, 0.0f,
									   lifeSec / ( 1.0f + 0.45f * static_cast<float>( job.generation ) ) };
				prevIdx = segIdx;

				if ( job.generation < maxForkDepth && i == 1u && forkTail < kMaxForkStackJobs &&
					 detail::randUnit01( rng ) <= cfg_.lightningForkProbability * 0.65f ) {
					const simd_float3 subDir =
						detail::safeNormalize3( fDir * 0.65f + fU * ( 0.7f * detail::randSigned( rng ) ) +
													fV * ( 0.7f * detail::randSigned( rng ) ),
												fDir );
					const float subLen = simd_length( job.endPos - fPts[i] ) * 0.55f;
					forkQueue[forkTail++] = ForkJob{
						fPts[i],
						fPts[i] + subDir * std::max( subLen, 0.08f ),
						job.radiusM * cfg_.lightningForkRadiusDecay,
						job.intensity * cfg_.lightningForkIntensityDecay,
						job.generation + 1u,
						segIdx,
					};
				}
			}
		}

		return activeLightningCount_ - startOut;
	}

	// 3. Hex-lattice Fresnel forcefield domes & expanding damped impact ripples
	[[nodiscard]] uint32_t spawnForcefieldDome( simd_float3 centerM, float radiusM, simd_float3 colorHdr,
												float integrity01 = 1.0f, float hexCellScale = -1.0f,
												float fresnelPower = -1.0f, float baseAlpha = 0.22f,
												float crackFlickerHz = 18.0f, float refractionStrength = 0.015f,
												uint32_t seed = 1u ) noexcept {
		if ( !isEnabled() || activeDomeCount_ >= domes_.size() ) {
			return kVfxInvalidIndex;
		}
		const uint32_t idx = activeDomeCount_++;
		ForcefieldDomeGpu d{};
		d.centerAndRadius = simd_make_float4( centerM, std::max( detail::finiteOr( radiusM, 1.0f ), 0.05f ) );
		d.colorAndIntegrity =
			simd_make_float4( simd_make_float3( std::max( detail::finiteOr( colorHdr.x, 0.0f ), 0.0f ),
												std::max( detail::finiteOr( colorHdr.y, 0.0f ), 0.0f ),
												std::max( detail::finiteOr( colorHdr.z, 0.0f ), 0.0f ) ),
							  std::clamp( detail::finiteOr( integrity01, 1.0f ), 0.0f, 1.0f ) );
		d.hexAndFresnelParams =
			simd_make_float4( hexCellScale > 0.0f ? hexCellScale : cfg_.forcefieldDefaultHexScale, 0.08f,
							  fresnelPower > 0.0f ? fresnelPower : cfg_.forcefieldDefaultFresnelPower,
							  std::clamp( detail::finiteOr( baseAlpha, 0.22f ), 0.0f, 1.0f ) );
		d.animParams =
			simd_make_float4( simTimeSec_, std::max( detail::finiteOr( crackFlickerHz, 12.0f ), 0.0f ),
							  std::clamp( detail::finiteOr( refractionStrength, 0.015f ), 0.0f, 0.2f ), 0.35f );
		d.flags = kForcefieldDomeFlagActive;
		d.seed = seed;
		domes_[idx] = d;
		return idx;
	}

	bool setForcefieldIntegrity( uint32_t domeIndex, float integrity01 ) noexcept {
		if ( !isEnabled() || domeIndex >= activeDomeCount_ ) {
			return false;
		}
		domes_[domeIndex].colorAndIntegrity.w = std::clamp( detail::finiteOr( integrity01, 1.0f ), 0.0f, 1.0f );
		return true;
	}

	[[nodiscard]] uint32_t spawnForcefieldRipple( uint32_t domeIndex, simd_float3 impactWorldPosM,
												  float peakAmplitude = 2.5f, float waveSpeedMps = 4.5f,
												  float bandWidthM = 0.45f,
												  simd_float3 colorHdr = { 0.45f, 0.90f, 1.0f } ) noexcept {
		if ( !isEnabled() || domeIndex >= activeDomeCount_ || ripples_.empty() ) {
			return kVfxInvalidIndex;
		}
		const ForcefieldDomeGpu& dome = domes_[domeIndex];
		const simd_float3 center{ dome.centerAndRadius.x, dome.centerAndRadius.y, dome.centerAndRadius.z };
		const float radius = dome.centerAndRadius.w;
		const simd_float3 dir =
			detail::safeNormalize3( impactWorldPosM - center, simd_make_float3( 0.0f, -1.0f, 0.0f ) );
		const simd_float3 snappedPos = center + dir * radius;

		uint32_t slot = kVfxInvalidIndex;
		if ( activeRippleCount_ < ripples_.size() ) {
			slot = activeRippleCount_++;
		} else {
			// Recycle oldest ripple in place (0 allocs).
			float maxAge = -1.0f;
			slot = 0u;
			for ( uint32_t i = 0u; i < activeRippleCount_; ++i ) {
				if ( ripples_[i].waveParams.w > maxAge ) {
					maxAge = ripples_[i].waveParams.w;
					slot = i;
				}
			}
		}

		ForcefieldRippleGpu rip{};
		rip.impactPosAndRadius = simd_make_float4( snappedPos, 0.0f );
		rip.waveParams = simd_make_float4( cfg_.forcefieldRippleWaveNumber, cfg_.forcefieldRippleAngularFreq,
										   cfg_.forcefieldRippleDamping, 0.0f );
		rip.colorAndAmplitude =
			simd_make_float4( simd_make_float3( std::max( detail::finiteOr( colorHdr.x, 0.0f ), 0.0f ),
												std::max( detail::finiteOr( colorHdr.y, 0.0f ), 0.0f ),
												std::max( detail::finiteOr( colorHdr.z, 0.0f ), 0.0f ) ),
							  std::max( detail::finiteOr( peakAmplitude, 0.0f ), 0.0f ) );
		rip.domeIndex = domeIndex;
		rip.waveSpeedMps = std::max( detail::finiteOr( waveSpeedMps, 4.0f ), 0.05f );
		rip.bandWidthM = std::max( detail::finiteOr( bandWidthM, 0.4f ), 0.02f );
		rip.flags = kForcefieldRippleFlagActive;
		ripples_[slot] = rip;
		return slot;
	}

	// 4. Persistent OBB-projected fluid/blood/scorch/impact/footprint decals (zero-alloc LRU ring)
	[[nodiscard]] uint32_t spawnDecal( const ProjectedDecalDesc& desc ) noexcept {
		if ( !isEnabled() || decalRing_.capacity() == 0u ) {
			return kVfxInvalidIndex;
		}
		simd_float3 right{};
		simd_float3 forward{};
		simd_float3 projNormal{};
		detail::buildOrthonormalBasis( desc.surfaceNormal, desc.tangentHint, right, forward, projNormal );

		const float hx = std::max( detail::finiteOr( desc.halfExtentsM.x, 0.5f ), 1.0e-3f );
		const float hy = std::max( detail::finiteOr( desc.halfExtentsM.y, 0.5f ), 1.0e-3f );
		const float hz = std::max( detail::finiteOr( desc.halfExtentsM.z, 0.25f ), 1.0e-3f );
		const float nCosMin = ( desc.normalFadeCosMin >= -1.0f )
								  ? std::clamp( desc.normalFadeCosMin, -1.0f, 0.99f )
								  : cfg_.decalDefaultNormalFadeCos;
		const float soft = ( desc.edgeSoftness > 0.0f ) ? std::clamp( desc.edgeSoftness, 0.001f, 0.5f )
														: cfg_.decalDefaultEdgeSoftness;
		const float tempC = ( desc.ambientTempC < 1.0e7f ) ? std::clamp( desc.ambientTempC, -40.0f, 120.0f )
														   : cfg_.decalAmbientTempC;
		const float rh01 = ( desc.relativeHumidity >= 0.0f ) ? std::clamp( desc.relativeHumidity, 0.0f, 1.0f )
															 : cfg_.decalRelativeHumidity;
		const float evap = ( desc.evaporationRatePerS >= 0.0f )
							   ? std::clamp( desc.evaporationRatePerS, 0.0f, 1.0f )
							   : cfg_.decalBaseEvaporationRatePerS;

		uint32_t flags = kDecalFlagActive;
		if ( desc.useLiquidSpecies ) {
			flags |= kDecalFlagUseLiquidSpecies;
		}
		if ( desc.persistentNoEvap || desc.style == kDecalStyleScorch || desc.style == kDecalStyleBulletHole ||
			 desc.style == kDecalStyleCrater ) {
			flags |= kDecalFlagPersistentNoEvap;
		}
		if ( desc.affectRoughness ) {
			flags |= kDecalFlagAffectRoughness;
		}
		if ( desc.affectNormal ) {
			flags |= kDecalFlagAffectNormal;
		}

		const uint32_t clampedSpecies =
			( desc.liquidSpeciesKind < engine::physics::thermo::kLiquidSpeciesBuiltinCount )
				? desc.liquidSpeciesKind
				: engine::physics::thermo::kLiquidSpeciesFreshWater;

		ProjectedDecalGpu d{};
		d.centerAndAgeSec = simd_make_float4( desc.centerWorldM, 0.0f );
		d.rightAndInvHalfX = simd_make_float4( right, 1.0f / hx );
		d.forwardAndInvHalfY = simd_make_float4( forward, 1.0f / hy );
		d.projNormalAndInvHalfZ = simd_make_float4( projNormal, 1.0f / hz );
		d.baseColorAndOpacity = simd_make_float4(
			simd_make_float3( std::clamp( detail::finiteOr( desc.baseColorRgb.x, 1.0f ), 0.0f, 4.0f ),
							  std::clamp( detail::finiteOr( desc.baseColorRgb.y, 1.0f ), 0.0f, 4.0f ),
							  std::clamp( detail::finiteOr( desc.baseColorRgb.z, 1.0f ), 0.0f, 4.0f ) ),
			std::clamp( detail::finiteOr( desc.baseOpacity, 1.0f ), 0.0f, 1.0f ) );
		d.surfaceParams = simd_make_float4(
			std::clamp( detail::finiteOr( desc.roughnessOverride, 0.1f ), 0.02f, 0.99f ), nCosMin, soft,
			std::clamp( detail::finiteOr( desc.initialWetness01, 1.0f ), 0.0f, 1.0f ) );
		d.agingParams = simd_make_float4( evap, tempC, rh01,
										  std::max( detail::finiteOr( desc.filmThicknessMm, 0.35f ), 0.01f ) );
		d.style = static_cast<uint32_t>( desc.style );
		d.liquidSpeciesKind = clampedSpecies;
		d.flags = flags;
		d.seedAndGeneration = desc.seed & 0xFFFFu;
		return decalRing_.emplace( d );
	}

	bool touchDecal( uint32_t slot ) noexcept { return isEnabled() && decalRing_.touch( slot ); }
	bool setDecalAgeSec( uint32_t slot, float ageSec ) noexcept {
		return isEnabled() && decalRing_.setAge( slot, ageSec );
	}

	// 5. Shockwave refraction rings & thermal heat-haze distortion volumes
	[[nodiscard]] uint32_t spawnShockwave( simd_float3 centerWorldM, float peakOverpressurePa = 45000.0f,
										   float expansionSpeedMps = 343.0f, float maxRadiusM = 18.0f,
										   float shellThicknessM = 0.65f, float refractionStrengthUv = -1.0f,
										   bool supersonicCondensation = false, uint32_t seed = 1u ) noexcept {
		if ( !isEnabled() || shockwaves_.empty() ) {
			return kVfxInvalidIndex;
		}
		uint32_t slot = kVfxInvalidIndex;
		if ( activeShockwaveCount_ < shockwaves_.size() ) {
			slot = activeShockwaveCount_++;
		} else {
			float maxAge = -1.0f;
			slot = 0u;
			for ( uint32_t i = 0u; i < activeShockwaveCount_; ++i ) {
				if ( shockwaves_[i].shellParams.w > maxAge ) {
					maxAge = shockwaves_[i].shellParams.w;
					slot = i;
				}
			}
		}

		const float refractUv = ( refractionStrengthUv >= 0.0f )
									? std::clamp( refractionStrengthUv, 0.0f, 0.25f )
									: cfg_.shockwaveDefaultRefractionUv;
		const float speed = std::max( detail::finiteOr( expansionSpeedMps, 343.0f ), 1.0f );
		const float maxR = std::max( detail::finiteOr( maxRadiusM, 15.0f ), 0.25f );
		const float thick = std::max( detail::finiteOr( shellThicknessM, 0.5f ), 0.05f );

		ShockwaveRingGpu sw{};
		sw.centerAndRadius = simd_make_float4( centerWorldM, 0.05f );
		sw.shellParams =
			simd_make_float4( thick, std::max( detail::finiteOr( peakOverpressurePa, 1000.0f ), 1.0f ),
							  cfg_.shockwaveFriedlanderDecayB, 0.0f );
		sw.refractionAndSpeed = simd_make_float4( refractUv, speed, maxR, maxR / speed );
		sw.flags = kShockwaveFlagActive |
				   ( supersonicCondensation ? kShockwaveFlagSupersonicCondensation : kShockwaveFlagNone );
		sw.condensationTint = supersonicCondensation ? 0.22f : 0.06f;
		sw.radialFalloffPower = 1.0f;
		sw.seed = seed;
		shockwaves_[slot] = sw;
		return slot;
	}

	bool setShockwaveRadiusM( uint32_t slot, float radiusM ) noexcept {
		if ( !isEnabled() || slot >= activeShockwaveCount_ || !std::isfinite( radiusM ) || radiusM < 0.0f ) {
			return false;
		}
		shockwaves_[slot].centerAndRadius.w = radiusM;
		return true;
	}

	[[nodiscard]] uint32_t spawnThermalHaze( simd_float3 originWorldM, float baseRadiusM, float plumeHeightM,
											 float deltaTempK = 450.0f, float buoyancyRiseMps = 2.4f,
											 simd_float3 windVelMps = { 0.3f, 0.0f, 0.0f },
											 float refractionStrengthUv = -1.0f, float turbulenceFreq = 3.2f,
											 uint32_t seed = 1u ) noexcept {
		if ( !isEnabled() || activeHeatHazeCount_ >= heatHaze_.size() ) {
			return kVfxInvalidIndex;
		}
		const uint32_t idx = activeHeatHazeCount_++;
		const float refractUv = ( refractionStrengthUv >= 0.0f )
									? std::clamp( refractionStrengthUv, 0.0f, 0.15f )
									: cfg_.heatHazeDefaultRefractionUv;
		ThermalHazeVolumeGpu hz{};
		hz.originAndRadius =
			simd_make_float4( originWorldM, std::max( detail::finiteOr( baseRadiusM, 0.4f ), 0.05f ) );
		hz.plumeAndTemp =
			simd_make_float4( std::max( detail::finiteOr( plumeHeightM, 2.0f ), 0.1f ),
							  std::max( detail::finiteOr( deltaTempK, 200.0f ), 1.0f ),
							  std::max( detail::finiteOr( buoyancyRiseMps, 1.5f ), 0.1f ),
							  std::clamp( detail::finiteOr( turbulenceFreq, 3.0f ), 0.2f, 32.0f ) );
		hz.windAndStrength = simd_make_float4( windVelMps, refractUv );
		hz.flags = kThermalHazeFlagActive;
		hz.timeSec = simTimeSec_;
		hz.curlAmplitude = 0.35f;
		hz.seed = seed;
		heatHaze_[idx] = hz;
		return idx;
	}

	// Zero-allocation simulation advance: ripples expand, shockwaves propagate,
	// lightning decays (forks faster than leaders), decals age via LiquidSpecies kinetics.
	void step( float dtSec ) noexcept {
		if ( !isEnabled() || !std::isfinite( dtSec ) || dtSec <= 0.0f ) {
			return;
		}
		simTimeSec_ += dtSec;
		++frameIndex_;

		// Advance & compact lightning segments
		uint32_t liveLight = 0u;
		for ( uint32_t i = 0u; i < activeLightningCount_; ++i ) {
			LightningLifeMeta meta = lightningLife_[i];
			meta.ageSec += dtSec;
			if ( meta.ageSec < meta.lifeSec ) {
				const float ageNorm = std::clamp( meta.ageSec / meta.lifeSec, 0.0f, 1.0f );
				LightningSegmentGpu seg = lightning_[i];
				const float genPenalty = 1.0f + 1.35f * static_cast<float>( seg.generation );
				const float decay = std::exp( -ageNorm * 2.2f * genPenalty );
				const float flicker = 0.85f + 0.15f * std::sin( simTimeSec_ * 95.0f +
																static_cast<float>( seg.boltId * 13u + i ) );
				seg.endPosAndIntensity.w = meta.baseIntensity * decay * flicker;
				seg.colorAndAgeNorm.w = ageNorm;
				lightning_[liveLight] = seg;
				lightningLife_[liveLight] = meta;
				++liveLight;
			}
		}
		activeLightningCount_ = liveLight;

		// Advance forcefield dome clocks
		for ( uint32_t i = 0u; i < activeDomeCount_; ++i ) {
			domes_[i].animParams.x = simTimeSec_;
		}

		// Expand & compact damped sinusoidal forcefield ripples
		uint32_t liveRipples = 0u;
		for ( uint32_t i = 0u; i < activeRippleCount_; ++i ) {
			ForcefieldRippleGpu rip = ripples_[i];
			rip.waveParams.w += dtSec;
			rip.impactPosAndRadius.w += rip.waveSpeedMps * dtSec;
			const float dampingEnv = std::exp( -rip.waveParams.z * rip.waveParams.w );
			const float maxArc =
				( rip.domeIndex < activeDomeCount_ )
					? ( kVfxPi * domes_[rip.domeIndex].centerAndRadius.w + 3.0f * rip.bandWidthM )
					: 100.0f;
			if ( dampingEnv > 1.0e-4f && rip.impactPosAndRadius.w <= maxArc ) {
				ripples_[liveRipples++] = rip;
			}
		}
		activeRippleCount_ = liveRipples;

		// Advance persistent decals (species aging / drying / evaporation evaluated continuously)
		decalRing_.advanceAge( dtSec );

		// Expand & compact Friedlander shockwave rings
		uint32_t liveShocks = 0u;
		for ( uint32_t i = 0u; i < activeShockwaveCount_; ++i ) {
			ShockwaveRingGpu sw = shockwaves_[i];
			sw.shellParams.w += dtSec;
			sw.centerAndRadius.w += sw.refractionAndSpeed.y * dtSec;
			if ( sw.centerAndRadius.w <= sw.refractionAndSpeed.z + sw.shellParams.x * 3.5f ) {
				shockwaves_[liveShocks++] = sw;
			}
		}
		activeShockwaveCount_ = liveShocks;

		// Advance convective heat haze clocks
		for ( uint32_t i = 0u; i < activeHeatHazeCount_; ++i ) {
			heatHaze_[i].timeSec = simTimeSec_;
		}
	}

	// Drains PhysicalFieldBus deposit & pressure rings into decals & shockwaves and updates
	// thermal heat-haze wind/temperature from live bus ports (0 steady-state heap allocations).
	FieldBusIngestionStats ingestPhysicalFieldBus( engine::core::fields::PhysicalFieldBus& bus ) noexcept {
		FieldBusIngestionStats stats{};
		if ( !isEnabled() || !bus.isInitialized() ) {
			return stats;
		}

		if ( bus.surfaceLiquid().isEnabled() ) {
			stats.depositsIngested = bus.surfaceLiquid().forEachSurfaceDeposit(
				[&]( const engine::core::fields::SurfaceDepositEventGpu& ev ) noexcept {
					const simd_float3 posM = simd_make_float3( ev.worldX, ev.worldY, ev.worldZ );
					const uint32_t busSpecies =
						engine::core::fields::unpackDepositSpeciesId( ev.speciesAndFlags );
					const uint32_t thermoKind = vfx_math::fieldBusSpeciesToThermoKind( busSpecies );

					ProjectedDecalDesc d{};
					d.centerWorldM = posM;
					d.surfaceNormal = simd_make_float3( 0.0f, 0.0f, 1.0f );
					if ( bus.geometrySdf().hasSdfProducers() ) {
						const auto sdf = bus.geometrySdf().sampleSignedDistanceDetailed( posM );
						if ( sdf.valid ) {
							d.surfaceNormal = sdf.normal;
						}
					}

					const float radiusM =
						std::clamp( 0.08f + 0.025f * std::sqrt( std::max( ev.volumeMl, 0.1f ) ), 0.08f, 1.8f );
					d.halfExtentsM = simd_make_float3( radiusM, radiusM, 0.25f );
					d.liquidSpeciesKind = thermoKind;
					d.useLiquidSpecies = true;
					d.initialWetness01 = 1.0f;
					d.filmThicknessMm =
						std::clamp( 0.15f + 0.02f * std::max( ev.volumeMl, 0.0f ), 0.05f, 3.0f );
					d.ambientTempC = ev.tempC;
					if ( bus.thermalPhase().hasProducers() ) {
						const auto therm = bus.thermalPhase().sampleThermal( posM );
						d.ambientTempC = therm.temperatureK - kVfxKelvinOffset;
						d.relativeHumidity = therm.relativeHumidity01;
					}

					if ( thermoKind == engine::physics::thermo::kLiquidSpeciesArterialBlood ||
						 thermoKind == engine::physics::thermo::kLiquidSpeciesVenousBlood ) {
						d.style = kDecalStyleBloodSplatter;
					} else if ( thermoKind == engine::physics::thermo::kLiquidSpeciesCrudeMotorOil ) {
						d.style = kDecalStyleOilSlick;
					} else {
						d.style = kDecalStyleFluidPuddle;
					}
					d.seed = detail::pcgHash32( static_cast<uint32_t>( decalRing_.totalSpawned() + 1u ) );
					(void)spawnDecal( d );
				} );
		}

		if ( bus.velocityPressure().isEnabled() ) {
			stats.pressureImpulsesIngested = bus.velocityPressure().forEachPressureImpulse(
				[&]( const engine::core::fields::PressureImpulseEventGpu& ev ) noexcept {
					const simd_float3 posM = simd_make_float3( ev.worldX, ev.worldY, ev.worldZ );
					const uint32_t pFlags = engine::core::fields::unpackPressureFlags( ev.sourceAndFlags );
					const float overp = std::max( ev.overpressurePa, 500.0f );
					const bool supersonic =
						( ( pFlags & engine::core::fields::kPressureFlagSupersonicShock ) != 0u ) ||
						( overp >= 30000.0f );
					const float refractScale = std::clamp(
						cfg_.shockwaveDefaultRefractionUv * std::sqrt( overp / 45000.0f ), 0.002f, 0.12f );
					const float maxRadius = std::clamp( 4.0f + 0.045f * std::sqrt( overp ), 4.0f, 60.0f );
					(void)spawnShockwave( posM, overp, supersonic ? 420.0f : 343.0f, maxRadius, 0.65f,
										  refractScale, supersonic,
										  detail::pcgHash32( frameIndex_ + activeShockwaveCount_ + 7u ) );
				} );
		}

		if ( activeHeatHazeCount_ > 0u &&
			 ( bus.velocityPressure().hasProducers() || bus.thermalPhase().hasProducers() ) ) {
			for ( uint32_t i = 0u; i < activeHeatHazeCount_; ++i ) {
				const simd_float3 pos{ heatHaze_[i].originAndRadius.x, heatHaze_[i].originAndRadius.y,
									   heatHaze_[i].originAndRadius.z };
				if ( bus.velocityPressure().hasProducers() ) {
					const auto vp = bus.velocityPressure().sampleVelocityPressure( pos );
					heatHaze_[i].windAndStrength.x = vp.velX;
					heatHaze_[i].windAndStrength.y = vp.velY;
					heatHaze_[i].windAndStrength.z = vp.velZ;
				}
				if ( bus.thermalPhase().hasProducers() ) {
					const auto th = bus.thermalPhase().sampleThermal( pos );
					const float busDeltaK =
						std::max( th.temperatureK - engine::core::fields::kAmbientTemperatureKelvin, 0.0f );
					if ( busDeltaK > 1.0f ) {
						heatHaze_[i].plumeAndTemp.y = std::max( heatHaze_[i].plumeAndTemp.y, busDeltaK );
					}
				}
				++stats.heatVolumesUpdated;
			}
		}

		return stats;
	}

	[[nodiscard]] VfxFrameUniforms
	makeFrameUniforms( const VfxCameraParams& cam, uint32_t width, uint32_t height,
					   uint32_t flags = kVfxFrameFlagWriteLinearReadback ) const noexcept {
		VfxFrameUniforms u{};
		u.dimsAndFlags =
			simd_make_uint4( width, height, flags, engine::physics::thermo::kLiquidSpeciesBuiltinCount );
		u.countsA =
			simd_make_uint4( activeBeamCount_, activeLightningCount_, activeDomeCount_, activeRippleCount_ );
		u.countsB = simd_make_uint4( decalRing_.activeCount(), activeShockwaveCount_, activeHeatHazeCount_,
									 frameIndex_ );
		u.camPosAndTanFov = simd_make_float4( cam.positionM, std::max( cam.tanHalfFovY, 0.05f ) );
		u.camForwardAsp =
			simd_make_float4( detail::safeNormalize3( cam.forward, simd_make_float3( 0.0f, 1.0f, 0.0f ) ),
							  std::max( cam.aspectRatio, 0.1f ) );
		u.camRightTime = simd_make_float4(
			detail::safeNormalize3( cam.right, simd_make_float3( 1.0f, 0.0f, 0.0f ) ), simTimeSec_ );
		u.camUpMaxDist =
			simd_make_float4( detail::safeNormalize3( cam.up, simd_make_float3( 0.0f, 0.0f, 1.0f ) ),
							  std::max( cam.maxRayDistM, 1.0f ) );
		return u;
	}

	[[nodiscard]] std::span<const VolumetricBeamGpu> beams() const noexcept {
		return std::span<const VolumetricBeamGpu>( beams_.data(), activeBeamCount_ );
	}
	[[nodiscard]] std::span<const LightningSegmentGpu> lightningSegments() const noexcept {
		return std::span<const LightningSegmentGpu>( lightning_.data(), activeLightningCount_ );
	}
	[[nodiscard]] std::span<const ForcefieldDomeGpu> forcefieldDomes() const noexcept {
		return std::span<const ForcefieldDomeGpu>( domes_.data(), activeDomeCount_ );
	}
	[[nodiscard]] std::span<const ForcefieldRippleGpu> forcefieldRipples() const noexcept {
		return std::span<const ForcefieldRippleGpu>( ripples_.data(), activeRippleCount_ );
	}
	[[nodiscard]] const PersistentDecalLruRing& decalRing() const noexcept { return decalRing_; }
	[[nodiscard]] std::span<const ShockwaveRingGpu> shockwaves() const noexcept {
		return std::span<const ShockwaveRingGpu>( shockwaves_.data(), activeShockwaveCount_ );
	}
	[[nodiscard]] std::span<const ThermalHazeVolumeGpu> thermalHazeVolumes() const noexcept {
		return std::span<const ThermalHazeVolumeGpu>( heatHaze_.data(), activeHeatHazeCount_ );
	}
	[[nodiscard]] std::span<const engine::physics::thermo::LiquidSpeciesGpu> speciesTable() const noexcept {
		return std::span<const engine::physics::thermo::LiquidSpeciesGpu>( speciesTable_.data(),
																		   speciesTable_.size() );
	}

private:
	struct LightningLifeMeta {
		float baseIntensity = 0.0f;
		float ageSec = 0.0f;
		float lifeSec = 0.25f;
	};

	VolumetricBeamsAndFluidDecalsConfig cfg_{};
	std::vector<VolumetricBeamGpu> beams_{};
	std::vector<LightningSegmentGpu> lightning_{};
	std::vector<LightningLifeMeta> lightningLife_{};
	std::vector<ForcefieldDomeGpu> domes_{};
	std::vector<ForcefieldRippleGpu> ripples_{};
	PersistentDecalLruRing decalRing_{};
	std::vector<ShockwaveRingGpu> shockwaves_{};
	std::vector<ThermalHazeVolumeGpu> heatHaze_{};
	std::array<engine::physics::thermo::LiquidSpeciesGpu, engine::physics::thermo::kLiquidSpeciesBuiltinCount>
		speciesTable_{};

	uint32_t activeBeamCount_{ 0u };
	uint32_t activeLightningCount_{ 0u };
	uint32_t activeDomeCount_{ 0u };
	uint32_t activeRippleCount_{ 0u };
	uint32_t activeShockwaveCount_{ 0u };
	uint32_t activeHeatHazeCount_{ 0u };
	float simTimeSec_{ 0.0f };
	uint32_t frameIndex_{ 0u };
	uint32_t nextBoltId_{ 1u };
	bool initialized_{ false };
};

#ifdef __OBJC__

// Metal 3.1 compute GPU driver for VolumetricBeamsAndFluidDecalsSystem.
// Kept separate from the pure C++20 system class to preserve identical C++ ODR across .cpp/.mm.
class VolumetricBeamsAndFluidDecalsGpu {
public:
	VolumetricBeamsAndFluidDecalsGpu() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const VolumetricBeamsAndFluidDecalsConfig& cfg,
					 std::string* errorOut = nullptr ) {
		shutdown();
		cfg_ = cfg;
		if ( !cfg_.enabled ) {
			initialized_ = true;
			return true;
		}
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "VolumetricBeamsAndFluidDecalsGpu requires valid Metal device and library" );
			return false;
		}
		device_ = dev;

		auto makePipe = [&]( NSString* name ) -> id<MTLComputePipelineState> {
			id<MTLFunction> fn = [lib newFunctionWithName:name];
			if ( fn == nil ) {
				setError( errorOut, std::string( "Missing Metal kernel: " ) + name.UTF8String );
				return nil;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [device_ newComputePipelineStateWithFunction:fn error:&err];
			if ( pso == nil ) {
				setError( errorOut, std::string( "Pipeline failed for " ) + name.UTF8String + ": " +
										( err ? err.localizedDescription.UTF8String : "unknown" ) );
				return nil;
			}
			return pso;
		};

		psoCullBeamsLightning_ = makePipe( @"vfxCullBeamsAndLightningTilesKernel" );
		psoCullForcefields_ = makePipe( @"vfxCullForcefieldsTilesKernel" );
		psoCullFluidDecals_ = makePipe( @"vfxCullFluidDecalsTilesKernel" );
		psoCullShockwaveHaze_ = makePipe( @"vfxCullShockwaveAndHeatHazeTilesKernel" );
		psoBeamsLightning_ = makePipe( @"vfxEvalBeamsAndLightningKernel" );
		psoForcefields_ = makePipe( @"vfxEvalForcefieldsKernel" );
		psoFluidDecals_ = makePipe( @"vfxProjectFluidDecalsKernel" );
		psoShockwaveHaze_ = makePipe( @"vfxEvalShockwaveAndHeatHazeKernel" );
		if ( psoCullBeamsLightning_ == nil || psoCullForcefields_ == nil || psoCullFluidDecals_ == nil ||
			 psoCullShockwaveHaze_ == nil || psoBeamsLightning_ == nil || psoForcefields_ == nil ||
			 psoFluidDecals_ == nil || psoShockwaveHaze_ == nil ) {
			shutdown();
			return false;
		}

		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;
		auto makeBuf = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t safeBytes = std::max<size_t>( bytes, 64u );
			id<MTLBuffer> buf = [device_ newBufferWithLength:safeBytes options:sharedOpts];
			if ( buf != nil ) {
				gpuAllocatedBytes_ += safeBytes;
			}
			return buf;
		};
		auto makePrivateBuf = [&]( size_t bytes ) -> id<MTLBuffer> {
			const size_t safeBytes = std::max<size_t>( bytes, 64u );
			id<MTLBuffer> buf = [device_ newBufferWithLength:safeBytes options:MTLResourceStorageModePrivate];
			if ( buf != nil ) {
				gpuAllocatedBytes_ += safeBytes;
			}
			return buf;
		};

		const size_t screenPx =
			static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		beamsBuf_ = makeBuf( static_cast<size_t>( std::max( cfg_.maxVolumetricBeams, 1u ) ) *
							 sizeof( VolumetricBeamGpu ) );
		lightningBuf_ = makeBuf( static_cast<size_t>( std::max( cfg_.maxLightningSegments, 1u ) ) *
								 sizeof( LightningSegmentGpu ) );
		domesBuf_ = makeBuf( static_cast<size_t>( std::max( cfg_.maxForcefieldDomes, 1u ) ) *
							 sizeof( ForcefieldDomeGpu ) );
		ripplesBuf_ = makeBuf( static_cast<size_t>( std::max( cfg_.maxForcefieldRipples, 1u ) ) *
							   sizeof( ForcefieldRippleGpu ) );
		decalsBuf_ = makeBuf( static_cast<size_t>( std::max( cfg_.maxPersistentDecals, 1u ) ) *
							  sizeof( ProjectedDecalGpu ) );
		shockwavesBuf_ = makeBuf( static_cast<size_t>( std::max( cfg_.maxShockwaveRings, 1u ) ) *
								  sizeof( ShockwaveRingGpu ) );
		heatHazeBuf_ = makeBuf( static_cast<size_t>( std::max( cfg_.maxThermalHazeVolumes, 1u ) ) *
								sizeof( ThermalHazeVolumeGpu ) );
		speciesBuf_ = makeBuf( static_cast<size_t>( engine::physics::thermo::kLiquidSpeciesBuiltinCount ) *
							   sizeof( engine::physics::thermo::LiquidSpeciesGpu ) );

		sceneDepthBuf_ = makeBuf( screenPx * sizeof( float ) );
		surfaceSamplesBuf_ = makeBuf( screenPx * sizeof( VfxSurfaceSampleGpu ) );
		sceneColorInBuf_ = makeBuf( screenPx * sizeof( simd_float4 ) );

		beamHdrOutBuf_ = makeBuf( screenPx * sizeof( simd_float4 ) );
		shieldHdrOutBuf_ = makeBuf( screenPx * sizeof( simd_float4 ) );
		shieldUvRefractOutBuf_ = makeBuf( screenPx * sizeof( simd_float2 ) );
		decalOutBuf_ = makeBuf( screenPx * sizeof( VfxDecalOutputGpu ) );
		distortionUvOutBuf_ = makeBuf( screenPx * sizeof( simd_float2 ) );
		distortedColorOutBuf_ = makeBuf( screenPx * sizeof( simd_float4 ) );

		const size_t tileCount = computeTileCount( cfg_.screenWidth, cfg_.screenHeight );
		tileCountsBuf_ = makePrivateBuf( tileCount * sizeof( simd_uint2 ) );
		tileIndicesABuf_ =
			makePrivateBuf( tileCount * static_cast<size_t>( kVfxTileMaxIndices ) * sizeof( uint16_t ) );
		tileIndicesBBuf_ =
			makePrivateBuf( tileCount * static_cast<size_t>( kVfxTileMaxIndices ) * sizeof( uint16_t ) );

		MTLTextureDescriptor* hdrDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.screenWidth
															  height:cfg_.screenHeight
														   mipmapped:NO];
		hdrDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		hdrDesc.storageMode = MTLStorageModePrivate;
		beamHdrTex_ = [device_ newTextureWithDescriptor:hdrDesc];
		shieldHdrTex_ = [device_ newTextureWithDescriptor:hdrDesc];
		decalAlbedoRoughTex_ = [device_ newTextureWithDescriptor:hdrDesc];
		distortedTex_ = [device_ newTextureWithDescriptor:hdrDesc];
		gpuAllocatedBytes_ += 4u * screenPx * 8u;

		if ( beamsBuf_ == nil || lightningBuf_ == nil || domesBuf_ == nil || ripplesBuf_ == nil ||
			 decalsBuf_ == nil || shockwavesBuf_ == nil || heatHazeBuf_ == nil || speciesBuf_ == nil ||
			 sceneDepthBuf_ == nil || surfaceSamplesBuf_ == nil || sceneColorInBuf_ == nil ||
			 beamHdrOutBuf_ == nil || shieldHdrOutBuf_ == nil || shieldUvRefractOutBuf_ == nil ||
			 decalOutBuf_ == nil || distortionUvOutBuf_ == nil || distortedColorOutBuf_ == nil ||
			 tileCountsBuf_ == nil || tileIndicesABuf_ == nil || tileIndicesBBuf_ == nil ||
			 beamHdrTex_ == nil || shieldHdrTex_ == nil || decalAlbedoRoughTex_ == nil ||
			 distortedTex_ == nil ) {
			setError( errorOut, "Failed allocating VolumetricBeamsAndFluidDecals Metal GPU resources" );
			shutdown();
			return false;
		}

		// Initialize default depth to 0 (infinite / unoccluded).
		std::memset( sceneDepthBuf_.contents, 0, screenPx * sizeof( float ) );
		allocScreenWidth_ = cfg_.screenWidth;
		allocScreenHeight_ = cfg_.screenHeight;
		allocTileCount_ = static_cast<uint32_t>( tileCount );
		allocMaxBeams_ = cfg_.maxVolumetricBeams;
		allocMaxLightning_ = cfg_.maxLightningSegments;
		allocMaxDomes_ = cfg_.maxForcefieldDomes;
		allocMaxRipples_ = cfg_.maxForcefieldRipples;
		allocMaxDecals_ = cfg_.maxPersistentDecals;
		allocMaxShockwaves_ = cfg_.maxShockwaveRings;
		allocMaxHeatHaze_ = cfg_.maxThermalHazeVolumes;
		initialized_ = true;
		return true;
	}

	void shutdown() noexcept {
		device_ = nil;
		psoCullBeamsLightning_ = nil;
		psoCullForcefields_ = nil;
		psoCullFluidDecals_ = nil;
		psoCullShockwaveHaze_ = nil;
		psoBeamsLightning_ = nil;
		psoForcefields_ = nil;
		psoFluidDecals_ = nil;
		psoShockwaveHaze_ = nil;
		beamsBuf_ = nil;
		lightningBuf_ = nil;
		domesBuf_ = nil;
		ripplesBuf_ = nil;
		decalsBuf_ = nil;
		shockwavesBuf_ = nil;
		heatHazeBuf_ = nil;
		speciesBuf_ = nil;
		sceneDepthBuf_ = nil;
		surfaceSamplesBuf_ = nil;
		sceneColorInBuf_ = nil;
		beamHdrOutBuf_ = nil;
		shieldHdrOutBuf_ = nil;
		shieldUvRefractOutBuf_ = nil;
		decalOutBuf_ = nil;
		distortionUvOutBuf_ = nil;
		distortedColorOutBuf_ = nil;
		tileCountsBuf_ = nil;
		tileIndicesABuf_ = nil;
		tileIndicesBBuf_ = nil;
		beamHdrTex_ = nil;
		shieldHdrTex_ = nil;
		decalAlbedoRoughTex_ = nil;
		distortedTex_ = nil;
		allocScreenWidth_ = 0u;
		allocScreenHeight_ = 0u;
		allocTileCount_ = 0u;
		allocMaxBeams_ = 0u;
		allocMaxLightning_ = 0u;
		allocMaxDomes_ = 0u;
		allocMaxRipples_ = 0u;
		allocMaxDecals_ = 0u;
		allocMaxShockwaves_ = 0u;
		allocMaxHeatHaze_ = 0u;
		gpuAllocatedBytes_ = 0u;
		initialized_ = false;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] bool strictZeroAllocSteadyState() const noexcept { return cfg_.strictZeroAllocSteadyState; }
	[[nodiscard]] size_t gpuAllocatedBytes() const noexcept { return gpuAllocatedBytes_; }
	[[nodiscard]] uint32_t width() const noexcept { return allocScreenWidth_; }
	[[nodiscard]] uint32_t height() const noexcept { return allocScreenHeight_; }
	[[nodiscard]] uint32_t allocatedTileCount() const noexcept { return allocTileCount_; }

	// Zero-allocation memcpy upload from CPU system state to shared GPU buffers when
	// strict_zero_alloc_steady_state is enabled (grows cleanly on demand when false).
	void uploadFromSystem( const VolumetricBeamsAndFluidDecalsSystem& sys ) noexcept {
		if ( !isEnabled() ) {
			return;
		}
		const auto beams = sys.beams();
		const auto light = sys.lightningSegments();
		const auto domes = sys.forcefieldDomes();
		const auto ripples = sys.forcefieldRipples();
		const auto decals = sys.decalRing().activeSpan();
		const auto shocks = sys.shockwaves();
		const auto haze = sys.thermalHazeVolumes();
		const auto sp = sys.speciesTable();

		if ( !cfg_.strictZeroAllocSteadyState ) {
			(void)ensureSharedArrayCapacity( beamsBuf_, allocMaxBeams_, cfg_.maxVolumetricBeams,
											 static_cast<uint32_t>( beams.size() ), sizeof( VolumetricBeamGpu ),
											 nullptr );
			(void)ensureSharedArrayCapacity( lightningBuf_, allocMaxLightning_, cfg_.maxLightningSegments,
											 static_cast<uint32_t>( light.size() ), sizeof( LightningSegmentGpu ),
											 nullptr );
			(void)ensureSharedArrayCapacity( domesBuf_, allocMaxDomes_, cfg_.maxForcefieldDomes,
											 static_cast<uint32_t>( domes.size() ), sizeof( ForcefieldDomeGpu ),
											 nullptr );
			(void)ensureSharedArrayCapacity( ripplesBuf_, allocMaxRipples_, cfg_.maxForcefieldRipples,
											 static_cast<uint32_t>( ripples.size() ),
											 sizeof( ForcefieldRippleGpu ), nullptr );
			(void)ensureSharedArrayCapacity( decalsBuf_, allocMaxDecals_, cfg_.maxPersistentDecals,
											 static_cast<uint32_t>( decals.size() ), sizeof( ProjectedDecalGpu ),
											 nullptr );
			(void)ensureSharedArrayCapacity( shockwavesBuf_, allocMaxShockwaves_, cfg_.maxShockwaveRings,
											 static_cast<uint32_t>( shocks.size() ), sizeof( ShockwaveRingGpu ),
											 nullptr );
			(void)ensureSharedArrayCapacity( heatHazeBuf_, allocMaxHeatHaze_, cfg_.maxThermalHazeVolumes,
											 static_cast<uint32_t>( haze.size() ), sizeof( ThermalHazeVolumeGpu ),
											 nullptr );
		}

		auto copySpan = []( id<MTLBuffer> dst, const void* src, size_t bytes ) noexcept {
			if ( dst != nil && src != nullptr && bytes > 0u ) {
				std::memcpy( dst.contents, src, std::min( bytes, static_cast<size_t>( dst.length ) ) );
			}
		};

		copySpan( beamsBuf_, beams.data(), beams.size_bytes() );
		copySpan( lightningBuf_, light.data(), light.size_bytes() );
		copySpan( domesBuf_, domes.data(), domes.size_bytes() );
		copySpan( ripplesBuf_, ripples.data(), ripples.size_bytes() );
		copySpan( decalsBuf_, decals.data(), decals.size_bytes() );
		copySpan( shockwavesBuf_, shocks.data(), shocks.size_bytes() );
		copySpan( heatHazeBuf_, haze.data(), haze.size_bytes() );
		copySpan( speciesBuf_, sp.data(), sp.size_bytes() );
	}

	void uploadSceneDepth( std::span<const float> depthM ) noexcept {
		if ( !isEnabled() || depthM.empty() ) {
			return;
		}
		const size_t maxCount =
			static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		const size_t n = std::min( depthM.size(), maxCount );
		std::memcpy( sceneDepthBuf_.contents, depthM.data(), n * sizeof( float ) );
	}

	void uploadSurfaceSamples( std::span<const VfxSurfaceSampleGpu> samples ) noexcept {
		if ( !isEnabled() || samples.empty() ) {
			return;
		}
		const size_t maxCount =
			static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		const size_t n = std::min( samples.size(), maxCount );
		std::memcpy( surfaceSamplesBuf_.contents, samples.data(), n * sizeof( VfxSurfaceSampleGpu ) );
	}

	void uploadSceneColor( std::span<const simd_float4> colorHdr ) noexcept {
		if ( !isEnabled() || colorHdr.empty() ) {
			return;
		}
		const size_t maxCount =
			static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		const size_t n = std::min( colorHdr.size(), maxCount );
		std::memcpy( sceneColorInBuf_.contents, colorHdr.data(), n * sizeof( simd_float4 ) );
	}

	bool encodeBeamsAndLightning( id<MTLCommandBuffer> cmd, const VfxFrameUniforms& uniforms,
								  std::string* errorOut = nullptr ) {
		if ( !isEnabled() || cmd == nil ) {
			return false;
		}
		if ( !ensureScreenCapacity( static_cast<uint32_t>( uniforms.dimsAndFlags.x ),
									static_cast<uint32_t>( uniforms.dimsAndFlags.y ), errorOut ) ||
			 !ensureSharedArrayCapacity( beamsBuf_, allocMaxBeams_, cfg_.maxVolumetricBeams,
										 static_cast<uint32_t>( uniforms.countsA.x ), sizeof( VolumetricBeamGpu ),
										 errorOut ) ||
			 !ensureSharedArrayCapacity( lightningBuf_, allocMaxLightning_, cfg_.maxLightningSegments,
										 static_cast<uint32_t>( uniforms.countsA.y ),
										 sizeof( LightningSegmentGpu ), errorOut ) ) {
			return false;
		}
		const VfxFrameUniforms safeUniforms = sanitizeUniforms( uniforms );
		engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			if ( safeUniforms.countsA.x > 0u || safeUniforms.countsA.y > 0u ) {
				[enc setComputePipelineState:psoCullBeamsLightning_];
				[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
				[enc setBuffer:beamsBuf_ offset:0 atIndex:1];
				[enc setBuffer:lightningBuf_ offset:0 atIndex:2];
				[enc setBuffer:sceneDepthBuf_ offset:0 atIndex:3];
				[enc setBuffer:tileCountsBuf_ offset:0 atIndex:4];
				[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:5];
				[enc setBuffer:tileIndicesBBuf_ offset:0 atIndex:6];
				dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			[enc setComputePipelineState:psoBeamsLightning_];
			[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
			[enc setBuffer:beamsBuf_ offset:0 atIndex:1];
			[enc setBuffer:lightningBuf_ offset:0 atIndex:2];
			[enc setBuffer:sceneDepthBuf_ offset:0 atIndex:3];
			[enc setBuffer:beamHdrOutBuf_ offset:0 atIndex:4];
			[enc setBuffer:tileCountsBuf_ offset:0 atIndex:5];
			[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:6];
			[enc setBuffer:tileIndicesBBuf_ offset:0 atIndex:7];
			[enc setTexture:beamHdrTex_ atIndex:0];
			dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
		} );
		return true;
	}

	bool encodeForcefields( id<MTLCommandBuffer> cmd, const VfxFrameUniforms& uniforms,
							std::string* errorOut = nullptr ) {
		if ( !isEnabled() || cmd == nil ) {
			return false;
		}
		if ( !ensureScreenCapacity( static_cast<uint32_t>( uniforms.dimsAndFlags.x ),
									static_cast<uint32_t>( uniforms.dimsAndFlags.y ), errorOut ) ||
			 !ensureSharedArrayCapacity( domesBuf_, allocMaxDomes_, cfg_.maxForcefieldDomes,
										 static_cast<uint32_t>( uniforms.countsA.z ), sizeof( ForcefieldDomeGpu ),
										 errorOut ) ||
			 !ensureSharedArrayCapacity( ripplesBuf_, allocMaxRipples_, cfg_.maxForcefieldRipples,
										 static_cast<uint32_t>( uniforms.countsA.w ),
										 sizeof( ForcefieldRippleGpu ), errorOut ) ) {
			return false;
		}
		const VfxFrameUniforms safeUniforms = sanitizeUniforms( uniforms );
		engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			if ( safeUniforms.countsA.z > 0u ) {
				[enc setComputePipelineState:psoCullForcefields_];
				[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
				[enc setBuffer:domesBuf_ offset:0 atIndex:1];
				[enc setBuffer:ripplesBuf_ offset:0 atIndex:2];
				[enc setBuffer:sceneDepthBuf_ offset:0 atIndex:3];
				[enc setBuffer:tileCountsBuf_ offset:0 atIndex:4];
				[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:5];
				[enc setBuffer:tileIndicesBBuf_ offset:0 atIndex:6];
				dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			[enc setComputePipelineState:psoForcefields_];
			[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
			[enc setBuffer:domesBuf_ offset:0 atIndex:1];
			[enc setBuffer:ripplesBuf_ offset:0 atIndex:2];
			[enc setBuffer:sceneDepthBuf_ offset:0 atIndex:3];
			[enc setBuffer:shieldHdrOutBuf_ offset:0 atIndex:4];
			[enc setBuffer:shieldUvRefractOutBuf_ offset:0 atIndex:5];
			[enc setBuffer:tileCountsBuf_ offset:0 atIndex:6];
			[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:7];
			[enc setBuffer:tileIndicesBBuf_ offset:0 atIndex:8];
			[enc setTexture:shieldHdrTex_ atIndex:0];
			dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
		} );
		return true;
	}

	bool encodeFluidDecals( id<MTLCommandBuffer> cmd, const VfxFrameUniforms& uniforms,
							std::string* errorOut = nullptr ) {
		if ( !isEnabled() || cmd == nil ) {
			return false;
		}
		if ( !ensureScreenCapacity( static_cast<uint32_t>( uniforms.dimsAndFlags.x ),
									static_cast<uint32_t>( uniforms.dimsAndFlags.y ), errorOut ) ||
			 !ensureSharedArrayCapacity( decalsBuf_, allocMaxDecals_, cfg_.maxPersistentDecals,
										 static_cast<uint32_t>( uniforms.countsB.x ), sizeof( ProjectedDecalGpu ),
										 errorOut ) ) {
			return false;
		}
		const VfxFrameUniforms safeUniforms = sanitizeUniforms( uniforms );
		engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			if ( safeUniforms.countsB.x > 0u ) {
				[enc setComputePipelineState:psoCullFluidDecals_];
				[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
				[enc setBuffer:surfaceSamplesBuf_ offset:0 atIndex:1];
				[enc setBuffer:decalsBuf_ offset:0 atIndex:2];
				[enc setBuffer:tileCountsBuf_ offset:0 atIndex:3];
				[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:4];
				dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			[enc setComputePipelineState:psoFluidDecals_];
			[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
			[enc setBuffer:surfaceSamplesBuf_ offset:0 atIndex:1];
			[enc setBuffer:decalsBuf_ offset:0 atIndex:2];
			[enc setBuffer:speciesBuf_ offset:0 atIndex:3];
			[enc setBuffer:decalOutBuf_ offset:0 atIndex:4];
			[enc setBuffer:tileCountsBuf_ offset:0 atIndex:5];
			[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:6];
			[enc setTexture:decalAlbedoRoughTex_ atIndex:0];
			dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
		} );
		return true;
	}

	bool encodeShockwavesAndHeatHaze( id<MTLCommandBuffer> cmd, const VfxFrameUniforms& uniforms,
									  std::string* errorOut = nullptr,
									  id<MTLBuffer> customSceneDepthBuf = nil ) {
		if ( !isEnabled() || cmd == nil ) {
			return false;
		}
		if ( !ensureScreenCapacity( static_cast<uint32_t>( uniforms.dimsAndFlags.x ),
									static_cast<uint32_t>( uniforms.dimsAndFlags.y ), errorOut ) ||
			 !ensureSharedArrayCapacity( shockwavesBuf_, allocMaxShockwaves_, cfg_.maxShockwaveRings,
										 static_cast<uint32_t>( uniforms.countsB.y ), sizeof( ShockwaveRingGpu ),
										 errorOut ) ||
			 !ensureSharedArrayCapacity( heatHazeBuf_, allocMaxHeatHaze_, cfg_.maxThermalHazeVolumes,
										 static_cast<uint32_t>( uniforms.countsB.z ),
										 sizeof( ThermalHazeVolumeGpu ), errorOut ) ) {
			return false;
		}
		VfxFrameUniforms safeUniforms = sanitizeUniforms( uniforms );
		if ( customSceneDepthBuf != nil ) {
			safeUniforms.dimsAndFlags.z |= kVfxFrameFlagUseDepthOcclusion;
		}
		id<MTLBuffer> depthBuf = ( customSceneDepthBuf != nil ) ? customSceneDepthBuf : sceneDepthBuf_;
		engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			if ( safeUniforms.countsB.y > 0u || safeUniforms.countsB.z > 0u ) {
				[enc setComputePipelineState:psoCullShockwaveHaze_];
				[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
				[enc setBuffer:shockwavesBuf_ offset:0 atIndex:1];
				[enc setBuffer:heatHazeBuf_ offset:0 atIndex:2];
				[enc setBuffer:tileCountsBuf_ offset:0 atIndex:3];
				[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:4];
				[enc setBuffer:tileIndicesBBuf_ offset:0 atIndex:5];
				dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
				[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];
			}
			[enc setComputePipelineState:psoShockwaveHaze_];
			[enc setBytes:&safeUniforms length:sizeof( VfxFrameUniforms ) atIndex:0];
			[enc setBuffer:shockwavesBuf_ offset:0 atIndex:1];
			[enc setBuffer:heatHazeBuf_ offset:0 atIndex:2];
			[enc setBuffer:sceneColorInBuf_ offset:0 atIndex:3];
			[enc setBuffer:distortionUvOutBuf_ offset:0 atIndex:4];
			[enc setBuffer:distortedColorOutBuf_ offset:0 atIndex:5];
			[enc setBuffer:tileCountsBuf_ offset:0 atIndex:6];
			[enc setBuffer:tileIndicesABuf_ offset:0 atIndex:7];
			[enc setBuffer:tileIndicesBBuf_ offset:0 atIndex:8];
			[enc setBuffer:depthBuf offset:0 atIndex:9];
			[enc setTexture:distortedTex_ atIndex:0];
			dispatchTiles16x16( enc, safeUniforms.dimsAndFlags.x, safeUniforms.dimsAndFlags.y );
		} );
		return true;
	}

	[[nodiscard]] std::span<const simd_float4> beamHdrReadback() const noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		return std::span<const simd_float4>( static_cast<const simd_float4*>( beamHdrOutBuf_.contents ), n );
	}

	[[nodiscard]] std::span<const simd_float4> shieldHdrReadback() const noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		return std::span<const simd_float4>( static_cast<const simd_float4*>( shieldHdrOutBuf_.contents ), n );
	}

	[[nodiscard]] std::span<const simd_float2> shieldUvRefractReadback() const noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		return std::span<const simd_float2>( static_cast<const simd_float2*>( shieldUvRefractOutBuf_.contents ),
											 n );
	}

	[[nodiscard]] std::span<const VfxDecalOutputGpu> decalOutputReadback() const noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		return std::span<const VfxDecalOutputGpu>(
			static_cast<const VfxDecalOutputGpu*>( decalOutBuf_.contents ), n );
	}

	[[nodiscard]] std::span<const simd_float2> distortionUvReadback() const noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		return std::span<const simd_float2>( static_cast<const simd_float2*>( distortionUvOutBuf_.contents ),
											 n );
	}

	[[nodiscard]] std::span<const simd_float4> distortedColorReadback() const noexcept {
		if ( !isEnabled() ) {
			return {};
		}
		const size_t n = static_cast<size_t>( cfg_.screenWidth ) * static_cast<size_t>( cfg_.screenHeight );
		return std::span<const simd_float4>( static_cast<const simd_float4*>( distortedColorOutBuf_.contents ),
											 n );
	}

	[[nodiscard]] id<MTLTexture> beamHdrTexture() const noexcept { return beamHdrTex_; }
	[[nodiscard]] id<MTLTexture> shieldHdrTexture() const noexcept { return shieldHdrTex_; }
	[[nodiscard]] id<MTLTexture> decalAlbedoRoughTexture() const noexcept { return decalAlbedoRoughTex_; }
	[[nodiscard]] id<MTLTexture> distortedTexture() const noexcept { return distortedTex_; }

private:
	[[nodiscard]] VfxFrameUniforms sanitizeUniforms( const VfxFrameUniforms& in ) const noexcept {
		VfxFrameUniforms out = in;
		const uint32_t safeWidth = std::min( static_cast<uint32_t>( in.dimsAndFlags.x ), cfg_.screenWidth );
		const uint32_t safeHeight = std::min( static_cast<uint32_t>( in.dimsAndFlags.y ), cfg_.screenHeight );
		const uint32_t safeSpeciesCount =
			std::min( static_cast<uint32_t>( in.dimsAndFlags.w ),
					  static_cast<uint32_t>( engine::physics::thermo::kLiquidSpeciesBuiltinCount ) );
		out.dimsAndFlags = simd_make_uint4( safeWidth, safeHeight, static_cast<uint32_t>( in.dimsAndFlags.z ),
											safeSpeciesCount );

		const uint32_t safeBeams = std::min( static_cast<uint32_t>( in.countsA.x ), cfg_.maxVolumetricBeams );
		const uint32_t safeLightning =
			std::min( static_cast<uint32_t>( in.countsA.y ), cfg_.maxLightningSegments );
		const uint32_t safeDomes = std::min( static_cast<uint32_t>( in.countsA.z ), cfg_.maxForcefieldDomes );
		const uint32_t safeRipples =
			std::min( static_cast<uint32_t>( in.countsA.w ), cfg_.maxForcefieldRipples );
		out.countsA = simd_make_uint4( safeBeams, safeLightning, safeDomes, safeRipples );

		const uint32_t safeDecals = std::min( static_cast<uint32_t>( in.countsB.x ), cfg_.maxPersistentDecals );
		const uint32_t safeShocks = std::min( static_cast<uint32_t>( in.countsB.y ), cfg_.maxShockwaveRings );
		const uint32_t safeHeatHaze =
			std::min( static_cast<uint32_t>( in.countsB.z ), cfg_.maxThermalHazeVolumes );
		out.countsB =
			simd_make_uint4( safeDecals, safeShocks, safeHeatHaze, static_cast<uint32_t>( in.countsB.w ) );
		return out;
	}

	static void setError( std::string* out, std::string msg ) {
		if ( out != nullptr ) {
			*out = std::move( msg );
		}
	}

	static void setError( std::string* out, const char* msg ) {
		if ( out != nullptr ) {
			*out = msg;
		}
	}

	bool ensureSharedArrayCapacity( id<MTLBuffer> __strong& buf, uint32_t& allocCap, uint32_t& cfgCap,
									uint32_t needed, size_t elemSize, std::string* errorOut ) {
		if ( needed <= allocCap ) {
			return true;
		}
		if ( cfg_.strictZeroAllocSteadyState ) {
			setError( errorOut, "VolumetricBeamsAndFluidDecalsGpu: steady-state buffer growth rejected "
								"while strict_zero_alloc_steady_state is enabled" );
			return false;
		}
		if ( device_ == nil ) {
			setError( errorOut, "VolumetricBeamsAndFluidDecalsGpu: device unavailable for buffer growth" );
			return false;
		}
		const size_t newBytes = std::max<size_t>( static_cast<size_t>( needed ) * elemSize, 64u );
		id<MTLBuffer> grown = [device_ newBufferWithLength:newBytes options:MTLResourceStorageModeShared];
		if ( grown == nil ) {
			setError( errorOut, "VolumetricBeamsAndFluidDecalsGpu: failed growing steady-state GPU buffer" );
			return false;
		}
		const size_t oldBytes = buf != nil ? static_cast<size_t>( buf.length ) : 0u;
		if ( buf != nil && oldBytes > 0u ) {
			std::memcpy( grown.contents, buf.contents, std::min( oldBytes, newBytes ) );
		}
		if ( gpuAllocatedBytes_ >= oldBytes ) {
			gpuAllocatedBytes_ -= oldBytes;
		}
		gpuAllocatedBytes_ += newBytes;
		buf = grown;
		allocCap = needed;
		cfgCap = std::max( cfgCap, needed );
		return true;
	}

	bool ensureScreenCapacity( uint32_t reqW, uint32_t reqH, std::string* errorOut ) {
		const size_t reqTiles = computeTileCount( reqW, reqH );
		if ( reqW <= allocScreenWidth_ && reqH <= allocScreenHeight_ && reqTiles <= allocTileCount_ ) {
			return true;
		}
		if ( cfg_.strictZeroAllocSteadyState ) {
			setError( errorOut, "VolumetricBeamsAndFluidDecalsGpu: steady-state screen buffer growth "
								"rejected while strict_zero_alloc_steady_state is enabled" );
			return false;
		}
		if ( device_ == nil ) {
			setError( errorOut,
					  "VolumetricBeamsAndFluidDecalsGpu: device unavailable for screen buffer growth" );
			return false;
		}
		const uint32_t newW = std::max( reqW, allocScreenWidth_ );
		const uint32_t newH = std::max( reqH, allocScreenHeight_ );
		const size_t oldPx = static_cast<size_t>( allocScreenWidth_ ) * static_cast<size_t>( allocScreenHeight_ );
		const size_t newPx = static_cast<size_t>( newW ) * static_cast<size_t>( newH );
		const size_t newTileCount = computeTileCount( newW, newH );
		const MTLResourceOptions sharedOpts = MTLResourceStorageModeShared;

		auto allocBuf = [&]( size_t bytes ) -> id<MTLBuffer> {
			return [device_ newBufferWithLength:std::max<size_t>( bytes, 64u ) options:sharedOpts];
		};
		auto allocPrivateBuf = [&]( size_t bytes ) -> id<MTLBuffer> {
			return [device_ newBufferWithLength:std::max<size_t>( bytes, 64u )
										options:MTLResourceStorageModePrivate];
		};
		id<MTLBuffer> nDepth = allocBuf( newPx * sizeof( float ) );
		id<MTLBuffer> nSurf = allocBuf( newPx * sizeof( VfxSurfaceSampleGpu ) );
		id<MTLBuffer> nSceneIn = allocBuf( newPx * sizeof( simd_float4 ) );
		id<MTLBuffer> nBeamOut = allocBuf( newPx * sizeof( simd_float4 ) );
		id<MTLBuffer> nShieldOut = allocBuf( newPx * sizeof( simd_float4 ) );
		id<MTLBuffer> nShieldUv = allocBuf( newPx * sizeof( simd_float2 ) );
		id<MTLBuffer> nDecalOut = allocBuf( newPx * sizeof( VfxDecalOutputGpu ) );
		id<MTLBuffer> nDistUv = allocBuf( newPx * sizeof( simd_float2 ) );
		id<MTLBuffer> nDistCol = allocBuf( newPx * sizeof( simd_float4 ) );
		id<MTLBuffer> nTileCounts = allocPrivateBuf( newTileCount * sizeof( simd_uint2 ) );
		id<MTLBuffer> nTileIdxA =
			allocPrivateBuf( newTileCount * static_cast<size_t>( kVfxTileMaxIndices ) * sizeof( uint16_t ) );
		id<MTLBuffer> nTileIdxB =
			allocPrivateBuf( newTileCount * static_cast<size_t>( kVfxTileMaxIndices ) * sizeof( uint16_t ) );

		MTLTextureDescriptor* hdrDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:newW
															  height:newH
														   mipmapped:NO];
		hdrDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		hdrDesc.storageMode = MTLStorageModePrivate;
		id<MTLTexture> nBeamTex = [device_ newTextureWithDescriptor:hdrDesc];
		id<MTLTexture> nShieldTex = [device_ newTextureWithDescriptor:hdrDesc];
		id<MTLTexture> nDecalTex = [device_ newTextureWithDescriptor:hdrDesc];
		id<MTLTexture> nDistTex = [device_ newTextureWithDescriptor:hdrDesc];

		if ( !nDepth || !nSurf || !nSceneIn || !nBeamOut || !nShieldOut || !nShieldUv || !nDecalOut ||
			 !nDistUv || !nDistCol || !nTileCounts || !nTileIdxA || !nTileIdxB || !nBeamTex || !nShieldTex ||
			 !nDecalTex || !nDistTex ) {
			setError( errorOut, "VolumetricBeamsAndFluidDecalsGpu: failed growing screen GPU resources" );
			return false;
		}
		std::memset( nDepth.contents, 0, newPx * sizeof( float ) );
		if ( sceneDepthBuf_ != nil && oldPx > 0u ) {
			std::memcpy( nDepth.contents, sceneDepthBuf_.contents, oldPx * sizeof( float ) );
		}
		if ( surfaceSamplesBuf_ != nil && oldPx > 0u ) {
			std::memcpy( nSurf.contents, surfaceSamplesBuf_.contents, oldPx * sizeof( VfxSurfaceSampleGpu ) );
		}
		if ( sceneColorInBuf_ != nil && oldPx > 0u ) {
			std::memcpy( nSceneIn.contents, sceneColorInBuf_.contents, oldPx * sizeof( simd_float4 ) );
		}
		auto swapBuf = [&]( id<MTLBuffer> __strong& dst, id<MTLBuffer> src ) noexcept {
			const size_t oldLen = dst != nil ? static_cast<size_t>( dst.length ) : 0u;
			if ( gpuAllocatedBytes_ >= oldLen ) {
				gpuAllocatedBytes_ -= oldLen;
			}
			gpuAllocatedBytes_ += static_cast<size_t>( src.length );
			dst = src;
		};
		swapBuf( sceneDepthBuf_, nDepth );
		swapBuf( surfaceSamplesBuf_, nSurf );
		swapBuf( sceneColorInBuf_, nSceneIn );
		swapBuf( beamHdrOutBuf_, nBeamOut );
		swapBuf( shieldHdrOutBuf_, nShieldOut );
		swapBuf( shieldUvRefractOutBuf_, nShieldUv );
		swapBuf( decalOutBuf_, nDecalOut );
		swapBuf( distortionUvOutBuf_, nDistUv );
		swapBuf( distortedColorOutBuf_, nDistCol );
		swapBuf( tileCountsBuf_, nTileCounts );
		swapBuf( tileIndicesABuf_, nTileIdxA );
		swapBuf( tileIndicesBBuf_, nTileIdxB );
		const size_t oldTexBytes = 4u * oldPx * 8u;
		if ( gpuAllocatedBytes_ >= oldTexBytes ) {
			gpuAllocatedBytes_ -= oldTexBytes;
		}
		gpuAllocatedBytes_ += 4u * newPx * 8u;
		beamHdrTex_ = nBeamTex;
		shieldHdrTex_ = nShieldTex;
		decalAlbedoRoughTex_ = nDecalTex;
		distortedTex_ = nDistTex;
		allocScreenWidth_ = newW;
		allocScreenHeight_ = newH;
		allocTileCount_ = static_cast<uint32_t>( newTileCount );
		cfg_.screenWidth = newW;
		cfg_.screenHeight = newH;
		return true;
	}

	[[nodiscard]] static size_t computeTileCount( uint32_t w, uint32_t h ) noexcept {
		const size_t tx = ( static_cast<size_t>( w ) + kVfxTileSize - 1u ) / kVfxTileSize;
		const size_t ty = ( static_cast<size_t>( h ) + kVfxTileSize - 1u ) / kVfxTileSize;
		return std::max<size_t>( tx * ty, 1u );
	}

	static void dispatchTiles16x16( id<MTLComputeCommandEncoder> enc, uint32_t w, uint32_t h ) noexcept {
		if ( w == 0u || h == 0u ) {
			return;
		}
		const MTLSize tg = MTLSizeMake( kVfxTileSize, kVfxTileSize, 1u );
		const MTLSize groups = MTLSizeMake( ( w + kVfxTileSize - 1u ) / kVfxTileSize,
											( h + kVfxTileSize - 1u ) / kVfxTileSize, 1u );
		[enc dispatchThreadgroups:groups threadsPerThreadgroup:tg];
	}

	VolumetricBeamsAndFluidDecalsConfig cfg_{};
	id<MTLDevice> device_ = nil;
	id<MTLComputePipelineState> psoCullBeamsLightning_ = nil;
	id<MTLComputePipelineState> psoCullForcefields_ = nil;
	id<MTLComputePipelineState> psoCullFluidDecals_ = nil;
	id<MTLComputePipelineState> psoCullShockwaveHaze_ = nil;
	id<MTLComputePipelineState> psoBeamsLightning_ = nil;
	id<MTLComputePipelineState> psoForcefields_ = nil;
	id<MTLComputePipelineState> psoFluidDecals_ = nil;
	id<MTLComputePipelineState> psoShockwaveHaze_ = nil;

	id<MTLBuffer> beamsBuf_ = nil;
	id<MTLBuffer> lightningBuf_ = nil;
	id<MTLBuffer> domesBuf_ = nil;
	id<MTLBuffer> ripplesBuf_ = nil;
	id<MTLBuffer> decalsBuf_ = nil;
	id<MTLBuffer> shockwavesBuf_ = nil;
	id<MTLBuffer> heatHazeBuf_ = nil;
	id<MTLBuffer> speciesBuf_ = nil;
	id<MTLBuffer> sceneDepthBuf_ = nil;
	id<MTLBuffer> surfaceSamplesBuf_ = nil;
	id<MTLBuffer> sceneColorInBuf_ = nil;

	id<MTLBuffer> beamHdrOutBuf_ = nil;
	id<MTLBuffer> shieldHdrOutBuf_ = nil;
	id<MTLBuffer> shieldUvRefractOutBuf_ = nil;
	id<MTLBuffer> decalOutBuf_ = nil;
	id<MTLBuffer> distortionUvOutBuf_ = nil;
	id<MTLBuffer> distortedColorOutBuf_ = nil;
	id<MTLBuffer> tileCountsBuf_ = nil;
	id<MTLBuffer> tileIndicesABuf_ = nil;
	id<MTLBuffer> tileIndicesBBuf_ = nil;

	id<MTLTexture> beamHdrTex_ = nil;
	id<MTLTexture> shieldHdrTex_ = nil;
	id<MTLTexture> decalAlbedoRoughTex_ = nil;
	id<MTLTexture> distortedTex_ = nil;

	uint32_t allocScreenWidth_{ 0u };
	uint32_t allocScreenHeight_{ 0u };
	uint32_t allocTileCount_{ 0u };
	uint32_t allocMaxBeams_{ 0u };
	uint32_t allocMaxLightning_{ 0u };
	uint32_t allocMaxDomes_{ 0u };
	uint32_t allocMaxRipples_{ 0u };
	uint32_t allocMaxDecals_{ 0u };
	uint32_t allocMaxShockwaves_{ 0u };
	uint32_t allocMaxHeatHaze_{ 0u };
	size_t gpuAllocatedBytes_{ 0u };
	bool initialized_{ false };
};

#endif // __OBJC__

} // namespace engine::render::vfx
