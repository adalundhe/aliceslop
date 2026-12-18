#pragma once

#include "Engine/AI/Character/BeliefAndTheoryOfMind.hpp"
#include "Engine/AI/Character/CombatStyleAndMotorQuirks.hpp"
#include "Engine/AI/Character/DrivesAndSchedules.hpp"
#include "Engine/AI/Character/MicroBehaviorsAndPresence.hpp"
#include "Engine/AI/Character/PersonalityAndEmotion.hpp"
#include "Engine/AI/Character/RelationshipsAndNemesis.hpp"
#include "Engine/AI/HtnRelationRegistry.hpp"
#include "Engine/AI/Senses/HearingSense.hpp"
#include "Engine/AI/Senses/SensoryCommon.hpp"
#include "Engine/AI/Senses/SensoryCortex.hpp"
#include "Engine/AI/Senses/SightSense.hpp"
#include "Engine/AI/Senses/SmellSense.hpp"
#include "Engine/AI/Senses/TasteSense.hpp"
#include "Engine/AI/Senses/TouchSense.hpp"
#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Units.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace engine::api {

// ============================================================================
// Declarative Opt-In Feature Flags for Zero-Cost Character Mind Composition
// Disabled senses & cognitive modules remain nullptr (0 B heap, 0 tick cycles).
// ============================================================================
struct MindFeatures {
	bool enableSight = true;
	bool enableHearing = true;
	bool enableTouch = false;
	bool enableSmell = false;
	bool enableTaste = false;
	bool enableSensoryCortex = true;

	bool enablePersonality = true;
	bool enableBeliefs = false;
	bool enableDrives = false;
	bool enableRelationships = false;
	bool enableCombatStyle = false;
	bool enableMicroPresence = false;

	uint32_t agentReserve = 64u;

	[[nodiscard]] static constexpr MindFeatures zeroCostEmpty() noexcept {
		MindFeatures f{};
		f.enableSight = false;
		f.enableHearing = false;
		f.enableTouch = false;
		f.enableSmell = false;
		f.enableTaste = false;
		f.enableSensoryCortex = false;
		f.enablePersonality = false;
		f.enableBeliefs = false;
		f.enableDrives = false;
		f.enableRelationships = false;
		f.enableCombatStyle = false;
		f.enableMicroPresence = false;
		return f;
	}

	[[nodiscard]] static constexpr MindFeatures minimalSightAndHearing() noexcept { return MindFeatures{}; }

	[[nodiscard]] static constexpr MindFeatures blindSubterranean() noexcept {
		MindFeatures f = zeroCostEmpty();
		f.enableHearing = true;
		f.enableTouch = true;
		f.enableSmell = true;
		f.enableSensoryCortex = true;
		f.enablePersonality = true;
		return f;
	}

	[[nodiscard]] static constexpr MindFeatures fullHumanoid() noexcept {
		MindFeatures f{};
		f.enableSight = true;
		f.enableHearing = true;
		f.enableTouch = true;
		f.enableSmell = true;
		f.enableTaste = true;
		f.enableSensoryCortex = true;
		f.enablePersonality = true;
		f.enableBeliefs = true;
		f.enableDrives = true;
		f.enableRelationships = true;
		f.enableCombatStyle = true;
		f.enableMicroPresence = true;
		return f;
	}

	constexpr MindFeatures& withSight( bool enabled = true ) noexcept {
		enableSight = enabled;
		return *this;
	}
	constexpr MindFeatures& withHearing( bool enabled = true ) noexcept {
		enableHearing = enabled;
		return *this;
	}
	constexpr MindFeatures& withTouch( bool enabled = true ) noexcept {
		enableTouch = enabled;
		return *this;
	}
	constexpr MindFeatures& withSmell( bool enabled = true ) noexcept {
		enableSmell = enabled;
		return *this;
	}
	constexpr MindFeatures& withTaste( bool enabled = true ) noexcept {
		enableTaste = enabled;
		return *this;
	}
	constexpr MindFeatures& withSensoryCortex( bool enabled = true ) noexcept {
		enableSensoryCortex = enabled;
		return *this;
	}
	constexpr MindFeatures& withPersonality( bool enabled = true ) noexcept {
		enablePersonality = enabled;
		return *this;
	}
	constexpr MindFeatures& withBeliefs( bool enabled = true ) noexcept {
		enableBeliefs = enabled;
		return *this;
	}
	constexpr MindFeatures& withDrives( bool enabled = true ) noexcept {
		enableDrives = enabled;
		return *this;
	}
	constexpr MindFeatures& withRelationships( bool enabled = true ) noexcept {
		enableRelationships = enabled;
		return *this;
	}
	constexpr MindFeatures& withCombatStyle( bool enabled = true ) noexcept {
		enableCombatStyle = enabled;
		return *this;
	}
	constexpr MindFeatures& withMicroPresence( bool enabled = true ) noexcept {
		enableMicroPresence = enabled;
		return *this;
	}
	constexpr MindFeatures& withAgentReserve( uint32_t reserveCount ) noexcept {
		agentReserve = reserveCount > 0u ? reserveCount : 1u;
		return *this;
	}
};

