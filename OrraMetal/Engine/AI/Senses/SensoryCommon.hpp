#pragma once

#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::ai::senses {

using engine::core::V2;
using engine::core::V3;
using engine::ecs::Entity;
using engine::ecs::Registry;

// ============================================================================
// Composable 5-Sense AI Common Contract (Decima Entity + Typed Effect + EventBus)
//
// Zero-allocation, strictly opt-in sensory primitives shared by Sight, Hearing,
// Smell, Touch, Taste, and optional SensoryCortex. Any single sense operates
// completely standalone or feeds SensoryCortex / Perception / HTN WorldState.
// ============================================================================

inline constexpr float kSensoryPi = 3.14159265358979323846f;
inline constexpr float kSensorySpeedOfSoundMps = 343.0f;
inline constexpr float kSensoryStefanBoltzmann = 5.670374419e-8f;
inline constexpr float kSensoryAirDensityKgM3 = 1.225f;

// Core sensory modalities (fits cleanly in uint8_t + 16-bit bitmask).
enum class SenseModality : uint8_t {
	None = 0u,
	Sight = 1u,
	Hearing = 2u,
	Smell = 3u,
	TouchCutaneous = 4u,
	TouchSeismic = 5u,
	TouchAirDraft = 6u,
	TouchThermal = 7u,
	Taste = 8u,
};

[[nodiscard]] inline constexpr uint16_t senseModalityBit( SenseModality m ) noexcept {
	const uint8_t idx = static_cast<uint8_t>( m );
	return ( idx > 0u && idx < 16u ) ? static_cast<uint16_t>( 1u << ( idx - 1u ) ) : 0u;
}

inline constexpr uint16_t kModalityBitSight = senseModalityBit( SenseModality::Sight );
inline constexpr uint16_t kModalityBitHearing = senseModalityBit( SenseModality::Hearing );
inline constexpr uint16_t kModalityBitSmell = senseModalityBit( SenseModality::Smell );
inline constexpr uint16_t kModalityBitTouchCutaneous = senseModalityBit( SenseModality::TouchCutaneous );
inline constexpr uint16_t kModalityBitTouchSeismic = senseModalityBit( SenseModality::TouchSeismic );
inline constexpr uint16_t kModalityBitTouchAirDraft = senseModalityBit( SenseModality::TouchAirDraft );
inline constexpr uint16_t kModalityBitTouchThermal = senseModalityBit( SenseModality::TouchThermal );
inline constexpr uint16_t kModalityBitTouchAny = kModalityBitTouchCutaneous | kModalityBitTouchSeismic |
												 kModalityBitTouchAirDraft | kModalityBitTouchThermal;
inline constexpr uint16_t kModalityBitTaste = senseModalityBit( SenseModality::Taste );

[[nodiscard]] inline constexpr std::string_view senseModalityName( SenseModality m ) noexcept {
	switch ( m ) {
		case SenseModality::None:
			return "None";
		case SenseModality::Sight:
			return "Sight";
		case SenseModality::Hearing:
			return "Hearing";
		case SenseModality::Smell:
			return "Smell";
		case SenseModality::TouchCutaneous:
			return "TouchCutaneous";
		case SenseModality::TouchSeismic:
			return "TouchSeismic";
		case SenseModality::TouchAirDraft:
			return "TouchAirDraft";
		case SenseModality::TouchThermal:
			return "TouchThermal";
		case SenseModality::Taste:
			return "Taste";
	}
	return "Unknown";
}

// Unified chemical & semantic cue taxonomy (zero heap string allocations).
enum class SensoryTag : uint16_t {
	None = 0u,

	// Olfactory & Gustatory chemical signatures (1..31)
	Blood = 1u,
	Smoke = 2u,
	WetWool = 3u,
	Iron = 4u,
	Oil = 5u,
	Carrion = 6u,
	Food = 7u,
	Pheromone = 8u,
	FearSweat = 9u,
	NutrientSweet = 10u,
	Salt = 11u,
	BitterToxin = 12u,
	AshSulfur = 13u,
	OilPoison = 14u,
	PotableWater = 15u,

