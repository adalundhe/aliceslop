#pragma once

#include "Engine/AI/HTN/WorldState.hpp"
#include "Engine/AI/Senses/HearingSense.hpp"
#include "Engine/AI/Senses/SensoryCommon.hpp"
#include "Engine/AI/Senses/SightSense.hpp"
#include "Engine/AI/Senses/SmellSense.hpp"
#include "Engine/AI/Senses/TasteSense.hpp"
#include "Engine/AI/Senses/TouchSense.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>
#include <vector>

namespace engine::ai::senses {

// ============================================================================
// Optional Composable SensoryCortex (Bayesian Cross-Modal Fusion & Attention)
//
// - Strictly opt-in: entities using a standalone sense (e.g., an acoustic
//   tripwire with ONLY HearingSenseComponent) pay 0 B and 0 CPU cycles!
// - Fuses incoming SensoryObservations from ONLY whichever senses are attached
//   on an entity (Sight, Hearing, Smell, Touch, Taste):
//     * Bayesian log-odds evidence accumulation with cross-modal corroboration
//       synergy when >= 2 distinct modalities confirm the same cue/region.
//     * Inverse-variance Gaussian spatial fusion shrinking uncertaintyRadiusM.
//     * Attentional salience routing: Hearing/Touch cues steer Sight focusBias
//       ONLY if SightSenseComponent is attached.
//     * Emergent cross-modal synthesis:
//         - Smell(Smoke) + TouchThermal(RadiantHeat) => high-confidence
//           FireNearby in total pitch darkness!
//         - Flashbang(Sight overload) + Thunderclap(Hearing overload) =>
//           supra-additive temporary SensoryOverload degradation!
//         - Back-of-neck brush / behind blade air-wake => AmbushBehind!
// - Direct bridge to htn::WorldState + EventBus (CortexFusedCueEvent) + fx::Effect.
// - 18-core AllCoreTeam deterministic parallel fusion, 0 steady-state allocs,
//   bitwise 1T == 18T determinism.
// ============================================================================

struct SensoryCortexConfig {
	uint32_t maxEntities = 512u;
	uint32_t maxIncomingObservations = 4096u;
	float beliefDecayRatePerSec = 0.25f;
	float fusionClusterRadiusM = 6.0f;
	float crossModalSynergyLogOdds = 1.35f;
	float sightBayesWeight = 1.25f;
	float hearingBayesWeight = 0.95f;
	float smellBayesWeight = 0.85f;
	float touchBayesWeight = 1.15f;
	float tasteBayesWeight = 1.10f;
	float attentionDecayPerSec = 0.45f;
	float sightFocusRoutingGain = 0.90f;
	float overloadCoincidenceWindowSec = 0.65f;
	float overloadRecoveryPerSec = 0.35f;
	float overloadConfidencePenalty = 0.65f;
	float fireFusionMaxDistanceM = 12.0f;
	uint32_t parallelMinEntities = 32u;
	uint32_t maxFusedBeliefsPerEntity = 4u;
	uint32_t maxObsPerEntityPerTick = 8u;

	[[nodiscard]] static engine::core::ConfigResult<SensoryCortexConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SensoryCortexConfig cfg{};
		cfg.maxEntities = r.requireUint( "max_entities", 1u, 1048576u );
		cfg.maxIncomingObservations = r.requireUint( "max_incoming_observations", 16u, 1048576u );
		cfg.beliefDecayRatePerSec = r.requireFloat( "belief_decay_rate_per_sec", 0.001f, 10.0f );
		cfg.fusionClusterRadiusM = r.requireFloat( "fusion_cluster_radius_m", 0.25f, 100.0f );
		cfg.crossModalSynergyLogOdds = r.requireFloat( "cross_modal_synergy_log_odds", 0.0f, 10.0f );
		cfg.sightBayesWeight = r.requireFloat( "sight_bayes_weight", 0.05f, 5.0f );
		cfg.hearingBayesWeight = r.requireFloat( "hearing_bayes_weight", 0.05f, 5.0f );
		cfg.smellBayesWeight = r.requireFloat( "smell_bayes_weight", 0.05f, 5.0f );
		cfg.touchBayesWeight = r.requireFloat( "touch_bayes_weight", 0.05f, 5.0f );
		cfg.tasteBayesWeight = r.requireFloat( "taste_bayes_weight", 0.05f, 5.0f );
		cfg.attentionDecayPerSec = r.requireFloat( "attention_decay_per_sec", 0.01f, 10.0f );
		cfg.sightFocusRoutingGain = r.requireFloat( "sight_focus_routing_gain", 0.0f, 2.0f );
		cfg.overloadCoincidenceWindowSec = r.requireFloat( "overload_coincidence_window_sec", 0.05f, 10.0f );
		cfg.overloadRecoveryPerSec = r.requireFloat( "overload_recovery_per_sec", 0.01f, 10.0f );
		cfg.overloadConfidencePenalty = r.requireFloat( "overload_confidence_penalty", 0.0f, 0.95f );
		cfg.fireFusionMaxDistanceM = r.requireFloat( "fire_fusion_max_distance_m", 0.5f, 100.0f );
		cfg.parallelMinEntities = r.requireUint( "parallel_min_entities", 1u, 65536u );
		if ( obj.contains( "max_fused_beliefs_per_entity" ) )
			cfg.maxFusedBeliefsPerEntity = r.requireUint( "max_fused_beliefs_per_entity", 1u, 64u );
		if ( obj.contains( "max_obs_per_entity_per_tick" ) )
			cfg.maxObsPerEntityPerTick = r.requireUint( "max_obs_per_entity_per_tick", 1u, 256u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<SensoryCortexConfig>( std::move( st ).error() );
		return engine::core::configOk<SensoryCortexConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SensoryCortexConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SensoryCortexConfig>( "AI/Senses/SensoryCortex" );
	}
};

// Shared immutable species cognitive-fusion Resource (deduplicated once per species).
struct CortexProfile {
	float beliefDecayScale = 1.0f;
	float crossModalSynergyScale = 1.0f;
	float overloadResistance = 1.0f;
	float attentionResponsiveness = 1.0f;
	float threatSalienceBoost = 1.35f;

	static constexpr CortexProfile humanGuard() noexcept { return CortexProfile{}; }

	static constexpr CortexProfile blindSubterranean() noexcept {
		CortexProfile p{};
		p.crossModalSynergyScale = 1.25f;
		p.overloadResistance = 0.85f;
		p.attentionResponsiveness = 1.30f;
		return p;
	}

	static constexpr CortexProfile foragingRodent() noexcept {
		CortexProfile p{};
		p.beliefDecayScale = 1.35f;
		p.attentionResponsiveness = 1.40f;
		p.threatSalienceBoost = 1.65f;
		return p;
	}
};

// Compact 40-byte Bayesian fused belief record (4 beliefs = 160 B).
struct FusedBelief {
	static constexpr uint8_t kFlagActive = 1u << 0u;
	static constexpr uint8_t kFlagThreat = 1u << 1u;
	static constexpr uint8_t kFlagEmergent = 1u << 2u;

	Entity sourceEntity{};			   //  8 B
	float posM[3]{ 0.0f, 0.0f, 0.0f }; // 12 B
	float uncertaintyRadiusM = 10.0f;  //  4 B
	float logOdds = 0.0f;			   //  4 B
	float lastUpdateSec = -1.0f;	   //  4 B
	uint16_t modalityMask = 0u;		   //  2 B
	uint16_t semanticTag = 0u;		   //  2 B
	uint16_t salienceQ16 = 0u;		   //  2 B
	uint8_t flags = 0u;				   //  1 B
	uint8_t pad = 0u;				   //  1 B

	[[nodiscard]] bool isActive() const noexcept { return ( flags & kFlagActive ) != 0u; }
	[[nodiscard]] bool isThreat() const noexcept { return ( flags & kFlagThreat ) != 0u; }
	[[nodiscard]] bool isEmergent() const noexcept { return ( flags & kFlagEmergent ) != 0u; }
	[[nodiscard]] uint32_t distinctModalities() const noexcept {
		return static_cast<uint32_t>( std::popcount( modalityMask ) );
	}
	[[nodiscard]] float confidence01() const noexcept {
		if ( !isActive() )
			return 0.0f;
		return 1.0f / ( 1.0f + std::exp( -std::clamp( logOdds, -12.0f, 12.0f ) ) );
	}
	[[nodiscard]] float salience01() const noexcept {
		return static_cast<float>( salienceQ16 ) * ( 1.0f / 65535.0f );
	}
	[[nodiscard]] V3 positionM() const noexcept { return V3{ posM[0], posM[1], posM[2] }; }
	[[nodiscard]] SensoryTag tag() const noexcept { return static_cast<SensoryTag>( semanticTag ); }

	void setPos( V3 p ) noexcept {
		posM[0] = p.x;
		posM[1] = p.y;
		posM[2] = p.z;
	}
	void setSalience01( float s ) noexcept {
		salienceQ16 = static_cast<uint16_t>( std::lround( detail::clamp01( s ) * 65535.0f ) );
	}
};
static_assert( sizeof( FusedBelief ) == 40u );
static_assert( std::is_trivially_copyable_v<FusedBelief> );

// Compact 212-byte optional SensoryCortex component (0 B paid when unattached!).
struct SensoryCortexComponent {
	using Traits = engine::ecs::TraitsList<SensoryReceiverTrait, SensoryCortexTrait>;
	using Handles = engine::ecs::Messages<QuerySensoryStatusMsg>;

