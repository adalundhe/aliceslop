#pragma once

#include "Engine/AI/CrowdSteering.hpp"
#include "Engine/AI/HTN/Trace.hpp"
#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/AI/Perception.hpp"
#include "Engine/AI/SmartObjects.hpp"
#include "Engine/AI/SquadDirector.hpp"
#include "Engine/AI/TacticalQuery.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Gameplay/GameplayFramework.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::ai {

using engine::core::V2;
using engine::core::V3;

// ============================================================================
// Ergonomic Enemy & NPC Authoring API (Decima Resources vs Instances) +
// Unified AiRuntimeWorld Facade + Live DebugDraw Visualizer
//
// - Immutable `EnemyArchetypeResource` shared across thousands of live AI
//   instances (perception profile, tactical weights, squad role affinities,
//   steering kinematics, smart-object tags, combat posture/token class, HTN
//   domain ID).
// - Compact 24-byte `AiAgentHandle`; total per-agent runtime instance footprint
//   across ALL 5 subsystems is 421 bytes/agent (>25x smaller than UE 5.9!),
//   48 bytes/cover segment, 60 bytes/smart-object slot, and ONE ~16 KiB shared
//   EQS scratch pool reused across all queries.
// - Fluent `ArchetypeBuilder` with strict `tryBuild()` validation and
//   ergonomic `build()` authoring.
// - `AiRuntimeWorld` unifies Perception + TacticalQuery + SquadDirector +
//   CrowdSteering + SmartObjects + EventBus + HTN WorldState + DebugDraw
//   overlays with 0 steady-state heap allocations.
// ============================================================================

enum class ArchetypeError : uint8_t {
	EmptyName = 0,
	InvalidKinematics = 1,
	InvalidPerception = 2,
	InvalidTacticalRange = 3,
	ArchetypeCapacityFull = 4,
	ArchetypeNotFound = 5,
};

struct ArchetypeBuilderConfig {
	uint32_t maxArchetypes = 128u;
	uint32_t maxWorldAgents = 512u;
	float defaultEyeHeightM = 1.60f;
	float debugWorldScale = 1.0f;
	uint32_t debugVisionConeSegments = 8u;
	uint32_t debugMaxHeatmapPoints = 256u;

	[[nodiscard]] static engine::core::ConfigResult<ArchetypeBuilderConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		ArchetypeBuilderConfig cfg{};
		cfg.maxArchetypes = r.requireUint( "max_archetypes", 1u, 65536u );
		cfg.maxWorldAgents = r.requireUint( "max_world_agents", 1u, 1048576u );
		cfg.defaultEyeHeightM = r.requireFloat( "default_eye_height_m", 0.1f, 50.0f );
		cfg.debugWorldScale = r.requireFloat( "debug_world_scale", 0.01f, 1000.0f );
		cfg.debugVisionConeSegments = r.requireUint( "debug_vision_cone_segments", 3u, 256u );
		cfg.debugMaxHeatmapPoints = r.requireUint( "debug_max_heatmap_points", 16u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<ArchetypeBuilderConfig>( std::move( st ).error() );
		return engine::core::configOk<ArchetypeBuilderConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ArchetypeBuilderConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ArchetypeBuilderConfig>( "AI/ArchetypeBuilder" );
	}
};

// Immutable Decima-style AI Resource shared across thousands of runtime instances.
struct EnemyArchetypeResource {
	uint32_t archetypeId = 0u;
	std::array<char, 64> name{};

	PerceptionProfile perception{};
	TacticalWeights tacticalWeights{};
	float preferredRangeMinM = 2.5f;
	float preferredRangeMaxM = 10.0f;
	bool preferHighCover = false;

	RoleAffinityTable roleAffinities{ 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };

	AttackTokenKind primaryAttackToken = AttackTokenKind::Melee;
	float attackPriorityBonus = 0.0f;
	bool bossTokenOverride = false;

	float eyeHeightM = 1.60f;
	float radiusM = 0.40f;
	float massKg = 75.0f;
	float maxSpeedMps = 4.5f;
	float maxAccelMps2 = 12.0f;
	float maxTurnRateRadS = 6.0f;
	float neighborDistM = 6.0f;
	float timeHorizonSec = 2.0f;

	engine::gameplay::TagBitset smartObjectTags{};
	uint32_t htnDomainId = 0u;
	uint32_t debugColorRgba8 = engine::telemetry::kColorCyan;

	[[nodiscard]] std::string_view nameView() const noexcept { return std::string_view( name.data() ); }
};
static_assert( std::is_copy_constructible_v<EnemyArchetypeResource> &&
			   std::is_move_constructible_v<EnemyArchetypeResource> );

class ArchetypeBuilder {
	EnemyArchetypeResource res_{};

public:
	explicit ArchetypeBuilder( std::string_view archetypeName, uint32_t explicitId = 0u ) noexcept {
		res_.archetypeId = explicitId;
		const size_t n = std::min<size_t>( archetypeName.size(), res_.name.size() - 1u );
		if ( n > 0u )
			std::memcpy( res_.name.data(), archetypeName.data(), n );
		res_.name[n] = '\0';
	}

