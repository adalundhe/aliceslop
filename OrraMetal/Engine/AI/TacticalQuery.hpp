#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Navigation/DynamicNavMesh.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

#if defined( __ARM_NEON ) && defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::ai {

using engine::core::V2;
using engine::core::V3;

// ============================================================================
// Decima / Killzone Spatial Tactical Query System (EQS-Class) & Dynamic Cover
//
// - Ruthlessly memory-compact: 48-byte CoverSegment (quantized Q15 normal,
//   cm height, bit-packed flags -> 2.67 cover segments per 128 B cache line!)
//   and ONE shared reusable SoA TacticalQueryScratch pool (~20 KiB total for
//   512 candidates across the entire world, 0 allocations per query).
// - Candidate generators: concentric rings, grid sectors, cover segments,
//   and flanking arcs around threats.
// - Composable weighted evaluators (ARM64 NEON 4-wide SIMD + 18-core parallel):
//   line-of-sight, cover quality (high/low/vantage + lean direction), flanking
//   angle vs threat facing, preferred engagement range band, elevation
//   advantage, ally crowding repulsion, weather/shelter preference, hazard
//   avoidance, travel distance, and optional NavMesh walkability.
// - Dynamic Cover & Vantage Graph with real-time Destruction invalidation
//   (`invalidateCoverInBounds`, `invalidateCoverByStructure`, and EventBus
//   `StructureBreachedEvent` consumption).
// ============================================================================

inline constexpr uint32_t kInvalidCoverIdx = UINT32_MAX;
inline constexpr uint16_t kInvalidCoverIdx16 = 0xFFFFu;
inline constexpr size_t kMaxTacticalTopResults = 16u;
inline constexpr float kTacticalPi = 3.14159265358979323846f;
inline constexpr float kTacticalTwoPi = 6.28318530717958647692f;

enum class CoverHeight : uint8_t {
	Low = 0,	 // Crouched cover (~1.0-1.4 m)
	High = 1,	 // Full standing cover (>= 1.65 m)
	Vantage = 2, // Elevated overlook / sniper perch
};

enum class LeanSide : uint8_t {
	None = 0,
	Left = 1,
	Right = 2,
	Both = 3,
};

namespace tactical_gen {
inline constexpr uint32_t kConcentricRings = 1u << 0u;
inline constexpr uint32_t kGridSector = 1u << 1u;
inline constexpr uint32_t kCoverSegments = 1u << 2u;
inline constexpr uint32_t kFlankingArcs = 1u << 3u;
inline constexpr uint32_t kAll = kConcentricRings | kGridSector | kCoverSegments | kFlankingArcs;
} // namespace tactical_gen

// Trivially copyable event emitted when a cover segment is destroyed/invalidated.
struct CoverInvalidatedEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint32_t coverId = 0u;
	uint32_t structureId = 0u;
	uint32_t displacedAgentId = 0u;
	float midpointM[3]{};
};
static_assert( std::is_trivially_copyable_v<CoverInvalidatedEvent> );

struct TacticalQueryConfig {
	uint32_t maxCandidates = 512u;
	uint32_t maxCoverSegments = 1024u;
	uint32_t maxTopResults = uint32_t( kMaxTacticalTopResults );
	float coverStandOffM = 0.65f;
	float coverSampleSpacingM = 1.5f;
	float coverProtectionCosThreshold = 0.45f;
	float highCoverMinHeightM = 1.65f;
	float crowdingRadiusM = 3.0f;
	float elevationScaleM = 4.0f;
	float destructionBreachMarginM = 0.75f;
	uint32_t parallelMinCandidates = 128u;

	[[nodiscard]] static engine::core::ConfigResult<TacticalQueryConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TacticalQueryConfig cfg{};
		cfg.maxCandidates = r.requireUint( "max_candidates", 16u, 1048576u );
		cfg.maxCoverSegments = r.requireUint( "max_cover_segments", 16u, 1048576u );
		if ( obj.contains( "max_top_results" ) )
			cfg.maxTopResults = r.requireUint( "max_top_results", 1u, 256u );
		cfg.coverStandOffM = r.requireFloat( "cover_stand_off_m", 0.1f, 5.0f );
		cfg.coverSampleSpacingM = r.requireFloat( "cover_sample_spacing_m", 0.25f, 10.0f );
		cfg.coverProtectionCosThreshold = r.requireFloat( "cover_protection_cos_threshold", 0.0f, 0.99f );
		cfg.highCoverMinHeightM = r.requireFloat( "high_cover_min_height_m", 0.8f, 4.0f );
		cfg.crowdingRadiusM = r.requireFloat( "crowding_radius_m", 0.2f, 25.0f );
		cfg.elevationScaleM = r.requireFloat( "elevation_scale_m", 0.5f, 50.0f );
		cfg.destructionBreachMarginM = r.requireFloat( "destruction_breach_margin_m", 0.0f, 10.0f );
		cfg.parallelMinCandidates = r.requireUint( "parallel_min_candidates", 16u, 65536u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<TacticalQueryConfig>( std::move( st ).error() );
		return engine::core::configOk<TacticalQueryConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TacticalQueryConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TacticalQueryConfig>( "AI/TacticalQuery" );
	}
};

// Ultra-compact 48-byte dynamic cover segment (2.67 segments per 128 B Apple Silicon cache line!).
struct CoverSegment {
	static constexpr uint8_t kFlagSheltered = 1u << 4u;
	static constexpr uint8_t kFlagIntact = 1u << 5u;

	float startRaw[3]{};
	float endRaw[3]{};
	uint32_t id = 0u;
	uint32_t structureId = 0u;
	uint32_t occupiedByAgentId = 0u;
	int16_t normalQ15[3]{ 32767, 0, 0 }; // Unit normal pointing from defender toward threat
	uint16_t heightCm = 120u;
	uint8_t qualityQ8 = 255u;
	uint8_t flags = kFlagIntact | ( static_cast<uint8_t>( LeanSide::Both ) << 2u );
	uint16_t pad = 0u;