	static constexpr size_t kMaxFusedBeliefs = 4u;
	static constexpr uint8_t kFlagEnabled = 1u << 0u;
	static constexpr uint8_t kFlagOverloaded = 1u << 1u;
	static constexpr uint8_t kFlagEmergentActive = 1u << 2u;
	static constexpr uint8_t kFlagAttentionRouted = 1u << 3u;

	uint16_t profileIdx = 0u;							 //   2 B
	uint16_t activeModalityMask = 0u;					 //   2 B
	float attentionDir[3]{ 1.0f, 0.0f, 0.0f };			 //  12 B
	float attentionSalience01 = 0.0f;					 //   4 B
	float overloadLevel01 = 0.0f;						 //   4 B
	float lastFlashTimeSec = -100.0f;					 //   4 B
	float lastBlastTimeSec = -100.0f;					 //   4 B
	uint16_t emergentHypothesisTag = 0u;				 //   2 B
	uint16_t emergentConfidenceQ16 = 0u;				 //   2 B
	float emergentPos[3]{ 0.0f, 0.0f, 0.0f };			 //  12 B
	uint8_t flags = kFlagEnabled;						 //   1 B
	uint8_t beliefCount = 0u;							 //   1 B
	uint16_t pad = 0u;									 //   2 B
	std::array<FusedBelief, kMaxFusedBeliefs> beliefs{}; // 160 B

	[[nodiscard]] bool isEnabled() const noexcept { return ( flags & kFlagEnabled ) != 0u; }
	[[nodiscard]] bool isOverloaded() const noexcept { return ( flags & kFlagOverloaded ) != 0u; }
	[[nodiscard]] bool hasEmergentHypothesis() const noexcept { return ( flags & kFlagEmergentActive ) != 0u; }
	[[nodiscard]] SensoryTag emergentTag() const noexcept {
		return static_cast<SensoryTag>( emergentHypothesisTag );
	}
	[[nodiscard]] float emergentConfidence01() const noexcept {
		return static_cast<float>( emergentConfidenceQ16 ) * ( 1.0f / 65535.0f );
	}
	[[nodiscard]] V3 attentionDirection() const noexcept {
		return V3{ attentionDir[0], attentionDir[1], attentionDir[2] };
	}
	[[nodiscard]] V3 emergentPosM() const noexcept {
		return V3{ emergentPos[0], emergentPos[1], emergentPos[2] };
	}

	[[nodiscard]] const FusedBelief* primaryBelief() const noexcept {
		const FusedBelief* best = nullptr;
		for ( const auto& b : beliefs ) {
			if ( !b.isActive() )
				continue;
			if ( best == nullptr || b.salienceQ16 > best->salienceQ16 ||
				 ( b.salienceQ16 == best->salienceQ16 && b.logOdds > best->logOdds ) ) {
				best = &b;
			}
		}
		return best;
	}

	[[nodiscard]] const FusedBelief* findBeliefByTag( SensoryTag tag ) const noexcept {
		const uint16_t raw = toTagU16( tag );
		for ( const auto& b : beliefs ) {
			if ( b.isActive() && b.semanticTag == raw )
				return &b;
		}
		return nullptr;
	}

	[[nodiscard]] const FusedBelief* findBeliefBySource( Entity src ) const noexcept {
		for ( const auto& b : beliefs ) {
			if ( b.isActive() && b.sourceEntity == src )
				return &b;
		}
		return nullptr;
	}

	[[nodiscard]] auto receive( const QuerySensoryStatusMsg&, const SensoryStatusSummary& prior ) const {
		SensoryStatusSummary next = prior;
		if ( const auto* pb = primaryBelief() ) {
			const float effConf = pb->confidence01() * ( 1.0f - 0.5f * overloadLevel01 );
			if ( effConf > next.peakConfidence ) {
				next.peakConfidence = effConf;
				next.peakIntensity = std::max( next.peakIntensity, attentionSalience01 );
			}
		}
		return engine::fx::succeed<engine::fx::Never, SensoryQueryServices>( next );
	}
};
static_assert( sizeof( SensoryCortexComponent ) == 212u );
static_assert( std::is_trivially_copyable_v<SensoryCortexComponent> );

// Typed EventBus event emitted on emergent hypotheses or high-salience fused beliefs.
struct CortexFusedCueEvent {
	static constexpr size_t kRingCapacity = 256u;
	Entity observerEntity{};
	Entity primarySource{};
	float posM[3]{ 0.0f, 0.0f, 0.0f };
	float uncertaintyRadiusM = 0.0f;
	float confidence01 = 0.0f;
	float overloadLevel01 = 0.0f;
	uint16_t modalityMask = 0u;
	uint16_t semanticTag = 0u;
	uint8_t isEmergent = 0u;
	uint8_t pad[3]{};
};
static_assert( sizeof( CortexFusedCueEvent ) == 48u );
static_assert( std::is_trivially_copyable_v<CortexFusedCueEvent> );

// Configurable HTN WorldState relation IDs for SensoryCortex bridge.
struct CortexHtnRelations {
	uint16_t perceivesSource = 20u;	 // arity 4: (entityIdx, sourceIdx, modalityMask, confPermille)
	uint16_t fusedHypothesis = 21u;	 // arity 4: (entityIdx, semanticTag, confPermille, uncertaintyCm)
	uint16_t attentionBearing = 22u; // arity 4: (entityIdx, encX, encY, encZ)
	uint16_t sensoryOverload = 23u;	 // arity 2: (entityIdx, overloadPermille)
	uint16_t avoidsChemical = 24u;	 // arity 2: (entityIdx, chemicalSignatureId)
};

enum class ObservationAdmission : uint8_t {
	Accepted = 0u,
	RejectedInvalid = 1u,
	RejectedSaturated = 2u,
};

struct CortexDeliveryStats {
	uint32_t lastAccepted = 0u;
	uint32_t lastInvalidRejected = 0u;
	uint32_t lastSaturationRejected = 0u;
	uint32_t lastBusSaturationDeferred = 0u;
	uint32_t lastBusPeekErrors = 0u;
	uint32_t lastPerEntitySaturationDropped = 0u;
	uint32_t lastPublishFailures = 0u;
	uint32_t lastPublishSaturationFailures = 0u;
	engine::events::EventError lastBusError = engine::events::EventError::StagingOverflow;
	uint64_t totalInvalidRejected = 0ull;
	uint64_t totalSaturationRejected = 0ull;
	uint64_t totalBusSaturationDeferred = 0ull;
	uint64_t totalBusPeekErrors = 0ull;
	uint64_t totalPerEntitySaturationDropped = 0ull;
	uint64_t totalPublishFailures = 0ull;
};

class SensoryCortexSystem {
	static constexpr size_t kMaxObsPerEntityPerTick = 8u;
	static constexpr uint32_t kNoSlot = 0xFFFFFFFFu;

	struct CortexWork {
		Entity entity{};
		SensoryPoseComponent pose{};
		SensoryCortexComponent comp{};
		uint32_t extraRow = kNoSlot;
		uint16_t attachedMask = 0u;
		uint16_t obsCount = 0u;
		uint8_t hasEvent = 0u;
		uint8_t routeSightFocus = 0u;
		uint16_t pad = 0u;
		float routedFocusDir[3]{ 0.0f, 0.0f, 0.0f };
		float routedFocusWeight = 0.0f;
		CortexFusedCueEvent outEvent{};
	};

	struct WorkHashEntry {
		Entity entity{};
		uint32_t workSlot = kNoSlot;
		uint32_t epoch = 0u;
	};

	struct ExtraRowMeta {
		Entity entity{};
		uint32_t lastEpoch = 0u;
	};

	SensoryCortexConfig cfg_{};
	uint32_t maxBeliefsPerEntity_ = static_cast<uint32_t>( SensoryCortexComponent::kMaxFusedBeliefs );
	uint32_t maxObsPerEntity_ = static_cast<uint32_t>( kMaxObsPerEntityPerTick );
	std::vector<CortexProfile> profiles_{};
	std::vector<CortexWork> work_{};
	std::vector<SensoryObservation> incomingFlat_{};
	size_t workCount_ = 0u;
	std::vector<WorkHashEntry> workHash_{};
	uint32_t workHashMask_ = 0u;
	uint32_t tickEpoch_ = 0u;
	std::vector<SensoryObservation> stagedObs_{};
	size_t stagedCount_ = 0u;
	CortexDeliveryStats deliveryStats_{};

	// Generation-checked pooled sideband belief storage ONLY allocated when cfg_.maxFusedBeliefsPerEntity > 4!
	std::vector<FusedBelief> extraBeliefsByRow_{};
	std::vector<ExtraRowMeta> extraRowMeta_{};
	std::vector<uint32_t> extraRowHash_{};
	uint32_t extraRowHashMask_ = 0u;
	uint32_t extraRowsUsed_ = 0u;

	[[nodiscard]] static uint32_t nextPow2AtLeast( size_t n ) noexcept {
		size_t p = 16u;
		while ( p < n && p < ( size_t( 1u ) << 30u ) )
			p <<= 1u;
		return static_cast<uint32_t>( p );
	}

	[[nodiscard]] static uint32_t hashEntityIdx( uint32_t idx ) noexcept {
		const uint32_t h = idx * 2654435761u;
		return h ^ ( h >> 16u );
	}