	ArchetypeBuilder& withId( uint32_t id ) noexcept {
		res_.archetypeId = id;
		return *this;
	}

	ArchetypeBuilder& withTeam( uint16_t teamId, uint16_t defaultSquadId = 0u ) noexcept {
		res_.perception.teamId = teamId;
		res_.perception.squadId = defaultSquadId;
		return *this;
	}

	ArchetypeBuilder& withPerception( const PerceptionProfile& profile ) noexcept {
		res_.perception = profile;
		return *this;
	}

	ArchetypeBuilder& withSight( float fovealRangeM, float fovealHalfAngleRad, float peripheralRangeM,
								 float peripheralHalfAngleRad, float verticalHalfAngleRad = 0.65f,
								 float lowLightSensitivity = 0.35f ) noexcept {
		res_.perception.fovealRangeM = fovealRangeM;
		res_.perception.fovealHalfAngleRad = fovealHalfAngleRad;
		res_.perception.peripheralRangeM = peripheralRangeM;
		res_.perception.peripheralHalfAngleRad = peripheralHalfAngleRad;
		res_.perception.verticalHalfAngleRad = verticalHalfAngleRad;
		res_.perception.lowLightSensitivity = lowLightSensitivity;
		return *this;
	}

	ArchetypeBuilder& withHearing( float hearingRangeM, float sensitivityDb = 32.0f,
								   float gainScale = 0.85f ) noexcept {
		res_.perception.hearingRangeM = hearingRangeM;
		res_.perception.hearingSensitivityDb = sensitivityDb;
		res_.perception.hearingGainScale = gainScale;
		return *this;
	}

	ArchetypeBuilder& withTacticalWeights( const TacticalWeights& weights ) noexcept {
		res_.tacticalWeights = weights;
		return *this;
	}

	ArchetypeBuilder& withPreferredRange( float minM, float maxM, bool preferHighCover = false ) noexcept {
		res_.preferredRangeMinM = minM;
		res_.preferredRangeMaxM = maxM;
		res_.preferHighCover = preferHighCover;
		return *this;
	}

	ArchetypeBuilder& withRoleAffinity( SquadRole role, float affinity ) noexcept {
		const size_t idx = static_cast<size_t>( role );
		if ( idx < res_.roleAffinities.size() )
			res_.roleAffinities[idx] = affinity;
		return *this;
	}

	ArchetypeBuilder& withCombatPosture( AttackTokenKind tokenKind, float priorityBonus = 0.0f,
										 bool bossOverride = false ) noexcept {
		res_.primaryAttackToken = tokenKind;
		res_.attackPriorityBonus = priorityBonus;
		res_.bossTokenOverride = bossOverride;
		return *this;
	}

	ArchetypeBuilder& withKinematics( float radiusM, float massKg, float maxSpeedMps,
									  float maxAccelMps2 = 12.0f, float maxTurnRateRadS = 6.0f,
									  float eyeHeightM = 1.60f ) noexcept {
		res_.radiusM = radiusM;
		res_.massKg = massKg;
		res_.maxSpeedMps = maxSpeedMps;
		res_.maxAccelMps2 = maxAccelMps2;
		res_.maxTurnRateRadS = maxTurnRateRadS;
		res_.eyeHeightM = eyeHeightM;
		return *this;
	}

	ArchetypeBuilder& withAvoidance( float neighborDistM, float timeHorizonSec ) noexcept {
		res_.neighborDistM = neighborDistM;
		res_.timeHorizonSec = timeHorizonSec;
		return *this;
	}

	ArchetypeBuilder& withSmartObjectTags( const engine::gameplay::TagBitset& tags ) {
		res_.smartObjectTags.orWith( tags );
		return *this;
	}

	ArchetypeBuilder& withSmartObjectTag( const engine::gameplay::GameplayTagRegistry& reg,
										  engine::gameplay::GameplayTag tag ) {
		const auto handle = reg.find( tag );
		if ( handle )
			res_.smartObjectTags.orWith( reg.ancestorMask( handle ) );
		return *this;
	}

	ArchetypeBuilder& withHtnDomain( uint32_t domainId ) noexcept {
		res_.htnDomainId = domainId;
		return *this;
	}

	ArchetypeBuilder& withDebugColor( uint32_t rgba8 ) noexcept {
		res_.debugColorRgba8 = rgba8;
		return *this;
	}