	static CoverSegment make( uint32_t segId, V3 startM, V3 endM, V3 normalM, float heightM = 1.2f,
							  float quality01 = 1.0f, CoverHeight ch = CoverHeight::Low,
							  LeanSide ln = LeanSide::Both, uint32_t structId = 0u, uint32_t occupiedBy = 0u,
							  bool sheltered = false, bool intact = true ) noexcept {
		CoverSegment s{};
		s.id = segId;
		s.startRaw[0] = startM.x;
		s.startRaw[1] = startM.y;
		s.startRaw[2] = startM.z;
		s.endRaw[0] = endM.x;
		s.endRaw[1] = endM.y;
		s.endRaw[2] = endM.z;
		s.setNormal( normalM );
		s.heightCm = static_cast<uint16_t>( std::clamp( std::lround( heightM * 100.0f ), 0L, 65535L ) );
		s.qualityQ8 = static_cast<uint8_t>( std::clamp( std::lround( quality01 * 255.0f ), 0L, 255L ) );
		s.structureId = structId;
		s.occupiedByAgentId = occupiedBy;
		s.flags = static_cast<uint8_t>( ( static_cast<uint8_t>( ch ) & 3u ) |
										( ( static_cast<uint8_t>( ln ) & 3u ) << 2u ) |
										( sheltered ? kFlagSheltered : 0u ) | ( intact ? kFlagIntact : 0u ) );
		return s;
	}

	void setNormal( V3 n ) noexcept {
		const float l2 = simd_length_squared( n );
		const V3 u =
			( l2 > 1e-12f && std::isfinite( l2 ) ) ? ( n * ( 1.0f / std::sqrt( l2 ) ) ) : V3{ 1.f, 0.f, 0.f };
		normalQ15[0] = static_cast<int16_t>( std::clamp( std::lround( u.x * 32767.0f ), -32767L, 32767L ) );
		normalQ15[1] = static_cast<int16_t>( std::clamp( std::lround( u.y * 32767.0f ), -32767L, 32767L ) );
		normalQ15[2] = static_cast<int16_t>( std::clamp( std::lround( u.z * 32767.0f ), -32767L, 32767L ) );
	}

	[[nodiscard]] V3 startM() const noexcept { return V3{ startRaw[0], startRaw[1], startRaw[2] }; }
	[[nodiscard]] V3 endM() const noexcept { return V3{ endRaw[0], endRaw[1], endRaw[2] }; }
	[[nodiscard]] V3 midpointM() const noexcept { return ( startM() + endM() ) * 0.5f; }
	[[nodiscard]] V3 normalM() const noexcept {
		constexpr float kInv = 1.0f / 32767.0f;
		return V3{ float( normalQ15[0] ) * kInv, float( normalQ15[1] ) * kInv, float( normalQ15[2] ) * kInv };
	}
	[[nodiscard]] float heightM() const noexcept { return float( heightCm ) * 0.01f; }
	[[nodiscard]] float quality01() const noexcept { return float( qualityQ8 ) * ( 1.0f / 255.0f ); }
	[[nodiscard]] CoverHeight coverHeight() const noexcept { return static_cast<CoverHeight>( flags & 3u ); }
	[[nodiscard]] LeanSide lean() const noexcept { return static_cast<LeanSide>( ( flags >> 2u ) & 3u ); }
	[[nodiscard]] bool shelteredFromRain() const noexcept { return ( flags & kFlagSheltered ) != 0u; }
	[[nodiscard]] bool intact() const noexcept { return ( flags & kFlagIntact ) != 0u; }
	void setIntact( bool v ) noexcept {
		if ( v )
			flags |= kFlagIntact;
		else
			flags &= static_cast<uint8_t>( ~kFlagIntact );
	}
};
static_assert( sizeof( CoverSegment ) == 48u );
static_assert( std::is_trivially_copyable_v<CoverSegment> );

struct TacticalHazard {
	V3 posM{};
	float radiusM = 2.0f;
	float severity01 = 1.0f;
};

struct TacticalWeights {
	float lineOfSight = 0.25f;
	float coverQuality = 0.30f;
	float flankingAngle = 0.25f;
	float preferredRange = 0.20f;
	float elevation = 0.10f;
	float crowdingRepulsion = 0.20f;
	float shelterPreference = 0.10f;
	float hazardAvoidance = 0.35f;
	float travelDistance = 0.10f;
	float customWeight = 0.0f;
};

struct TacticalLosCallback {
	using Fn = bool ( * )( void* ctx, V3 fromM, V3 toM ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	[[nodiscard]] bool hasLos( V3 fromM, V3 toM ) const noexcept { return fn ? fn( ctx, fromM, toM ) : true; }

	template <class Callable> static TacticalLosCallback bind( Callable& callable ) noexcept {
		return TacticalLosCallback{
			[]( void* p, V3 a, V3 b ) noexcept -> bool { return ( *static_cast<Callable*>( p ) )( a, b ); },
			std::addressof( callable ),
		};
	}
};

struct CustomTacticalEvaluator {
	using Fn = float ( * )( void* ctx, V3 posM, uint32_t candidateIndex ) noexcept;
	Fn fn = nullptr;
	void* ctx = nullptr;

	[[nodiscard]] float score( V3 posM, uint32_t idx ) const noexcept {
		return fn ? fn( ctx, posM, idx ) : 0.0f;
	}

	template <class Callable> static CustomTacticalEvaluator bind( Callable& callable ) noexcept {
		return CustomTacticalEvaluator{
			[]( void* p, V3 pos, uint32_t idx ) noexcept -> float {
				return ( *static_cast<Callable*>( p ) )( pos, idx );
			},
			std::addressof( callable ),
		};
	}
};

struct TacticalQuerySpec {
	uint32_t requesterAgentId = 0u;
	V3 originM{};
	V3 threatPosM{};
	V3 threatForwardM{ 1.f, 0.f, 0.f };
	uint32_t generatorMask = tactical_gen::kConcentricRings | tactical_gen::kCoverSegments;

	float ringMinRadiusM = 2.0f;
	float ringMaxRadiusM = 14.0f;
	uint32_t ringCount = 3u;
	uint32_t pointsPerRing = 12u;

	float gridHalfExtentM = 10.0f;
	float gridSpacingM = 2.5f;
	V3 gridForwardM{ 1.f, 0.f, 0.f };
	float gridSectorHalfAngleRad = kTacticalPi;

	float flankRadiusMinM = 4.0f;
	float flankRadiusMaxM = 10.0f;
	uint32_t flankArcRings = 2u;
	uint32_t flankPointsPerSide = 6u;

	float coverSearchRadiusM = 18.0f;

	float preferredRangeMinM = 3.0f;
	float preferredRangeMaxM = 10.0f;
	float eyeHeightOffsetM = 1.5f;
	float rainIntensity01 = 0.0f;
	bool preferLos = true;
	bool preferHighCover = false;
	bool requireWalkableNavMesh = false;