	void insertWorkHash( Entity e, uint32_t slotIdx ) noexcept {
		if ( workHash_.empty() )
			return;
		uint32_t pos = hashEntityIdx( e.index ) & workHashMask_;
		for ( uint32_t probe = 0u; probe <= workHashMask_; ++probe ) {
			auto& ent = workHash_[pos];
			if ( ent.epoch != tickEpoch_ || ent.entity == e ) {
				ent.entity = e;
				ent.workSlot = slotIdx;
				ent.epoch = tickEpoch_;
				return;
			}
			pos = ( pos + 1u ) & workHashMask_;
		}
	}

	[[nodiscard]] uint32_t lookupWorkHash( Entity e ) const noexcept {
		if ( workHash_.empty() )
			return kNoSlot;
		uint32_t pos = hashEntityIdx( e.index ) & workHashMask_;
		for ( uint32_t probe = 0u; probe <= workHashMask_; ++probe ) {
			const auto& ent = workHash_[pos];
			if ( ent.epoch != tickEpoch_ )
				return kNoSlot;
			if ( ent.entity == e )
				return ent.workSlot;
			pos = ( pos + 1u ) & workHashMask_;
		}
		return kNoSlot;
	}

	void rebuildExtraRowHash() noexcept {
		std::fill( extraRowHash_.begin(), extraRowHash_.end(), kNoSlot );
		for ( uint32_t row = 0u; row < extraRowsUsed_; ++row ) {
			if ( !static_cast<bool>( extraRowMeta_[row].entity ) )
				continue;
			uint32_t pos = hashEntityIdx( extraRowMeta_[row].entity.index ) & extraRowHashMask_;
			while ( extraRowHash_[pos] != kNoSlot )
				pos = ( pos + 1u ) & extraRowHashMask_;
			extraRowHash_[pos] = row;
		}
	}

	[[nodiscard]] uint32_t findExtraRow( Entity e ) const noexcept {
		if ( extraRowHash_.empty() || !static_cast<bool>( e ) )
			return kNoSlot;
		uint32_t pos = hashEntityIdx( e.index ) & extraRowHashMask_;
		for ( uint32_t probe = 0u; probe <= extraRowHashMask_; ++probe ) {
			const uint32_t row = extraRowHash_[pos];
			if ( row == kNoSlot )
				return kNoSlot;
			if ( extraRowMeta_[row].entity == e )
				return row;
			pos = ( pos + 1u ) & extraRowHashMask_;
		}
		return kNoSlot;
	}

	[[nodiscard]] uint32_t ensureExtraRow( Entity e ) noexcept {
		const size_t stride = extraBeliefStride();
		if ( stride == 0u || extraRowHash_.empty() || !static_cast<bool>( e ) )
			return kNoSlot;
		uint32_t pos = hashEntityIdx( e.index ) & extraRowHashMask_;
		for ( uint32_t probe = 0u; probe <= extraRowHashMask_; ++probe ) {
			const uint32_t row = extraRowHash_[pos];
			if ( row == kNoSlot ) {
				if ( extraRowsUsed_ < extraRowMeta_.size() ) {
					const uint32_t newRow = extraRowsUsed_++;
					extraRowMeta_[newRow] = ExtraRowMeta{ e, tickEpoch_ };
					extraRowHash_[pos] = newRow;
					FusedBelief* dst = extraBeliefsByRow_.data() + size_t( newRow ) * stride;
					for ( size_t k = 0u; k < stride; ++k )
						dst[k] = FusedBelief{};
					return newRow;
				}
				break;
			}
			// Match same index: if generation changed (ECS entity recycled!), clear & reuse row!
			if ( extraRowMeta_[row].entity.index == e.index ) {
				if ( extraRowMeta_[row].entity.generation != e.generation ) {
					FusedBelief* dst = extraBeliefsByRow_.data() + size_t( row ) * stride;
					for ( size_t k = 0u; k < stride; ++k )
						dst[k] = FusedBelief{};
					extraRowMeta_[row].entity = e;
				}
				extraRowMeta_[row].lastEpoch = tickEpoch_;
				return row;
			}
			pos = ( pos + 1u ) & extraRowHashMask_;
		}
		// Pool full: evict least-recently-used row from a previous tick
		uint32_t evictRow = kNoSlot;
		for ( uint32_t r = 0u; r < extraRowsUsed_; ++r ) {
			if ( extraRowMeta_[r].lastEpoch == tickEpoch_ )
				continue;
			if ( evictRow == kNoSlot || extraRowMeta_[r].lastEpoch < extraRowMeta_[evictRow].lastEpoch )
				evictRow = r;
		}
		if ( evictRow == kNoSlot )
			return kNoSlot;
		extraRowMeta_[evictRow] = ExtraRowMeta{ e, tickEpoch_ };
		FusedBelief* dst = extraBeliefsByRow_.data() + size_t( evictRow ) * stride;
		for ( size_t k = 0u; k < stride; ++k )
			dst[k] = FusedBelief{};
		rebuildExtraRowHash();
		return evictRow;
	}

	[[nodiscard]] size_t extraBeliefStride() const noexcept {
		return maxBeliefsPerEntity_ > SensoryCortexComponent::kMaxFusedBeliefs
				   ? size_t( maxBeliefsPerEntity_ - SensoryCortexComponent::kMaxFusedBeliefs )
				   : 0u;
	}

	[[nodiscard]] SensoryObservation* workIncoming( size_t slotIdx ) noexcept {
		return incomingFlat_.data() + slotIdx * maxObsPerEntity_;
	}

	[[nodiscard]] uint32_t effectiveBeliefSlotsForRow( uint32_t extraRow ) const noexcept {
		if ( maxBeliefsPerEntity_ <= SensoryCortexComponent::kMaxFusedBeliefs )
			return maxBeliefsPerEntity_;
		return ( extraRow != kNoSlot && extraBeliefStride() > 0u )
				   ? maxBeliefsPerEntity_
				   : static_cast<uint32_t>( SensoryCortexComponent::kMaxFusedBeliefs );
	}

	[[nodiscard]] FusedBelief& beliefSlotByRow( uint32_t extraRow, SensoryCortexComponent& comp,
												uint32_t slotIdx ) noexcept {
		if ( slotIdx < SensoryCortexComponent::kMaxFusedBeliefs )
			return comp.beliefs[slotIdx];
		const size_t stride = extraBeliefStride();
		return extraBeliefsByRow_[size_t( extraRow ) * stride +
								  ( slotIdx - SensoryCortexComponent::kMaxFusedBeliefs )];
	}

	[[nodiscard]] const FusedBelief& beliefSlotByRow( uint32_t extraRow, const SensoryCortexComponent& comp,
													  uint32_t slotIdx ) const noexcept {
		if ( slotIdx < SensoryCortexComponent::kMaxFusedBeliefs )
			return comp.beliefs[slotIdx];
		const size_t stride = extraBeliefStride();
		return extraBeliefsByRow_[size_t( extraRow ) * stride +
								  ( slotIdx - SensoryCortexComponent::kMaxFusedBeliefs )];
	}

	[[nodiscard]] static float logitSafe( float p ) noexcept {
		const float c = std::clamp( p, 0.05f, 0.97f );
		return std::log( c / ( 1.0f - c ) );
	}

	// Continuous persistent-field sensors re-emit the same steady cue every tick while active
	// (distinct from discrete one-shot impulse events such as footsteps, impacts, grabs, or pain).
	[[nodiscard]] static constexpr bool isContinuousObservation( const SensoryObservation& obs ) noexcept {
		if ( obs.isOverload() )
			return false;
		switch ( obs.modality ) {
			case SenseModality::Sight:
				return obs.tag() != SensoryTag::Flashbang;
			case SenseModality::Smell:
				return true;
			case SenseModality::TouchThermal:
				return obs.tag() != SensoryTag::PainImpulse;
			default:
				return false;
		}
	}

	[[nodiscard]] float modalityWeight( SenseModality m ) const noexcept {
		switch ( m ) {
			case SenseModality::Sight:
				return cfg_.sightBayesWeight;
			case SenseModality::Hearing:
				return cfg_.hearingBayesWeight;
			case SenseModality::Smell:
				return cfg_.smellBayesWeight;
			case SenseModality::TouchCutaneous:
			case SenseModality::TouchSeismic:
			case SenseModality::TouchAirDraft:
			case SenseModality::TouchThermal:
				return cfg_.touchBayesWeight;
			case SenseModality::Taste:
				return cfg_.tasteBayesWeight;
			default:
				return 0.5f;
		}
	}