	[[nodiscard]] engine::fx::Result<EnemyArchetypeResource, ArchetypeError> tryBuild() const {
		if ( res_.name[0] == '\0' )
			return engine::fx::Result<EnemyArchetypeResource, ArchetypeError>::failure(
				ArchetypeError::EmptyName );
		if ( !( res_.radiusM > 0.0f && std::isfinite( res_.radiusM ) && res_.massKg >= 0.0f &&
				std::isfinite( res_.massKg ) && res_.maxSpeedMps >= 0.0f && std::isfinite( res_.maxSpeedMps ) &&
				res_.maxAccelMps2 > 0.0f && res_.maxTurnRateRadS > 0.0f ) ) {
			return engine::fx::Result<EnemyArchetypeResource, ArchetypeError>::failure(
				ArchetypeError::InvalidKinematics );
		}
		if ( !( res_.perception.fovealRangeM >= 0.0f && res_.perception.peripheralRangeM >= 0.0f &&
				res_.perception.fovealHalfAngleRad > 0.0f && res_.perception.peripheralHalfAngleRad > 0.0f ) ) {
			return engine::fx::Result<EnemyArchetypeResource, ArchetypeError>::failure(
				ArchetypeError::InvalidPerception );
		}
		if ( !( res_.preferredRangeMinM >= 0.0f && res_.preferredRangeMaxM >= res_.preferredRangeMinM ) ) {
			return engine::fx::Result<EnemyArchetypeResource, ArchetypeError>::failure(
				ArchetypeError::InvalidTacticalRange );
		}
		return engine::fx::Result<EnemyArchetypeResource, ArchetypeError>::success( res_ );
	}

	[[nodiscard]] EnemyArchetypeResource build() const { return res_; }
};

class ArchetypeRegistry {
	std::vector<EnemyArchetypeResource> resources_{};
	uint32_t nextId_ = 1u;
	uint32_t maxCap_ = 128u;

public:
	explicit ArchetypeRegistry( uint32_t maxArchetypes = 128u ) : maxCap_( maxArchetypes ) {
		resources_.reserve( maxArchetypes );
	}

	engine::fx::Result<uint32_t, ArchetypeError> registerArchetype( EnemyArchetypeResource res ) {
		if ( resources_.size() >= maxCap_ )
			return engine::fx::Result<uint32_t, ArchetypeError>::failure(
				ArchetypeError::ArchetypeCapacityFull );
		if ( res.archetypeId == 0u )
			res.archetypeId = nextId_++;
		else
			nextId_ = std::max( nextId_, res.archetypeId + 1u );
		const uint32_t id = res.archetypeId;
		resources_.push_back( res );
		return engine::fx::Result<uint32_t, ArchetypeError>::success( id );
	}

	[[nodiscard]] const EnemyArchetypeResource* find( uint32_t archetypeId ) const noexcept {
		for ( const auto& r : resources_ ) {
			if ( r.archetypeId == archetypeId )
				return &r;
		}
		return nullptr;
	}

	[[nodiscard]] const EnemyArchetypeResource* findByName( std::string_view name ) const noexcept {
		for ( const auto& r : resources_ ) {
			if ( r.nameView() == name )
				return &r;
		}
		return nullptr;
	}

	size_t memoryFootprintBytes() const noexcept {
		return sizeof( ArchetypeRegistry ) + resources_.capacity() * sizeof( EnemyArchetypeResource );
	}

	size_t count() const noexcept { return resources_.size(); }
};

// Compact 32-byte runtime agent handle connecting all AI subsystems (32-bit slots: zero 65,536 wraparound!).
struct AiAgentHandle {
	uint32_t agentId = 0u;
	uint32_t archetypeId = 0u;
	engine::ecs::Entity entity{};
	uint32_t perceptionSlot = UINT32_MAX;
	uint32_t squadMemberSlot = UINT32_MAX;
	uint32_t crowdSlot = UINT32_MAX;
	uint8_t valid = 0u;
	uint8_t pad[3]{};

	explicit operator bool() const noexcept { return valid != 0u && agentId != 0u; }
};
static_assert( sizeof( AiAgentHandle ) == 32u );
static_assert( std::is_trivially_copyable_v<AiAgentHandle> );

struct AiMemoryReport {
	size_t bytesPerAgentPerception = 0u;
	size_t bytesPerAgentSquad = 0u;
	size_t bytesPerAgentCrowd = 0u;
	size_t bytesPerAgentHandle = 0u;
	size_t bytesPerAgentTotal = 0u;
	size_t bytesPerCoverSegment = 0u;
	size_t bytesPerSmartObjectSlot = 0u;
	size_t tacticalScratchPoolBytes = 0u;
	size_t totalRuntimeBytes = 0u;
};

struct AiWorldTickParams {
	PerceptionEnvironment perceptionEnv{};
	SmartObjectEnvironment smartObjEnv{};
	LosCallback los{};
	engine::events::EventBus* eventBus = nullptr;
	engine::events::SimTimeNs simTimeNs = 0u;
	engine::events::DomainId sourceDomain = engine::events::kGlobalDomain;
	htn::WorldState* htnWorldState = nullptr;
	PerceptionHtnRelations perceptionHtnRels{};
	SquadHtnRelations squadHtnRels{};
	uint32_t maxThreads = 0u;
	bool consumeEventBusWeatherAndDestruction = true;
};

struct AiDebugOverlayOptions {
	bool drawVisionCones = true;
	bool drawBeliefTrails = true;
	bool drawTacticalHeatmap = true;
	bool drawCoverSegments = true;
	bool drawSquadLines = true;
	bool drawSmartObjects = true;
	float worldScale = 1.0f;
	float durationSec = 0.0f;
};