	TacticalWeights weights{};
	std::span<const V3> allyPositions{};
	std::span<const TacticalHazard> hazards{};
	TacticalLosCallback los{};
	CustomTacticalEvaluator customEval{};
	const engine::navigation::NavMeshWorld* navMesh = nullptr;
};

struct ScoredCandidate {
	V3 posM{};
	float totalScore = -1e9f;
	uint32_t coverIndex = kInvalidCoverIdx;
	uint32_t coverId = 0u;
	CoverHeight coverHeight = CoverHeight::Low;
	LeanSide lean = LeanSide::None;
	bool hasLos = false;
	bool sheltered = false;
};

struct TacticalQueryResult {
	std::array<ScoredCandidate, kMaxTacticalTopResults> top{};
	std::vector<ScoredCandidate> extraTop{};
	uint32_t topCount = 0u;
	uint32_t evaluatedCount = 0u;
	bool valid = false;

	[[nodiscard]] const ScoredCandidate& best() const noexcept { return top[0]; }
	[[nodiscard]] const ScoredCandidate& resultAt( uint32_t i ) const noexcept {
		return i < kMaxTacticalTopResults ? top[i] : extraTop[i - kMaxTacticalTopResults];
	}
	[[nodiscard]] ScoredCandidate& resultAtMut( uint32_t i ) noexcept {
		return i < kMaxTacticalTopResults ? top[i] : extraTop[i - kMaxTacticalTopResults];
	}
};

// Compact shared SoA scratch pool (~34 B/candidate -> ~17.5 KiB total for 512 candidates!).
struct TacticalQueryScratch {
	alignas( 16 ) std::vector<float> posX{};
	alignas( 16 ) std::vector<float> posY{};
	alignas( 16 ) std::vector<float> posZ{};
	alignas( 16 ) std::vector<float> normalX{};
	alignas( 16 ) std::vector<float> normalY{};
	alignas( 16 ) std::vector<float> baseCoverScore{};
	alignas( 16 ) std::vector<float> totalScore{};
	std::vector<uint16_t> coverIndex{};
	std::vector<uint8_t> candFlags{}; // bits 0..1 CoverHeight, 2..3 LeanSide, 4 sheltered, 5 hasLos, 6 valid
	uint32_t count = 0u;
	uint32_t capacity = 0u;

	static constexpr uint8_t kFlagSheltered = 1u << 4u;
	static constexpr uint8_t kFlagHasLos = 1u << 5u;
	static constexpr uint8_t kFlagValid = 1u << 6u;

	void reserve( uint32_t maxCandidates ) {
		const uint32_t padded = ( maxCandidates + 3u ) & ~3u;
		if ( padded <= capacity )
			return;
		capacity = padded;
		posX.resize( padded, 0.f );
		posY.resize( padded, 0.f );
		posZ.resize( padded, 0.f );
		normalX.resize( padded, 0.f );
		normalY.resize( padded, 0.f );
		baseCoverScore.resize( padded, 0.f );
		totalScore.resize( padded, -1e9f );
		coverIndex.resize( padded, kInvalidCoverIdx16 );
		candFlags.resize( padded, 0u );
	}

	void clear() noexcept { count = 0u; }

	bool push( V3 pos, V3 coverNormal, float coverScore, bool sheltered, uint16_t covIdx, CoverHeight ch,
			   LeanSide ln ) noexcept {
		if ( count >= capacity )
			return false;
		const uint32_t i = count++;
		posX[i] = pos.x;
		posY[i] = pos.y;
		posZ[i] = pos.z;
		normalX[i] = coverNormal.x;
		normalY[i] = coverNormal.y;
		baseCoverScore[i] = coverScore;
		totalScore[i] = -1e9f;
		coverIndex[i] = covIdx;
		candFlags[i] = static_cast<uint8_t>( ( static_cast<uint8_t>( ch ) & 3u ) |
											 ( ( static_cast<uint8_t>( ln ) & 3u ) << 2u ) |
											 ( sheltered ? kFlagSheltered : 0u ) | kFlagValid );
		return true;
	}

	[[nodiscard]] bool isValid( uint32_t i ) const noexcept { return ( candFlags[i] & kFlagValid ) != 0u; }
	[[nodiscard]] bool isSheltered( uint32_t i ) const noexcept {
		return ( candFlags[i] & kFlagSheltered ) != 0u;
	}
	[[nodiscard]] bool hasLos( uint32_t i ) const noexcept { return ( candFlags[i] & kFlagHasLos ) != 0u; }
	[[nodiscard]] CoverHeight coverHeightAt( uint32_t i ) const noexcept {
		return static_cast<CoverHeight>( candFlags[i] & 3u );
	}
	[[nodiscard]] LeanSide leanAt( uint32_t i ) const noexcept {
		return static_cast<LeanSide>( ( candFlags[i] >> 2u ) & 3u );
	}

	size_t memoryFootprintBytes() const noexcept {
		return sizeof( TacticalQueryScratch ) + posX.capacity() * sizeof( float ) * 7u +
			   coverIndex.capacity() * sizeof( uint16_t ) + candFlags.capacity() * sizeof( uint8_t );
	}
};

// Dynamic Cover & Vantage Graph with real-time Destruction invalidation.
class CoverGraph {
	std::vector<CoverSegment> segments_{};
	uint32_t nextId_ = 1u;
	uint32_t intactCount_ = 0u;

	static bool segmentIntersectsAabb( V3 p0, V3 p1, V3 bmin, V3 bmax ) noexcept {
		const V3 d = p1 - p0;
		float tMin = 0.0f;
		float tMax = 1.0f;

		auto slab = [&]( float origin, float dir, float lo, float hi ) noexcept -> bool {
			if ( std::fabs( dir ) <= 1e-8f )
				return origin >= lo && origin <= hi;
			const float invD = 1.0f / dir;
			float t0 = ( lo - origin ) * invD;
			float t1 = ( hi - origin ) * invD;
			if ( t0 > t1 )
				std::swap( t0, t1 );
			tMin = std::max( tMin, t0 );
			tMax = std::min( tMax, t1 );
			return tMin <= tMax;
		};

		return slab( p0.x, d.x, bmin.x, bmax.x ) && slab( p0.y, d.y, bmin.y, bmax.y ) &&
			   slab( p0.z, d.z, bmin.z, bmax.z );
	}

public:
	void reserve( size_t maxSegments ) { segments_.reserve( maxSegments ); }
	void clear() noexcept {
		segments_.clear();
		intactCount_ = 0u;
	}

	uint32_t addSegment( CoverSegment seg ) {
		if ( seg.id == 0u )
			seg.id = nextId_++;
		else
			nextId_ = std::max( nextId_, seg.id + 1u );
		const uint32_t idx = static_cast<uint32_t>( segments_.size() );
		if ( seg.intact() )
			++intactCount_;
		segments_.push_back( seg );
		return idx;
	}

