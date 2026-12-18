#pragma once

#include "Engine/AI/Senses/SensoryCommon.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>
#include <vector>

namespace engine::ai::senses {

// ============================================================================
// Independent Composable Taste / Gustatory Sense (Contact Chemoreception)
//
// - Evaluates ChemoContactEvent on foraging, biting, drinking, or surface
//   sampling against 7 chemical taste channels:
//     NutrientSweet, Salt, BitterToxin, IronBlood, AshSulfur, OilPoison,
//     PotableWater.
// - Compact 8-entry learned conditioned taste aversion ring (32 B inline!):
//   a foraging rodent tastes poisoned bait once, learns its chemicalSignatureId,
//   and immediately emits an aversive warning / avoids it thereafter!
// - Blood-trail freshness estimation via oxidation kinetics exp(-age / halfLife).
// - Zero steady-state allocations, 0 B and 0 CPU cycles paid when unattached.
// ============================================================================

enum class TasteChannel : uint8_t {
	None = 0u,
	NutrientSweet = 1u,
	Salt = 2u,
	BitterToxin = 3u,
	IronBlood = 4u,
	AshSulfur = 5u,
	OilPoison = 6u,
	PotableWater = 7u,
};

enum class ChemoContactAction : uint8_t {
	Forage = 0u,
	Bite = 1u,
	Drink = 2u,
	SurfaceSample = 3u,
};

struct TasteSenseConfig {
	uint32_t maxTasters = 512u;
	uint32_t maxContactsPerTick = 256u;
	float bloodOxidationHalfLifeSec = 300.0f;
	float toxinLearnThreshold = 0.28f;
	float aversionWarnThreshold = 0.35f;
	float aversionDecayPerHour = 0.02f;
	uint32_t parallelMinTasters = 32u;
	uint32_t aversionRingCapacity = 8u;

	[[nodiscard]] static engine::core::ConfigResult<TasteSenseConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TasteSenseConfig cfg{};
		cfg.maxTasters = r.requireUint( "max_tasters", 1u, 1048576u );
		cfg.maxContactsPerTick = r.requireUint( "max_contacts_per_tick", 1u, 65536u );
		cfg.bloodOxidationHalfLifeSec = r.requireFloat( "blood_oxidation_half_life_sec", 5.0f, 36000.0f );
		cfg.toxinLearnThreshold = r.requireFloat( "toxin_learn_threshold", 0.01f, 1.0f );
		cfg.aversionWarnThreshold = r.requireFloat( "aversion_warn_threshold", 0.05f, 1.0f );
		cfg.aversionDecayPerHour = r.requireFloat( "aversion_decay_per_hour", 0.0f, 1.0f );
		cfg.parallelMinTasters = r.requireUint( "parallel_min_tasters", 1u, 65536u );
		if ( obj.contains( "aversion_ring_capacity" ) )
			cfg.aversionRingCapacity = r.requireUint( "aversion_ring_capacity", 1u, 256u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<TasteSenseConfig>( std::move( st ).error() );
		return engine::core::configOk<TasteSenseConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TasteSenseConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TasteSenseConfig>( "AI/Senses/TasteSense" );
	}
};

// Chemical profile of a sampled surface, food, bait, liquid, or blood drop.
struct MaterialChemicalProfile {
	uint16_t chemicalSignatureId = 0u; // Unique substance/bait signature for conditioned aversion
	uint16_t pad = 0u;
	float nutrientSweet01 = 0.0f;
	float salt01 = 0.0f;
	float bitterToxin01 = 0.0f;
	float ironBlood01 = 0.0f;
	float ashSulfur01 = 0.0f;
	float oilPoison01 = 0.0f;
	float potableWater01 = 0.0f;
	float sampleAgeSec = 0.0f; // Age of blood drop or residue for freshness estimation

	static constexpr MaterialChemicalProfile poisonedBait( uint16_t sigId, float sweet = 0.70f,
														   float toxin = 0.65f ) noexcept {
		MaterialChemicalProfile p{};
		p.chemicalSignatureId = sigId;
		p.nutrientSweet01 = sweet;
		p.bitterToxin01 = toxin;
		return p;
	}

	static constexpr MaterialChemicalProfile freshFood( uint16_t sigId, float sweet = 0.80f,
														float salt = 0.25f ) noexcept {
		MaterialChemicalProfile p{};
		p.chemicalSignatureId = sigId;
		p.nutrientSweet01 = sweet;
		p.salt01 = salt;
		return p;
	}

	static constexpr MaterialChemicalProfile bloodTrail( uint16_t sigId, float ageSec,
														 float concentration01 = 0.85f ) noexcept {
		MaterialChemicalProfile p{};
		p.chemicalSignatureId = sigId;
		p.ironBlood01 = concentration01;
		p.salt01 = 0.20f;
		p.sampleAgeSec = ageSec;
		return p;
	}