struct CharacterMindHandle {
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

	engine::ecs::Entity entity{};
	uint16_t attachedSenseMask = 0u;
	uint32_t personalitySlot = kInvalidSlot;
	uint32_t beliefSlot = kInvalidSlot;
	uint32_t drivesSlot = kInvalidSlot;
	uint32_t relationshipSlot = kInvalidSlot;
	uint32_t combatStyleSlot = kInvalidSlot;
	uint32_t presenceSlot = kInvalidSlot;

	[[nodiscard]] constexpr bool valid() const noexcept { return static_cast<bool>( entity ); }
};

struct MindTickSummary {
	uint32_t sightEvaluated = 0u;
	uint32_t hearingEvaluated = 0u;
	uint32_t touchEvaluated = 0u;
	uint32_t smellEvaluated = 0u;
	uint32_t tasteEvaluated = 0u;
	uint32_t cortexEvaluated = 0u;
	uint32_t activeSensoryObservations = 0u;
	uint32_t personalityStepped = 0u;
	uint32_t beliefsEvaluated = 0u;
	uint32_t drivesStepped = 0u;
	uint32_t combatStylesStepped = 0u;
	uint32_t presenceStepped = 0u;
};

struct MindTickContext {
	engine::ai::senses::SensoryEnvironment sensoryEnv{};
	engine::ai::senses::SensoryLosCallback sightLos{};
	engine::ai::senses::SensoryLosCallback thermalLos{};
	engine::ai::senses::WindFieldCallback smellWind{};
	engine::ai::senses::SensoryLosCallback smellWallLos{};
	engine::ai::character::WeatherContext weather{};
	float gameHoursPerRealSec = 1.0f / 60.0f;
	engine::events::EventBus* eventBus = nullptr;
	engine::events::SimTimeNs simTimeNs = 0u;
	engine::events::DomainId sourceDomain = engine::events::kGlobalDomain;
	uint32_t maxThreads = 1u;
};

// ============================================================================
// CharacterMindComposer: Zero-Cost Opt-In Sensory & Cognitive Composition
// ============================================================================
class CharacterMindComposer {
	MindFeatures features_{};
	bool initialized_ = false;
	float simTimeSec_ = 0.0f;

	// Opt-in sensory systems (nullptr when disabled -> 0 B allocated, 0 cycles!)
	std::unique_ptr<engine::ai::senses::SightSenseSystem> sight_{};
	std::unique_ptr<engine::ai::senses::HearingSenseSystem> hearing_{};
	std::unique_ptr<engine::ai::senses::SomatosensorySystem> touch_{};
	std::unique_ptr<engine::ai::senses::OlfactoryPlumeField> smell_{};
	std::unique_ptr<engine::ai::senses::GustatorySystem> taste_{};
	std::unique_ptr<engine::ai::senses::SensoryCortexSystem> cortex_{};

	// Opt-in cognitive systems (nullptr when disabled -> 0 B allocated, 0 cycles!)
	std::unique_ptr<engine::ai::character::PersonalityEmotionSystem> personality_{};
	std::unique_ptr<engine::ai::character::BeliefAndTheoryOfMindWorld> beliefs_{};
	std::unique_ptr<engine::ai::character::DrivesAndSchedulesSystem> drives_{};
	std::unique_ptr<engine::ai::character::RelationshipsAndNemesisWorld> relationships_{};
	std::unique_ptr<engine::ai::character::CombatStyleSystem> combatStyle_{};
	std::unique_ptr<engine::ai::character::MicroBehaviorsAndPresenceWorld> presence_{};

	// Pre-sized steady-state scratch buffers (allocated ONLY for enabled modules during initialize()!)
	std::vector<engine::ai::character::EmotionModulation> emotionModScratch_{};
	std::vector<engine::ai::character::InvestigationTask> beliefTaskScratch_{};
	std::vector<engine::ai::character::ScheduleDecision> scheduleDecisionScratch_{};
	std::vector<engine::ai::character::CombatDecisionModulation> combatModScratch_{};
	std::vector<engine::ai::character::PresenceBatchInput> presenceInputScratch_{};
	std::vector<engine::ai::character::PresenceBatchOutput> presenceOutputScratch_{};

	template <class VecT> static void ensureScratchCapacity( VecT& vec, size_t needed ) {
		if ( vec.size() < needed ) {
			size_t nextCap = std::max<size_t>( vec.size(), 64u );
			while ( nextCap < needed ) {
				nextCap *= 2u;
			}
			vec.resize( nextCap );
		}
	}

public:
	class AgentBuilder {
		CharacterMindComposer* composer_ = nullptr;
		engine::ecs::Registry* registry_ = nullptr;
		CharacterMindHandle handle_{};
		simd_float3 posM_{ 0.0f, 0.0f, 0.0f };
		simd_float3 fwd_{ 1.0f, 0.0f, 0.0f };
		simd_float3 velMps_{ 0.0f, 0.0f, 0.0f };
		uint16_t teamId_ = 1u;
		bool poseWritten_ = false;