	void fuseOneEntity( size_t idx, float dtSec, float simTimeSec ) noexcept {
		auto& w = work_[idx];
		auto& comp = w.comp;
		w.hasEvent = 0u;
		w.routeSightFocus = 0u;

		comp.activeModalityMask = w.attachedMask;
		comp.flags = static_cast<uint8_t>( comp.flags & SensoryCortexComponent::kFlagEnabled );
		if ( !comp.isEnabled() || comp.profileIdx >= profiles_.size() )
			return;

		const CortexProfile& prof = profiles_[comp.profileIdx];
		const V3 selfPos = w.pose.positionM();
		const uint32_t extraRow = w.extraRow;
		const uint32_t totalBeliefSlots = effectiveBeliefSlotsForRow( extraRow );

		// 1. Precompute per-tick forgetting factors & decay attentional salience / overload level.
		//    Unobserved belief forgetting runs after Step 2 so continuous active cues are not
		//    operator-split against decay, while discrete/cross-modal arrivals decay prior state once.
		constexpr float kUnobservedPriorLogOdds = -3.0f; // sigmoid(-3.0) ~= 0.047 < 0.08 expiry threshold
		const float decayMult = std::exp( -cfg_.beliefDecayRatePerSec * prof.beliefDecayScale * dtSec );
		const float attenDecayMult = std::exp( -cfg_.attentionDecayPerSec * dtSec );
		const float posAlpha = 1.0f - std::exp( -dtSec );
		const float continuousEvidenceRate =
			std::max( 1.0f, cfg_.beliefDecayRatePerSec * prof.beliefDecayScale * 4.0f );
		const float continuousEvidenceAlpha = 1.0f - std::exp( -continuousEvidenceRate * dtSec );
		uint64_t refreshedBeliefMask = 0ull;

		comp.attentionSalience01 *= attenDecayMult;
		comp.overloadLevel01 *= std::exp( -cfg_.overloadRecoveryPerSec * prof.overloadResistance * dtSec );
		if ( comp.overloadLevel01 < 0.01f )
			comp.overloadLevel01 = 0.0f;

		// Track smoke + radiant heat cues in this tick or recent beliefs for FireNearby emergence
		bool hasSmokeCue = false;
		V3 smokePos = selfPos;
		float smokeConf = 0.0f;
		float smokeUnc = 6.0f;
		Entity smokeSrc{};

		bool hasHeatCue = false;
		V3 heatPos = selfPos;
		float heatConf = 0.0f;
		float heatUnc = 4.0f;
		Entity heatSrc{};

		// Check existing active beliefs for recent smoke / radiant heat so slightly staggered ticks also fuse!
		for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
			const auto& b = beliefSlotByRow( extraRow, comp, bi );
			if ( !b.isActive() || ( simTimeSec - b.lastUpdateSec ) > 2.0f )
				continue;
			if ( b.semanticTag == toTagU16( SensoryTag::Smoke ) ||
				 ( b.modalityMask & kModalityBitSmell ) != 0u ) {
				if ( b.semanticTag == toTagU16( SensoryTag::Smoke ) ) {
					hasSmokeCue = true;
					smokePos = b.positionM();
					smokeConf = b.confidence01();
					smokeUnc = b.uncertaintyRadiusM;
					smokeSrc = b.sourceEntity;
				}
			}
			if ( b.semanticTag == toTagU16( SensoryTag::RadiantHeat ) ) {
				hasHeatCue = true;
				heatPos = b.positionM();
				heatConf = b.confidence01();
				heatUnc = b.uncertaintyRadiusM;
				heatSrc = b.sourceEntity;
			}
		}

		bool sawFlashOverload = false;
		bool heardBlastOverload = false;
		float flashOverloadMag = 0.0f;
		float blastOverloadMag = 0.0f;

		bool ambushBehindTriggered = false;
		V3 ambushPos = selfPos;
		Entity ambushSrc{};

		bool audioCueForSight = false;
		V3 audioCueDir = w.pose.forwardDir();
		float audioCueStrength = 0.0f;