	static constexpr MaterialChemicalProfile cleanWater( uint16_t sigId ) noexcept {
		MaterialChemicalProfile p{};
		p.chemicalSignatureId = sigId;
		p.potableWater01 = 0.95f;
		return p;
	}

	static constexpr MaterialChemicalProfile oiledToxicPuddle( uint16_t sigId ) noexcept {
		MaterialChemicalProfile p{};
		p.chemicalSignatureId = sigId;
		p.oilPoison01 = 0.78f;
		p.ashSulfur01 = 0.35f;
		p.potableWater01 = 0.10f;
		return p;
	}
};

struct ChemoContactEvent {
	Entity tasterEntity{};
	Entity sourceEntity{};
	V3 samplePosM{ 0.0f, 0.0f, 0.0f };
	ChemoContactAction action = ChemoContactAction::Forage;
	uint8_t pad[3]{};
	MaterialChemicalProfile profile{};
};

// Compact 4-byte learned flavor-aversion ring entry (8 entries = 32 B!).
struct TasteAversionEntry {
	uint16_t chemicalSignatureId = 0u;
	uint16_t aversionQ16 = 0u; // [0..65535] -> [0..1]

	[[nodiscard]] float aversion01() const noexcept {
		return static_cast<float>( aversionQ16 ) * ( 1.0f / 65535.0f );
	}
	void setAversion01( float v ) noexcept {
		aversionQ16 = static_cast<uint16_t>( std::lround( detail::clamp01( v ) * 65535.0f ) );
	}
};
static_assert( sizeof( TasteAversionEntry ) == 4u );
static_assert( std::is_trivially_copyable_v<TasteAversionEntry> );

// Shared immutable species gustatory Resource (deduplicated once per species).
struct TasteProfile {
	float bitterSensitivity = 1.0f;
	float sweetAffinity = 1.0f;
	float bloodAffinity = 0.5f;
	float saltAffinity = 0.6f;
	float poisonSensitivity = 1.0f;
	float learningRate = 0.85f; // Single-trial Garcia-effect conditioned taste aversion!
	float detectionThreshold = 0.08f;

	static constexpr TasteProfile foragingRodent() noexcept {
		TasteProfile p{};
		p.bitterSensitivity = 1.50f;
		p.sweetAffinity = 1.35f;
		p.bloodAffinity = 0.75f;
		p.poisonSensitivity = 1.60f;
		p.learningRate = 0.92f; // Rodents form rapid 1-trial bait-shyness!
		p.detectionThreshold = 0.06f;
		return p;
	}

	static constexpr TasteProfile predatorTracker() noexcept {
		TasteProfile p{};
		p.bitterSensitivity = 1.15f;
		p.sweetAffinity = 0.55f;
		p.bloodAffinity = 1.85f; // Acute blood-trail sampling & freshness estimation!
		p.poisonSensitivity = 1.25f;
		p.learningRate = 0.80f;
		p.detectionThreshold = 0.05f;
		return p;
	}

	static constexpr TasteProfile humanStandard() noexcept { return TasteProfile{}; }
};

// Compact 72-byte per-entity Taste component INCLUDING 8-entry learned aversion ring!
struct TasteSenseComponent {
	using Traits = engine::ecs::TraitsList<SensoryReceiverTrait, TasteSenseTrait>;
	using Handles = engine::ecs::Messages<QuerySensoryStatusMsg>;

	static constexpr size_t kAversionRingSize = 8u;
	static constexpr uint16_t kFlagEnabled = 1u << 0u;
	static constexpr uint16_t kFlagTastedThisTick = 1u << 1u;
	static constexpr uint16_t kFlagAversiveWarning = 1u << 2u;
	static constexpr uint16_t kFlagToxicDetected = 1u << 3u;
	static constexpr uint16_t kFlagPotableFound = 1u << 4u;
	static constexpr uint16_t kFlagBloodSampled = 1u << 5u;

	uint16_t profileIdx = 0u;										  //  2 B
	uint16_t flags = kFlagEnabled;									  //  2 B
	uint8_t aversionWriteCursor = 0u;								  //  1 B
	TasteChannel dominantChannel = TasteChannel::None;				  //  1 B
	uint16_t lastChemicalTag = 0u;									  //  2 B
	uint16_t lastSignatureId = 0u;									  //  2 B
	uint16_t pad0 = 0u;												  //  2 B
	float lastPalatability = 0.0f;									  //  4 B [-1..+1]
	float bloodFreshness01 = 0.0f;									  //  4 B [0..1]
	float intensity = 0.0f;											  //  4 B
	float confidence = 0.0f;										  //  4 B
	float lastTastedTimeSec = -1.0f;								  //  4 B
	Entity lastSampleSource{};										  //  8 B
	std::array<TasteAversionEntry, kAversionRingSize> aversionRing{}; // 32 B