		template <class CompT> void attachOrReplace( const CompT& value ) {
			if ( registry_->has<CompT>( handle_.entity ) ) {
				(void)registry_->replace<CompT>( handle_.entity, value );
			} else {
				(void)registry_->attach<CompT>( handle_.entity, value );
			}
		}

		void ensurePoseAttached() {
			if ( poseWritten_ || registry_ == nullptr || !handle_.valid() ) {
				return;
			}
			const auto pose = engine::ai::senses::SensoryPoseComponent::make( posM_, fwd_, velMps_, teamId_ );
			attachOrReplace( pose );
			poseWritten_ = true;
		}

		[[nodiscard]] float forwardYawRad() const noexcept { return std::atan2( fwd_.y, fwd_.x ); }

	public:
		AgentBuilder( CharacterMindComposer& composer, engine::ecs::Registry& registry,
					  engine::ecs::Entity entity ) noexcept
			: composer_( &composer ), registry_( &registry ) {
			handle_.entity = entity;
		}

		AgentBuilder& at( engine::units::Pos3Meters posM, simd_float3 forward = simd_float3{ 1.0f, 0.0f, 0.0f },
						  engine::units::Vel3Mps velMps = engine::units::Vel3Mps::zero(),
						  uint16_t teamId = 1u ) {
			posM_ = posM.raw();
			fwd_ = forward;
			velMps_ = velMps.raw();
			teamId_ = teamId;
			poseWritten_ = false;
			ensurePoseAttached();
			return *this;
		}

		AgentBuilder&
		withSight( engine::ai::senses::SightProfile profile = engine::ai::senses::SightProfile::humanGuard() ) {
			if ( composer_ != nullptr && composer_->sight_ != nullptr && registry_ != nullptr &&
				 handle_.valid() ) {
				ensurePoseAttached();
				engine::ai::senses::SightSenseComponent comp{};
				comp.profileIdx = composer_->sight_->registerProfile( profile );
				comp.flags = engine::ai::senses::SightSenseComponent::kFlagEnabled;
				attachOrReplace( comp );
				handle_.attachedSenseMask |= engine::ai::senses::kModalityBitSight;
			}
			return *this;
		}

		AgentBuilder& withHearing(
			engine::ai::senses::HearingProfile profile = engine::ai::senses::HearingProfile::humanGuard() ) {
			if ( composer_ != nullptr && composer_->hearing_ != nullptr && registry_ != nullptr &&
				 handle_.valid() ) {
				ensurePoseAttached();
				engine::ai::senses::HearingSenseComponent comp{};
				comp.profileIdx = composer_->hearing_->registerProfile( profile );
				comp.flags = engine::ai::senses::HearingSenseComponent::kFlagEnabled;
				attachOrReplace( comp );
				handle_.attachedSenseMask |= engine::ai::senses::kModalityBitHearing;
			}
			return *this;
		}

		AgentBuilder&
		withTouch( engine::ai::senses::TouchProfile profile = engine::ai::senses::TouchProfile::humanGuard() ) {
			if ( composer_ != nullptr && composer_->touch_ != nullptr && registry_ != nullptr &&
				 handle_.valid() ) {
				ensurePoseAttached();
				engine::ai::senses::TouchSenseComponent comp{};
				comp.profileIdx = composer_->touch_->registerProfile( profile );
				comp.flags = engine::ai::senses::TouchSenseComponent::kFlagEnabled;
				attachOrReplace( comp );
				handle_.attachedSenseMask |= engine::ai::senses::kModalityBitTouchAny;
			}
			return *this;
		}

		AgentBuilder&
		withSmell( engine::ai::senses::SmellProfile profile = engine::ai::senses::SmellProfile::humanGuard() ) {
			if ( composer_ != nullptr && composer_->smell_ != nullptr && registry_ != nullptr &&
				 handle_.valid() ) {
				ensurePoseAttached();
				engine::ai::senses::SmellSenseComponent comp{};
				comp.profileIdx = composer_->smell_->registerProfile( profile );
				comp.flags = engine::ai::senses::SmellSenseComponent::kFlagEnabled;
				attachOrReplace( comp );
				handle_.attachedSenseMask |= engine::ai::senses::kModalityBitSmell;
			}
			return *this;
		}