		// 2. Process all incoming observations for this entity
		const SensoryObservation* incoming = workIncoming( idx );
		for ( uint16_t k = 0u; k < w.obsCount; ++k ) {
			const auto& obs = incoming[k];
			if ( !obs.isValid() )
				continue;

			const uint16_t modBit = senseModalityBit( obs.modality );
			// Strictly ignore modalities not attached to this entity!
			if ( ( w.attachedMask & modBit ) == 0u )
				continue;

			// Overload detectors (Flashbang + Thunderclap)
			if ( obs.isOverload() ) {
				if ( obs.modality == SenseModality::Sight ) {
					sawFlashOverload = true;
					flashOverloadMag = std::max( flashOverloadMag, obs.intensity );
					comp.lastFlashTimeSec = simTimeSec;
				} else if ( obs.modality == SenseModality::Hearing ) {
					heardBlastOverload = true;
					blastOverloadMag = std::max( blastOverloadMag, obs.intensity );
					comp.lastBlastTimeSec = simTimeSec;
				}
			}

			// Track smoke & radiant heat for cross-modal FireNearby emergence
			if ( obs.modality == SenseModality::Smell && obs.tag() == SensoryTag::Smoke ) {
				hasSmokeCue = true;
				smokePos = obs.estimatedPosM();
				smokeConf = std::max( smokeConf, obs.confidence );
				smokeUnc = std::max( 0.5f, obs.uncertaintyRadiusM );
				smokeSrc = obs.sourceEntity;
			}
			if ( obs.modality == SenseModality::TouchThermal && obs.tag() == SensoryTag::RadiantHeat ) {
				hasHeatCue = true;
				heatPos = obs.estimatedPosM();
				heatConf = std::max( heatConf, obs.confidence );
				heatUnc = std::max( 0.4f, obs.uncertaintyRadiusM );
				heatSrc = obs.sourceEntity;
			}

			// Behind-body ambush triggers (back-of-neck brush or blade air-wake)
			if ( obs.tag() == SensoryTag::BackOfNeckBrush || obs.tag() == SensoryTag::BladeAirWake ) {
				ambushBehindTriggered = true;
				ambushPos = obs.estimatedPosM();
				ambushSrc = obs.sourceEntity;
			}

			// Non-visual directional cue that can route visual attention (e.g. Hearing a rustle!)
			if ( obs.modality == SenseModality::Hearing || obs.modality == SenseModality::TouchAirDraft ||
				 obs.modality == SenseModality::TouchSeismic ||
				 obs.modality == SenseModality::TouchCutaneous ) {
				const float cueSal =
					obs.intensity * obs.confidence * ( obs.isThreat() ? prof.threatSalienceBoost : 1.0f );
				if ( cueSal > audioCueStrength ) {
					audioCueStrength = cueSal;
					audioCueDir = obs.bearingDir();
					audioCueForSight = true;
				}
			}

			// Match or allocate a Bayesian FusedBelief slot
			uint32_t slotBi = kNoSlot;
			const V3 obsPos = obs.estimatedPosM();
			const float obsSigma = std::max( 0.15f, obs.uncertaintyRadiusM );

			// Priority 1: exact sourceEntity match
			if ( static_cast<bool>( obs.sourceEntity ) ) {
				for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
					const auto& b = beliefSlotByRow( extraRow, comp, bi );
					if ( b.isActive() && b.sourceEntity == obs.sourceEntity ) {
						slotBi = bi;
						break;
					}
				}
			}
			// Priority 2: spatial proximity cluster match (fuses independent anonymous sensors!)
			if ( slotBi == kNoSlot ) {
				float bestDistSq = 1e30f;
				for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
					const auto& b = beliefSlotByRow( extraRow, comp, bi );
					if ( !b.isActive() )
						continue;
					const V3 d = b.positionM() - obsPos;
					const float dSq = d.x * d.x + d.y * d.y + d.z * d.z;
					const float gate =
						std::max( { cfg_.fusionClusterRadiusM, b.uncertaintyRadiusM, obsSigma } );
					if ( dSq <= gate * gate && dSq < bestDistSq ) {
						bestDistSq = dSq;
						slotBi = bi;
					}
				}
			}
			// Priority 3: empty slot or lowest-salience eviction
			if ( slotBi == kNoSlot ) {
				for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
					if ( !beliefSlotByRow( extraRow, comp, bi ).isActive() ) {
						slotBi = bi;
						break;
					}
				}
				if ( slotBi == kNoSlot ) {
					slotBi = 0u;
					for ( uint32_t bi = 1u; bi < totalBeliefSlots; ++bi ) {
						const auto& cand = beliefSlotByRow( extraRow, comp, bi );
						const auto& curBest = beliefSlotByRow( extraRow, comp, slotBi );
						if ( cand.salienceQ16 < curBest.salienceQ16 )
							slotBi = bi;
					}
					beliefSlotByRow( extraRow, comp, slotBi ) = FusedBelief{};
				}
			}

			FusedBelief* slot = &beliefSlotByRow( extraRow, comp, slotBi );
			const bool alreadyRefreshedThisTick =
				( slotBi < 64u ) && ( ( refreshedBeliefMask & ( 1ull << slotBi ) ) != 0ull );
			if ( slotBi < 64u )
				refreshedBeliefMask |= ( 1ull << slotBi );

			// Bayesian log-odds + inverse-variance Gaussian spatial fusion!
			const float llr = modalityWeight( obs.modality ) *
							  logitSafe( obs.confidence * ( 0.45f + 0.55f * obs.intensity ) );
			const bool continuousObs = isContinuousObservation( obs );
			bool steadyContinuousRefresh = false;

			if ( !slot->isActive() ) {
				slot->sourceEntity = obs.sourceEntity;
				slot->setPos( obsPos );
				slot->uncertaintyRadiusM = obsSigma;
				slot->logOdds = std::clamp( llr, -6.0f, 10.0f );
				slot->lastUpdateSec = simTimeSec;
				slot->modalityMask = modBit;
				slot->semanticTag = obs.chemicalOrSemanticTag;
				slot->flags = FusedBelief::kFlagActive | ( obs.isThreat() ? FusedBelief::kFlagThreat : 0u );
			} else {
				const uint16_t prevMask = slot->modalityMask;
				const uint16_t newMask = static_cast<uint16_t>( prevMask | modBit );
				const bool addedNewModality = ( newMask != prevMask );

				if ( !addedNewModality && continuousObs ) {
					// Tick-rate-independent continuous-time filter for persistent cues:
					// relaxes smoothly toward current sensor evidence rather than adding fresh Bayesian
					// evidence or shrinking spatial variance once per tick.
					steadyContinuousRefresh = true;
					const V3 prevPos = slot->positionM();
					slot->setPos( prevPos + ( obsPos - prevPos ) * posAlpha );
					slot->uncertaintyRadiusM = std::max(
						0.05f, slot->uncertaintyRadiusM + ( obsSigma - slot->uncertaintyRadiusM ) * posAlpha );
					const float targetLogOdds = std::clamp( llr, -6.0f, 10.0f );
					if ( slot->distinctModalities() <= 1u || targetLogOdds > slot->logOdds ) {
						slot->logOdds = std::clamp(
							slot->logOdds + ( targetLogOdds - slot->logOdds ) * continuousEvidenceAlpha, -6.0f,
							10.0f );
					}
				} else {
					// Independent cross-modal corroboration OR discrete impulse cue:
					// apply prior forgetting across the elapsed tick once before adding new evidence.
					if ( !alreadyRefreshedThisTick ) {
						slot->logOdds =
							kUnobservedPriorLogOdds + ( slot->logOdds - kUnobservedPriorLogOdds ) * decayMult;
						slot->uncertaintyRadiusM = std::min( 40.0f, slot->uncertaintyRadiusM + 0.35f * dtSec );
						slot->setSalience01( slot->salience01() * attenDecayMult );
					}

					// Inverse-variance Gaussian position update (strictly shrinks uncertainty!)
					const float invVarOld =
						1.0f / std::max( 0.01f, slot->uncertaintyRadiusM * slot->uncertaintyRadiusM );
					const float invVarObs = 1.0f / std::max( 0.01f, obsSigma * obsSigma );
					const float invVarSum = invVarOld + invVarObs;
					const V3 fusedPos =
						( slot->positionM() * invVarOld + obsPos * invVarObs ) * ( 1.0f / invVarSum );
					slot->setPos( fusedPos );
					slot->uncertaintyRadiusM = std::max( 0.05f, 1.0f / std::sqrt( invVarSum ) );

					// Bayesian log-odds evidence update + cross-modal corroboration bonus!
					const float synergy = addedNewModality
											  ? ( cfg_.crossModalSynergyLogOdds * prof.crossModalSynergyScale )
											  : 0.0f;
					slot->logOdds = std::clamp( slot->logOdds + llr + synergy, -6.0f, 10.0f );
				}

				if ( !static_cast<bool>( slot->sourceEntity ) && static_cast<bool>( obs.sourceEntity ) )
					slot->sourceEntity = obs.sourceEntity;

				slot->modalityMask = newMask;
				slot->lastUpdateSec = simTimeSec;
				if ( obs.isThreat() )
					slot->flags |= FusedBelief::kFlagThreat;
				if ( obs.chemicalOrSemanticTag != toTagU16( SensoryTag::None ) &&
					 ( slot->semanticTag == toTagU16( SensoryTag::None ) ||
					   obs.modality == SenseModality::Sight || obs.isThreat() ) ) {
					slot->semanticTag = obs.chemicalOrSemanticTag;
				}
			}

			const float modalityBoost =
				1.0f + 0.25f * static_cast<float>( std::max<uint32_t>( 1u, slot->distinctModalities() ) - 1u );
			const float sal = detail::clamp01( slot->confidence01() * modalityBoost *
											   ( slot->isThreat() ? prof.threatSalienceBoost : 1.0f ) *
											   prof.attentionResponsiveness );
			slot->setSalience01( steadyContinuousRefresh ? sal : std::max( slot->salience01(), sal ) );
		}

		// 2b. Decay unobserved beliefs toward negative unobserved prior (so stale beliefs forget cleanly!).
		for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
			if ( bi < 64u && ( refreshedBeliefMask & ( 1ull << bi ) ) != 0ull )
				continue;
			auto& b = beliefSlotByRow( extraRow, comp, bi );
			if ( !b.isActive() )
				continue;
			b.logOdds = kUnobservedPriorLogOdds + ( b.logOdds - kUnobservedPriorLogOdds ) * decayMult;
			b.uncertaintyRadiusM = std::min( 40.0f, b.uncertaintyRadiusM + 0.35f * dtSec );
			b.setSalience01( b.salience01() * attenDecayMult );
			if ( b.confidence01() < 0.08f && ( simTimeSec - b.lastUpdateSec ) > 4.0f ) {
				b = FusedBelief{};
			}
		}

		// 3. Cross-modal Sensory Overload (Flashbang + Thunderclap coincidence!)
		const bool recentFlash = ( simTimeSec - comp.lastFlashTimeSec ) <= cfg_.overloadCoincidenceWindowSec;
		const bool recentBlast = ( simTimeSec - comp.lastBlastTimeSec ) <= cfg_.overloadCoincidenceWindowSec;
		if ( recentFlash && recentBlast ) {
			// Supra-additive audiovisual stun when flash + thunderclap coincide!
			const float comboLoad =
				detail::clamp01( ( 0.65f + 0.35f * std::max( flashOverloadMag, blastOverloadMag ) + 0.35f ) /
								 std::max( 0.5f, prof.overloadResistance ) );
			comp.overloadLevel01 = std::max( comp.overloadLevel01, comboLoad );
		} else if ( sawFlashOverload || heardBlastOverload ) {
			const float singleLoad = detail::clamp01( 0.48f * std::max( flashOverloadMag, blastOverloadMag ) /
													  std::max( 0.5f, prof.overloadResistance ) );
			comp.overloadLevel01 = std::max( comp.overloadLevel01, singleLoad );
		}
		if ( comp.overloadLevel01 >= 0.40f )
			comp.flags |= SensoryCortexComponent::kFlagOverloaded;

		// 4. Emergent Cross-Modal Hypotheses
		uint16_t emergentTag = toTagU16( SensoryTag::None );
		float emergentConf = 0.0f;
		V3 emergentPos = selfPos;
		uint16_t emergentModMask = 0u;

		// 4a. Smoke (Smell) + RadiantHeat (TouchThermal) => FireNearby in total darkness!
		if ( hasSmokeCue && hasHeatCue ) {
			const V3 sep = smokePos - heatPos;
			const float sepDist = std::sqrt( sep.x * sep.x + sep.y * sep.y + sep.z * sep.z );
			if ( sepDist <= cfg_.fireFusionMaxDistanceM ) {
				const float invVarS = 1.0f / std::max( 0.25f, smokeUnc * smokeUnc );
				const float invVarH = 1.0f / std::max( 0.16f, heatUnc * heatUnc );
				const V3 firePos =
					( smokePos * invVarS + heatPos * invVarH ) * ( 1.0f / ( invVarS + invVarH ) );
				const float fireUnc = 1.0f / std::sqrt( invVarS + invVarH );
				const float fireLogOdds = cfg_.smellBayesWeight * logitSafe( std::max( 0.55f, smokeConf ) ) +
										  cfg_.touchBayesWeight * logitSafe( std::max( 0.55f, heatConf ) ) +
										  cfg_.crossModalSynergyLogOdds * prof.crossModalSynergyScale * 1.4f;
				const float fireConf = 1.0f / ( 1.0f + std::exp( -std::clamp( fireLogOdds, -10.0f, 10.0f ) ) );

				emergentTag = toTagU16( SensoryTag::FireNearby );
				emergentConf = fireConf;
				emergentPos = firePos;
				emergentModMask = static_cast<uint16_t>( kModalityBitSmell | kModalityBitTouchThermal );

				// Upsert FireNearby directly into beliefs (promoting matching fire source if present!)
				const Entity fireSrc = static_cast<bool>( heatSrc ) ? heatSrc : smokeSrc;
				FusedBelief* fireSlot = nullptr;
				for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
					auto& b = beliefSlotByRow( extraRow, comp, bi );
					if ( b.isActive() && ( b.semanticTag == toTagU16( SensoryTag::FireNearby ) ||
										   ( static_cast<bool>( fireSrc ) && b.sourceEntity == fireSrc ) ) ) {
						fireSlot = &b;
						break;
					}
				}
				if ( fireSlot == nullptr ) {
					for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
						auto& b = beliefSlotByRow( extraRow, comp, bi );
						if ( !b.isActive() ) {
							fireSlot = &b;
							break;
						}
					}
				}
				if ( fireSlot == nullptr )
					fireSlot = &beliefSlotByRow( extraRow, comp, totalBeliefSlots - 1u );
				fireSlot->sourceEntity = fireSrc;
				fireSlot->setPos( firePos );
				fireSlot->uncertaintyRadiusM = fireUnc;
				fireSlot->logOdds = std::max( fireSlot->logOdds, fireLogOdds );
				fireSlot->lastUpdateSec = simTimeSec;
				fireSlot->modalityMask = static_cast<uint16_t>( fireSlot->modalityMask | emergentModMask );
				fireSlot->semanticTag = toTagU16( SensoryTag::FireNearby );
				fireSlot->flags =
					FusedBelief::kFlagActive | FusedBelief::kFlagThreat | FusedBelief::kFlagEmergent;
				fireSlot->setSalience01( std::max( 0.92f, fireConf ) );
			}
		}

		// 4b. AmbushBehind emergence
		if ( ambushBehindTriggered && emergentConf < 0.96f ) {
			emergentTag = toTagU16( SensoryTag::AmbushBehind );
			emergentConf = 0.96f;
			emergentPos = ambushPos;
			emergentModMask = static_cast<uint16_t>( kModalityBitTouchCutaneous | kModalityBitTouchAirDraft );
		}

		// 4c. SensoryOverload emergence (overrides attention clarity while stunned!)
		if ( comp.overloadLevel01 >= 0.72f ) {
			emergentTag = toTagU16( SensoryTag::SensoryOverload );
			emergentConf = comp.overloadLevel01;
			emergentPos = selfPos;
			emergentModMask = static_cast<uint16_t>( kModalityBitSight | kModalityBitHearing );
		}

		if ( emergentTag != toTagU16( SensoryTag::None ) ) {
			comp.flags |= SensoryCortexComponent::kFlagEmergentActive;
			comp.emergentHypothesisTag = emergentTag;
			comp.emergentConfidenceQ16 =
				static_cast<uint16_t>( std::lround( detail::clamp01( emergentConf ) * 65535.0f ) );
			comp.emergentPos[0] = emergentPos.x;
			comp.emergentPos[1] = emergentPos.y;
			comp.emergentPos[2] = emergentPos.z;
		} else {
			comp.emergentHypothesisTag = toTagU16( SensoryTag::None );
			comp.emergentConfidenceQ16 = 0u;
		}

		// 5. Attentional Salience Routing & Overload Degradation
		uint32_t activeCount = 0u;
		uint32_t bestIdx = kNoSlot;
		const FusedBelief* bestBelief = nullptr;
		for ( uint32_t bi = 0u; bi < totalBeliefSlots; ++bi ) {
			const auto& b = beliefSlotByRow( extraRow, comp, bi );
			if ( !b.isActive() )
				continue;
			++activeCount;
			if ( bestBelief == nullptr || b.salienceQ16 > bestBelief->salienceQ16 ||
				 ( b.salienceQ16 == bestBelief->salienceQ16 && b.logOdds > bestBelief->logOdds ) ) {
				bestBelief = &b;
				bestIdx = bi;
			}
		}
		// Keep highest-salience belief in inline slots so comp.primaryBelief() always reflects extraBeliefs!
		if ( bestIdx != kNoSlot && bestIdx >= SensoryCortexComponent::kMaxFusedBeliefs ) {
			uint32_t inlineMin = 0u;
			for ( uint32_t bi = 1u; bi < SensoryCortexComponent::kMaxFusedBeliefs; ++bi ) {
				if ( !comp.beliefs[bi].isActive() ||
					 comp.beliefs[bi].salienceQ16 < comp.beliefs[inlineMin].salienceQ16 ) {
					inlineMin = bi;
				}
			}
			std::swap( comp.beliefs[inlineMin], beliefSlotByRow( extraRow, comp, bestIdx ) );
			bestBelief = &comp.beliefs[inlineMin];
		}
		comp.beliefCount = static_cast<uint8_t>( std::min<uint32_t>( activeCount, 255u ) );

		const float overloadDegrade = 1.0f - cfg_.overloadConfidencePenalty * comp.overloadLevel01;
		if ( bestBelief != nullptr ) {
			const V3 toTarget =
				detail::safeNormalize3( bestBelief->positionM() - selfPos, w.pose.forwardDir() );
			comp.attentionDir[0] = toTarget.x;
			comp.attentionDir[1] = toTarget.y;
			comp.attentionDir[2] = toTarget.z;
			comp.attentionSalience01 = detail::clamp01( bestBelief->salience01() * overloadDegrade );
		}

		// Route cross-modal attention to SightSenseComponent ONLY if Sight is attached!
		if ( ( w.attachedMask & kModalityBitSight ) != 0u ) {
			if ( audioCueForSight && !comp.isOverloaded() ) {
				w.routeSightFocus = 1u;
				w.routedFocusDir[0] = audioCueDir.x;
				w.routedFocusDir[1] = audioCueDir.y;
				w.routedFocusDir[2] = audioCueDir.z;
				w.routedFocusWeight =
					detail::clamp01( audioCueStrength * cfg_.sightFocusRoutingGain * overloadDegrade );
				comp.flags |= SensoryCortexComponent::kFlagAttentionRouted;
			} else if ( comp.attentionSalience01 > 0.20f && !comp.isOverloaded() ) {
				w.routeSightFocus = 1u;
				w.routedFocusDir[0] = comp.attentionDir[0];
				w.routedFocusDir[1] = comp.attentionDir[1];
				w.routedFocusDir[2] = comp.attentionDir[2];
				w.routedFocusWeight = detail::clamp01( comp.attentionSalience01 * cfg_.sightFocusRoutingGain );
				comp.flags |= SensoryCortexComponent::kFlagAttentionRouted;
			} else {
				w.routeSightFocus = 2u; // Clear stale sight focus during overload / calm
				w.routedFocusWeight = 0.0f;
			}
		}

		// 6. Stage CortexFusedCueEvent if emergent or high-salience belief active
		if ( emergentTag != toTagU16( SensoryTag::None ) ||
			 ( bestBelief != nullptr && bestBelief->confidence01() >= 0.45f ) ) {
			w.hasEvent = 1u;
			CortexFusedCueEvent ev{};
			ev.observerEntity = w.entity;
			if ( emergentTag != toTagU16( SensoryTag::None ) ) {
				ev.primarySource = ( emergentTag == toTagU16( SensoryTag::AmbushBehind ) )
									   ? ambushSrc
									   : ( bestBelief ? bestBelief->sourceEntity : Entity{} );
				ev.posM[0] = emergentPos.x;
				ev.posM[1] = emergentPos.y;
				ev.posM[2] = emergentPos.z;
				ev.uncertaintyRadiusM = bestBelief ? bestBelief->uncertaintyRadiusM : 1.0f;
				ev.confidence01 = detail::clamp01(
					emergentConf *
					( emergentTag == toTagU16( SensoryTag::SensoryOverload ) ? 1.0f : overloadDegrade ) );
				ev.overloadLevel01 = comp.overloadLevel01;
				ev.modalityMask = emergentModMask;
				ev.semanticTag = emergentTag;
				ev.isEmergent = 1u;
			} else {
				ev.primarySource = bestBelief->sourceEntity;
				ev.posM[0] = bestBelief->posM[0];
				ev.posM[1] = bestBelief->posM[1];
				ev.posM[2] = bestBelief->posM[2];
				ev.uncertaintyRadiusM = bestBelief->uncertaintyRadiusM;
				ev.confidence01 = detail::clamp01( bestBelief->confidence01() * overloadDegrade );
				ev.overloadLevel01 = comp.overloadLevel01;
				ev.modalityMask = bestBelief->modalityMask;
				ev.semanticTag = bestBelief->semanticTag;
				ev.isEmergent = 0u;
			}
			w.outEvent = ev;
		}
	}