	[[nodiscard]] bool isEnabled() const noexcept { return ( flags & kFlagEnabled ) != 0u; }
	[[nodiscard]] bool tastedThisTick() const noexcept { return ( flags & kFlagTastedThisTick ) != 0u; }
	[[nodiscard]] bool hasAversiveWarning() const noexcept { return ( flags & kFlagAversiveWarning ) != 0u; }
	[[nodiscard]] bool detectedToxin() const noexcept { return ( flags & kFlagToxicDetected ) != 0u; }

	[[nodiscard]] float queryAversion01( uint16_t sigId ) const noexcept {
		if ( sigId == 0u )
			return 0.0f;
		for ( const auto& e : aversionRing ) {
			if ( e.chemicalSignatureId == sigId )
				return e.aversion01();
		}
		return 0.0f;
	}

	[[nodiscard]] bool isSignatureAversive( uint16_t sigId, float threshold = 0.35f ) const noexcept {
		return queryAversion01( sigId ) >= threshold;
	}

	void learnAversion( uint16_t sigId, float strength01 ) noexcept {
		if ( sigId == 0u || strength01 <= 0.0f )
			return;
		for ( auto& e : aversionRing ) {
			if ( e.chemicalSignatureId == sigId ) {
				e.setAversion01( std::max( e.aversion01(), detail::clamp01( strength01 ) ) );
				return;
			}
		}
		// Fill first empty slot if available, otherwise overwrite ring cursor
		for ( auto& e : aversionRing ) {
			if ( e.chemicalSignatureId == 0u ) {
				e.chemicalSignatureId = sigId;
				e.setAversion01( strength01 );
				return;
			}
		}
		auto& slot = aversionRing[aversionWriteCursor % kAversionRingSize];
		slot.chemicalSignatureId = sigId;
		slot.setAversion01( strength01 );
		aversionWriteCursor = static_cast<uint8_t>( ( aversionWriteCursor + 1u ) % kAversionRingSize );
	}

	[[nodiscard]] auto receive( const QuerySensoryStatusMsg&, const SensoryStatusSummary& prior ) const {
		SensoryStatusSummary next = prior;
		next.attachedModalityMask |= kModalityBitTaste;
		if ( tastedThisTick() ) {
			next.activeStimulusMask |= kModalityBitTaste;
			if ( confidence > next.peakConfidence ||
				 ( confidence == next.peakConfidence && intensity > next.peakIntensity ) ) {
				next.peakIntensity = intensity;
				next.peakConfidence = confidence;
				next.dominantModality = SenseModality::Taste;
			}
		}
		return engine::fx::succeed<engine::fx::Never, SensoryQueryServices>( next );
	}
};
static_assert( sizeof( TasteSenseComponent ) == 72u );
static_assert( std::is_trivially_copyable_v<TasteSenseComponent> );

class GustatorySystem {
	static constexpr uint32_t kNoRow = 0xFFFFFFFFu;

	struct TasterWork {
		Entity entity{};
		SensoryPoseComponent pose{};
		TasteSenseComponent comp{};
		uint32_t entityRow = kNoRow;
		SensoryObservation primaryObs{};
	};

	struct TasterRowMeta {
		Entity entity{};
		uint32_t lastEpoch = 0u;
		uint16_t extraCursor = 0u;
		uint16_t pad = 0u;
	};

	// High-precision FP32 shadow state preventing Q16 rounding freeze under 1 Hz / 240 Hz ticks
	// while preserving compact 4 B TasteAversionEntry & 72 B TasteSenseComponent!
	struct AversionDecayShadow {
		float exact01 = 0.0f;
		uint16_t sigId = 0u;
		uint16_t lastWrittenQ16 = 0u;
	};

	TasteSenseConfig cfg_{};
	uint32_t aversionCap_ = static_cast<uint32_t>( TasteSenseComponent::kAversionRingSize );
	std::vector<TasteProfile> profiles_{};
	std::vector<TasterWork> work_{};
	size_t workCount_ = 0u;
	std::vector<ChemoContactEvent> contacts_{};
	size_t contactCount_ = 0u;
	ObservationStream observations_{};

	// Generation-checked pooled per-taster table (supports arbitrary sparse Entity::index & clean recycle!)
	std::vector<TasterRowMeta> rowMeta_{};
	std::vector<uint32_t> rowHash_{};
	uint32_t rowHashMask_ = 0u;
	uint32_t rowsUsed_ = 0u;
	uint32_t tickEpoch_ = 0u;
	std::vector<AversionDecayShadow> decayShadow_{}; // rowCap * aversionCap_
	// Optional sideband aversion storage ONLY allocated when cfg_.aversionRingCapacity > 8 (0 B at default!).
	std::vector<TasteAversionEntry> extraAversions_{};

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