	// Acoustic, Visual, Somatosensory & Fused semantic cues (32..95)
	Footstep = 32u,
	Voice = 33u,
	WeaponImpact = 34u,
	Thunder = 35u,
	Rain = 36u,
	Rustle = 37u,
	UltrasonicCue = 38u,
	Flashbang = 39u,
	Silhouette = 40u,
	MotionPop = 41u,
	BackOfNeckBrush = 42u,
	BodyBrush = 43u,
	WeaponGraze = 44u,
	Grab = 45u,
	SeismicFootstep = 46u,
	StructuralCollapse = 47u,
	BladeAirWake = 48u,
	SprintAirWake = 49u,
	RadiantHeat = 50u,
	ColdDrain = 51u,
	PainImpulse = 52u,
	PoisonedBait = 53u,
	FireNearby = 54u,
	AmbushBehind = 55u,
	PreyTrail = 56u,
	SensoryOverload = 57u,
	ThermalBody = 58u,
	UvTrail = 59u,
	PortalSound = 60u,
};

[[nodiscard]] inline constexpr uint16_t toTagU16( SensoryTag t ) noexcept {
	return static_cast<uint16_t>( t );
}

[[nodiscard]] inline constexpr SensoryTag toSensoryTag( uint16_t raw ) noexcept {
	return static_cast<SensoryTag>( raw );
}

// ============================================================================
// Decima ECS Trait Tags (Zero-Cost Compile-Time Archetype Classification)
// ============================================================================
struct SensorySpatialTrait {};
struct SensoryReceiverTrait {};
struct SenseEmitterTrait {};
struct SightSenseTrait {};
struct HearingSenseTrait {};
struct SmellSenseTrait {};
struct TouchSenseTrait {};
struct TasteSenseTrait {};
struct SensoryCortexTrait {};

// ============================================================================
// Compact SensoryObservation (Exact 64 Bytes, Trivially Copyable)
// ============================================================================
struct SensoryObservation {
	static constexpr uint8_t kFlagValid = 1u << 0u;
	static constexpr uint8_t kFlagThreat = 1u << 1u;
	static constexpr uint8_t kFlagUpwindGradient = 1u << 2u;
	static constexpr uint8_t kFlagAversive = 1u << 3u;
	static constexpr uint8_t kFlagOverload = 1u << 4u;
	static constexpr uint8_t kFlagDiffracted = 1u << 5u;

	Entity observerEntity{};					  //  8 B (offset  0)
	Entity sourceEntity{};						  //  8 B (offset  8)
	float estimatedPos[3]{ 0.0f, 0.0f, 0.0f };	  // 12 B (offset 16)
	float bearing[3]{ 1.0f, 0.0f, 0.0f };		  // 12 B (offset 28)
	float uncertaintyRadiusM = 0.0f;			  //  4 B (offset 40)
	float intensity = 0.0f;						  //  4 B (offset 44)
	float confidence = 0.0f;					  //  4 B (offset 48)
	float timestampSec = 0.0f;					  //  4 B (offset 52)
	uint16_t chemicalOrSemanticTag = 0u;		  //  2 B (offset 56)
	uint16_t auxMetricQ12 = 0u;					  //  2 B (offset 58)
	SenseModality modality = SenseModality::None; // 1 B (offset 60)
	uint8_t subChannel = 0u;					  //  1 B (offset 61)
	uint8_t flags = 0u;							  //  1 B (offset 62)
	uint8_t pad = 0u;							  //  1 B (offset 63)

	[[nodiscard]] bool isValid() const noexcept { return ( flags & kFlagValid ) != 0u; }
	[[nodiscard]] bool isThreat() const noexcept { return ( flags & kFlagThreat ) != 0u; }
	[[nodiscard]] bool isAversive() const noexcept { return ( flags & kFlagAversive ) != 0u; }
	[[nodiscard]] bool isOverload() const noexcept { return ( flags & kFlagOverload ) != 0u; }
	[[nodiscard]] SensoryTag tag() const noexcept { return static_cast<SensoryTag>( chemicalOrSemanticTag ); }
	[[nodiscard]] V3 estimatedPosM() const noexcept {
		return V3{ estimatedPos[0], estimatedPos[1], estimatedPos[2] };
	}
	[[nodiscard]] V3 bearingDir() const noexcept { return V3{ bearing[0], bearing[1], bearing[2] }; }
	[[nodiscard]] float auxMetric() const noexcept {
		return static_cast<float>( auxMetricQ12 ) * ( 1.0f / 4096.0f );
	}

	void setEstimatedPos( V3 p ) noexcept {
		estimatedPos[0] = p.x;
		estimatedPos[1] = p.y;
		estimatedPos[2] = p.z;
	}
	void setBearing( V3 b ) noexcept {
		bearing[0] = b.x;
		bearing[1] = b.y;
		bearing[2] = b.z;
	}
	void setAuxMetric( float v ) noexcept {
		auxMetricQ12 = static_cast<uint16_t>( std::clamp( std::lround( v * 4096.0f ), 0L, 65535L ) );
	}
};
static_assert( sizeof( SensoryObservation ) == 64u );
static_assert( std::is_trivially_copyable_v<SensoryObservation> );