	uint32_t
	invalidateCoverInBounds( V3 minM, V3 maxM, engine::events::EventBus* bus = nullptr,
							 engine::events::SimTimeNs simTimeNs = 0u,
							 engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		const V3 lo{ std::min( minM.x, maxM.x ), std::min( minM.y, maxM.y ), std::min( minM.z, maxM.z ) };
		const V3 hi{ std::max( minM.x, maxM.x ), std::max( minM.y, maxM.y ), std::max( minM.z, maxM.z ) };
		uint32_t invalidated = 0u;
		uint16_t order = 0u;
		for ( auto& seg : segments_ ) {
			if ( !seg.intact() )
				continue;
			const V3 s0 = seg.startM();
			const V3 s1 = seg.endM();
			const float h = seg.heightM();
			const V3 segMin{ std::min( s0.x, s1.x ), std::min( s0.y, s1.y ), std::min( s0.z, s1.z ) };
			const V3 segMax{ std::max( s0.x, s1.x ), std::max( s0.y, s1.y ), std::max( s0.z, s1.z ) + h };
			if ( segMax.x < lo.x || segMin.x > hi.x || segMax.y < lo.y || segMin.y > hi.y || segMax.z < lo.z ||
				 segMin.z > hi.z )
				continue;

			const V3 loZ{ lo.x, lo.y, -1e9f };
			const V3 hiZ{ hi.x, hi.y, 1e9f };
			if ( segmentIntersectsAabb( s0, s1, loZ, hiZ ) ||
				 segmentIntersectsAabb( s0 + V3{ 0.f, 0.f, h }, s1 + V3{ 0.f, 0.f, h }, lo, hi ) ) {
				seg.setIntact( false );
				const uint32_t displaced = seg.occupiedByAgentId;
				seg.occupiedByAgentId = 0u;
				if ( intactCount_ > 0u )
					--intactCount_;
				++invalidated;
				if ( bus != nullptr ) {
					const V3 mid = seg.midpointM();
					(void)bus->tryPublish<CoverInvalidatedEvent>(
						simTimeNs, sourceDomain,
						CoverInvalidatedEvent{ seg.id, seg.structureId, displaced, { mid.x, mid.y, mid.z } },
						{}, order++ );
				}
			}
		}
		return invalidated;
	}

	uint32_t invalidateCoverByStructure(
		uint32_t structureId, engine::events::EventBus* bus = nullptr, engine::events::SimTimeNs simTimeNs = 0u,
		engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		if ( structureId == 0u )
			return 0u;
		uint32_t invalidated = 0u;
		uint16_t order = 0u;
		for ( auto& seg : segments_ ) {
			if ( !seg.intact() || seg.structureId != structureId )
				continue;
			seg.setIntact( false );
			const uint32_t displaced = seg.occupiedByAgentId;
			seg.occupiedByAgentId = 0u;
			if ( intactCount_ > 0u )
				--intactCount_;
			++invalidated;
			if ( bus != nullptr ) {
				const V3 mid = seg.midpointM();
				(void)bus->tryPublish<CoverInvalidatedEvent>(
					simTimeNs, sourceDomain,
					CoverInvalidatedEvent{ seg.id, seg.structureId, displaced, { mid.x, mid.y, mid.z } }, {},
					order++ );
			}
		}
		return invalidated;
	}

	uint32_t consumeDestructionEvents(
		engine::events::EventBus& bus,
		engine::events::EventCursor<engine::world::destruction::StructureBreachedEvent>& cursor,
		float marginM = 0.75f, engine::events::SimTimeNs simTimeNs = 0u,
		engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		auto sliceRes = bus.tryDrain<engine::world::destruction::StructureBreachedEvent>( cursor );
		if ( !sliceRes )
			return 0u;
		const auto slice = sliceRes.value();
		uint32_t totalInvalidated = 0u;
		for ( size_t i = 0u; i < slice.size(); ++i ) {
			const auto& ev = slice[i].payload;
			const V3 centerM{
				ev.breachCenterCm[0] * 0.01f,
				ev.breachCenterCm[1] * 0.01f,
				ev.breachCenterCm[2] * 0.01f,
			};
			const float halfRad =
				std::max( 0.5f, 0.5f * std::sqrt( std::max( 0.0f, ev.openingAreaM2 ) ) ) + marginM;
			const V3 ext{ halfRad, halfRad, std::max( 1.5f, halfRad ) };
			totalInvalidated +=
				invalidateCoverInBounds( centerM - ext, centerM + ext, &bus, simTimeNs, sourceDomain );
		}
		return totalInvalidated;
	}

	bool occupy( uint32_t segIdx, uint32_t agentId ) noexcept {
		if ( segIdx >= segments_.size() || !segments_[segIdx].intact() )
			return false;
		if ( segments_[segIdx].occupiedByAgentId != 0u && segments_[segIdx].occupiedByAgentId != agentId )
			return false;
		segments_[segIdx].occupiedByAgentId = agentId;
		return true;
	}

	void release( uint32_t segIdx, uint32_t agentId ) noexcept {
		if ( segIdx < segments_.size() && segments_[segIdx].occupiedByAgentId == agentId )
			segments_[segIdx].occupiedByAgentId = 0u;
	}

	static constexpr size_t bytesPerSegment() noexcept { return sizeof( CoverSegment ); }
	size_t memoryFootprintBytes() const noexcept {
		return sizeof( CoverGraph ) + segments_.capacity() * sizeof( CoverSegment );
	}

	size_t segmentCount() const noexcept { return segments_.size(); }
	uint32_t intactCount() const noexcept { return intactCount_; }
	CoverSegment& segment( size_t idx ) noexcept { return segments_[idx]; }
	const CoverSegment& segment( size_t idx ) const noexcept { return segments_[idx]; }
	std::span<const CoverSegment> segments() const noexcept { return segments_; }
};

class TacticalQuerySystem {
	TacticalQueryConfig cfg_{};
	CoverGraph coverGraph_{};
	TacticalQueryScratch defaultScratch_{};

	static V3 safeNormalize3( V3 v, V3 fallback = V3{ 1.f, 0.f, 0.f } ) noexcept {
		const float l2 = simd_length_squared( v );
		return ( l2 > 1e-12f && std::isfinite( l2 ) ) ? ( v * ( 1.f / std::sqrt( l2 ) ) ) : fallback;
	}

	static float clamp01( float x ) noexcept { return std::clamp( x, 0.0f, 1.0f ); }