	void clearRowData( uint32_t row ) noexcept {
		const size_t stride = extraAversionStride();
		if ( stride > 0u ) {
			TasteAversionEntry* dst = extraAversions_.data() + size_t( row ) * stride;
			for ( size_t k = 0u; k < stride; ++k )
				dst[k] = TasteAversionEntry{};
		}
		AversionDecayShadow* sh = decayShadow_.data() + size_t( row ) * aversionCap_;
		for ( uint32_t k = 0u; k < aversionCap_; ++k )
			sh[k] = AversionDecayShadow{};
		rowMeta_[row].extraCursor = 0u;
	}

	void rebuildRowHash() noexcept {
		std::fill( rowHash_.begin(), rowHash_.end(), kNoRow );
		for ( uint32_t r = 0u; r < rowsUsed_; ++r ) {
			if ( !static_cast<bool>( rowMeta_[r].entity ) )
				continue;
			uint32_t pos = hashEntityIdx( rowMeta_[r].entity.index ) & rowHashMask_;
			while ( rowHash_[pos] != kNoRow )
				pos = ( pos + 1u ) & rowHashMask_;
			rowHash_[pos] = r;
		}
	}

	[[nodiscard]] uint32_t findEntityRow( Entity e ) const noexcept {
		if ( rowHash_.empty() || !static_cast<bool>( e ) )
			return kNoRow;
		uint32_t pos = hashEntityIdx( e.index ) & rowHashMask_;
		for ( uint32_t probe = 0u; probe <= rowHashMask_; ++probe ) {
			const uint32_t row = rowHash_[pos];
			if ( row == kNoRow )
				return kNoRow;
			if ( rowMeta_[row].entity == e )
				return row;
			pos = ( pos + 1u ) & rowHashMask_;
		}
		return kNoRow;
	}

	[[nodiscard]] uint32_t ensureEntityRow( Entity e ) noexcept {
		if ( rowHash_.empty() || !static_cast<bool>( e ) )
			return kNoRow;
		uint32_t pos = hashEntityIdx( e.index ) & rowHashMask_;
		for ( uint32_t probe = 0u; probe <= rowHashMask_; ++probe ) {
			const uint32_t row = rowHash_[pos];
			if ( row == kNoRow ) {
				if ( rowsUsed_ < rowMeta_.size() ) {
					const uint32_t newRow = rowsUsed_++;
					rowMeta_[newRow] = TasterRowMeta{ e, tickEpoch_, 0u, 0u };
					rowHash_[pos] = newRow;
					clearRowData( newRow );
					return newRow;
				}
				break;
			}
			if ( rowMeta_[row].entity.index == e.index ) {
				if ( rowMeta_[row].entity.generation != e.generation ) {
					clearRowData( row );
					rowMeta_[row].entity = e;
				}
				rowMeta_[row].lastEpoch = tickEpoch_;
				return row;
			}
			pos = ( pos + 1u ) & rowHashMask_;
		}
		uint32_t evictRow = kNoRow;
		for ( uint32_t r = 0u; r < rowsUsed_; ++r ) {
			if ( rowMeta_[r].lastEpoch == tickEpoch_ )
				continue;
			if ( evictRow == kNoRow || rowMeta_[r].lastEpoch < rowMeta_[evictRow].lastEpoch )
				evictRow = r;
		}
		if ( evictRow == kNoRow )
			return kNoRow;
		rowMeta_[evictRow] = TasterRowMeta{ e, tickEpoch_, 0u, 0u };
		clearRowData( evictRow );
		rebuildRowHash();
		return evictRow;
	}

	[[nodiscard]] size_t extraAversionStride() const noexcept {
		return aversionCap_ > TasteSenseComponent::kAversionRingSize
				   ? size_t( aversionCap_ - TasteSenseComponent::kAversionRingSize )
				   : 0u;
	}

	[[nodiscard]] float queryCombinedAversionByRow( uint32_t row, const TasteSenseComponent& comp,
													uint16_t sigId ) const noexcept {
		if ( sigId == 0u )
			return 0.0f;
		const float inl = comp.queryAversion01( sigId );
		if ( inl > 0.0f )
			return inl;
		const size_t stride = extraAversionStride();
		if ( stride == 0u || row == kNoRow )
			return 0.0f;
		const TasteAversionEntry* extraRow = extraAversions_.data() + size_t( row ) * stride;
		for ( size_t k = 0u; k < stride; ++k ) {
			if ( extraRow[k].chemicalSignatureId == sigId )
				return extraRow[k].aversion01();
		}
		return 0.0f;
	}

	void syncShadowSlot( uint32_t row, uint32_t slotIdx, uint16_t sigId, uint16_t q16,
						 float exact01 ) noexcept {
		if ( row == kNoRow || slotIdx >= aversionCap_ )
			return;
		decayShadow_[size_t( row ) * aversionCap_ + slotIdx] = AversionDecayShadow{ exact01, sigId, q16 };
	}