		AgentBuilder& withTaste(
			engine::ai::senses::TasteProfile profile = engine::ai::senses::TasteProfile::humanStandard() ) {
			if ( composer_ != nullptr && composer_->taste_ != nullptr && registry_ != nullptr &&
				 handle_.valid() ) {
				ensurePoseAttached();
				engine::ai::senses::TasteSenseComponent comp{};
				comp.profileIdx = composer_->taste_->registerProfile( profile );
				comp.flags = engine::ai::senses::TasteSenseComponent::kFlagEnabled;
				attachOrReplace( comp );
				handle_.attachedSenseMask |= engine::ai::senses::kModalityBitTaste;
			}
			return *this;
		}

		AgentBuilder& withSensoryCortex(
			engine::ai::senses::CortexProfile profile = engine::ai::senses::CortexProfile::humanGuard() ) {
			if ( composer_ != nullptr && composer_->cortex_ != nullptr && registry_ != nullptr &&
				 handle_.valid() ) {
				ensurePoseAttached();
				engine::ai::senses::SensoryCortexComponent comp{};
				comp.profileIdx = composer_->cortex_->registerProfile( profile );
				comp.flags = engine::ai::senses::SensoryCortexComponent::kFlagEnabled;
				attachOrReplace( comp );
			}
			return *this;
		}

		AgentBuilder& withPersonality( engine::ai::character::PersonalityArchetype archetype,
									   uint64_t seed = 1u ) {
			if ( composer_ != nullptr && composer_->personality_ != nullptr && handle_.valid() ) {
				handle_.personalitySlot =
					composer_->personality_->addSeededAgent( handle_.entity.index, archetype, seed );
				CharacterMindComposer::ensureScratchCapacity( composer_->emotionModScratch_,
															  composer_->personality_->agentCount() );
			}
			return *this;
		}

		AgentBuilder& withPersonalityProfile( const engine::ai::character::PersonalityProfile& profile ) {
			if ( composer_ != nullptr && composer_->personality_ != nullptr && handle_.valid() ) {
				handle_.personalitySlot = composer_->personality_->addAgent( handle_.entity.index, profile );
				CharacterMindComposer::ensureScratchCapacity( composer_->emotionModScratch_,
															  composer_->personality_->agentCount() );
			}
			return *this;
		}

		AgentBuilder& withBeliefs( float paranoiaBias = 0.25f, float skepticismBias = 0.25f,
								   uint32_t buddyEntityId = 0u ) {
			if ( composer_ != nullptr && composer_->beliefs_ != nullptr && handle_.valid() ) {
				engine::ai::character::BeliefAgentDesc desc{};
				desc.entityId = handle_.entity.index;
				desc.buddyEntityId = buddyEntityId;
				desc.posCm = engine::units::Pos3Meters( posM_ ).toCm().raw();
				desc.forwardYawRad = forwardYawRad();
				desc.paranoiaBias = paranoiaBias;
				desc.skepticismBias = skepticismBias;
				desc.lastBuddyCheckInSec = composer_->simTimeSec_;
				handle_.beliefSlot = composer_->beliefs_->registerNpc( desc );
				CharacterMindComposer::ensureScratchCapacity( composer_->beliefTaskScratch_,
															  composer_->beliefs_->npcCount() );
			}
			return *this;
		}

		AgentBuilder& withDrives( uint32_t scheduleId, float startHour = 8.0f,
								  const engine::ai::character::HomeostaticDrives& initialDrives = {},
								  uint16_t driveProfileId = 0u, uint32_t seed = 0u ) {
			if ( composer_ != nullptr && composer_->drives_ != nullptr && handle_.valid() ) {
				handle_.drivesSlot = composer_->drives_->addNpc( handle_.entity.index, scheduleId, startHour,
																 initialDrives, driveProfileId, seed );
				CharacterMindComposer::ensureScratchCapacity( composer_->scheduleDecisionScratch_,
															  composer_->drives_->npcCount() );
			}
			return *this;
		}

		AgentBuilder& withRelationships( uint16_t squadId = 0u,
										 uint8_t commandRank = engine::ai::character::command_rank::kTrooper,
										 float discipline01 = 0.6f, float bravery01 = 0.55f,
										 float loyalty01 = 0.6f ) {
			if ( composer_ != nullptr && composer_->relationships_ != nullptr && handle_.valid() ) {
				engine::ai::character::SocialAgentDesc desc{};
				desc.entityId = handle_.entity.index;
				desc.squadId = squadId;
				desc.commandRank = commandRank;
				desc.discipline01 = discipline01;
				desc.bravery01 = bravery01;
				desc.loyalty01 = loyalty01;
				handle_.relationshipSlot = composer_->relationships_->registerNpc( desc );
			}
			return *this;
		}

		AgentBuilder& withCombatStyle( engine::ai::character::CombatStyleArchetype archetype,
									   uint64_t seed = 1u ) {
			if ( composer_ != nullptr && composer_->combatStyle_ != nullptr && handle_.valid() ) {
				handle_.combatStyleSlot =
					composer_->combatStyle_->addSeededFighter( handle_.entity.index, archetype, seed );
				CharacterMindComposer::ensureScratchCapacity( composer_->combatModScratch_,
															  composer_->combatStyle_->fighterCount() );
			}
			return *this;
		}