	void generateCandidates( const TacticalQuerySpec& spec, TacticalQueryScratch& scratch ) const noexcept {
		scratch.clear();
		const uint32_t maxCands = std::min( cfg_.maxCandidates, scratch.capacity );

		// 1. Cover Segments generator
		if ( ( spec.generatorMask & tactical_gen::kCoverSegments ) != 0u ) {
			const float rSq = spec.coverSearchRadiusM * spec.coverSearchRadiusM;
			const auto segs = coverGraph_.segments();
			for ( uint32_t idx = 0u; idx < static_cast<uint32_t>( segs.size() ) && scratch.count < maxCands;
				  ++idx ) {
				const auto& seg = segs[idx];
				if ( !seg.intact() )
					continue;
				if ( seg.occupiedByAgentId != 0u && seg.occupiedByAgentId != spec.requesterAgentId )
					continue;
				const V3 mid = seg.midpointM();
				const float dx = mid.x - spec.originM.x;
				const float dy = mid.y - spec.originM.y;
				if ( dx * dx + dy * dy > rSq )
					continue;

				const V3 s0 = seg.startM();
				const V3 segVec = seg.endM() - s0;
				const V3 nrm = seg.normalM();
				const float segLen = simd_length( segVec );
				const uint32_t samples = std::max<uint32_t>(
					1u, static_cast<uint32_t>( std::ceil( segLen / cfg_.coverSampleSpacingM ) ) );
				for ( uint32_t s = 0u; s < samples && scratch.count < maxCands; ++s ) {
					const float t = ( float( s ) + 0.5f ) / float( samples );
					const V3 wallPt = s0 + segVec * t;
					const V3 standPt = wallPt - nrm * cfg_.coverStandOffM;
					float heightScore = seg.quality01();
					if ( spec.preferHighCover ) {
						heightScore *= ( seg.coverHeight() == CoverHeight::High ||
										 seg.heightM() >= cfg_.highCoverMinHeightM )
										   ? 1.0f
										   : 0.65f;
					}
					if ( seg.lean() == LeanSide::Both )
						heightScore = std::min( 1.0f, heightScore * 1.05f );
					(void)scratch.push( standPt, nrm, clamp01( heightScore ), seg.shelteredFromRain(),
										static_cast<uint16_t>( idx ), seg.coverHeight(), seg.lean() );
				}
			}
		}

		// 2. Flanking Arcs generator
		if ( ( spec.generatorMask & tactical_gen::kFlankingArcs ) != 0u && spec.flankArcRings > 0u &&
			 spec.flankPointsPerSide > 0u ) {
			const V3 tf = safeNormalize3( V3{ spec.threatForwardM.x, spec.threatForwardM.y, 0.f } );
			const float baseYaw = std::atan2( tf.y, tf.x );
			for ( uint32_t r = 0u; r < spec.flankArcRings && scratch.count < maxCands; ++r ) {
				const float frac =
					( spec.flankArcRings == 1u ) ? 0.5f : ( float( r ) / float( spec.flankArcRings - 1u ) );
				const float rad = spec.flankRadiusMinM + frac * ( spec.flankRadiusMaxM - spec.flankRadiusMinM );
				for ( int side = -1; side <= 1; side += 2 ) {
					for ( uint32_t p = 0u; p < spec.flankPointsPerSide && scratch.count < maxCands; ++p ) {
						const float pf = ( spec.flankPointsPerSide == 1u )
											 ? 0.5f
											 : ( float( p ) / float( spec.flankPointsPerSide - 1u ) );
						const float relAngle = float( side ) * ( 1.04719755f + pf * 2.00712864f );
						const float ang = baseYaw + relAngle;
						const V3 pt{
							spec.threatPosM.x + std::cos( ang ) * rad,
							spec.threatPosM.y + std::sin( ang ) * rad,
							spec.originM.z,
						};
						(void)scratch.push( pt, V3{ 0.f, 0.f, 0.f }, 0.0f, false, kInvalidCoverIdx16,
											CoverHeight::Low, LeanSide::None );
					}
				}
			}
		}

		// 3. Concentric Rings generator
		if ( ( spec.generatorMask & tactical_gen::kConcentricRings ) != 0u && spec.ringCount > 0u &&
			 spec.pointsPerRing > 0u ) {
			for ( uint32_t r = 0u; r < spec.ringCount && scratch.count < maxCands; ++r ) {
				const float frac =
					( spec.ringCount == 1u ) ? 1.0f : ( float( r ) / float( spec.ringCount - 1u ) );
				const float rad = spec.ringMinRadiusM + frac * ( spec.ringMaxRadiusM - spec.ringMinRadiusM );
				const float phaseOffset = ( r & 1u ) ? ( kTacticalPi / float( spec.pointsPerRing ) ) : 0.0f;
				for ( uint32_t p = 0u; p < spec.pointsPerRing && scratch.count < maxCands; ++p ) {
					const float ang =
						phaseOffset + ( kTacticalTwoPi * float( p ) ) / float( spec.pointsPerRing );
					const V3 pt{
						spec.originM.x + std::cos( ang ) * rad,
						spec.originM.y + std::sin( ang ) * rad,
						spec.originM.z,
					};
					(void)scratch.push( pt, V3{ 0.f, 0.f, 0.f }, 0.0f, false, kInvalidCoverIdx16,
										CoverHeight::Low, LeanSide::None );
				}
			}
		}

		// 4. Grid Sector generator
		if ( ( spec.generatorMask & tactical_gen::kGridSector ) != 0u && spec.gridSpacingM > 0.1f ) {
			const V3 gf = safeNormalize3( V3{ spec.gridForwardM.x, spec.gridForwardM.y, 0.f } );
			const float cosHalf = std::cos( std::clamp( spec.gridSectorHalfAngleRad, 0.05f, kTacticalPi ) );
			const int32_t steps = std::max<int32_t>(
				1, static_cast<int32_t>( std::floor( spec.gridHalfExtentM / spec.gridSpacingM ) ) );
			for ( int32_t gy = -steps; gy <= steps && scratch.count < maxCands; ++gy ) {
				for ( int32_t gx = -steps; gx <= steps && scratch.count < maxCands; ++gx ) {
					const float ox = float( gx ) * spec.gridSpacingM;
					const float oy = float( gy ) * spec.gridSpacingM;
					const float rSq = ox * ox + oy * oy;
					if ( rSq > 1e-6f && spec.gridSectorHalfAngleRad < kTacticalPi - 1e-3f ) {
						const float invR = 1.0f / std::sqrt( rSq );
						if ( ( ox * gf.x + oy * gf.y ) * invR < cosHalf )
							continue;
					}
					const V3 pt{ spec.originM.x + ox, spec.originM.y + oy, spec.originM.z };
					(void)scratch.push( pt, V3{ 0.f, 0.f, 0.f }, 0.0f, false, kInvalidCoverIdx16,
										CoverHeight::Low, LeanSide::None );
				}
			}
		}

		const uint32_t padded = ( scratch.count + 3u ) & ~3u;
		for ( uint32_t i = scratch.count; i < padded && i < scratch.capacity; ++i ) {
			scratch.posX[i] = spec.originM.x;
			scratch.posY[i] = spec.originM.y;
			scratch.posZ[i] = spec.originM.z;
			scratch.normalX[i] = 0.f;
			scratch.normalY[i] = 0.f;
			scratch.baseCoverScore[i] = 0.f;
			scratch.totalScore[i] = -1e9f;
			scratch.candFlags[i] = 0u;
		}
	}