	void learnCombinedAversionByRow( uint32_t row, TasteSenseComponent& comp, uint16_t sigId,
									 float strength01 ) noexcept {
		if ( sigId == 0u || strength01 <= 0.0f )
			return;
		const float clamped = detail::clamp01( strength01 );
		const size_t stride = extraAversionStride();
		if ( stride == 0u || row == kNoRow ) {
			comp.learnAversion( sigId, clamped );
			if ( row != kNoRow ) {
				for ( uint32_t k = 0u; k < TasteSenseComponent::kAversionRingSize; ++k ) {
					if ( comp.aversionRing[k].chemicalSignatureId == sigId ) {
						syncShadowSlot( row, k, sigId, comp.aversionRing[k].aversionQ16,
										comp.aversionRing[k].aversion01() );
						break;
					}
				}
			}
			return;
		}
		for ( uint32_t k = 0u; k < TasteSenseComponent::kAversionRingSize; ++k ) {
			auto& entry = comp.aversionRing[k];
			if ( entry.chemicalSignatureId == sigId ) {
				const float next = std::max( entry.aversion01(), clamped );
				entry.setAversion01( next );
				syncShadowSlot( row, k, sigId, entry.aversionQ16, next );
				return;
			}
		}
		TasteAversionEntry* extraRow = extraAversions_.data() + size_t( row ) * stride;
		for ( size_t k = 0u; k < stride; ++k ) {
			if ( extraRow[k].chemicalSignatureId == sigId ) {
				const float next = std::max( extraRow[k].aversion01(), clamped );
				extraRow[k].setAversion01( next );
				syncShadowSlot( row, uint32_t( TasteSenseComponent::kAversionRingSize + k ), sigId,
								extraRow[k].aversionQ16, next );
				return;
			}
		}
		for ( uint32_t k = 0u; k < TasteSenseComponent::kAversionRingSize; ++k ) {
			auto& entry = comp.aversionRing[k];
			if ( entry.chemicalSignatureId == 0u ) {
				entry.chemicalSignatureId = sigId;
				entry.setAversion01( clamped );
				syncShadowSlot( row, k, sigId, entry.aversionQ16, clamped );
				return;
			}
		}
		for ( size_t k = 0u; k < stride; ++k ) {
			if ( extraRow[k].chemicalSignatureId == 0u ) {
				extraRow[k].chemicalSignatureId = sigId;
				extraRow[k].setAversion01( clamped );
				syncShadowSlot( row, uint32_t( TasteSenseComponent::kAversionRingSize + k ), sigId,
								extraRow[k].aversionQ16, clamped );
				return;
			}
		}
		uint16_t& cur = rowMeta_[row].extraCursor;
		const uint32_t total = aversionCap_;
		const uint32_t slotIdx = cur % total;
		cur = static_cast<uint16_t>( ( slotIdx + 1u ) % total );
		auto& slot = ( slotIdx < TasteSenseComponent::kAversionRingSize )
						 ? comp.aversionRing[slotIdx]
						 : extraRow[slotIdx - TasteSenseComponent::kAversionRingSize];
		slot.chemicalSignatureId = sigId;
		slot.setAversion01( clamped );
		syncShadowSlot( row, slotIdx, sigId, slot.aversionQ16, clamped );
	}