// ============================================================================
// Shared Spatial Pose Component (32 B) & SenseEmitterTag (16 B)
// ============================================================================
struct SensoryPoseComponent {
	using Traits = engine::ecs::TraitsList<SensorySpatialTrait>;

	float posM[3]{ 0.0f, 0.0f, 0.0f };	  // 12 B
	float forward[3]{ 1.0f, 0.0f, 0.0f }; // 12 B
	int16_t velCmps[3]{ 0, 0, 0 };		  //  6 B
	uint16_t teamId = 0u;				  //  2 B

	[[nodiscard]] V3 positionM() const noexcept { return V3{ posM[0], posM[1], posM[2] }; }
	[[nodiscard]] V3 forwardDir() const noexcept { return V3{ forward[0], forward[1], forward[2] }; }
	[[nodiscard]] V3 velocityMps() const noexcept {
		return V3{ float( velCmps[0] ) * 0.01f, float( velCmps[1] ) * 0.01f, float( velCmps[2] ) * 0.01f };
	}

	static SensoryPoseComponent make( V3 pos, V3 fwd = V3{ 1.0f, 0.0f, 0.0f }, V3 vel = V3{ 0.0f, 0.0f, 0.0f },
									  uint16_t team = 0u ) noexcept {
		SensoryPoseComponent p{};
		p.setPosition( pos );
		p.setForward( fwd );
		p.setVelocity( vel );
		p.teamId = team;
		return p;
	}

	void setPosition( V3 p ) noexcept {
		posM[0] = p.x;
		posM[1] = p.y;
		posM[2] = p.z;
	}
	void setForward( V3 f ) noexcept {
		const float l2 = f.x * f.x + f.y * f.y + f.z * f.z;
		if ( l2 > 1e-12f && std::isfinite( l2 ) ) {
			const float inv = 1.0f / std::sqrt( l2 );
			forward[0] = f.x * inv;
			forward[1] = f.y * inv;
			forward[2] = f.z * inv;
		} else {
			forward[0] = 1.0f;
			forward[1] = 0.0f;
			forward[2] = 0.0f;
		}
	}
	void setVelocity( V3 v ) noexcept {
		velCmps[0] = static_cast<int16_t>( std::clamp( std::lround( v.x * 100.0f ), -32767L, 32767L ) );
		velCmps[1] = static_cast<int16_t>( std::clamp( std::lround( v.y * 100.0f ), -32767L, 32767L ) );
		velCmps[2] = static_cast<int16_t>( std::clamp( std::lround( v.z * 100.0f ), -32767L, 32767L ) );
	}
};
static_assert( sizeof( SensoryPoseComponent ) == 32u );
static_assert( std::is_trivially_copyable_v<SensoryPoseComponent> );

struct SenseEmitterTag {
	using Traits = engine::ecs::TraitsList<SenseEmitterTrait>;

	uint32_t emitterId = 0u;
	uint16_t teamId = 0u;
	uint16_t chemicalOrSemanticTag = 0u;
	uint16_t modalityMask = 0u;
	uint16_t flags = 0u;
	float emissionScale = 1.0f;
};
static_assert( sizeof( SenseEmitterTag ) == 16u );
static_assert( std::is_trivially_copyable_v<SenseEmitterTag> );

// ============================================================================
// Typed EventBus Contract & Pure fx::Effect Combinators
// ============================================================================
struct SensoryStimulusEvent {
	static constexpr size_t kRingCapacity = 512u;
	SensoryObservation observation{};
};
static_assert( sizeof( SensoryStimulusEvent ) == 64u );
static_assert( std::is_trivially_copyable_v<SensoryStimulusEvent> );

// Open Decima Entity message allowing any entity to report its active senses
// without coupling the caller to which sense components are attached.
struct SensoryStatusSummary {
	uint16_t attachedModalityMask = 0u;
	uint16_t activeStimulusMask = 0u;
	float peakIntensity = 0.0f;
	float peakConfidence = 0.0f;
	SenseModality dominantModality = SenseModality::None;
	uint8_t pad[3]{};
};

struct SensoryQueryServices {};

struct QuerySensoryStatusMsg {
	using Reply = SensoryStatusSummary;
	using Error = engine::fx::Never;
	using Services = SensoryQueryServices;
	static constexpr Reply initial() noexcept { return {}; }
};