public:
	explicit SensoryCortexSystem( const SensoryCortexConfig& cfg = {} ) : cfg_( cfg ) {
		reserve( cfg_.maxEntities, cfg_.maxIncomingObservations );
	}

	void reserve( size_t maxEntities, size_t maxIncoming ) {
		maxBeliefsPerEntity_ = std::clamp<uint32_t>( cfg_.maxFusedBeliefsPerEntity, 1u, 64u );
		maxObsPerEntity_ = std::clamp<uint32_t>( cfg_.maxObsPerEntityPerTick, 1u, 256u );
		profiles_.reserve( 32u );
		work_.resize( maxEntities );
		incomingFlat_.resize( maxEntities * maxObsPerEntity_ );
		const uint32_t hashSz = nextPow2AtLeast( maxEntities * 2u + 8u );
		workHash_.assign( hashSz, WorkHashEntry{} );
		workHashMask_ = hashSz - 1u;
		tickEpoch_ = 0u;
		stagedObs_.resize( maxIncoming );
		const size_t stride = extraBeliefStride();
		if ( stride > 0u ) {
			const size_t rowCap = std::max<size_t>( 1u, maxEntities );
			extraBeliefsByRow_.assign( rowCap * stride, FusedBelief{} );
			extraRowMeta_.assign( rowCap, ExtraRowMeta{} );
			const uint32_t exHashSz = nextPow2AtLeast( rowCap * 2u + 8u );
			extraRowHash_.assign( exHashSz, kNoSlot );
			extraRowHashMask_ = exHashSz - 1u;
			extraRowsUsed_ = 0u;
		} else {
			extraBeliefsByRow_.clear();
			extraRowMeta_.clear();
			extraRowHash_.clear();
			extraRowHashMask_ = 0u;
			extraRowsUsed_ = 0u;
		}
	}

	[[nodiscard]] const FusedBelief* primaryEntityBelief( const Registry& registry,
														  Entity observer ) const noexcept {
		const auto* comp = registry.get<SensoryCortexComponent>( observer );
		if ( !comp )
			return nullptr;
		const uint32_t row = findExtraRow( observer );
		const uint32_t n = effectiveBeliefSlotsForRow( row );
		const FusedBelief* best = nullptr;
		for ( uint32_t bi = 0u; bi < n; ++bi ) {
			const auto& b = beliefSlotByRow( row, *comp, bi );
			if ( !b.isActive() )
				continue;
			if ( best == nullptr || b.salienceQ16 > best->salienceQ16 ||
				 ( b.salienceQ16 == best->salienceQ16 && b.logOdds > best->logOdds ) ) {
				best = &b;
			}
		}
		return best;
	}

	[[nodiscard]] const FusedBelief* findEntityBeliefByTag( const Registry& registry, Entity observer,
															SensoryTag tag ) const noexcept {
		const auto* comp = registry.get<SensoryCortexComponent>( observer );
		if ( !comp )
			return nullptr;
		const uint16_t raw = toTagU16( tag );
		const uint32_t row = findExtraRow( observer );
		const uint32_t n = effectiveBeliefSlotsForRow( row );
		for ( uint32_t bi = 0u; bi < n; ++bi ) {
			const auto& b = beliefSlotByRow( row, *comp, bi );
			if ( b.isActive() && b.semanticTag == raw )
				return &b;
		}
		return nullptr;
	}

	[[nodiscard]] const FusedBelief* findEntityBeliefBySource( const Registry& registry, Entity observer,
															   Entity source ) const noexcept {
		const auto* comp = registry.get<SensoryCortexComponent>( observer );
		if ( !comp )
			return nullptr;
		const uint32_t row = findExtraRow( observer );
		const uint32_t n = effectiveBeliefSlotsForRow( row );
		for ( uint32_t bi = 0u; bi < n; ++bi ) {
			const auto& b = beliefSlotByRow( row, *comp, bi );
			if ( b.isActive() && b.sourceEntity == source )
				return &b;
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t activeEntityBeliefCount( const Registry& registry, Entity observer ) const noexcept {
		const auto* comp = registry.get<SensoryCortexComponent>( observer );
		if ( !comp )
			return 0u;
		const uint32_t row = findExtraRow( observer );
		const uint32_t n = effectiveBeliefSlotsForRow( row );
		uint32_t cnt = 0u;
		for ( uint32_t bi = 0u; bi < n; ++bi ) {
			if ( beliefSlotByRow( row, *comp, bi ).isActive() )
				++cnt;
		}
		return cnt;
	}

	template <class Fn>
	void forEachEntityBelief( const Registry& registry, Entity observer, Fn&& fn ) const noexcept {
		const auto* comp = registry.get<SensoryCortexComponent>( observer );
		if ( !comp )
			return;
		const uint32_t row = findExtraRow( observer );
		const uint32_t n = effectiveBeliefSlotsForRow( row );
		for ( uint32_t bi = 0u; bi < n; ++bi ) {
			const auto& b = beliefSlotByRow( row, *comp, bi );
			if ( b.isActive() )
				fn( b );
		}
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<SensoryStimulusEvent>();
		bus.registerEvent<CortexFusedCueEvent>();
	}

	uint16_t registerProfile( const CortexProfile& prof ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &prof, sizeof( CortexProfile ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( profiles_.size() );
		profiles_.push_back( prof );
		return idx;
	}

	void clearStagedObservations() noexcept { stagedCount_ = 0u; }

	[[nodiscard]] ObservationAdmission trySubmitObservation( const SensoryObservation& obs ) noexcept {
		const bool finitePayload =
			std::isfinite( obs.estimatedPos[0] ) && std::isfinite( obs.estimatedPos[1] ) &&
			std::isfinite( obs.estimatedPos[2] ) && std::isfinite( obs.intensity ) &&
			std::isfinite( obs.confidence ) && std::isfinite( obs.uncertaintyRadiusM );
		if ( !obs.isValid() || !finitePayload ) {
			++deliveryStats_.lastInvalidRejected;
			++deliveryStats_.totalInvalidRejected;
			return ObservationAdmission::RejectedInvalid;
		}
		if ( stagedCount_ >= stagedObs_.size() ) {
			++deliveryStats_.lastSaturationRejected;
			++deliveryStats_.totalSaturationRejected;
			return ObservationAdmission::RejectedSaturated;
		}
		stagedObs_[stagedCount_++] = obs;
		++deliveryStats_.lastAccepted;
		return ObservationAdmission::Accepted;
	}

	bool submitObservation( const SensoryObservation& obs ) noexcept {
		return trySubmitObservation( obs ) == ObservationAdmission::Accepted;
	}

	void submitObservations( std::span<const SensoryObservation> obsSpan ) noexcept {
		for ( size_t i = 0u; i < obsSpan.size(); ++i ) {
			const ObservationAdmission adm = trySubmitObservation( obsSpan[i] );
			if ( adm == ObservationAdmission::RejectedSaturated ) {
				const size_t remainingAfter = obsSpan.size() - i - 1u;
				deliveryStats_.lastSaturationRejected += static_cast<uint32_t>( remainingAfter );
				deliveryStats_.totalSaturationRejected += static_cast<uint64_t>( remainingAfter );
				break;
			}
		}
	}

	// Zero-allocation EventBus peek + per-accepted-item cursor advancement feeding SensoryStimulusEvent
	// into Cortex without ever dropping the unprocessed event tail on staging saturation!
	size_t drainFromEventBus( engine::events::EventBus& bus,
							  engine::events::EventCursor<SensoryStimulusEvent>& cursor ) noexcept {
		deliveryStats_.lastBusPeekErrors = 0u;
		deliveryStats_.lastBusSaturationDeferred = 0u;
		auto res = bus.tryPeek<SensoryStimulusEvent>( cursor );
		if ( !res ) {
			deliveryStats_.lastBusError = res.error();
			++deliveryStats_.lastBusPeekErrors;
			++deliveryStats_.totalBusPeekErrors;
			return 0u;
		}
		const auto slice = res.value();
		size_t accepted = 0u;
		size_t advanced = 0u;
		for ( size_t i = 0u; i < slice.size(); ++i ) {
			const ObservationAdmission adm = trySubmitObservation( slice[i].payload.observation );
			if ( adm == ObservationAdmission::Accepted ) {
				++accepted;
				++advanced;
			} else if ( adm == ObservationAdmission::RejectedInvalid ) {
				// Advance past corrupt/invalid event so it never wedges valid events behind it.
				++advanced;
			} else {
				// Staging saturated: stop WITHOUT advancing cursor past i so the unprocessed tail stays intact!
				const size_t deferred = slice.size() - i;
				deliveryStats_.lastBusSaturationDeferred = static_cast<uint32_t>( deferred );
				deliveryStats_.totalBusSaturationDeferred += static_cast<uint64_t>( deferred );
				break;
			}
		}
		cursor.seen += static_cast<uint64_t>( advanced );
		return accepted;
	}

	// Evaluate ONLY entities with SensoryCortexComponent attached (0 cycles for tripwires!).
	// Preserves staged observations on negative/invalid dt and makes same-time dt == 0 observations actionable!
	void tick( Registry& registry, float dtSec, float simTimeSec, engine::events::EventBus* bus = nullptr,
			   engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId domain = engine::events::kGlobalDomain,
			   uint32_t maxThreads = 0u ) noexcept {
		deliveryStats_.lastPerEntitySaturationDropped = 0u;
		deliveryStats_.lastPublishFailures = 0u;
		deliveryStats_.lastPublishSaturationFailures = 0u;

		if ( !std::isfinite( dtSec ) || dtSec < 0.0f ) {
			return;
		}
		if ( dtSec == 0.0f && stagedCount_ == 0u ) {
			return;
		}

		// Advance epoch for O(1) sparse entity-to-work-slot hash (zero allocs, arbitrary Entity::index!)
		if ( ++tickEpoch_ == 0u ) {
			for ( auto& ent : workHash_ )
				ent.epoch = 0u;
			tickEpoch_ = 1u;
		}

		// Gather ONLY entities with SensoryCortexComponent + SensoryPoseComponent (0 allocs!)
		workCount_ = 0u;
		registry.view<SensoryCortexComponent, SensoryPoseComponent>(
			[&]( Entity e, const SensoryCortexComponent& comp, const SensoryPoseComponent& pose ) noexcept {
				if ( workCount_ >= work_.size() )
					return;
				const uint32_t slotIdx = static_cast<uint32_t>( workCount_++ );
				auto& w = work_[slotIdx];
				w.entity = e;
				w.pose = pose;
				w.comp = comp;
				w.extraRow = ( extraBeliefStride() > 0u ) ? ensureExtraRow( e ) : kNoSlot;
				w.obsCount = 0u;
				uint16_t mask = 0u;
				if ( registry.has<SightSenseComponent>( e ) )
					mask |= kModalityBitSight;
				if ( registry.has<HearingSenseComponent>( e ) )
					mask |= kModalityBitHearing;
				if ( registry.has<SmellSenseComponent>( e ) )
					mask |= kModalityBitSmell;
				if ( registry.has<TouchSenseComponent>( e ) )
					mask |= kModalityBitTouchAny;
				if ( registry.has<TasteSenseComponent>( e ) )
					mask |= kModalityBitTaste;
				w.attachedMask = mask;
				insertWorkHash( e, slotIdx );
			} );

		if ( workCount_ == 0u ) {
			if ( dtSec > 0.0f )
				stagedCount_ = 0u;
			return;
		}

		// Scatter staged observations into disjoint per-entity buckets (deterministic arrival order)
		for ( size_t s = 0u; s < stagedCount_; ++s ) {
			const auto& obs = stagedObs_[s];
			const uint32_t slotIdx = lookupWorkHash( obs.observerEntity );
			if ( slotIdx == kNoSlot )
				continue;
			auto& w = work_[slotIdx];
			if ( w.entity == obs.observerEntity ) {
				if ( w.obsCount < maxObsPerEntity_ ) {
					workIncoming( slotIdx )[w.obsCount++] = obs;
				} else {
					++deliveryStats_.lastPerEntitySaturationDropped;
					++deliveryStats_.totalPerEntitySaturationDropped;
				}
			}
		}

		// Parallel 18-core Bayesian fusion across all cortex entities!
		const uint32_t effectiveThreads = ( workCount_ >= cfg_.parallelMinEntities ) ? maxThreads : 1u;
		if ( effectiveThreads == 1u || stagedCount_ < 64u ) {
			for ( size_t i = 0u; i < workCount_; ++i )
				fuseOneEntity( i, dtSec, simTimeSec );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				workCount_, 32u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						fuseOneEntity( i, dtSec, simTimeSec );
				},
				effectiveThreads );
		}

		// Deterministic writeback + optional cross-modal Sight focus routing + EventBus publish
		uint16_t order = 0u;
		for ( size_t i = 0u; i < workCount_; ++i ) {
			const auto& w = work_[i];
			(void)registry.replace<SensoryCortexComponent>( w.entity, w.comp );
			if ( w.routeSightFocus == 1u ) {
				(void)registry.edit<SightSenseComponent>( w.entity, [&]( SightSenseComponent& sight ) noexcept {
					sight.setFocusBias( V3{ w.routedFocusDir[0], w.routedFocusDir[1], w.routedFocusDir[2] },
										w.routedFocusWeight );
				} );
			} else if ( w.routeSightFocus == 2u ) {
				(void)registry.edit<SightSenseComponent>(
					w.entity, []( SightSenseComponent& sight ) noexcept { sight.clearFocusBias(); } );
			}
			if ( bus != nullptr && w.hasEvent ) {
				auto pubRes = bus->tryPublish<CortexFusedCueEvent>( simTimeNs, domain, w.outEvent, w.entity,
																	order++ );
				if ( !pubRes ) {
					++deliveryStats_.lastPublishFailures;
					++deliveryStats_.totalPublishFailures;
					if ( pubRes.error() == engine::events::EventError::StagingOverflow )
						++deliveryStats_.lastPublishSaturationFailures;
				}
			}
		}

		stagedCount_ = 0u;
	}

	// Instance bridge exporting BOTH inline and sideband extraBeliefs_ (+ optional extra Taste aversions)
	// to any HTN WorldState instantiation!
	template <class WorldStateT>
	void syncSystemToHtnWorldState( const Registry& registry, WorldStateT& ws,
									const CortexHtnRelations& rels = {},
									const GustatorySystem* tasteSys = nullptr ) const noexcept {
		(void)ws.retractMatching( rels.perceivesSource, 4u );
		(void)ws.retractMatching( rels.fusedHypothesis, 4u );
		(void)ws.retractMatching( rels.attentionBearing, 4u );
		(void)ws.retractMatching( rels.sensoryOverload, 2u );
		(void)ws.retractMatching( rels.avoidsChemical, 2u );

		registry.view<SensoryCortexComponent>( [&]( Entity e, const SensoryCortexComponent& cx ) noexcept {
			if ( !cx.isEnabled() )
				return;
			const uint32_t eid = e.index;
			if ( cx.attentionSalience01 > 0.10f ) {
				(void)ws.assertFact( rels.attentionBearing, 4u, eid,
									 engine::ai::encodeHtnCoordM( cx.attentionDir[0] ),
									 engine::ai::encodeHtnCoordM( cx.attentionDir[1] ),
									 engine::ai::encodeHtnCoordM( cx.attentionDir[2] ) );
			}
			if ( cx.overloadLevel01 > 0.10f ) {
				const uint32_t perm = static_cast<uint32_t>( std::lround( cx.overloadLevel01 * 1000.0f ) );
				(void)ws.assertFact( rels.sensoryOverload, 2u, eid, perm );
			}
			const FusedBelief* pb = primaryEntityBelief( registry, e );
			if ( cx.hasEmergentHypothesis() ) {
				const uint32_t confPerm =
					static_cast<uint32_t>( std::lround( cx.emergentConfidence01() * 1000.0f ) );
				const uint32_t uncCm =
					pb ? static_cast<uint32_t>( std::lround( pb->uncertaintyRadiusM * 100.0f ) ) : 100u;
				(void)ws.assertFact( rels.fusedHypothesis, 4u, eid, cx.emergentHypothesisTag, confPerm, uncCm );
			}
			forEachEntityBelief( registry, e, [&]( const FusedBelief& b ) noexcept {
				const uint32_t confPerm = static_cast<uint32_t>( std::lround( b.confidence01() * 1000.0f ) );
				if ( static_cast<bool>( b.sourceEntity ) ) {
					(void)ws.assertFact( rels.perceivesSource, 4u, eid, b.sourceEntity.index, b.modalityMask,
										 confPerm );
				}
			} );
			if ( tasteSys != nullptr ) {
				tasteSys->forEachEntityAversion( registry, e, [&]( const TasteAversionEntry& av ) noexcept {
					if ( av.chemicalSignatureId != 0u && av.aversion01() >= 0.35f )
						(void)ws.assertFact( rels.avoidsChemical, 2u, eid, av.chemicalSignatureId );
				} );
			} else if ( const auto* taste = registry.get<TasteSenseComponent>( e ) ) {
				for ( const auto& av : taste->aversionRing ) {
					if ( av.chemicalSignatureId != 0u && av.aversion01() >= 0.35f )
						(void)ws.assertFact( rels.avoidsChemical, 2u, eid, av.chemicalSignatureId );
				}
			}
		} );
	}

	// Direct zero-allocation bridge to engine::ai::htn::WorldState!
	static void syncToHtnWorldState( const Registry& registry, engine::ai::htn::WorldState& ws,
									 const CortexHtnRelations& rels = {} ) noexcept {
		(void)ws.retractMatching( rels.perceivesSource, 4u );
		(void)ws.retractMatching( rels.fusedHypothesis, 4u );
		(void)ws.retractMatching( rels.attentionBearing, 4u );
		(void)ws.retractMatching( rels.sensoryOverload, 2u );
		(void)ws.retractMatching( rels.avoidsChemical, 2u );

		registry.view<SensoryCortexComponent>( [&]( Entity e, const SensoryCortexComponent& cx ) noexcept {
			if ( !cx.isEnabled() )
				return;
			const uint32_t eid = e.index;
			if ( cx.attentionSalience01 > 0.10f ) {
				(void)ws.assertFact( rels.attentionBearing, 4u, eid,
									 engine::ai::encodeHtnCoordM( cx.attentionDir[0] ),
									 engine::ai::encodeHtnCoordM( cx.attentionDir[1] ),
									 engine::ai::encodeHtnCoordM( cx.attentionDir[2] ) );
			}
			if ( cx.overloadLevel01 > 0.10f ) {
				const uint32_t perm = static_cast<uint32_t>( std::lround( cx.overloadLevel01 * 1000.0f ) );
				(void)ws.assertFact( rels.sensoryOverload, 2u, eid, perm );
			}
			if ( cx.hasEmergentHypothesis() ) {
				const uint32_t confPerm =
					static_cast<uint32_t>( std::lround( cx.emergentConfidence01() * 1000.0f ) );
				const auto* pb = cx.primaryBelief();
				const uint32_t uncCm =
					pb ? static_cast<uint32_t>( std::lround( pb->uncertaintyRadiusM * 100.0f ) ) : 100u;
				(void)ws.assertFact( rels.fusedHypothesis, 4u, eid, cx.emergentHypothesisTag, confPerm, uncCm );
			}
			for ( const auto& b : cx.beliefs ) {
				if ( !b.isActive() )
					continue;
				const uint32_t confPerm = static_cast<uint32_t>( std::lround( b.confidence01() * 1000.0f ) );
				if ( static_cast<bool>( b.sourceEntity ) ) {
					(void)ws.assertFact( rels.perceivesSource, 4u, eid, b.sourceEntity.index, b.modalityMask,
										 confPerm );
				}
			}
			// Optional Taste aversion export (0 cost if TasteSenseComponent is absent!)
			if ( const auto* taste = registry.get<TasteSenseComponent>( e ) ) {
				for ( const auto& av : taste->aversionRing ) {
					if ( av.chemicalSignatureId != 0u && av.aversion01() >= 0.35f )
						(void)ws.assertFact( rels.avoidsChemical, 2u, eid, av.chemicalSignatureId );
				}
			}
		} );
	}

	[[nodiscard]] const CortexDeliveryStats& deliveryStats() const noexcept { return deliveryStats_; }
	[[nodiscard]] size_t stagedObservationCount() const noexcept { return stagedCount_; }
	[[nodiscard]] size_t profileCount() const noexcept { return profiles_.size(); }
	[[nodiscard]] size_t lastEvaluatedCount() const noexcept { return workCount_; }
	[[nodiscard]] const SensoryCortexConfig& config() const noexcept { return cfg_; }
	static constexpr size_t bytesPerComponent() noexcept { return sizeof( SensoryCortexComponent ); }
};

} // namespace engine::ai::senses