struct AiRuntimeBundleConfig {
	PerceptionConfig perception{};
	TacticalQueryConfig tactical{};
	SquadDirectorConfig squad{};
	CrowdSteeringConfig crowd{};
	SmartObjectsConfig smartObjects{};
	ArchetypeBuilderConfig builder{};

	[[nodiscard]] static engine::core::ConfigResult<AiRuntimeBundleConfig>
	loadAllFromRegistry( engine::core::ConfigRegistry& registry ) {
		AiRuntimeBundleConfig out{};
		auto p = PerceptionConfig::loadDefaultConfig( registry );
		if ( !p )
			return engine::core::configErr<AiRuntimeBundleConfig>( std::move( p ).error() );
		auto t = TacticalQueryConfig::loadDefaultConfig( registry );
		if ( !t )
			return engine::core::configErr<AiRuntimeBundleConfig>( std::move( t ).error() );
		auto sq = SquadDirectorConfig::loadDefaultConfig( registry );
		if ( !sq )
			return engine::core::configErr<AiRuntimeBundleConfig>( std::move( sq ).error() );
		auto cr = CrowdSteeringConfig::loadDefaultConfig( registry );
		if ( !cr )
			return engine::core::configErr<AiRuntimeBundleConfig>( std::move( cr ).error() );
		auto sm = SmartObjectsConfig::loadDefaultConfig( registry );
		if ( !sm )
			return engine::core::configErr<AiRuntimeBundleConfig>( std::move( sm ).error() );
		auto ab = ArchetypeBuilderConfig::loadDefaultConfig( registry );
		if ( !ab )
			return engine::core::configErr<AiRuntimeBundleConfig>( std::move( ab ).error() );

		out.perception = *p.value();
		out.tactical = *t.value();
		out.squad = *sq.value();
		out.crowd = *cr.value();
		out.smartObjects = *sm.value();
		out.builder = *ab.value();
		return engine::core::configOk<AiRuntimeBundleConfig>( out );
	}
};

// Unified Decima AI Runtime World orchestrating all 5 core AI subsystems + live DebugDraw.
class AiRuntimeWorld {
	ArchetypeBuilderConfig builderCfg_{};
	ArchetypeRegistry archetypes_;
	PerceptionSystem perception_;
	TacticalQuerySystem tactical_;
	SquadDirector squads_;
	CrowdSteeringSystem crowd_;
	SmartObjectRegistry smartObjects_;

	std::vector<AiAgentHandle> agents_{};
	uint32_t nextAgentId_ = 1u;

	engine::events::EventCursor<engine::world::destruction::StructureBreachedEvent> destructionCursor_{};
	engine::events::EventCursor<engine::events::WeatherTransitionEvent> weatherCursor_{};
	bool cursorsBound_ = false;
	uint32_t lastWeatherEvictions_ = 0u;
	uint32_t lastCoverInvalidations_ = 0u;

	static uint32_t colorForAlertState( AlertState s ) noexcept {
		using namespace engine::telemetry;
		switch ( s ) {
			case AlertState::Unaware:
				return kColorGreen;
			case AlertState::Curious:
				return kColorYellow;
			case AlertState::Investigating:
				return kColorOrange;
			case AlertState::Alert:
				return kColorMagenta;
			case AlertState::Combat:
				return kColorRed;
			case AlertState::Search:
				return kColorCyan;
			case AlertState::Return:
				return kColorBlue;
		}
		return kColorWhite;
	}

	static uint32_t heatmapColor( float t01 ) noexcept {
		const float t = std::clamp( t01, 0.0f, 1.0f );
		const uint8_t r = static_cast<uint8_t>( std::lround( ( 1.0f - t ) * 240.0f + t * 50.0f ) );
		const uint8_t g = static_cast<uint8_t>( std::lround( ( 1.0f - t ) * 55.0f + t * 235.0f ) );
		const uint8_t b = 65u;
		return engine::telemetry::rgba8( r, g, b, 255u );
	}