	void evaluateTaster( size_t idx, float dtSec, const SensoryEnvironment& env ) noexcept {
		auto& w = work_[idx];
		auto& comp = w.comp;
		const uint32_t row = w.entityRow;
		w.primaryObs = SensoryObservation{};

		comp.flags = static_cast<uint16_t>( comp.flags & TasteSenseComponent::kFlagEnabled );
		if ( !comp.isEnabled() || comp.profileIdx >= profiles_.size() )
			return;

		const TasteProfile& prof = profiles_[comp.profileIdx];

		// High-precision forgetting of old taste aversions over hours (exact at 1 Hz and 240 Hz!)
		if ( cfg_.aversionDecayPerHour > 0.0f && dtSec > 0.0f ) {
			const double decay =
				std::exp( -double( cfg_.aversionDecayPerHour ) * ( double( dtSec ) / 3600.0 ) );
			auto decaySlot = [&]( TasteAversionEntry& entry, uint32_t slotIdx ) noexcept {
				if ( entry.chemicalSignatureId == 0u ) {
					if ( row != kNoRow && slotIdx < aversionCap_ )
						decayShadow_[size_t( row ) * aversionCap_ + slotIdx] = AversionDecayShadow{};
					return;
				}
				double cur = double( entry.aversion01() );
				if ( row != kNoRow && slotIdx < aversionCap_ ) {
					const auto& sh = decayShadow_[size_t( row ) * aversionCap_ + slotIdx];
					if ( sh.sigId == entry.chemicalSignatureId && sh.lastWrittenQ16 == entry.aversionQ16 )
						cur = double( sh.exact01 );
				}
				const double next = cur * decay;
				if ( next < 0.02 ) {
					entry.chemicalSignatureId = 0u;
					entry.aversionQ16 = 0u;
					if ( row != kNoRow && slotIdx < aversionCap_ )
						decayShadow_[size_t( row ) * aversionCap_ + slotIdx] = AversionDecayShadow{};
				} else {
					const float nextF = static_cast<float>( next );
					entry.setAversion01( nextF );
					syncShadowSlot( row, slotIdx, entry.chemicalSignatureId, entry.aversionQ16, nextF );
				}
			};
			for ( uint32_t k = 0u; k < TasteSenseComponent::kAversionRingSize; ++k )
				decaySlot( comp.aversionRing[k], k );
			const size_t stride = extraAversionStride();
			if ( stride > 0u && row != kNoRow ) {
				TasteAversionEntry* extraRow = extraAversions_.data() + size_t( row ) * stride;
				for ( size_t k = 0u; k < stride; ++k )
					decaySlot( extraRow[k], uint32_t( TasteSenseComponent::kAversionRingSize + k ) );
			}
		}

		// Find most salient ChemoContactEvent targeting this entity
		const ChemoContactEvent* chosen = nullptr;
		float bestSalience = 0.0f;
		for ( size_t c = 0u; c < contactCount_; ++c ) {
			if ( contacts_[c].tasterEntity != w.entity )
				continue;
			const auto& p = contacts_[c].profile;
			const float sal = std::max( { p.nutrientSweet01, p.salt01, p.bitterToxin01 * prof.bitterSensitivity,
										  p.ironBlood01 * prof.bloodAffinity, p.ashSulfur01,
										  p.oilPoison01 * prof.poisonSensitivity, p.potableWater01 } );
			if ( sal >= prof.detectionThreshold && sal > bestSalience ) {
				bestSalience = sal;
				chosen = &contacts_[c];
			}
		}

		if ( chosen == nullptr ) {
			comp.intensity = 0.0f;
			comp.confidence = 0.0f;
			return;
		}

		const auto& chem = chosen->profile;
		const float priorAversion = queryCombinedAversionByRow( row, comp, chem.chemicalSignatureId );
		const bool alreadyAversive = ( priorAversion >= cfg_.aversionWarnThreshold );

		// Evaluate per-channel intensities
		const float cSweet = chem.nutrientSweet01 * prof.sweetAffinity;
		const float cSalt = chem.salt01 * prof.saltAffinity;
		const float cBitter = chem.bitterToxin01 * prof.bitterSensitivity;
		const float cBlood = chem.ironBlood01 * prof.bloodAffinity;
		const float cAsh = chem.ashSulfur01;
		const float cOilPoison = chem.oilPoison01 * prof.poisonSensitivity;
		const float cWater = chem.potableWater01;

		const float toxicity = std::max( cBitter, cOilPoison );
		const bool toxicNow = ( toxicity >= cfg_.toxinLearnThreshold );

		// Blood-trail freshness estimation via oxidation kinetics: exp(-age / halfLife * ln(2))
		float bloodFreshness = 0.0f;
		if ( chem.ironBlood01 >= prof.detectionThreshold ) {
			constexpr float kLn2 = 0.69314718f;
			bloodFreshness = std::exp( -kLn2 * std::max( 0.0f, chem.sampleAgeSec ) /
									   std::max( 1.0f, cfg_.bloodOxidationHalfLifeSec ) );
			comp.flags |= TasteSenseComponent::kFlagBloodSampled;
		}
		comp.bloodFreshness01 = bloodFreshness;

		// Single-trial conditioned taste aversion learning when encountering toxins/poisons
		if ( toxicNow && chem.chemicalSignatureId != 0u ) {
			const float learned = detail::clamp01( toxicity * prof.learningRate );
			learnCombinedAversionByRow( row, comp, chem.chemicalSignatureId, learned );
			comp.flags |= TasteSenseComponent::kFlagToxicDetected;
		}

		const float updatedAversion = queryCombinedAversionByRow( row, comp, chem.chemicalSignatureId );
		const bool aversiveWarn =
			alreadyAversive || ( updatedAversion >= cfg_.aversionWarnThreshold ) || toxicNow;
		if ( aversiveWarn )
			comp.flags |= TasteSenseComponent::kFlagAversiveWarning;
		if ( cWater >= 0.45f && !toxicNow && !alreadyAversive )
			comp.flags |= TasteSenseComponent::kFlagPotableFound;

		// Determine dominant channel & semantic tag
		TasteChannel domCh = TasteChannel::None;
		SensoryTag domTag = SensoryTag::None;
		float domVal = 0.0f;

		auto tryChannel = [&]( TasteChannel ch, SensoryTag tag, float v ) noexcept {
			if ( v > domVal ) {
				domVal = v;
				domCh = ch;
				domTag = tag;
			}
		};
		tryChannel( TasteChannel::NutrientSweet, SensoryTag::NutrientSweet, cSweet );
		tryChannel( TasteChannel::Salt, SensoryTag::Salt, cSalt );
		tryChannel( TasteChannel::BitterToxin, SensoryTag::BitterToxin, cBitter );
		tryChannel( TasteChannel::IronBlood, SensoryTag::Blood, cBlood );
		tryChannel( TasteChannel::AshSulfur, SensoryTag::AshSulfur, cAsh );
		tryChannel( TasteChannel::OilPoison, SensoryTag::OilPoison, cOilPoison );
		tryChannel( TasteChannel::PotableWater, SensoryTag::PotableWater, cWater );

		// Conditioned aversion overrides sweet palatability into PoisonedBait warning!
		if ( alreadyAversive ) {
			domTag = SensoryTag::PoisonedBait;
			domVal = std::max( domVal, priorAversion );
		} else if ( toxicNow && chem.nutrientSweet01 > 0.25f ) {
			domTag = SensoryTag::PoisonedBait;
		}

		const float positiveDrive = cSweet + 0.4f * cSalt + 0.6f * cWater + 0.5f * cBlood;
		const float negativeDrive = cBitter * 1.4f + cOilPoison * 1.5f + 0.5f * cAsh + updatedAversion * 1.6f;
		const float palatability = std::clamp( positiveDrive - negativeDrive, -1.0f, 1.0f );

		const float intensity = detail::clamp01( domVal );
		const float confidence = detail::clamp01( 0.65f + 0.35f * intensity );

		comp.flags |= TasteSenseComponent::kFlagTastedThisTick;
		comp.dominantChannel = domCh;
		comp.lastChemicalTag = toTagU16( domTag );
		comp.lastSignatureId = chem.chemicalSignatureId;
		comp.lastPalatability = palatability;
		comp.intensity = intensity;
		comp.confidence = confidence;
		comp.lastTastedTimeSec = env.simTimeSec;
		comp.lastSampleSource = chosen->sourceEntity;

		SensoryObservation obs{};
		obs.observerEntity = w.entity;
		obs.sourceEntity = chosen->sourceEntity;
		obs.setEstimatedPos( chosen->samplePosM );
		obs.setBearing(
			detail::safeNormalize3( chosen->samplePosM - w.pose.positionM(), w.pose.forwardDir() ) );
		obs.uncertaintyRadiusM = 0.05f; // Direct physical contact chemoreception
		obs.intensity = intensity;
		obs.confidence = confidence;
		obs.timestampSec = env.simTimeSec;
		obs.chemicalOrSemanticTag = toTagU16( domTag );
		obs.setAuxMetric( ( domCh == TasteChannel::IronBlood ) ? bloodFreshness : updatedAversion );
		obs.modality = SenseModality::Taste;
		obs.subChannel = static_cast<uint8_t>( domCh );
		obs.flags =
			SensoryObservation::kFlagValid |
			( aversiveWarn ? ( SensoryObservation::kFlagAversive | SensoryObservation::kFlagThreat ) : 0u );
		w.primaryObs = obs;
	}

public:
	explicit GustatorySystem( const TasteSenseConfig& cfg = {} ) : cfg_( cfg ) {
		reserve( cfg_.maxTasters, cfg_.maxContactsPerTick );
	}