[[nodiscard]] inline auto emitSensoryObservationEffect( const SensoryObservation& obs ) {
	return engine::events::emit<SensoryStimulusEvent>( SensoryStimulusEvent{ obs }, obs.observerEntity );
}

template <class HandlerFn>
[[nodiscard]] inline auto
drainSensoryObservationsEffect( engine::events::EventCursor<SensoryStimulusEvent>& cursor, HandlerFn handler ) {
	return engine::events::forEachEvent<SensoryStimulusEvent>(
		cursor, [fn = std::move( handler )]( const engine::events::EventEnvelope<SensoryStimulusEvent>& env ) {
			fn( env.payload.observation );
			return engine::fx::unit<engine::events::EventError, engine::events::EventRuntime>();
		} );
}

// ============================================================================
// Shared Weather / Ambient Environment & Zero-Alloc Occlusion Callback
// ============================================================================
struct SensoryEnvironment {
	float ambientLightLux = 1000.0f;   // 0.001=starless pitch dark, 1=moonlight, 1000=overcast day, 50000=sun
	float fogDensity01 = 0.0f;		   // [0..1] optical scattering fog
	float rainIntensity01 = 0.0f;	   // [0..1] precipitation rate
	float humidity01 = 0.50f;		   // [0..1] relative humidity (boosts scent persistence)
	float ambientTempC = 14.0f;		   // deg C
	float ambientNoiseFloorDb = 22.0f; // baseline quiet background dB SPL
	V3 windVelocityMps{ 0.0f, 0.0f, 0.0f };
	float simTimeSec = 0.0f;
};

struct SensoryLosCallback {
	using Fn = bool ( * )( void* ctx, V3 fromM, V3 toM, Entity observer, Entity target ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	[[nodiscard]] bool isClear( V3 fromM, V3 toM, Entity observer = {}, Entity target = {} ) const noexcept {
		return fn ? fn( ctx, fromM, toM, observer, target ) : true;
	}

	template <class Callable> static SensoryLosCallback bind( Callable& callable ) noexcept {
		return SensoryLosCallback{
			[]( void* p, V3 a, V3 b, Entity obs, Entity tgt ) noexcept -> bool {
				return ( *static_cast<Callable*>( p ) )( a, b, obs, tgt );
			},
			std::addressof( callable ),
		};
	}
};

// ============================================================================
// Zero-Allocation Fixed-Capacity Observation Stream & Small Math Helpers
// ============================================================================
class ObservationStream {
	std::vector<SensoryObservation> items_{};
	size_t count_ = 0u;

public:
	explicit ObservationStream( size_t cap = 1024u ) { reserve( cap ); }

	void reserve( size_t cap ) {
		if ( items_.size() < cap )
			items_.resize( cap );
	}

	void clear() noexcept { count_ = 0u; }

	bool push( const SensoryObservation& obs ) noexcept {
		if ( count_ >= items_.size() )
			return false;
		items_[count_++] = obs;
		return true;
	}