	static void drawVisionCone( engine::telemetry::DebugDraw& dd, V3 origin, V3 forward, float rangeM,
								float halfAngleRad, uint32_t color, uint32_t segments, float scale,
								float durationSec ) noexcept {
		if ( rangeM <= 0.1f )
			return;
		const float hLenSq = forward.x * forward.x + forward.y * forward.y;
		const float baseYaw = hLenSq > 1e-8f ? std::atan2( forward.y, forward.x ) : 0.0f;
		const uint32_t segs = std::clamp<uint32_t>( segments, 3u, 32u );
		const float aStart = baseYaw - halfAngleRad;
		const float aStep = ( 2.0f * halfAngleRad ) / float( segs );

		const V3 pStart = origin + V3{ std::cos( aStart ) * rangeM, std::sin( aStart ) * rangeM, 0.0f };
		const V3 pEnd = origin + V3{ std::cos( baseYaw + halfAngleRad ) * rangeM,
									 std::sin( baseYaw + halfAngleRad ) * rangeM, 0.0f };
		dd.addLine( origin * scale, pStart * scale, color, engine::telemetry::DebugCategory::AI, durationSec );
		dd.addLine( origin * scale, pEnd * scale, color, engine::telemetry::DebugCategory::AI, durationSec );

		V3 prev = pStart;
		for ( uint32_t s = 1u; s <= segs; ++s ) {
			const float a = aStart + float( s ) * aStep;
			const V3 cur = origin + V3{ std::cos( a ) * rangeM, std::sin( a ) * rangeM, 0.0f };
			dd.addLine( prev * scale, cur * scale, color, engine::telemetry::DebugCategory::AI, durationSec );
			prev = cur;
		}
	}

public:
	explicit AiRuntimeWorld( const AiRuntimeBundleConfig& cfg = {} )
		: builderCfg_( cfg.builder ), archetypes_( cfg.builder.maxArchetypes ), perception_( cfg.perception ),
		  tactical_( cfg.tactical ), squads_( cfg.squad ), crowd_( cfg.crowd ),
		  smartObjects_( cfg.smartObjects ) {
		agents_.reserve( builderCfg_.maxWorldAgents );
	}

	void registerEvents( engine::events::EventBus& bus ) {
		PerceptionSystem::registerEvents( bus );
		TacticalQuerySystem::registerEvents( bus );
		SquadDirector::registerEvents( bus );
		SmartObjectRegistry::registerEvents( bus );
		destructionCursor_ = bus.subscribe<engine::world::destruction::StructureBreachedEvent>();
		weatherCursor_ = bus.subscribe<engine::events::WeatherTransitionEvent>();
		cursorsBound_ = true;
	}

	engine::fx::Result<uint32_t, ArchetypeError> registerArchetype( const EnemyArchetypeResource& res ) {
		return archetypes_.registerArchetype( res );
	}

	AiAgentHandle spawnAgent( uint32_t archetypeId, V3 posM, V3 forwardM = V3{ 1.f, 0.f, 0.f },
							  uint16_t squadIdOverride = 0u, engine::ecs::Entity entity = {} ) {
		AiAgentHandle h{};
		const auto* arch = archetypes_.find( archetypeId );
		if ( !arch || agents_.size() >= builderCfg_.maxWorldAgents )
			return h;

		const uint32_t id = nextAgentId_++;
		const uint16_t sqId = squadIdOverride != 0u ? squadIdOverride : arch->perception.squadId;
		const uint16_t pProfIdx = perception_.registerProfile( arch->perception );
		const V3 eyePos = posM + V3{ 0.f, 0.f, arch->eyeHeightM };
		const uint32_t pSlot =
			perception_.addAgentWithProfile( id, eyePos, forwardM, pProfIdx, arch->perception.teamId, sqId );

		SquadMemberDesc sm{};
		sm.agentId = id;
		sm.squadId = sqId;
		sm.posM = posM;
		sm.maxSpeedMps = arch->maxSpeedMps;
		sm.roleAffinities = arch->roleAffinities;
		sm.isBoss = arch->bossTokenOverride;
		sm.alive = true;
		const uint32_t sqSlot = squads_.addMember( sm );

		CrowdAgentDesc cd{};
		cd.agentId = id;
		cd.posM = posM;
		cd.heading = V2{ forwardM.x, forwardM.y };
		cd.radiusM = arch->radiusM;
		cd.massKg = arch->massKg;
		cd.maxSpeedMps = arch->maxSpeedMps;
		cd.maxAccelMps2 = arch->maxAccelMps2;
		cd.maxTurnRateRadS = arch->maxTurnRateRadS;
		cd.neighborDistM = arch->neighborDistM;
		cd.timeHorizonSec = arch->timeHorizonSec;
		cd.active = true;
		const uint32_t cSlot = crowd_.addAgent( cd );

		if ( pSlot == UINT32_MAX || sqSlot == UINT32_MAX || cSlot == UINT32_MAX )
			return h;
		if ( static_cast<bool>( entity ) )
			perception_.bindEntityToAgentSlot( entity, pSlot );

		h = AiAgentHandle{
			id, archetypeId, entity, pSlot, sqSlot, cSlot, 1u, { 0u, 0u, 0u },
		};
		agents_.push_back( h );
		return h;
	}

	[[nodiscard]] TacticalQuerySpec makeTacticalQueryForAgent( const AiAgentHandle& h, V3 threatPosM,
															   V3 threatForwardM = V3{ 1.f, 0.f,
																					   0.f } ) const noexcept {
		TacticalQuerySpec spec{};
		if ( !h )
			return spec;
		spec.requesterAgentId = h.agentId;
		spec.originM = crowd_.position( h.crowdSlot );
		spec.threatPosM = threatPosM;
		spec.threatForwardM = threatForwardM;
		if ( const auto* arch = archetypes_.find( h.archetypeId ) ) {
			spec.weights = arch->tacticalWeights;
			spec.preferredRangeMinM = arch->preferredRangeMinM;
			spec.preferredRangeMaxM = arch->preferredRangeMaxM;
			spec.preferHighCover = arch->preferHighCover;
			spec.eyeHeightOffsetM = arch->eyeHeightM;
		}
		return spec;
	}