	void reserve( size_t maxTasters, size_t maxContacts ) {
		aversionCap_ = std::clamp<uint32_t>( cfg_.aversionRingCapacity, 1u, 256u );
		profiles_.reserve( 32u );
		work_.resize( maxTasters );
		contacts_.resize( maxContacts );
		observations_.reserve( maxTasters );
		const size_t rowCap = std::max<size_t>( 1u, maxTasters );
		rowMeta_.assign( rowCap, TasterRowMeta{} );
		const uint32_t hashSz = nextPow2AtLeast( rowCap * 2u + 8u );
		rowHash_.assign( hashSz, kNoRow );
		rowHashMask_ = hashSz - 1u;
		rowsUsed_ = 0u;
		tickEpoch_ = 0u;
		decayShadow_.assign( rowCap * aversionCap_, AversionDecayShadow{} );
		const size_t stride = extraAversionStride();
		if ( stride > 0u ) {
			extraAversions_.assign( rowCap * stride, TasteAversionEntry{} );
		} else {
			extraAversions_.clear();
		}
	}

	[[nodiscard]] float queryEntityAversion01( const Registry& registry, Entity e,
											   uint16_t sigId ) const noexcept {
		const auto* comp = registry.get<TasteSenseComponent>( e );
		return comp ? queryCombinedAversionByRow( findEntityRow( e ), *comp, sigId ) : 0.0f;
	}