	[[nodiscard]] size_t size() const noexcept { return count_; }
	[[nodiscard]] size_t capacity() const noexcept { return items_.size(); }
	[[nodiscard]] bool empty() const noexcept { return count_ == 0u; }
	[[nodiscard]] const SensoryObservation& operator[]( size_t idx ) const noexcept { return items_[idx]; }
	[[nodiscard]] std::span<const SensoryObservation> span() const noexcept {
		return std::span<const SensoryObservation>( items_.data(), count_ );
	}
};

namespace detail {

[[nodiscard]] inline float clamp01( float x ) noexcept {
	return std::clamp( x, 0.0f, 1.0f );
}

[[nodiscard]] inline V3 safeNormalize3( V3 v, V3 fallback = V3{ 1.0f, 0.0f, 0.0f } ) noexcept {
	const float l2 = v.x * v.x + v.y * v.y + v.z * v.z;
	if ( l2 > 1e-12f && std::isfinite( l2 ) )
		return v * ( 1.0f / std::sqrt( l2 ) );
	return fallback;
}

[[nodiscard]] inline uint64_t fnv1aMixBytes( uint64_t h, const void* ptr, size_t n ) noexcept {
	const auto* b = static_cast<const uint8_t*>( ptr );
	for ( size_t i = 0u; i < n; ++i ) {
		h ^= uint64_t( b[i] );
		h *= 1099511628211ull;
	}
	return h;
}

} // namespace detail

// Optional bridge forwarding a SensoryObservation directly into existing PerceptionSystem.
inline void forwardObservationToPerception( const SensoryObservation& obs, engine::ai::PerceptionSystem& ps,
											uint16_t sourceTeamId = 0u ) noexcept {
	if ( !obs.isValid() )
		return;
	const uint32_t sourceId = ps.encodeSourceIdForEntity( obs.sourceEntity );
	if ( obs.modality == SenseModality::Hearing ) {
		const float loudDb = 35.0f + detail::clamp01( obs.intensity ) * 75.0f;
		const engine::ai::SoundCategory cat =
			( obs.tag() == SensoryTag::Footstep )
				? engine::ai::SoundCategory::Footstep
				: ( ( obs.tag() == SensoryTag::Voice )
						? engine::ai::SoundCategory::Voice
						: ( ( obs.tag() == SensoryTag::WeaponImpact )
								? engine::ai::SoundCategory::WeaponImpact
								: ( ( obs.tag() == SensoryTag::Thunder || obs.tag() == SensoryTag::Flashbang )
										? engine::ai::SoundCategory::Explosion
										: engine::ai::SoundCategory::Generic ) ) );
		const engine::ai::AcousticDelivery delivery =
			( obs.tag() == SensoryTag::Thunder || obs.tag() == SensoryTag::Flashbang ||
			  obs.tag() == SensoryTag::WeaponImpact )
				? engine::ai::AcousticDelivery::Impulse
				: engine::ai::AcousticDelivery::Continuous;
		(void)ps.submitAcousticStimulus( engine::ai::AcousticStimulus{ sourceId, obs.estimatedPosM(), loudDb,
																	   50.0f, 0.0f, cat, sourceTeamId, delivery } );
	} else if ( obs.modality == SenseModality::TouchCutaneous || obs.modality == SenseModality::TouchAirDraft ||
				obs.modality == SenseModality::TouchSeismic || obs.modality == SenseModality::TouchThermal ) {
		const uint32_t observerId = ps.resolveAgentIdForEntity( obs.observerEntity );
		const bool isContinuous =
			( obs.modality == SenseModality::TouchThermal && obs.tag() != SensoryTag::PainImpulse ) ||
			( obs.modality == SenseModality::TouchCutaneous && obs.tag() == SensoryTag::Rain );
		const engine::ai::TouchDelivery delivery =
			isContinuous ? engine::ai::TouchDelivery::Continuous : engine::ai::TouchDelivery::Impulse;
		const float nonThreatCeiling = std::max( 0.0f, ps.config().alertThreshold - 1.0e-3f );
		const float maxAwareness =
			( isContinuous && !obs.isThreat() ) ? std::min( detail::clamp01( obs.intensity ), nonThreatCeiling )
												: 1.0f;
		(void)ps.submitTouchStimulus( engine::ai::TouchStimulus{
			observerId, sourceId, obs.estimatedPosM(), obs.intensity, delivery, maxAwareness } );
	}
}

// ============================================================================
// Mirrored Strict JSON Configuration (Engine/Config/AI/Senses/sensory_common_config.json)
// ============================================================================
struct SensoryCommonConfig {
	uint32_t maxObservationsPerTick = 4096u;
	uint32_t defaultRingCapacity = 512u;
	float minObservationConfidence = 0.02f;
	float maxUncertaintyRadiusM = 150.0f;
	uint32_t parallelMinEntities = 32u;

	[[nodiscard]] static engine::core::ConfigResult<SensoryCommonConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SensoryCommonConfig cfg{};
		cfg.maxObservationsPerTick = r.requireUint( "max_observations_per_tick", 16u, 1048576u );
		cfg.defaultRingCapacity = r.requireUint( "default_ring_capacity", 16u, 1048576u );
		cfg.minObservationConfidence = r.requireFloat( "min_observation_confidence", 0.001f, 0.5f );
		cfg.maxUncertaintyRadiusM = r.requireFloat( "max_uncertainty_radius_m", 1.0f, 1000.0f );
		cfg.parallelMinEntities = r.requireUint( "parallel_min_entities", 1u, 65536u );
		if ( r.ok() && ( cfg.defaultRingCapacity & ( cfg.defaultRingCapacity - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_ring_capacity",
					"default_ring_capacity must be a power of two" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SensoryCommonConfig>( std::move( st ).error() );
		return engine::core::configOk<SensoryCommonConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SensoryCommonConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SensoryCommonConfig>( "AI/Senses/SensoryCommon" );
	}
};

} // namespace engine::ai::senses