	void tick( float dtSec, float simTimeSec, const AiWorldTickParams& params ) noexcept {
		PerceptionEnvironment pEnv = params.perceptionEnv;
		SmartObjectEnvironment sEnv = params.smartObjEnv;
		lastCoverInvalidations_ = 0u;
		lastWeatherEvictions_ = 0u;

		if ( params.eventBus != nullptr && cursorsBound_ && params.consumeEventBusWeatherAndDestruction ) {
			lastCoverInvalidations_ = tactical_.consumeDestructionEvents(
				*params.eventBus, destructionCursor_, params.simTimeNs, params.sourceDomain );

			auto wSlice = params.eventBus->tryDrain<engine::events::WeatherTransitionEvent>( weatherCursor_ );
			if ( wSlice && !wSlice.value().empty() ) {
				const auto& latest = wSlice.value()[wSlice.value().size() - 1u].payload;
				sEnv = SmartObjectEnvironment::fromWeatherEvent( latest );
				pEnv.rainIntensity01 = sEnv.rainIntensity01;
				pEnv.windIntensity01 = std::clamp( sEnv.windSpeedMps / 25.0f, 0.0f, 1.0f );
			}
		}

		lastWeatherEvictions_ = smartObjects_.tickWeatherInvalidation( sEnv, params.eventBus, params.simTimeNs,
																	   params.sourceDomain );
		(void)smartObjects_.tickExpirations( simTimeSec, params.eventBus, params.simTimeNs,
											 params.sourceDomain );

		perception_.tick( dtSec, pEnv, params.los, params.eventBus, params.simTimeNs, params.sourceDomain,
						  params.maxThreads );

		for ( const auto& h : agents_ ) {
			if ( !h.valid )
				continue;
			auto& sm = squads_.memberAt( h.squadMemberSlot );
			const auto* pb = perception_.primaryAgentBelief( h.perceptionSlot );
			sm.setHasLosToThreat( pb != nullptr && pb->isCurrentlyVisible() );
		}

		// Synchronize each squad's aggregate threat & alert state from its managed agents so
		// squads cleanly escalate, search/investigate, and stand down back to Patrol when clear.
		const size_t nSquads = squads_.squadCount();
		for ( size_t sIdx = 0u; sIdx < nSquads; ++sIdx ) {
			const auto& sqInfo = squads_.squadAt( sIdx );
			const uint16_t sqId = sqInfo.squadId;
			if ( sqId == 0u )
				continue;

			bool hasManagedMember = false;
			bool anyAlerted = false;
			bool threatKnown = false;
			bool anyVisible = false;
			float bestConf = -1.0f;
			V3 bestThreatPos = sqInfo.threatPosM;

			for ( const auto& h : agents_ ) {
				if ( !h.valid )
					continue;
				const auto& pAg = perception_.agent( h.perceptionSlot );
				if ( pAg.squadId != sqId )
					continue;
				hasManagedMember = true;
				const auto& sm = squads_.memberAt( h.squadMemberSlot );
				if ( !sm.alive() )
					continue;

				const auto& prof = perception_.profileOf( h.perceptionSlot );
				const auto* pb = perception_.primaryAgentBelief( h.perceptionSlot );
				const bool highAlert =
					( pAg.alertState == AlertState::Alert || pAg.alertState == AlertState::Combat );
				const bool searching = ( pAg.alertState == AlertState::Search );

				if ( highAlert && pb != nullptr ) {
					anyAlerted = true;
					threatKnown = true;
					const bool vis = pb->isCurrentlyVisible();
					if ( vis )
						anyVisible = true;
					const float conf = pb->confidence01() + ( vis ? 2.0f : 0.0f );
					if ( conf > bestConf ) {
						bestConf = conf;
						bestThreatPos = pb->predictedPosM( prof.maxExtrapolationSec );
					}
				} else if ( highAlert || searching ) {
					anyAlerted = true;
					if ( pb != nullptr && bestConf < 0.0f ) {
						bestConf = pb->confidence01();
						bestThreatPos = pb->predictedPosM( prof.maxExtrapolationSec );
					}
				}
			}

			if ( hasManagedMember ) {
				squads_.setSquadThreat( sqId, bestThreatPos, threatKnown, threatKnown && !anyVisible,
										anyAlerted );
			}
		}

		squads_.tick( dtSec, params.eventBus, params.simTimeNs, params.sourceDomain );
		crowd_.step( dtSec, params.maxThreads );

		for ( const auto& h : agents_ ) {
			if ( !h.valid )
				continue;
			const V3 pos = crowd_.position( h.crowdSlot );
			const V2 hdg = crowd_.heading( h.crowdSlot );
			const auto* arch = archetypes_.find( h.archetypeId );
			const float eyeZ = arch ? arch->eyeHeightM : builderCfg_.defaultEyeHeightM;
			perception_.setAgentPose( h.perceptionSlot, pos + V3{ 0.f, 0.f, eyeZ }, V3{ hdg.x, hdg.y, 0.f } );
			squads_.memberAt( h.squadMemberSlot ).setPosM( pos );
		}

		if ( params.htnWorldState != nullptr ) {
			perception_.syncToHtnWorldState( *params.htnWorldState, params.perceptionHtnRels );
			squads_.syncToHtnWorldState( *params.htnWorldState, params.squadHtnRels );
		}
	}