		AgentBuilder& withPresence() {
			if ( composer_ != nullptr && composer_->presence_ != nullptr && handle_.valid() ) {
				handle_.presenceSlot = composer_->presence_->registerNpc( handle_.entity.index );
				const size_t cnt = composer_->presence_->npcCount();
				CharacterMindComposer::ensureScratchCapacity( composer_->presenceInputScratch_, cnt );
				CharacterMindComposer::ensureScratchCapacity( composer_->presenceOutputScratch_, cnt );
			}
			return *this;
		}

		[[nodiscard]] CharacterMindHandle finish() noexcept { return handle_; }
	};

	CharacterMindComposer() = default;

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( engine::core::ConfigRegistry& registry,
															 const MindFeatures& features = {} ) {
		features_ = features;
		features_.agentReserve = std::max<uint32_t>( 1u, features_.agentReserve );
		simTimeSec_ = 0.0f;
		initialized_ = false;

		sight_.reset();
		hearing_.reset();
		touch_.reset();
		smell_.reset();
		taste_.reset();
		cortex_.reset();
		personality_.reset();
		beliefs_.reset();
		drives_.reset();
		relationships_.reset();
		combatStyle_.reset();
		presence_.reset();

		emotionModScratch_.clear();
		beliefTaskScratch_.clear();
		scheduleDecisionScratch_.clear();
		combatModScratch_.clear();
		presenceInputScratch_.clear();
		presenceOutputScratch_.clear();

		// Load ONLY configs for enabled modules (zero overhead for disabled senses/cognition!).
		if ( features_.enableSight ) {
			auto cfg = engine::core::loadConfig<engine::ai::senses::SightSenseConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Sight",
														  std::move( cfg ).error() );
			}
			sight_ = std::make_unique<engine::ai::senses::SightSenseSystem>( cfg.value() );
		}
		if ( features_.enableHearing ) {
			auto cfg = engine::core::loadConfig<engine::ai::senses::HearingSenseConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Hearing",
														  std::move( cfg ).error() );
			}
			hearing_ = std::make_unique<engine::ai::senses::HearingSenseSystem>( cfg.value() );
		}
		if ( features_.enableTouch ) {
			auto cfg = engine::core::loadConfig<engine::ai::senses::TouchSenseConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Touch",
														  std::move( cfg ).error() );
			}
			touch_ = std::make_unique<engine::ai::senses::SomatosensorySystem>( cfg.value() );
		}
		if ( features_.enableSmell ) {
			auto cfg = engine::core::loadConfig<engine::ai::senses::SmellSenseConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Smell",
														  std::move( cfg ).error() );
			}
			smell_ = std::make_unique<engine::ai::senses::OlfactoryPlumeField>( cfg.value() );
		}
		if ( features_.enableTaste ) {
			auto cfg = engine::core::loadConfig<engine::ai::senses::TasteSenseConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Taste",
														  std::move( cfg ).error() );
			}
			taste_ = std::make_unique<engine::ai::senses::GustatorySystem>( cfg.value() );
		}
		if ( features_.enableSensoryCortex ) {
			auto cfg = engine::core::loadConfig<engine::ai::senses::SensoryCortexConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.SensoryCortex",
														  std::move( cfg ).error() );
			}
			cortex_ = std::make_unique<engine::ai::senses::SensoryCortexSystem>( cfg.value() );
		}

		const size_t scratchCap = size_t( features_.agentReserve );
		if ( features_.enablePersonality ) {
			auto cfg = engine::core::loadConfig<engine::ai::character::PersonalityAndEmotionConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Personality",
														  std::move( cfg ).error() );
			}
			personality_ = std::make_unique<engine::ai::character::PersonalityEmotionSystem>( cfg.value() );
			emotionModScratch_.resize( scratchCap );
		}
		if ( features_.enableBeliefs ) {
			auto cfg = engine::core::loadConfig<engine::ai::character::BeliefAndTheoryOfMindConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Beliefs",
														  std::move( cfg ).error() );
			}
			beliefs_ = std::make_unique<engine::ai::character::BeliefAndTheoryOfMindWorld>( cfg.value() );
			beliefTaskScratch_.resize( scratchCap );
		}
		if ( features_.enableDrives ) {
			auto cfg = engine::core::loadConfig<engine::ai::character::DrivesAndSchedulesConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Drives",
														  std::move( cfg ).error() );
			}
			drives_ = std::make_unique<engine::ai::character::DrivesAndSchedulesSystem>( cfg.value() );
			scheduleDecisionScratch_.resize( scratchCap );
		}
		if ( features_.enableRelationships ) {
			auto cfg =
				engine::core::loadConfig<engine::ai::character::RelationshipsAndNemesisConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.Relationships",
														  std::move( cfg ).error() );
			}
			relationships_ =
				std::make_unique<engine::ai::character::RelationshipsAndNemesisWorld>( cfg.value() );
		}
		if ( features_.enableCombatStyle ) {
			auto cfg =
				engine::core::loadConfig<engine::ai::character::CombatStyleAndMotorQuirksConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.CombatStyle",
														  std::move( cfg ).error() );
			}
			combatStyle_ = std::make_unique<engine::ai::character::CombatStyleSystem>( cfg.value() );
			combatModScratch_.resize( scratchCap );
		}
		if ( features_.enableMicroPresence ) {
			auto cfg =
				engine::core::loadConfig<engine::ai::character::MicroBehaviorsAndPresenceConfig>( registry );
			if ( !cfg ) {
				return studioConfigErr<engine::fx::Unit>( "CharacterMindComposer.MicroPresence",
														  std::move( cfg ).error() );
			}
			presence_ = std::make_unique<engine::ai::character::MicroBehaviorsAndPresenceWorld>( cfg.value() );
			presenceInputScratch_.resize( scratchCap );
			presenceOutputScratch_.resize( scratchCap );
		}

		initialized_ = true;
		return studioOk<engine::fx::Unit>( engine::fx::Unit{} );
	}

	[[nodiscard]] StudioResult<engine::fx::Unit> initialize( CoreStudio& core,
															 const MindFeatures& features = {} ) {
		return initialize( core.configs(), features );
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] const MindFeatures& features() const noexcept { return features_; }

	[[nodiscard]] AgentBuilder composeAgent( engine::ecs::Registry& registry,
											 engine::ecs::Entity entity ) noexcept {
		return AgentBuilder( *this, registry, entity );
	}

	// Zero-allocation steady-state tick stepping ONLY enabled senses & cognitive modules.
	[[nodiscard]] MindTickSummary tick( engine::ecs::Registry& registry, engine::units::Seconds dt,
										const MindTickContext& ctx = {} ) noexcept {
		MindTickSummary summary{};
		const float dtSec = dt.raw();
		if ( !initialized_ || dtSec <= 0.0f ) {
			return summary;
		}
		simTimeSec_ += dtSec;

		engine::ai::senses::SensoryEnvironment env = ctx.sensoryEnv;
		if ( env.simTimeSec <= 0.0f ) {
			env.simTimeSec = simTimeSec_;
		}

		if ( cortex_ != nullptr ) {
			cortex_->clearStagedObservations();
		}

		if ( sight_ != nullptr ) {
			sight_->tick( registry, dtSec, env, ctx.sightLos, ctx.eventBus, ctx.simTimeNs, ctx.sourceDomain,
						  ctx.maxThreads );
			summary.sightEvaluated = static_cast<uint32_t>( sight_->lastEvaluatedCount() );
			const auto obs = sight_->observations();
			summary.activeSensoryObservations += static_cast<uint32_t>( obs.size() );
			if ( cortex_ != nullptr ) {
				cortex_->submitObservations( obs );
			}
		}

		if ( hearing_ != nullptr ) {
			hearing_->tick( registry, dtSec, env, ctx.eventBus, ctx.simTimeNs, ctx.sourceDomain,
							ctx.maxThreads );
			summary.hearingEvaluated = static_cast<uint32_t>( hearing_->lastEvaluatedCount() );
			const auto obs = hearing_->observations();
			summary.activeSensoryObservations += static_cast<uint32_t>( obs.size() );
			if ( cortex_ != nullptr ) {
				cortex_->submitObservations( obs );
			}
		}

		if ( touch_ != nullptr ) {
			touch_->tick( registry, dtSec, env, ctx.thermalLos, ctx.eventBus, ctx.simTimeNs, ctx.sourceDomain,
						  ctx.maxThreads );
			summary.touchEvaluated = static_cast<uint32_t>( touch_->lastEvaluatedCount() );
			const auto obs = touch_->observations();
			summary.activeSensoryObservations += static_cast<uint32_t>( obs.size() );
			if ( cortex_ != nullptr ) {
				cortex_->submitObservations( obs );
			}
		}

		if ( smell_ != nullptr ) {
			smell_->tick( registry, dtSec, env, ctx.smellWind, ctx.smellWallLos, ctx.eventBus, ctx.simTimeNs,
						  ctx.sourceDomain, ctx.maxThreads );
			summary.smellEvaluated = static_cast<uint32_t>( smell_->lastEvaluatedCount() );
			const auto obs = smell_->observations();
			summary.activeSensoryObservations += static_cast<uint32_t>( obs.size() );
			if ( cortex_ != nullptr ) {
				cortex_->submitObservations( obs );
			}
		}

		if ( taste_ != nullptr ) {
			taste_->tick( registry, dtSec, env, ctx.eventBus, ctx.simTimeNs, ctx.sourceDomain, ctx.maxThreads );
			summary.tasteEvaluated = static_cast<uint32_t>( taste_->lastEvaluatedCount() );
			const auto obs = taste_->observations();
			summary.activeSensoryObservations += static_cast<uint32_t>( obs.size() );
			if ( cortex_ != nullptr ) {
				cortex_->submitObservations( obs );
			}
		}

		if ( cortex_ != nullptr ) {
			cortex_->tick( registry, dtSec, env.simTimeSec, ctx.eventBus, ctx.simTimeNs, ctx.sourceDomain,
						   ctx.maxThreads );
			summary.cortexEvaluated = static_cast<uint32_t>( cortex_->lastEvaluatedCount() );
		}

		if ( personality_ != nullptr ) {
			const size_t n = personality_->agentCount();
			if ( n > 0u ) {
				const auto outSpan =
					emotionModScratch_.size() >= n
						? std::span<engine::ai::character::EmotionModulation>( emotionModScratch_.data(), n )
						: std::span<engine::ai::character::EmotionModulation>{};
				personality_->stepBatchParallel( dtSec, outSpan, nullptr, ctx.maxThreads );
				summary.personalityStepped = static_cast<uint32_t>( n );
			}
		}

		if ( beliefs_ != nullptr ) {
			const size_t n = beliefs_->npcCount();
			if ( n > 0u ) {
				const auto outSpan =
					beliefTaskScratch_.size() >= n
						? std::span<engine::ai::character::InvestigationTask>( beliefTaskScratch_.data(), n )
						: std::span<engine::ai::character::InvestigationTask>{};
				beliefs_->evaluateBatch( env.simTimeSec, dtSec, {}, outSpan, {}, ctx.maxThreads );
				summary.beliefsEvaluated = static_cast<uint32_t>( n );
			}
		}

		if ( drives_ != nullptr ) {
			const size_t n = drives_->npcCount();
			if ( n > 0u ) {
				const auto outSpan = scheduleDecisionScratch_.size() >= n
										 ? std::span<engine::ai::character::ScheduleDecision>(
											   scheduleDecisionScratch_.data(), n )
										 : std::span<engine::ai::character::ScheduleDecision>{};
				drives_->stepBatchParallel( dtSec, ctx.gameHoursPerRealSec, ctx.weather, {}, outSpan, nullptr,
											ctx.maxThreads );
				summary.drivesStepped = static_cast<uint32_t>( n );
			}
		}

		if ( combatStyle_ != nullptr ) {
			const size_t n = combatStyle_->fighterCount();
			if ( n > 0u ) {
				const auto outSpan = combatModScratch_.size() >= n
										 ? std::span<engine::ai::character::CombatDecisionModulation>(
											   combatModScratch_.data(), n )
										 : std::span<engine::ai::character::CombatDecisionModulation>{};
				combatStyle_->stepBatchParallel( dtSec, {}, outSpan, nullptr, ctx.maxThreads );
				summary.combatStylesStepped = static_cast<uint32_t>( n );
			}
		}

		if ( presence_ != nullptr ) {
			const size_t n = presence_->npcCount();
			if ( n > 0u && presenceInputScratch_.size() >= n && presenceOutputScratch_.size() >= n ) {
				presence_->stepBatch(
					std::span<const engine::ai::character::PresenceBatchInput>( presenceInputScratch_.data(),
																				n ),
					std::span<engine::ai::character::PresenceBatchOutput>( presenceOutputScratch_.data(), n ),
					dtSec, ctx.maxThreads );
				summary.presenceStepped = static_cast<uint32_t>( n );
			}
		}

		return summary;
	}

	template <class WorldStateT>
	void syncCortexToHtn( const engine::ecs::Registry& registry, WorldStateT& ws,
						  const engine::ai::senses::CortexHtnRelations& rels =
							  engine::ai::defaultCortexHtnRelationsFor<WorldStateT>() ) const noexcept {
		if ( cortex_ == nullptr ) {
			return;
		}
		engine::ai::syncCortexToWorldState( registry, ws, rels, cortex_.get(), taste_.get() );
	}

	// ---- Pre-Allocated Scratch Output Inspection (Zero Copies) ----
	[[nodiscard]] std::span<const engine::ai::character::EmotionModulation>
	lastEmotionModulations() const noexcept {
		if ( personality_ == nullptr ) {
			return {};
		}
		const size_t n = personality_->agentCount();
		if ( n > emotionModScratch_.size() ) {
			return {};
		}
		return std::span<const engine::ai::character::EmotionModulation>( emotionModScratch_.data(), n );
	}
	[[nodiscard]] std::span<const engine::ai::character::InvestigationTask> lastBeliefTasks() const noexcept {
		if ( beliefs_ == nullptr ) {
			return {};
		}
		const size_t n = beliefs_->npcCount();
		if ( n > beliefTaskScratch_.size() ) {
			return {};
		}
		return std::span<const engine::ai::character::InvestigationTask>( beliefTaskScratch_.data(), n );
	}
	[[nodiscard]] std::span<const engine::ai::character::ScheduleDecision>
	lastScheduleDecisions() const noexcept {
		if ( drives_ == nullptr ) {
			return {};
		}
		const size_t n = drives_->npcCount();
		if ( n > scheduleDecisionScratch_.size() ) {
			return {};
		}
		return std::span<const engine::ai::character::ScheduleDecision>( scheduleDecisionScratch_.data(), n );
	}
	[[nodiscard]] std::span<const engine::ai::character::CombatDecisionModulation>
	lastCombatModulations() const noexcept {
		if ( combatStyle_ == nullptr ) {
			return {};
		}
		const size_t n = combatStyle_->fighterCount();
		if ( n > combatModScratch_.size() ) {
			return {};
		}
		return std::span<const engine::ai::character::CombatDecisionModulation>( combatModScratch_.data(), n );
	}
	[[nodiscard]] std::span<engine::ai::character::PresenceBatchInput> presenceInputs() noexcept {
		const size_t n =
			presence_ != nullptr ? std::min( presence_->npcCount(), presenceInputScratch_.size() ) : 0u;
		return std::span<engine::ai::character::PresenceBatchInput>( presenceInputScratch_.data(), n );
	}
	[[nodiscard]] std::span<const engine::ai::character::PresenceBatchOutput>
	lastPresenceOutputs() const noexcept {
		const size_t n =
			presence_ != nullptr ? std::min( presence_->npcCount(), presenceOutputScratch_.size() ) : 0u;
		return std::span<const engine::ai::character::PresenceBatchOutput>( presenceOutputScratch_.data(), n );
	}

	// ---- Direct Raw Escape Hatches (nullptr when disabled) ----
	[[nodiscard]] engine::ai::senses::SightSenseSystem* sight() noexcept { return sight_.get(); }
	[[nodiscard]] const engine::ai::senses::SightSenseSystem* sight() const noexcept { return sight_.get(); }
	[[nodiscard]] engine::ai::senses::HearingSenseSystem* hearing() noexcept { return hearing_.get(); }
	[[nodiscard]] const engine::ai::senses::HearingSenseSystem* hearing() const noexcept {
		return hearing_.get();
	}
	[[nodiscard]] engine::ai::senses::SomatosensorySystem* touch() noexcept { return touch_.get(); }
	[[nodiscard]] const engine::ai::senses::SomatosensorySystem* touch() const noexcept { return touch_.get(); }
	[[nodiscard]] engine::ai::senses::OlfactoryPlumeField* smell() noexcept { return smell_.get(); }
	[[nodiscard]] const engine::ai::senses::OlfactoryPlumeField* smell() const noexcept { return smell_.get(); }
	[[nodiscard]] engine::ai::senses::GustatorySystem* taste() noexcept { return taste_.get(); }
	[[nodiscard]] const engine::ai::senses::GustatorySystem* taste() const noexcept { return taste_.get(); }
	[[nodiscard]] engine::ai::senses::SensoryCortexSystem* cortex() noexcept { return cortex_.get(); }
	[[nodiscard]] const engine::ai::senses::SensoryCortexSystem* cortex() const noexcept {
		return cortex_.get();
	}

	[[nodiscard]] engine::ai::character::PersonalityEmotionSystem* personality() noexcept {
		return personality_.get();
	}
	[[nodiscard]] const engine::ai::character::PersonalityEmotionSystem* personality() const noexcept {
		return personality_.get();
	}
	[[nodiscard]] engine::ai::character::BeliefAndTheoryOfMindWorld* beliefs() noexcept {
		return beliefs_.get();
	}
	[[nodiscard]] const engine::ai::character::BeliefAndTheoryOfMindWorld* beliefs() const noexcept {
		return beliefs_.get();
	}
	[[nodiscard]] engine::ai::character::DrivesAndSchedulesSystem* drives() noexcept { return drives_.get(); }
	[[nodiscard]] const engine::ai::character::DrivesAndSchedulesSystem* drives() const noexcept {
		return drives_.get();
	}
	[[nodiscard]] engine::ai::character::RelationshipsAndNemesisWorld* relationships() noexcept {
		return relationships_.get();
	}
	[[nodiscard]] const engine::ai::character::RelationshipsAndNemesisWorld* relationships() const noexcept {
		return relationships_.get();
	}
	[[nodiscard]] engine::ai::character::CombatStyleSystem* combatStyle() noexcept {
		return combatStyle_.get();
	}
	[[nodiscard]] const engine::ai::character::CombatStyleSystem* combatStyle() const noexcept {
		return combatStyle_.get();
	}
	[[nodiscard]] engine::ai::character::MicroBehaviorsAndPresenceWorld* presence() noexcept {
		return presence_.get();
	}
	[[nodiscard]] const engine::ai::character::MicroBehaviorsAndPresenceWorld* presence() const noexcept {
		return presence_.get();
	}
};

} // namespace engine::api