	template <class Fn>
	void forEachEntityAversion( const Registry& registry, Entity e, Fn&& fn ) const noexcept {
		const auto* comp = registry.get<TasteSenseComponent>( e );
		if ( !comp )
			return;
		for ( const auto& av : comp->aversionRing ) {
			if ( av.chemicalSignatureId != 0u )
				fn( av );
		}
		const size_t stride = extraAversionStride();
		const uint32_t row = findEntityRow( e );
		if ( stride > 0u && row != kNoRow ) {
			const TasteAversionEntry* extraRow = extraAversions_.data() + size_t( row ) * stride;
			for ( size_t k = 0u; k < stride; ++k ) {
				if ( extraRow[k].chemicalSignatureId != 0u )
					fn( extraRow[k] );
			}
		}
	}

	bool reinforceEntityMalaiseAversion( Registry& registry, Entity entity, uint16_t chemicalSignatureId,
										 float severity01 ) noexcept {
		return registry.edit<TasteSenseComponent>( entity, [&]( TasteSenseComponent& comp ) noexcept {
			const uint32_t row = ensureEntityRow( entity );
			learnCombinedAversionByRow( row, comp, chemicalSignatureId, severity01 );
		} );
	}

	uint16_t registerProfile( const TasteProfile& prof ) {
		for ( uint16_t i = 0u; i < static_cast<uint16_t>( profiles_.size() ); ++i ) {
			if ( std::memcmp( &profiles_[i], &prof, sizeof( TasteProfile ) ) == 0 )
				return i;
		}
		const uint16_t idx = static_cast<uint16_t>( profiles_.size() );
		profiles_.push_back( prof );
		return idx;
	}

	bool submitContact( const ChemoContactEvent& ev ) noexcept {
		if ( contactCount_ >= contacts_.size() )
			return false;
		contacts_[contactCount_++] = ev;
		return true;
	}

	// Delayed post-ingestive malaise reinforcement (Garcia effect) on a previously sampled signature.
	static bool reinforceMalaiseAversion( Registry& registry, Entity entity, uint16_t chemicalSignatureId,
										  float severity01 ) noexcept {
		return registry.edit<TasteSenseComponent>( entity, [&]( TasteSenseComponent& comp ) noexcept {
			comp.learnAversion( chemicalSignatureId, severity01 );
		} );
	}

	void tick( Registry& registry, float dtSec, const SensoryEnvironment& env,
			   engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
			   engine::events::DomainId domain = engine::events::kGlobalDomain,
			   uint32_t maxThreads = 0u ) noexcept {
		observations_.clear();
		if ( dtSec <= 0.0f ) {
			contactCount_ = 0u;
			return;
		}

		if ( ++tickEpoch_ == 0u )
			tickEpoch_ = 1u;

		workCount_ = 0u;
		registry.view<TasteSenseComponent, SensoryPoseComponent>(
			[&]( Entity e, const TasteSenseComponent& comp, const SensoryPoseComponent& pose ) noexcept {
				if ( workCount_ < work_.size() ) {
					auto& slot = work_[workCount_++];
					slot.entity = e;
					slot.pose = pose;
					slot.comp = comp;
					slot.entityRow = ensureEntityRow( e );
				}
			} );

		if ( workCount_ == 0u ) {
			contactCount_ = 0u;
			return;
		}

		const uint32_t effectiveThreads = ( workCount_ >= cfg_.parallelMinTasters ) ? maxThreads : 1u;
		if ( effectiveThreads == 1u || contactCount_ == 0u ) {
			for ( size_t i = 0u; i < workCount_; ++i )
				evaluateTaster( i, dtSec, env );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				workCount_, 32u,
				[&]( size_t start, size_t end, uint32_t ) noexcept {
					for ( size_t i = start; i < end; ++i )
						evaluateTaster( i, dtSec, env );
				},
				effectiveThreads );
		}

		uint16_t order = 0u;
		for ( size_t i = 0u; i < workCount_; ++i ) {
			const auto& w = work_[i];
			(void)registry.replace<TasteSenseComponent>( w.entity, w.comp );
			if ( w.primaryObs.isValid() ) {
				(void)observations_.push( w.primaryObs );
				if ( bus != nullptr ) {
					(void)bus->tryPublish<SensoryStimulusEvent>(
						simTimeNs, domain, SensoryStimulusEvent{ w.primaryObs }, w.entity, order++ );
				}
			}
		}

		contactCount_ = 0u;
	}

	[[nodiscard]] std::span<const SensoryObservation> observations() const noexcept {
		return observations_.span();
	}
	[[nodiscard]] size_t profileCount() const noexcept { return profiles_.size(); }
	[[nodiscard]] size_t lastEvaluatedCount() const noexcept { return workCount_; }
	[[nodiscard]] const TasteSenseConfig& config() const noexcept { return cfg_; }
	static constexpr size_t bytesPerComponent() noexcept { return sizeof( TasteSenseComponent ); }
};

} // namespace engine::ai::senses