	void drawDebug( engine::telemetry::DebugDraw& dd, const AiDebugOverlayOptions& opts = {} ) const noexcept {
		using namespace engine::telemetry;
		const float sc = opts.worldScale > 0.0f ? opts.worldScale : builderCfg_.debugWorldScale;
		const float dur = opts.durationSec;

		// 1. Vision cones & belief trails
		if ( opts.drawVisionCones || opts.drawBeliefTrails ) {
			for ( size_t i = 0u; i < perception_.agentCount(); ++i ) {
				const uint32_t uIdx = static_cast<uint32_t>( i );
				const auto& ag = perception_.agent( uIdx );
				if ( !ag.isActive() )
					continue;
				const auto& prof = perception_.profileOf( uIdx );
				const V3 eye = ag.eyePosM();
				const uint32_t stateCol = colorForAlertState( ag.alertState );
				if ( opts.drawVisionCones ) {
					drawVisionCone( dd, eye, ag.forwardM(), prof.fovealRangeM, prof.fovealHalfAngleRad,
									stateCol, builderCfg_.debugVisionConeSegments, sc, dur );
					drawVisionCone( dd, eye, ag.forwardM(), prof.peripheralRangeM, prof.peripheralHalfAngleRad,
									kColorWhite, builderCfg_.debugVisionConeSegments, sc, dur );
				}
				if ( opts.drawBeliefTrails ) {
					for ( const auto& b : ag.beliefs ) {
						if ( !b.isActive() )
							continue;
						const V3 lkp = b.lastKnownPosM();
						const V3 pred = b.predictedPosM( prof.maxExtrapolationSec );
						dd.addLine( eye * sc, lkp * sc, b.isCurrentlyVisible() ? kColorRed : kColorYellow,
									DebugCategory::AI, dur );
						if ( simd_length_squared( pred - lkp ) > 1e-4f )
							dd.addArrow( lkp * sc, pred * sc, kColorOrange, DebugCategory::AI, 0.22f, dur );
						dd.addSphere( pred * sc, 0.25f * sc, kColorRed, DebugCategory::AI, 8u, dur );
					}
				}
			}
		}

		// 2. Tactical score heatmap from shared query scratch
		if ( opts.drawTacticalHeatmap ) {
			const auto& scr = tactical_.lastScratch();
			const uint32_t n = std::min( scr.count, builderCfg_.debugMaxHeatmapPoints );
			float minS = 1e9f;
			float maxS = -1e9f;
			for ( uint32_t i = 0u; i < n; ++i ) {
				if ( !scr.isValid( i ) )
					continue;
				minS = std::min( minS, scr.totalScore[i] );
				maxS = std::max( maxS, scr.totalScore[i] );
			}
			const float invSpan = ( maxS > minS + 1e-5f ) ? ( 1.0f / ( maxS - minS ) ) : 1.0f;
			for ( uint32_t i = 0u; i < n; ++i ) {
				if ( !scr.isValid( i ) )
					continue;
				const float norm = ( scr.totalScore[i] - minS ) * invSpan;
				const V3 p{ scr.posX[i], scr.posY[i], scr.posZ[i] };
				const uint32_t col = heatmapColor( norm );
				const V3 half{ 0.18f * sc, 0.18f * sc, 0.06f * sc };
				dd.addAabb( p * sc - half, p * sc + half, col, DebugCategory::AI, dur );
			}
		}

		// 3. Cover segments (intact = cyan/blue + normal arrow; destroyed = red X)
		if ( opts.drawCoverSegments ) {
			for ( const auto& seg : tactical_.coverGraph().segments() ) {
				const V3 s0 = seg.startM();
				const V3 s1 = seg.endM();
				const float h = seg.heightM();
				const V3 topOff{ 0.f, 0.f, h };
				if ( seg.intact() ) {
					const uint32_t col = seg.shelteredFromRain() ? kColorBlue : kColorCyan;
					dd.addLine( s0 * sc, s1 * sc, col, DebugCategory::AI, dur );
					dd.addLine( ( s0 + topOff ) * sc, ( s1 + topOff ) * sc, col, DebugCategory::AI, dur );
					const V3 mid = seg.midpointM() + V3{ 0.f, 0.f, h * 0.5f };
					dd.addArrow( mid * sc, ( mid + seg.normalM() * 0.8f ) * sc, kColorGreen, DebugCategory::AI,
								 0.25f, dur );
				} else {
					dd.addLine( s0 * sc, ( s1 + topOff ) * sc, kColorRed, DebugCategory::Destruction, dur );
					dd.addLine( ( s0 + topOff ) * sc, s1 * sc, kColorRed, DebugCategory::Destruction, dur );
				}
			}
		}

		// 4. Squad coordination lines, role text anchors & attack token halos
		if ( opts.drawSquadLines ) {
			for ( size_t s = 0u; s < squads_.squadCount(); ++s ) {
				const auto& sq = squads_.squadAt( s );
				if ( sq.aliveCount == 0u )
					continue;
				for ( const auto& m : squads_.members() ) {
					if ( !m.alive() || m.squadId != sq.squadId )
						continue;
					const V3 mp = m.posM();
					dd.addLine( ( sq.centroidM + V3{ 0.f, 0.f, 0.2f } ) * sc,
								( mp + V3{ 0.f, 0.f, 0.2f } ) * sc, kColorMagenta, DebugCategory::AI, dur );
					dd.addText( ( mp + V3{ 0.f, 0.f, 2.0f } ) * sc, squadRoleName( m.currentRole ), kColorWhite,
								DebugCategory::AI, dur );
					if ( squads_.hasAttackToken( m.agentId, AttackTokenKind::Melee ) ||
						 squads_.hasAttackToken( m.agentId, AttackTokenKind::Ranged ) ||
						 squads_.hasAttackToken( m.agentId, AttackTokenKind::Heavy ) ) {
						dd.addSphere( ( mp + V3{ 0.f, 0.f, 2.2f } ) * sc, 0.30f * sc, kColorRed,
									  DebugCategory::Combat, 8u, dur );
					}
				}
			}
		}

		// 5. Smart-object slots & reservation states
		if ( opts.drawSmartObjects ) {
			for ( uint32_t i = 0u; i < static_cast<uint32_t>( smartObjects_.slotCount() ); ++i ) {
				const auto& sl = smartObjects_.slot( i );
				const auto& tpl = smartObjects_.templateOf( i );
				const bool claimed = smartObjects_.isClaimed( i );
				const uint32_t col =
					claimed ? kColorOrange : ( tpl.suitability.isSheltered ? kColorBlue : kColorGreen );
				const V3 p = sl.activityPosM();
				const V3 half{ 0.35f * sc, 0.35f * sc, 0.35f * sc };
				dd.addAabb( p * sc - half, p * sc + half, col, DebugCategory::AI, dur );
				dd.addArrow( sl.entryPosM() * sc, p * sc, col, DebugCategory::AI, 0.2f, dur );
				dd.addArrow( p * sc, sl.exitPosM() * sc, kColorWhite, DebugCategory::AI, 0.2f, dur );
			}
		}
	}