	void scoreQuad( uint32_t baseIdx, uint32_t totalCount, const TacticalQuerySpec& spec,
					TacticalQueryScratch& scratch ) const noexcept {
		const V3 tFwd = safeNormalize3( V3{ spec.threatForwardM.x, spec.threatForwardM.y, 0.f } );
		const float rangeMin = std::min( spec.preferredRangeMinM, spec.preferredRangeMaxM );
		const float rangeMax = std::max( spec.preferredRangeMinM, spec.preferredRangeMaxM );
		const float invRangeBand = 1.0f / std::max( 2.0f, rangeMax );
		const float invElevScale = 1.0f / std::max( 0.5f, cfg_.elevationScaleM );
		const float maxTravelDist =
			std::max( { spec.ringMaxRadiusM, spec.coverSearchRadiusM, spec.gridHalfExtentM, 1.0f } );
		const float invTravel = 1.0f / maxTravelDist;
		const float crowdR = std::max( 0.25f, cfg_.crowdingRadiusM );
		const float invCrowdR = 1.0f / crowdR;
		const float rain = clamp01( spec.rainIntensity01 );
		const auto& w = spec.weights;

		float rangeScores[4]{};
		float flankScores[4]{};
		float elevScores[4]{};
		float travelScores[4]{};
		float coverScores[4]{};
		float crowdScores[4]{ 1.f, 1.f, 1.f, 1.f };
		float hazardScores[4]{ 1.f, 1.f, 1.f, 1.f };

#if defined( __ARM_NEON ) && defined( __aarch64__ )
		const float32x4_t px = vld1q_f32( scratch.posX.data() + baseIdx );
		const float32x4_t py = vld1q_f32( scratch.posY.data() + baseIdx );
		const float32x4_t pz = vld1q_f32( scratch.posZ.data() + baseIdx );
		const float32x4_t nx = vld1q_f32( scratch.normalX.data() + baseIdx );
		const float32x4_t ny = vld1q_f32( scratch.normalY.data() + baseIdx );
		const float32x4_t covBase = vld1q_f32( scratch.baseCoverScore.data() + baseIdx );

		const float32x4_t zero = vdupq_n_f32( 0.0f );
		const float32x4_t one = vdupq_n_f32( 1.0f );
		const float32x4_t half = vdupq_n_f32( 0.5f );
		const float32x4_t eps = vdupq_n_f32( 1e-6f );

		const float32x4_t dtx = vsubq_f32( px, vdupq_n_f32( spec.threatPosM.x ) );
		const float32x4_t dty = vsubq_f32( py, vdupq_n_f32( spec.threatPosM.y ) );
		const float32x4_t dtz = vsubq_f32( pz, vdupq_n_f32( spec.threatPosM.z ) );
		const float32x4_t distHorizSq = vmlaq_f32( vmulq_f32( dtx, dtx ), dty, dty );
		const float32x4_t dist3Sq = vmlaq_f32( distHorizSq, dtz, dtz );
		const float32x4_t dist3 = vsqrtq_f32( vmaxq_f32( dist3Sq, eps ) );
		const float32x4_t distH = vsqrtq_f32( vmaxq_f32( distHorizSq, eps ) );
		const float32x4_t invDistH = vdivq_f32( one, distH );

		const float32x4_t belowMin = vmaxq_f32( vsubq_f32( vdupq_n_f32( rangeMin ), dist3 ), zero );
		const float32x4_t aboveMax = vmaxq_f32( vsubq_f32( dist3, vdupq_n_f32( rangeMax ) ), zero );
		const float32x4_t rangeErr = vaddq_f32( belowMin, aboveMax );
		const float32x4_t vRangeScore =
			vmaxq_f32( zero, vsubq_f32( one, vmulq_f32( rangeErr, vdupq_n_f32( invRangeBand ) ) ) );
		vst1q_f32( rangeScores, vRangeScore );

		const float32x4_t cosFlank = vmulq_f32(
			vmlaq_f32( vmulq_f32( dtx, vdupq_n_f32( tFwd.x ) ), dty, vdupq_n_f32( tFwd.y ) ), invDistH );
		const float32x4_t vFlankScore =
			vminq_f32( one, vmaxq_f32( zero, vmulq_f32( vsubq_f32( one, cosFlank ), half ) ) );
		vst1q_f32( flankScores, vFlankScore );

		// Cover protects only if the threat lies strictly beyond the cover wall plane
		// (wallPt = standPt + normal * coverStandOffM -> (threat - wallPt) . normal > 0)
		// AND the threat direction aligns within the cover protection cone.
		const float32x4_t alongN = vnegq_f32( vmlaq_f32( vmulq_f32( dtx, nx ), dty, ny ) );
		const float32x4_t nHorizSq = vmlaq_f32( vmulq_f32( nx, nx ), ny, ny );
		const float32x4_t wallDist = vmulq_f32( vdupq_n_f32( cfg_.coverStandOffM ), nHorizSq );
		const uint32x4_t beyondWall = vcgtq_f32( alongN, wallDist );
		const float32x4_t cosCov = vmulq_f32( alongN, invDistH );
		const float32x4_t covThresh = vdupq_n_f32( cfg_.coverProtectionCosThreshold );
		const float32x4_t invCovSpan =
			vdupq_n_f32( 1.0f / std::max( 0.05f, 1.0f - cfg_.coverProtectionCosThreshold ) );
		const float32x4_t covAlignRaw =
			vminq_f32( one, vmaxq_f32( zero, vmulq_f32( vsubq_f32( cosCov, covThresh ), invCovSpan ) ) );
		const float32x4_t covAlign = vbslq_f32( beyondWall, covAlignRaw, zero );
		vst1q_f32( coverScores, vmulq_f32( covBase, covAlign ) );

		const float32x4_t elevNorm =
			vminq_f32( one, vmaxq_f32( vdupq_n_f32( -1.0f ), vmulq_f32( dtz, vdupq_n_f32( invElevScale ) ) ) );
		const float32x4_t vElevScore = vmlaq_f32( half, elevNorm, half );
		vst1q_f32( elevScores, vElevScore );

		const float32x4_t dox = vsubq_f32( px, vdupq_n_f32( spec.originM.x ) );
		const float32x4_t doy = vsubq_f32( py, vdupq_n_f32( spec.originM.y ) );
		const float32x4_t travelD =
			vsqrtq_f32( vmaxq_f32( vmlaq_f32( vmulq_f32( dox, dox ), doy, doy ), eps ) );
		const float32x4_t vTravelScore =
			vmaxq_f32( zero, vsubq_f32( one, vmulq_f32( travelD, vdupq_n_f32( invTravel ) ) ) );
		vst1q_f32( travelScores, vTravelScore );

		float32x4_t vCrowdMin = one;
		for ( const V3& ally : spec.allyPositions ) {
			const float32x4_t ax = vsubq_f32( px, vdupq_n_f32( ally.x ) );
			const float32x4_t ay = vsubq_f32( py, vdupq_n_f32( ally.y ) );
			const float32x4_t ad = vsqrtq_f32( vmaxq_f32( vmlaq_f32( vmulq_f32( ax, ax ), ay, ay ), eps ) );
			const float32x4_t c = vminq_f32( one, vmulq_f32( ad, vdupq_n_f32( invCrowdR ) ) );
			vCrowdMin = vminq_f32( vCrowdMin, c );
		}
		vst1q_f32( crowdScores, vCrowdMin );

		float32x4_t vHazardMin = one;
		for ( const auto& hz : spec.hazards ) {
			const float32x4_t hx = vsubq_f32( px, vdupq_n_f32( hz.posM.x ) );
			const float32x4_t hy = vsubq_f32( py, vdupq_n_f32( hz.posM.y ) );
			const float32x4_t hd = vsqrtq_f32( vmaxq_f32( vmlaq_f32( vmulq_f32( hx, hx ), hy, hy ), eps ) );
			const float32x4_t invHr = vdupq_n_f32( 1.0f / std::max( 0.2f, hz.radiusM ) );
			const float32x4_t pen = vmulq_f32( vmaxq_f32( zero, vsubq_f32( one, vmulq_f32( hd, invHr ) ) ),
											   vdupq_n_f32( hz.severity01 ) );
			vHazardMin = vminq_f32( vHazardMin, vmaxq_f32( zero, vsubq_f32( one, pen ) ) );
		}
		vst1q_f32( hazardScores, vHazardMin );
#else
		for ( uint32_t lane = 0u; lane < 4u; ++lane ) {
			const uint32_t idx = baseIdx + lane;
			const float dtx = scratch.posX[idx] - spec.threatPosM.x;
			const float dty = scratch.posY[idx] - spec.threatPosM.y;
			const float dtz = scratch.posZ[idx] - spec.threatPosM.z;
			const float dHSq = dtx * dtx + dty * dty;
			const float d3 = std::sqrt( std::max( 1e-6f, dHSq + dtz * dtz ) );
			const float invDH = 1.0f / std::sqrt( std::max( 1e-6f, dHSq ) );

			const float rangeErr = std::max( 0.0f, rangeMin - d3 ) + std::max( 0.0f, d3 - rangeMax );
			rangeScores[lane] = std::max( 0.0f, 1.0f - rangeErr * invRangeBand );

			const float cosFlank = ( dtx * tFwd.x + dty * tFwd.y ) * invDH;
			flankScores[lane] = clamp01( 0.5f * ( 1.0f - cosFlank ) );

			const float alongN = -( dtx * scratch.normalX[idx] + dty * scratch.normalY[idx] );
			const float wallDist =
				cfg_.coverStandOffM *
				( scratch.normalX[idx] * scratch.normalX[idx] + scratch.normalY[idx] * scratch.normalY[idx] );
			if ( alongN > wallDist ) {
				const float cosCov = alongN * invDH;
				const float covSpan = std::max( 0.05f, 1.0f - cfg_.coverProtectionCosThreshold );
				coverScores[lane] = scratch.baseCoverScore[idx] *
									clamp01( ( cosCov - cfg_.coverProtectionCosThreshold ) / covSpan );
			} else {
				coverScores[lane] = 0.0f;
			}

			elevScores[lane] = 0.5f + 0.5f * std::clamp( dtz * invElevScale, -1.0f, 1.0f );

			const float dox = scratch.posX[idx] - spec.originM.x;
			const float doy = scratch.posY[idx] - spec.originM.y;
			const float tDist = std::sqrt( std::max( 1e-6f, dox * dox + doy * doy ) );
			travelScores[lane] = std::max( 0.0f, 1.0f - tDist * invTravel );

			float cMin = 1.0f;
			for ( const V3& ally : spec.allyPositions ) {
				const float ax = scratch.posX[idx] - ally.x;
				const float ay = scratch.posY[idx] - ally.y;
				const float ad = std::sqrt( std::max( 1e-6f, ax * ax + ay * ay ) );
				cMin = std::min( cMin, std::min( 1.0f, ad * invCrowdR ) );
			}
			crowdScores[lane] = cMin;

			float hMin = 1.0f;
			for ( const auto& hz : spec.hazards ) {
				const float hx = scratch.posX[idx] - hz.posM.x;
				const float hy = scratch.posY[idx] - hz.posM.y;
				const float hd = std::sqrt( std::max( 1e-6f, hx * hx + hy * hy ) );
				const float pen = std::max( 0.0f, 1.0f - hd / std::max( 0.2f, hz.radiusM ) ) * hz.severity01;
				hMin = std::min( hMin, std::max( 0.0f, 1.0f - pen ) );
			}
			hazardScores[lane] = hMin;
		}
#endif

		for ( uint32_t lane = 0u; lane < 4u; ++lane ) {
			const uint32_t idx = baseIdx + lane;
			if ( idx >= totalCount )
				break;

			const V3 candPos{ scratch.posX[idx], scratch.posY[idx], scratch.posZ[idx] };

			if ( spec.navMesh != nullptr && spec.requireWalkableNavMesh ) {
				const auto poly = spec.navMesh->findPolyAt( candPos );
				if ( !poly.valid() ) {
					scratch.candFlags[idx] &= static_cast<uint8_t>( ~TacticalQueryScratch::kFlagValid );
					scratch.totalScore[idx] = -1e9f;
					continue;
				}
			}

			const V3 eyeFrom = candPos + V3{ 0.f, 0.f, spec.eyeHeightOffsetM };
			const V3 eyeTo = spec.threatPosM + V3{ 0.f, 0.f, spec.eyeHeightOffsetM };
			const bool clearLos =
				( w.lineOfSight != 0.0f && spec.los.fn != nullptr ) ? spec.los.hasLos( eyeFrom, eyeTo ) : true;
			if ( clearLos )
				scratch.candFlags[idx] |= TacticalQueryScratch::kFlagHasLos;
			const float losScore = ( clearLos == spec.preferLos ) ? 1.0f : 0.0f;

			const float shelterScore = rain * ( scratch.isSheltered( idx ) ? 1.0f : 0.0f );
			const float customScore = ( w.customWeight != 0.0f && spec.customEval.fn != nullptr )
										  ? clamp01( spec.customEval.score( candPos, idx ) )
										  : 0.0f;

			scratch.totalScore[idx] =
				w.lineOfSight * losScore + w.coverQuality * coverScores[lane] +
				w.flankingAngle * flankScores[lane] + w.preferredRange * rangeScores[lane] +
				w.elevation * elevScores[lane] + w.crowdingRepulsion * crowdScores[lane] +
				w.shelterPreference * shelterScore + w.hazardAvoidance * hazardScores[lane] +
				w.travelDistance * travelScores[lane] + w.customWeight * customScore;
		}
	}

public:
	explicit TacticalQuerySystem( const TacticalQueryConfig& cfg = {} ) : cfg_( cfg ) {
		coverGraph_.reserve( cfg_.maxCoverSegments );
		defaultScratch_.reserve( cfg_.maxCandidates );
	}