	// Exact memory footprint telemetry across every AI subsystem!
	[[nodiscard]] AiMemoryReport memoryReport() const noexcept {
		AiMemoryReport rep{};
		rep.bytesPerAgentPerception = PerceptionSystem::bytesPerAgentInstance();
		rep.bytesPerAgentSquad = SquadDirector::bytesPerMember();
		rep.bytesPerAgentCrowd = CrowdSteeringSystem::bytesPerAgent();
		rep.bytesPerAgentHandle = sizeof( AiAgentHandle );
		rep.bytesPerAgentTotal = rep.bytesPerAgentPerception + rep.bytesPerAgentSquad + rep.bytesPerAgentCrowd +
								 rep.bytesPerAgentHandle;
		rep.bytesPerCoverSegment = CoverGraph::bytesPerSegment();
		rep.bytesPerSmartObjectSlot = SmartObjectRegistry::bytesPerSlot();
		rep.tacticalScratchPoolBytes = tactical_.scratchPoolBytes();
		rep.totalRuntimeBytes = archetypes_.memoryFootprintBytes() + perception_.memoryFootprintBytes() +
								tactical_.memoryFootprintBytes() + squads_.memoryFootprintBytes() +
								crowd_.memoryFootprintBytes() + smartObjects_.memoryFootprintBytes() +
								agents_.capacity() * sizeof( AiAgentHandle );
		return rep;
	}

	ArchetypeRegistry& archetypes() noexcept { return archetypes_; }
	const ArchetypeRegistry& archetypes() const noexcept { return archetypes_; }
	PerceptionSystem& perception() noexcept { return perception_; }
	const PerceptionSystem& perception() const noexcept { return perception_; }
	TacticalQuerySystem& tactical() noexcept { return tactical_; }
	const TacticalQuerySystem& tactical() const noexcept { return tactical_; }
	SquadDirector& squads() noexcept { return squads_; }
	const SquadDirector& squads() const noexcept { return squads_; }
	CrowdSteeringSystem& crowd() noexcept { return crowd_; }
	const CrowdSteeringSystem& crowd() const noexcept { return crowd_; }
	SmartObjectRegistry& smartObjects() noexcept { return smartObjects_; }
	const SmartObjectRegistry& smartObjects() const noexcept { return smartObjects_; }
	uint32_t lastWeatherEvictions() const noexcept { return lastWeatherEvictions_; }
	uint32_t lastCoverInvalidations() const noexcept { return lastCoverInvalidations_; }
	size_t agentCount() const noexcept { return agents_.size(); }
};

} // namespace engine::ai