	static void registerEvents( engine::events::EventBus& bus ) {
		bus.registerEvent<CoverInvalidatedEvent>();
		bus.registerEvent<engine::world::destruction::StructureBreachedEvent>();
	}

	const TacticalQueryConfig& config() const noexcept { return cfg_; }
	CoverGraph& coverGraph() noexcept { return coverGraph_; }
	const CoverGraph& coverGraph() const noexcept { return coverGraph_; }
	const TacticalQueryScratch& lastScratch() const noexcept { return defaultScratch_; }

	uint32_t
	invalidateCoverInBounds( V3 minM, V3 maxM, engine::events::EventBus* bus = nullptr,
							 engine::events::SimTimeNs simTimeNs = 0u,
							 engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		return coverGraph_.invalidateCoverInBounds( minM, maxM, bus, simTimeNs, sourceDomain );
	}

	uint32_t consumeDestructionEvents(
		engine::events::EventBus& bus,
		engine::events::EventCursor<engine::world::destruction::StructureBreachedEvent>& cursor,
		engine::events::SimTimeNs simTimeNs = 0u,
		engine::events::DomainId sourceDomain = engine::events::kGlobalDomain ) noexcept {
		return coverGraph_.consumeDestructionEvents( bus, cursor, cfg_.destructionBreachMarginM, simTimeNs,
													 sourceDomain );
	}

	TacticalQueryResult evaluateInto( const TacticalQuerySpec& spec, TacticalQueryScratch& scratch,
									  uint32_t maxThreads = 0u ) const noexcept {
		generateCandidates( spec, scratch );
		TacticalQueryResult res{};
		res.evaluatedCount = scratch.count;
		if ( scratch.count == 0u )
			return res;

		const uint32_t numQuads = ( scratch.count + 3u ) >> 2u;
		const bool useParallel = ( scratch.count >= cfg_.parallelMinCandidates ) && ( maxThreads != 1u );
		if ( !useParallel ) {
			for ( uint32_t q = 0u; q < numQuads; ++q )
				scoreQuad( q << 2u, scratch.count, spec, scratch );
		} else {
			engine::core::allCoreTeam().parallelForDeterministic(
				numQuads,
				[&]( size_t q ) noexcept {
					scoreQuad( static_cast<uint32_t>( q ) << 2u, scratch.count, spec, scratch );
				},
				maxThreads );
		}

		const uint32_t maxTop = std::clamp<uint32_t>( cfg_.maxTopResults, 1u, 256u );
		if ( maxTop > kMaxTacticalTopResults )
			res.extraTop.resize( maxTop - kMaxTacticalTopResults );

		for ( uint32_t i = 0u; i < scratch.count; ++i ) {
			if ( !scratch.isValid( i ) )
				continue;
			const float sc = scratch.totalScore[i];
			if ( res.topCount == maxTop && sc <= res.resultAt( maxTop - 1u ).totalScore )
				continue;

			const uint16_t cIdx16 = scratch.coverIndex[i];
			const uint32_t cIdx = ( cIdx16 == kInvalidCoverIdx16 ) ? kInvalidCoverIdx : uint32_t( cIdx16 );
			const uint32_t cId = ( cIdx < coverGraph_.segmentCount() ) ? coverGraph_.segment( cIdx ).id : 0u;

			const ScoredCandidate cand{
				V3{ scratch.posX[i], scratch.posY[i], scratch.posZ[i] },
				sc,
				cIdx,
				cId,
				scratch.coverHeightAt( i ),
				scratch.leanAt( i ),
				scratch.hasLos( i ),
				scratch.isSheltered( i ),
			};

			uint32_t insertAt = res.topCount;
			if ( res.topCount < maxTop )
				++res.topCount;
			else
				insertAt = maxTop - 1u;
			while ( insertAt > 0u && cand.totalScore > res.resultAt( insertAt - 1u ).totalScore ) {
				res.resultAtMut( insertAt ) = res.resultAt( insertAt - 1u );
				--insertAt;
			}
			res.resultAtMut( insertAt ) = cand;
		}
		res.valid = ( res.topCount > 0u );
		return res;
	}

	TacticalQueryResult evaluate( const TacticalQuerySpec& spec, uint32_t maxThreads = 0u ) noexcept {
		return evaluateInto( spec, defaultScratch_, maxThreads );
	}

	size_t scratchPoolBytes() const noexcept { return defaultScratch_.memoryFootprintBytes(); }
	size_t memoryFootprintBytes() const noexcept {
		return sizeof( TacticalQuerySystem ) - sizeof( CoverGraph ) - sizeof( TacticalQueryScratch ) +
			   coverGraph_.memoryFootprintBytes() + defaultScratch_.memoryFootprintBytes();
	}
};

} // namespace engine::ai
