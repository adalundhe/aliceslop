#pragma once

// ============================================================================
// OrraMetal Generic Traversal & Environment Anchor Detector
//
// Zero-allocation, lock-free environmental traversal detector shared across
// player characters, NPCs, and AI agents. Driven purely by CharacterBodySpec,
// mirrored JSON config (`Engine/Config/Character/traversal_detector_config.json`),
// and SceneQueryWorld collision geometry.
//
// Detects:
//   - Registered ladders (bottom mount, top mount, airborne catch + rung grips)
//   - Vaults (left-hand, right-hand, two-handed, thickness, apex & landing clearance)
//   - Ledge catches & mantles (braced vs free hang, bilateral hand validation,
//     pull-up clearance, live lateral shimmy edge probing)
//   - Drop-offs & controlled drop-to-hang transitions
//
// Emits ordered WarpAnchorSpec sequences directly consumable by
// `engine::animation::frontier::MultiAnchorMotionWarper::preparePlan(...)`.
//
// Coordinate convention: right-handed Z-up (+Z up, +X yaw=0, cm, rad, sec).
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Character/CharacterTypes.hpp"
#include "Engine/Animation/Frontier/SyncedInteractionWarp.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::character {

using engine::physics::collision::frontier::CharacterCapsule;
using engine::physics::collision::frontier::RayQuery;
using engine::physics::collision::frontier::SceneQueryHit;
using engine::physics::collision::frontier::SceneQueryWorld;

// ============================================================================
// Strict Mirrored Configuration Schema
// Mirrored at: Engine/Config/Character/traversal_detector_config.json
// ============================================================================

struct TraversalDetectorConfig {
	float forwardProbeDistCm = 135.0f;
	float airborneForwardProbeDistCm = 110.0f;
	float probeStepCm = 14.0f;

	float minVaultHeightCm = 55.0f;
	float maxVaultHeightCm = 130.0f;
	float maxVaultThicknessCm = 95.0f;
	float twoHandedVaultHeightThresholdCm = 102.0f;
	float vaultClearanceMarginCm = 12.0f;
	float vaultLandingForwardOffsetCm = 55.0f;
	float maxVaultDropHeightCm = 240.0f;

	float minMantleHeightCm = 60.0f;
	float maxMantleHeightCm = 195.0f;
	float minLedgeCatchHeightCm = 115.0f;
	float maxLedgeCatchHeightCm = 245.0f;
	float ledgeMinTopDepthCm = 35.0f;
	float ledgeHandSpreadFactor = 0.55f;
	float bracedHangWallProbeDistCm = 55.0f;
	float shimmyProbeStepCm = 32.0f;
	float maxWalkableTopSlopeDeg = 38.0f;

	float ladderMountSearchRadiusCm = 110.0f;
	float ladderFacingDotThreshold = 0.35f;
	float ladderTopApproachRadiusCm = 90.0f;

	float dropOffProbeForwardCm = 65.0f;
	float dropOffMinHeightCm = 55.0f;
	float dropOffMaxProbeDepthCm = 600.0f;

	uint32_t initialLadderCapacity = 32u;
	uint32_t maxLadders = 0u; // 0 = unbounded
	float wallMaxUpDot = 0.35f;

	[[nodiscard]] bool operator==( const TraversalDetectorConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<TraversalDetectorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		TraversalDetectorConfig c{};
		c.forwardProbeDistCm = r.requireFloatAtLeast( "forward_probe_dist_cm", 1.0f );
		c.airborneForwardProbeDistCm = r.requireFloatAtLeast( "airborne_forward_probe_dist_cm", 1.0f );
		c.probeStepCm = r.requireFloatAtLeast( "probe_step_cm", 1.0f );

		c.minVaultHeightCm = r.requireFloatAtLeast( "min_vault_height_cm", 1.0f );
		c.maxVaultHeightCm = r.requireFloatAtLeast( "max_vault_height_cm", 1.0f );
		c.maxVaultThicknessCm = r.requireFloatAtLeast( "max_vault_thickness_cm", 1.0f );
		c.twoHandedVaultHeightThresholdCm =
			r.requireFloatAtLeast( "two_handed_vault_height_threshold_cm", 0.0f );
		c.vaultClearanceMarginCm = r.requireFloatAtLeast( "vault_clearance_margin_cm", 0.0f );
		c.vaultLandingForwardOffsetCm = r.requireFloatAtLeast( "vault_landing_forward_offset_cm", 1.0f );
		c.maxVaultDropHeightCm = r.requireFloatAtLeast( "max_vault_drop_height_cm", 0.0f );

		c.minMantleHeightCm = r.requireFloatAtLeast( "min_mantle_height_cm", 1.0f );
		c.maxMantleHeightCm = r.requireFloatAtLeast( "max_mantle_height_cm", 1.0f );
		c.minLedgeCatchHeightCm = r.requireFloatAtLeast( "min_ledge_catch_height_cm", 1.0f );
		c.maxLedgeCatchHeightCm = r.requireFloatAtLeast( "max_ledge_catch_height_cm", 1.0f );
		c.ledgeMinTopDepthCm = r.requireFloatAtLeast( "ledge_min_top_depth_cm", 1.0f );
		c.ledgeHandSpreadFactor = r.requireFloatAtLeast( "ledge_hand_spread_factor", 0.05f );
		c.bracedHangWallProbeDistCm = r.requireFloatAtLeast( "braced_hang_wall_probe_dist_cm", 1.0f );
		c.shimmyProbeStepCm = r.requireFloatAtLeast( "shimmy_probe_step_cm", 1.0f );
		c.maxWalkableTopSlopeDeg = r.requireFloat( "max_walkable_top_slope_deg", 1.0f, 89.0f );

		c.ladderMountSearchRadiusCm = r.requireFloatAtLeast( "ladder_mount_search_radius_cm", 1.0f );
		c.ladderFacingDotThreshold = r.requireFloat( "ladder_facing_dot_threshold", -1.0f, 1.0f );
		c.ladderTopApproachRadiusCm = r.requireFloatAtLeast( "ladder_top_approach_radius_cm", 1.0f );

		c.dropOffProbeForwardCm = r.requireFloatAtLeast( "drop_off_probe_forward_cm", 1.0f );
		c.dropOffMinHeightCm = r.requireFloatAtLeast( "drop_off_min_height_cm", 1.0f );
		c.dropOffMaxProbeDepthCm = r.requireFloatAtLeast( "drop_off_max_probe_depth_cm", 1.0f );

		c.initialLadderCapacity = r.requireUintAtLeast( "initial_ladder_capacity", 0u );
		c.maxLadders = r.requireUintAtLeast( "max_ladders", 0u );
		c.wallMaxUpDot = r.requireFloat( "wall_max_up_dot", 0.0f, 0.99f );

		if ( c.minVaultHeightCm > c.maxVaultHeightCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_vault_height_cm",
					"min_vault_height_cm exceeds max_vault_height_cm" );
		}
		if ( c.minMantleHeightCm > c.maxMantleHeightCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_mantle_height_cm",
					"min_mantle_height_cm exceeds max_mantle_height_cm" );
		}
		if ( c.minLedgeCatchHeightCm > c.maxLedgeCatchHeightCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "min_ledge_catch_height_cm",
					"min_ledge_catch_height_cm exceeds max_ledge_catch_height_cm" );
		}
		if ( c.dropOffMinHeightCm > c.dropOffMaxProbeDepthCm ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "drop_off_min_height_cm",
					"drop_off_min_height_cm exceeds drop_off_max_probe_depth_cm" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<TraversalDetectorConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<TraversalDetectorConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const TraversalDetectorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<TraversalDetectorConfig>( "Character/TraversalDetector" );
	}
};

// ============================================================================
// Query Input, Detection Result & Rig-Agnostic Warp Anchor Mapping
// ============================================================================

struct TraversalQueryContext {
	V3 feetPositionCm{};
	V3 velocityCmS{};
	V2 forwardDirXY{ 1.0f, 0.0f };
	float yawRad = 0.0f;
	MovementMode currentMode = MovementMode::Grounded;
	HandAvailability handAvailability = HandAvailability::BothFree;
	uint32_t collisionLayerMask = ~0u;
	bool wantDropToHang = false;
	bool wantVaultOrClimb = true;
};

struct TraversalDetectionResult {
	bool found = false;
	TraversalOpportunity best{};
	TraversalOpportunity vaultCandidate{};
	TraversalOpportunity ledgeCandidate{};
	TraversalOpportunity ladderCandidate{};
	TraversalOpportunity dropOffCandidate{};
	uint32_t candidateCount = 0u;
};

struct TraversalRigMapping {
	uint32_t rootBone = 0u;
	uint32_t leftHandBone = 0u;
	uint32_t rightHandBone = 0u;
	uint32_t leftFootBone = 0u;
	uint32_t rightFootBone = 0u;
	engine::animation::frontier::LimbChainDef leftArmIK{};
	engine::animation::frontier::LimbChainDef rightArmIK{};
	engine::animation::frontier::LimbChainDef leftLegIK{};
	engine::animation::frontier::LimbChainDef rightLegIK{};
};

// ============================================================================
// Internal Geometry Helpers (Zero Allocs, Strictly noexcept)
// ============================================================================

namespace traversal_detail {

inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kWallApproachMinDot = 0.35f;

[[nodiscard]] inline V3 safeNormalizeXY( V3 v, V3 fallback ) noexcept {
	const float lenSq = v.x * v.x + v.y * v.y;
	if ( !( lenSq > 1e-10f && std::isfinite( lenSq ) ) ) {
		return fallback;
	}
	const float inv = 1.0f / std::sqrt( lenSq );
	return V3{ v.x * inv, v.y * inv, 0.0f };
}

[[nodiscard]] inline V3 resolveForwardXY( const TraversalQueryContext& ctx ) noexcept {
	const float lenSq = ctx.forwardDirXY.x * ctx.forwardDirXY.x + ctx.forwardDirXY.y * ctx.forwardDirXY.y;
	if ( lenSq > 1e-10f && std::isfinite( lenSq ) ) {
		const float inv = 1.0f / std::sqrt( lenSq );
		return V3{ ctx.forwardDirXY.x * inv, ctx.forwardDirXY.y * inv, 0.0f };
	}
	return V3{ std::cos( ctx.yawRad ), std::sin( ctx.yawRad ), 0.0f };
}

// Right-handed Z-up: facing fwdXY, character's left is (+Z x fwdXY) and right is (fwdXY x +Z).
[[nodiscard]] inline V3 leftOfXY( V3 fwdXY ) noexcept {
	return V3{ -fwdXY.y, fwdXY.x, 0.0f };
}

[[nodiscard]] inline V3 rightOfXY( V3 fwdXY ) noexcept {
	return V3{ fwdXY.y, -fwdXY.x, 0.0f };
}

[[nodiscard]] inline float yawFromDirXY( V3 dirXY ) noexcept {
	return std::atan2( dirXY.y, dirXY.x );
}

[[nodiscard]] inline engine::animation::Quat quatFromYaw( float yawRad ) noexcept {
	return engine::animation::quatFromAxisAngle( V3{ 0.0f, 0.0f, 1.0f }, yawRad );
}

[[nodiscard]] inline float horizDist( V3 a, V3 b ) noexcept {
	const float dx = a.x - b.x;
	const float dy = a.y - b.y;
	return std::sqrt( dx * dx + dy * dy );
}

[[nodiscard]] inline float standingHeightCm( const CharacterBodySpec& body ) noexcept {
	return 2.0f * ( std::max( 0.0f, body.standingHalfHeightCm ) + std::max( 1.0f, body.capsuleRadiusCm ) );
}

[[nodiscard]] inline float crouchedHeightCm( const CharacterBodySpec& body ) noexcept {
	return 2.0f * ( std::max( 0.0f, body.crouchedHalfHeightCm ) + std::max( 1.0f, body.capsuleRadiusCm ) );
}

[[nodiscard]] inline bool isBetterCandidate( const TraversalOpportunity& a,
											 const TraversalOpportunity& b ) noexcept {
	if ( b.kind == TraversalOpportunityKind::None ) {
		return a.kind != TraversalOpportunityKind::None;
	}
	if ( a.kind == TraversalOpportunityKind::None ) {
		return false;
	}
	if ( std::fabs( a.score - b.score ) > 1e-5f ) {
		return a.score > b.score;
	}
	if ( a.surfaceId != b.surfaceId ) {
		return a.surfaceId < b.surfaceId;
	}
	return static_cast<uint8_t>( a.kind ) < static_cast<uint8_t>( b.kind );
}

[[nodiscard]] inline SceneQueryHit castRay( const SceneQueryWorld& world, V3 originCm, V3 unitDir,
											float maxDistCm, uint32_t layerMask ) noexcept {
	if ( !( maxDistCm > 1e-4f ) ) {
		return SceneQueryHit{};
	}
	RayQuery q{};
	q.originCm = originCm;
	q.dir = unitDir;
	q.maxDistCm = maxDistCm;
	q.layerMask = layerMask;
	return world.raycastClosest( q );
}

[[nodiscard]] inline float clampBelowCeilingZ( const SceneQueryWorld& world, V3 sampleBaseCm,
											   float desiredTopZ, uint32_t layerMask ) noexcept {
	const float upDist = desiredTopZ - sampleBaseCm.z;
	if ( upDist <= 1.0f ) {
		return desiredTopZ;
	}
	const SceneQueryHit upHit = castRay( world, sampleBaseCm, V3{ 0.0f, 0.0f, 1.0f }, upDist, layerMask );
	if ( upHit.hit ) {
		return std::min( desiredTopZ, upHit.pointCm.z - 2.0f );
	}
	return desiredTopZ;
}

[[nodiscard]] inline bool hasStandingCapsuleClearance( const SceneQueryWorld& world,
													   const CharacterBodySpec& body, V3 feetPosCm,
													   V3 surfaceNormal, uint32_t layerMask ) noexcept {
	const float r = std::max( 1.0f, body.capsuleRadiusCm );
	const float totalH = standingHeightCm( body );
	const float nz = std::clamp( surfaceNormal.z, 0.25f, 1.0f );
	const float floorLift = 1.5f;
	const float lowCenterOffset = ( r + floorLift ) / nz;
	const float highCenterOffset = std::max( lowCenterOffset + 1.0f, totalH - r );

	CharacterCapsule cap{};
	cap.radiusCm = std::max( 0.5f, r - 0.5f );
	cap.halfHeightCm = 0.5f * ( highCenterOffset - lowCenterOffset );
	cap.centerCm =
		V3{ feetPosCm.x, feetPosCm.y, feetPosCm.z + 0.5f * ( lowCenterOffset + highCenterOffset ) };
	cap.upAxis = V3{ 0.0f, 0.0f, 1.0f };
	return world.minDistanceToScene( cap, layerMask ) >= 0.0f;
}

[[nodiscard]] inline bool hasClearLineOfSight( const SceneQueryWorld& world, V3 fromCm, V3 toCm,
											   uint32_t layerMask ) noexcept {
	const V3 delta = toCm - fromCm;
	const float dist = simd_length( delta );
	if ( dist <= 2.0f ) {
		return true;
	}
	const SceneQueryHit hit = castRay( world, fromCm, delta / dist, dist - 1.5f, layerMask );
	return !hit.hit;
}

} // namespace traversal_detail

// ============================================================================
// TraversalDetector
// ============================================================================

class TraversalDetector {
	TraversalDetectorConfig cfg_{};
	std::vector<LadderDescriptor> ladders_{};

	void reserveInitialLadders() {
		const uint32_t cap = ( cfg_.maxLadders > 0u )
								 ? std::min( cfg_.initialLadderCapacity, cfg_.maxLadders )
								 : cfg_.initialLadderCapacity;
		if ( cap > 0u && ladders_.capacity() < cap ) {
			ladders_.reserve( cap );
		}
	}

	static void computeLadderRung( const LadderDescriptor& ladder, float desiredZ, uint32_t& outIndex,
								   float& outRungZ, V3& outRungCenter ) noexcept {
		const float height = std::max( 1.0f, ladder.topCenterCm.z - ladder.bottomCenterCm.z );
		const float spacing = std::max( 5.0f, ladder.rungSpacingCm );
		const uint32_t count =
			( ladder.rungCount > 0u )
				? ladder.rungCount
				: std::max<uint32_t>( 1u, static_cast<uint32_t>( std::round( height / spacing ) ) );

		auto rungHeightAt = [&]( uint32_t idx ) noexcept -> float {
			if ( count <= 1u ) {
				return ladder.topCenterCm.z;
			}
			if ( ladder.rungCount > 0u ) {
				const float frac = static_cast<float>( idx + 1u ) / static_cast<float>( count );
				return ladder.bottomCenterCm.z + frac * height;
			}
			return ladder.bottomCenterCm.z +
				   std::min( height, static_cast<float>( idx + 1u ) * spacing );
		};

		uint32_t bestIdx = 0u;
		float bestZ = rungHeightAt( 0u );
		float bestErr = std::fabs( bestZ - desiredZ );
		for ( uint32_t i = 1u; i < count; ++i ) {
			const float z = rungHeightAt( i );
			const float err = std::fabs( z - desiredZ );
			if ( err < bestErr ) {
				bestErr = err;
				bestIdx = i;
				bestZ = z;
			}
		}

		const float u = std::clamp( ( bestZ - ladder.bottomCenterCm.z ) / height, 0.0f, 1.0f );
		outIndex = bestIdx;
		outRungZ = bestZ;
		outRungCenter = ladder.bottomCenterCm + ( ladder.topCenterCm - ladder.bottomCenterCm ) * u;
		outRungCenter.z = bestZ;
	}

	[[nodiscard]] bool probeLadders( const SceneQueryWorld& world, const CharacterBodySpec& body,
									 const TraversalQueryContext& ctx, V3 fwdXY,
									 TraversalOpportunity& outLadder ) const noexcept {
		outLadder = {};
		if ( ladders_.empty() || !ctx.wantVaultOrClimb ||
			 ctx.handAvailability == HandAvailability::BothOccupied ||
			 ctx.currentMode == MovementMode::Climbing ) {
			return false;
		}

		const bool isAirborne = ( ctx.currentMode == MovementMode::Airborne );
		const float standH = traversal_detail::standingHeightCm( body );

		for ( const LadderDescriptor& ladder : ladders_ ) {
			const float height = ladder.topCenterCm.z - ladder.bottomCenterCm.z;
			if ( height <= 10.0f ) {
				continue;
			}

			const V3 faceN =
				traversal_detail::safeNormalizeXY( ladder.faceNormal, V3{ 0.0f, -1.0f, 0.0f } );
			const V3 toLadder = -faceN;
			const float climbYaw = traversal_detail::yawFromDirXY( toLadder );
			const V3 leftDir = traversal_detail::leftOfXY( toLadder );
			const V3 rightDir = traversal_detail::rightOfXY( toLadder );
			const float facingToLadderDot = simd_dot( fwdXY, toLadder );
			const float facingOutDot = simd_dot( fwdXY, faceN );

			const float halfRailWidth = std::max( 4.0f, 0.5f * ladder.widthCm - body.handGripRadiusCm );
			const float halfGrip = std::clamp(
				0.5f * body.shoulderWidthCm * cfg_.ledgeHandSpreadFactor, 4.0f, halfRailWidth );
			const float rungSpace = std::max( 5.0f, ladder.rungSpacingCm );
			const float zTol = std::max( 45.0f, 1.5f * rungSpace );

			auto evaluateLadderCandidate = [&]( TraversalOpportunityKind kind, uint32_t rungIdx, float rungZ,
												V3 rungCenter, V3 standFeetPos, V3 apexPos, float dist,
												float radius, float alignDot, float basePriority ) noexcept {
				TraversalOpportunity cand{};
				cand.kind = kind;
				cand.surfaceId = ladder.ladderId;
				cand.obstacleHeightCm = height;
				cand.dropHeightCm = ( kind == TraversalOpportunityKind::LadderMountTop ) ? height : 0.0f;
				cand.approachPosCm = ctx.feetPositionCm;
				cand.edgePointCm = rungCenter;
				cand.wallNormal = faceN;
				cand.surfaceNormal = V3{ 0.0f, 0.0f, 1.0f };
				cand.leftHandAnchorCm = rungCenter + leftDir * halfGrip;
				cand.rightHandAnchorCm = rungCenter + rightDir * halfGrip;
				cand.clearanceApexCm = apexPos;
				cand.landingPosCm = standFeetPos;
				cand.landingNormal = V3{ 0.0f, 0.0f, 1.0f };
				cand.targetYawRad = climbYaw;
				cand.ladderRungIndex = rungIdx;
				cand.ladderRungZCm = rungZ;

				const float distNorm = std::clamp( dist / std::max( 1.0f, radius ), 0.0f, 1.0f );
				cand.score = basePriority - 0.30f * distNorm + 0.15f * std::clamp( alignDot, 0.0f, 1.0f );
				if ( traversal_detail::isBetterCandidate( cand, outLadder ) ) {
					outLadder = cand;
				}
			};

			// A1. Airborne ladder catch
			if ( isAirborne ) {
				if ( !ladder.allowAirCatch ) {
					continue;
				}
				const float catchHandZ = ctx.feetPositionCm.z + body.eyeHeightStandingCm * 0.95f;
				if ( catchHandZ < ladder.bottomCenterCm.z ||
					 catchHandZ > ladder.topCenterCm.z + body.handGripRadiusCm * 4.0f ) {
					continue;
				}
				const float u =
					std::clamp( ( catchHandZ - ladder.bottomCenterCm.z ) / height, 0.0f, 1.0f );
				const V3 ladderPt = ladder.bottomCenterCm + ( ladder.topCenterCm - ladder.bottomCenterCm ) * u;
				const float hDist = traversal_detail::horizDist( ctx.feetPositionCm, ladderPt );
				const float frontSigned = simd_dot( ctx.feetPositionCm - ladderPt, faceN );
				if ( hDist > cfg_.ladderMountSearchRadiusCm ||
					 frontSigned < -0.5f * body.capsuleRadiusCm ||
					 facingToLadderDot < cfg_.ladderFacingDotThreshold ) {
					continue;
				}

				uint32_t rungIdx = 0u;
				float rungZ = 0.0f;
				V3 rungCenter{};
				computeLadderRung( ladder, catchHandZ, rungIdx, rungZ, rungCenter );
				const V3 climbFacePt = rungCenter + faceN * ladder.standOffsetCm;
				const V3 chestFrom{ ctx.feetPositionCm.x, ctx.feetPositionCm.y,
									std::clamp( catchHandZ, ladder.bottomCenterCm.z + 10.0f,
												ladder.topCenterCm.z ) };
				if ( !traversal_detail::hasClearLineOfSight( world, chestFrom, climbFacePt,
															 ctx.collisionLayerMask ) ) {
					continue;
				}

				const float climbFeetZ = std::clamp(
					rungZ - body.eyeHeightStandingCm * 0.82f, ladder.bottomCenterCm.z,
					std::max( ladder.bottomCenterCm.z, ladder.topCenterCm.z - rungSpace ) );
				const V3 standPos{ climbFacePt.x, climbFacePt.y, climbFeetZ };
				const V3 apexPos{ climbFacePt.x, climbFacePt.y, rungZ };
				evaluateLadderCandidate( TraversalOpportunityKind::LadderAirCatch, rungIdx, rungZ,
										 rungCenter, standPos, apexPos, hDist,
										 cfg_.ladderMountSearchRadiusCm, facingToLadderDot, 1.30f );
				continue;
			}

			// A2. Grounded bottom mount
			if ( ladder.allowBottomMount &&
				 std::fabs( ctx.feetPositionCm.z - ladder.bottomCenterCm.z ) <= zTol ) {
				const float hDist = traversal_detail::horizDist( ctx.feetPositionCm, ladder.bottomCenterCm );
				const float frontSigned = simd_dot( ctx.feetPositionCm - ladder.bottomCenterCm, faceN );
				const float latOffset =
					std::fabs( simd_dot( ctx.feetPositionCm - ladder.bottomCenterCm, rightDir ) );
				if ( hDist <= cfg_.ladderMountSearchRadiusCm &&
					 frontSigned >= -0.5f * body.capsuleRadiusCm &&
					 latOffset <= 0.5f * ladder.widthCm + 0.5f * cfg_.ladderMountSearchRadiusCm &&
					 facingToLadderDot >= cfg_.ladderFacingDotThreshold ) {
					const V3 standPos = ladder.bottomCenterCm + faceN * ladder.standOffsetCm;
					const float chestZ = ctx.feetPositionCm.z + 0.55f * standH;
					const V3 fromPt{ ctx.feetPositionCm.x, ctx.feetPositionCm.y, chestZ };
					const V3 toPt{ standPos.x, standPos.y, chestZ };
					if ( traversal_detail::hasClearLineOfSight( world, fromPt, toPt,
																ctx.collisionLayerMask ) ) {
						const float desiredHandZ =
							ladder.bottomCenterCm.z + std::min( height, body.eyeHeightStandingCm * 0.92f );
						uint32_t rungIdx = 0u;
						float rungZ = 0.0f;
						V3 rungCenter{};
						computeLadderRung( ladder, desiredHandZ, rungIdx, rungZ, rungCenter );
						const V3 apexPos{ standPos.x, standPos.y, rungZ };
						evaluateLadderCandidate( TraversalOpportunityKind::LadderMountBottom, rungIdx, rungZ,
												 rungCenter, standPos, apexPos, hDist,
												 cfg_.ladderMountSearchRadiusCm, facingToLadderDot, 1.20f );
					}
				}
			}

			// A3. Grounded top mount (stepping down from upper deck onto ladder)
			if ( ladder.allowTopMount &&
				 std::fabs( ctx.feetPositionCm.z - ladder.topCenterCm.z ) <= zTol ) {
				const float hDist = traversal_detail::horizDist( ctx.feetPositionCm, ladder.topCenterCm );
				const float frontSigned = simd_dot( ctx.feetPositionCm - ladder.topCenterCm, faceN );
				const bool facingOk = ( facingOutDot >= cfg_.ladderFacingDotThreshold ) ||
									  ( ctx.wantDropToHang &&
										std::fabs( facingOutDot ) >= cfg_.ladderFacingDotThreshold );
				if ( hDist <= cfg_.ladderTopApproachRadiusCm && frontSigned <= ladder.standOffsetCm &&
					 facingOk ) {
					const float desiredHandZ =
						std::max( ladder.bottomCenterCm.z, ladder.topCenterCm.z - 0.5f * rungSpace );
					uint32_t rungIdx = 0u;
					float rungZ = 0.0f;
					V3 rungCenter{};
					computeLadderRung( ladder, desiredHandZ, rungIdx, rungZ, rungCenter );

					const float climbFeetZ = std::max( ladder.bottomCenterCm.z,
													   rungZ - body.eyeHeightStandingCm * 0.78f );
					const V3 standPos{ ladder.topCenterCm.x + faceN.x * ladder.standOffsetCm,
									   ladder.topCenterCm.y + faceN.y * ladder.standOffsetCm, climbFeetZ };
					const V3 apexPos{ ladder.topCenterCm.x + faceN.x * ( 0.5f * ladder.standOffsetCm ),
									  ladder.topCenterCm.y + faceN.y * ( 0.5f * ladder.standOffsetCm ),
									  ladder.topCenterCm.z + cfg_.vaultClearanceMarginCm };
					const V3 fromChest{ ctx.feetPositionCm.x, ctx.feetPositionCm.y,
										ctx.feetPositionCm.z + 0.55f * standH };
					const V3 toTopChest{ ladder.topCenterCm.x + faceN.x * ( 0.5f * ladder.standOffsetCm ),
										 ladder.topCenterCm.y + faceN.y * ( 0.5f * ladder.standOffsetCm ),
										 ladder.topCenterCm.z + 0.55f * standH };
					if ( traversal_detail::hasClearLineOfSight( world, fromChest, toTopChest,
																ctx.collisionLayerMask ) ) {
						evaluateLadderCandidate( TraversalOpportunityKind::LadderMountTop, rungIdx, rungZ,
												 rungCenter, standPos, apexPos, hDist,
												 cfg_.ladderTopApproachRadiusCm,
												 std::max( 0.0f, facingOutDot ), 1.18f );
					}
				}
			}
		}

		return outLadder.kind != TraversalOpportunityKind::None;
	}

	[[nodiscard]] bool probeVault( const SceneQueryWorld& world, const CharacterBodySpec& body,
								   const TraversalQueryContext& ctx, V3 fwdXY,
								   TraversalOpportunity& outVault ) const noexcept {
		outVault = {};
		if ( !ctx.wantVaultOrClimb || ctx.handAvailability == HandAvailability::BothOccupied ||
			 ctx.currentMode == MovementMode::Hanging || ctx.currentMode == MovementMode::Climbing ) {
			return false;
		}

		const bool isAirborne = ( ctx.currentMode == MovementMode::Airborne );
		const float probeDist =
			isAirborne ? cfg_.airborneForwardProbeDistCm : cfg_.forwardProbeDistCm;
		const float feetZ = ctx.feetPositionCm.z;
		const float cosMaxSlope = std::cos( cfg_.maxWalkableTopSlopeDeg * traversal_detail::kDegToRad );

		// 1. Forward wall sweep across waist/chest band (raycast primary, sphereCast fallback)
		const float probeHeights[3] = {
			feetZ + std::max( 20.0f, cfg_.minVaultHeightCm * 0.72f ),
			feetZ + 0.5f * ( cfg_.minVaultHeightCm + cfg_.maxVaultHeightCm ) * 0.75f,
			feetZ + std::min( cfg_.maxVaultHeightCm * 0.85f, body.eyeHeightStandingCm * 0.72f ),
		};

		SceneQueryHit wallHit{};
		float bestWallDist = probeDist + 1.0f;

		for ( int i = 0; i < 3; ++i ) {
			const V3 origin{ ctx.feetPositionCm.x, ctx.feetPositionCm.y, probeHeights[i] };
			SceneQueryHit h =
				traversal_detail::castRay( world, origin, fwdXY, probeDist, ctx.collisionLayerMask );
			float hitDist = h.t;
			if ( !h.hit ) {
				const float sphR = std::clamp( 0.45f * body.capsuleRadiusCm, 4.0f, 12.0f );
				h = world.sphereCastClosest( origin, sphR, fwdXY * probeDist, ctx.collisionLayerMask );
				hitDist = h.t * probeDist;
			}
			if ( !h.hit || h.startedPenetrating ) {
				continue;
			}
			if ( std::fabs( h.normal.z ) > cfg_.wallMaxUpDot ) {
				continue;
			}
			const V3 nXY = traversal_detail::safeNormalizeXY( h.normal, -fwdXY );
			if ( simd_dot( -nXY, fwdXY ) < traversal_detail::kWallApproachMinDot ) {
				continue;
			}
			if ( !wallHit.hit || hitDist < bestWallDist - 1e-4f ||
				 ( std::fabs( hitDist - bestWallDist ) <= 1e-4f && h.colliderId < wallHit.colliderId ) ) {
				wallHit = h;
				bestWallDist = hitDist;
			}
		}

		if ( !wallHit.hit ) {
			return false;
		}

		const V3 wallNormal = traversal_detail::safeNormalizeXY( wallHit.normal, -fwdXY );
		const V3 toWall = -wallNormal;
		const V3 leftDir = traversal_detail::leftOfXY( toWall );
		const V3 rightDir = traversal_detail::rightOfXY( toWall );
		const float targetYaw = traversal_detail::yawFromDirXY( toWall );

		// 2. Trace downward onto top deck (clamped below any low ceiling)
		const float maxDownStartZ =
			feetZ + cfg_.maxVaultHeightCm + cfg_.vaultClearanceMarginCm + 12.0f;
		const V3 frontAirBase{ wallHit.pointCm.x - toWall.x * 4.0f, wallHit.pointCm.y - toWall.y * 4.0f,
							   wallHit.pointCm.z };
		const float rayTopZ = traversal_detail::clampBelowCeilingZ(
			world, frontAirBase, maxDownStartZ, ctx.collisionLayerMask );
		if ( rayTopZ <= feetZ + cfg_.minVaultHeightCm ) {
			return false;
		}

		const float downMaxLen = ( rayTopZ - ( feetZ + cfg_.minVaultHeightCm ) ) + 6.0f;
		float firstInset = 2.0f;
		SceneQueryHit topHit = traversal_detail::castRay(
			world, V3{ wallHit.pointCm.x + toWall.x * firstInset, wallHit.pointCm.y + toWall.y * firstInset,
					   rayTopZ },
			V3{ 0.0f, 0.0f, -1.0f }, downMaxLen, ctx.collisionLayerMask );
		if ( !topHit.hit || topHit.startedPenetrating ) {
			firstInset = std::min( 8.0f, std::max( 3.0f, 0.5f * cfg_.probeStepCm ) );
			topHit = traversal_detail::castRay(
				world, V3{ wallHit.pointCm.x + toWall.x * firstInset,
						   wallHit.pointCm.y + toWall.y * firstInset, rayTopZ },
				V3{ 0.0f, 0.0f, -1.0f }, downMaxLen, ctx.collisionLayerMask );
		}
		if ( !topHit.hit || topHit.startedPenetrating || topHit.normal.z < cosMaxSlope ) {
			return false;
		}

		const float topZ = topHit.pointCm.z;
		const float obstacleHeightCm = topZ - feetZ;
		if ( obstacleHeightCm < cfg_.minVaultHeightCm - 1e-3f ||
			 obstacleHeightCm > cfg_.maxVaultHeightCm + 1e-3f ) {
			return false;
		}

		const V3 edgePointCm{ wallHit.pointCm.x, wallHit.pointCm.y, topZ };

		// 3. Step across obstacle deck to measure exact thickness and confirm far-side drop-off
		const float stepCm = std::max( 2.0f, cfg_.probeStepCm );
		const float deckStartZ = std::min( rayTopZ, topZ + 14.0f );
		const float deckProbeLen = ( deckStartZ - topZ ) + 22.0f;

		auto probeDeckAt = [&]( float distAlongWall, SceneQueryHit& hitOut ) noexcept -> int {
			// Returns: +1 on deck, 0 dropped off far side, -1 blocked by taller obstruction
			const V3 p{ edgePointCm.x + toWall.x * distAlongWall, edgePointCm.y + toWall.y * distAlongWall,
						deckStartZ };
			hitOut = traversal_detail::castRay( world, p, V3{ 0.0f, 0.0f, -1.0f }, deckProbeLen,
												ctx.collisionLayerMask );
			if ( !hitOut.hit ) {
				return 0;
			}
			if ( hitOut.startedPenetrating || hitOut.pointCm.z > topZ + 12.0f ) {
				return -1;
			}
			if ( topZ - hitOut.pointCm.z > 18.0f ) {
				return 0;
			}
			return 1;
		};

		float lastDeckDist = firstInset;
		float maxDeckZ = topZ;
		bool foundFarEdge = false;
		float firstDropDist = firstInset;

		for ( float d = firstInset + stepCm; d <= cfg_.maxVaultThicknessCm + stepCm + 0.5f; d += stepCm ) {
			SceneQueryHit dh{};
			const int status = probeDeckAt( d, dh );
			if ( status < 0 ) {
				return false;
			}
			if ( status > 0 ) {
				lastDeckDist = d;
				maxDeckZ = std::max( maxDeckZ, dh.pointCm.z );
				if ( lastDeckDist > cfg_.maxVaultThicknessCm ) {
					return false;
				}
			} else {
				foundFarEdge = true;
				firstDropDist = d;
				break;
			}
		}

		if ( !foundFarEdge ) {
			return false;
		}

		// Refine far edge location via 6-step bisection (< 0.25 cm accuracy, 0 allocs)
		float loD = lastDeckDist;
		float hiD = firstDropDist;
		for ( int b = 0; b < 6; ++b ) {
			const float midD = 0.5f * ( loD + hiD );
			SceneQueryHit bh{};
			const int st = probeDeckAt( midD, bh );
			if ( st < 0 ) {
				return false;
			}
			if ( st > 0 ) {
				loD = midD;
				maxDeckZ = std::max( maxDeckZ, bh.pointCm.z );
			} else {
				hiD = midD;
			}
		}

		if ( loD > cfg_.maxVaultThicknessCm + 1e-3f ) {
			return false;
		}
		const float obstacleDepthCm = std::min( cfg_.maxVaultThicknessCm, 0.5f * ( loD + hiD ) );

		// 4. Cast down on far side to locate walkable landing surface
		const V3 farEdgeXY{ edgePointCm.x + toWall.x * obstacleDepthCm,
							edgePointCm.y + toWall.y * obstacleDepthCm, maxDeckZ };
		const V3 landingProbeXY{ farEdgeXY.x + toWall.x * cfg_.vaultLandingForwardOffsetCm,
								 farEdgeXY.y + toWall.y * cfg_.vaultLandingForwardOffsetCm, maxDeckZ };
		const float landStartZ = maxDeckZ + cfg_.vaultClearanceMarginCm;
		const float landMinZ = feetZ - cfg_.maxVaultDropHeightCm;
		const float landRayLen = landStartZ - landMinZ + 2.0f;
		const SceneQueryHit landingHit = traversal_detail::castRay(
			world, V3{ landingProbeXY.x, landingProbeXY.y, landStartZ }, V3{ 0.0f, 0.0f, -1.0f },
			landRayLen, ctx.collisionLayerMask );
		if ( !landingHit.hit || landingHit.startedPenetrating || landingHit.normal.z < cosMaxSlope ) {
			return false;
		}
		if ( landingHit.pointCm.z >= maxDeckZ - 15.0f ) {
			// Continuous elevated deck on the far side -> leave for Mantle instead of Vault
			return false;
		}

		const float dropHeightCm = std::max( 0.0f, feetZ - landingHit.pointCm.z );
		if ( dropHeightCm > cfg_.maxVaultDropHeightCm ) {
			return false;
		}

		// 5. Verify overhead clearance across clearance apex AND standing clearance at landingPosCm
		const V3 clearanceApexCm{ edgePointCm.x + toWall.x * ( 0.5f * obstacleDepthCm ),
								  edgePointCm.y + toWall.y * ( 0.5f * obstacleDepthCm ),
								  maxDeckZ + cfg_.vaultClearanceMarginCm };

		const float r = std::max( 2.0f, body.capsuleRadiusCm );
		const float tuckedH = traversal_detail::crouchedHeightCm( body );
		const float sweepR = std::max( 1.5f, r - 0.5f );
		const float sweepStartDist = -( r + 2.0f );
		const float sweepEndDist = obstacleDepthCm + std::max( r + 2.0f, cfg_.vaultLandingForwardOffsetCm );
		const V3 sweepDelta = toWall * ( sweepEndDist - sweepStartDist );

		const float lowSweepZ = clearanceApexCm.z + r;
		const V3 lowSweepStart{ edgePointCm.x + toWall.x * sweepStartDist,
								edgePointCm.y + toWall.y * sweepStartDist, lowSweepZ };
		if ( world.sphereCastClosest( lowSweepStart, sweepR, sweepDelta, ctx.collisionLayerMask ).hit ) {
			return false;
		}

		const float highSweepZ = clearanceApexCm.z + std::max( r, tuckedH - r );
		if ( highSweepZ > lowSweepZ + 2.0f ) {
			const V3 highSweepStart{ lowSweepStart.x, lowSweepStart.y, highSweepZ };
			if ( world.sphereCastClosest( highSweepStart, sweepR, sweepDelta, ctx.collisionLayerMask )
					 .hit ) {
				return false;
			}
		}

		// Verify tucked body capsule directly over the apex peak
		CharacterCapsule apexCap{};
		apexCap.radiusCm = sweepR;
		apexCap.halfHeightCm = std::max( 1.0f, body.crouchedHalfHeightCm );
		apexCap.centerCm = V3{ clearanceApexCm.x, clearanceApexCm.y,
							   clearanceApexCm.z + apexCap.halfHeightCm + r };
		apexCap.upAxis = V3{ 0.0f, 0.0f, 1.0f };
		if ( world.minDistanceToScene( apexCap, ctx.collisionLayerMask ) < 0.0f ) {
			return false;
		}

		if ( !traversal_detail::hasStandingCapsuleClearance( world, body, landingHit.pointCm,
															 landingHit.normal,
															 ctx.collisionLayerMask ) ) {
			return false;
		}

		// 6. Handedness & bilateral deck hand anchors
		const float halfSpread = 0.5f * body.shoulderWidthCm * cfg_.ledgeHandSpreadFactor;
		const float handInset = std::min( 12.0f, std::max( firstInset, 0.5f * obstacleDepthCm ) );

		auto probeHandAnchor = [&]( V3 latVec, V3& outAnchor ) noexcept -> bool {
			const V3 base{ edgePointCm.x + toWall.x * handInset + latVec.x,
						   edgePointCm.y + toWall.y * handInset + latVec.y, deckStartZ };
			const SceneQueryHit hh = traversal_detail::castRay(
				world, base, V3{ 0.0f, 0.0f, -1.0f }, deckProbeLen, ctx.collisionLayerMask );
			if ( hh.hit && !hh.startedPenetrating && hh.normal.z >= cosMaxSlope &&
				 std::fabs( hh.pointCm.z - topZ ) <= 12.0f ) {
				outAnchor = hh.pointCm;
				return true;
			}
			outAnchor = V3{ base.x, base.y, topZ };
			return false;
		};

		V3 leftHandAnchor{};
		V3 rightHandAnchor{};
		const bool leftSolid = probeHandAnchor( leftDir * halfSpread, leftHandAnchor );
		const bool rightSolid = probeHandAnchor( rightDir * halfSpread, rightHandAnchor );
		const V3 centerAnchor{ edgePointCm.x + toWall.x * handInset,
							   edgePointCm.y + toWall.y * handInset, topZ };

		VaultHandedness chosenHand = VaultHandedness::None;
		if ( ctx.handAvailability == HandAvailability::RightOccupied ) {
			chosenHand = VaultHandedness::LeftHand;
			if ( !leftSolid ) {
				leftHandAnchor = centerAnchor;
			}
		} else if ( ctx.handAvailability == HandAvailability::LeftOccupied ) {
			chosenHand = VaultHandedness::RightHand;
			if ( !rightSolid ) {
				rightHandAnchor = centerAnchor;
			}
		} else {
			// BothFree
			const bool highVault =
				( obstacleHeightCm >= cfg_.twoHandedVaultHeightThresholdCm ) || isAirborne;
			if ( highVault && leftSolid && rightSolid ) {
				chosenHand = VaultHandedness::TwoHanded;
			} else if ( leftSolid && !rightSolid ) {
				chosenHand = VaultHandedness::LeftHand;
			} else if ( rightSolid && !leftSolid ) {
				chosenHand = VaultHandedness::RightHand;
			} else {
				const float sideCheckDist = body.capsuleRadiusCm + halfSpread;
				const float sideProbeR = std::max( 2.0f, 0.4f * body.capsuleRadiusCm );
				const V3 apexMid{ clearanceApexCm.x, clearanceApexCm.y, lowSweepZ };
				const bool leftSideClear =
					!world.sphereCastClosest( apexMid, sideProbeR, leftDir * sideCheckDist,
											  ctx.collisionLayerMask )
						 .hit;
				const bool rightSideClear =
					!world.sphereCastClosest( apexMid, sideProbeR, rightDir * sideCheckDist,
											  ctx.collisionLayerMask )
						 .hit;
				if ( leftSideClear && !rightSideClear ) {
					chosenHand = VaultHandedness::LeftHand;
				} else if ( rightSideClear && !leftSideClear ) {
					chosenHand = VaultHandedness::RightHand;
				} else {
					const float latVel = simd_dot( ctx.velocityCmS, rightDir );
					const float latFwd = simd_dot( fwdXY, rightDir );
					if ( latVel > 15.0f || latFwd > 0.12f ) {
						chosenHand = VaultHandedness::RightHand;
					} else {
						chosenHand = VaultHandedness::LeftHand;
					}
				}
				if ( !leftSolid ) {
					leftHandAnchor = centerAnchor;
				}
				if ( !rightSolid ) {
					rightHandAnchor = centerAnchor;
				}
			}
		}

		outVault.kind = TraversalOpportunityKind::Vault;
		outVault.vaultHand = chosenHand;
		outVault.hangStyle = HangStyle::None;
		outVault.surfaceId = wallHit.colliderId;
		outVault.obstacleHeightCm = obstacleHeightCm;
		outVault.obstacleDepthCm = obstacleDepthCm;
		outVault.dropHeightCm = dropHeightCm;
		outVault.approachPosCm = ctx.feetPositionCm;
		outVault.edgePointCm = edgePointCm;
		outVault.wallNormal = wallNormal;
		outVault.surfaceNormal = topHit.normal;
		outVault.leftHandAnchorCm = leftHandAnchor;
		outVault.rightHandAnchorCm = rightHandAnchor;
		outVault.clearanceApexCm = clearanceApexCm;
		outVault.landingPosCm = landingHit.pointCm;
		outVault.landingNormal = landingHit.normal;
		outVault.targetYawRad = targetYaw;

		const float distNorm = std::clamp( bestWallDist / std::max( 1.0f, probeDist ), 0.0f, 1.0f );
		const float alignDot = std::clamp( simd_dot( toWall, fwdXY ), 0.0f, 1.0f );
		const float fwdSpeedBonus = ( simd_dot( ctx.velocityCmS, toWall ) > 40.0f ) ? 0.06f : 0.0f;
		outVault.score = 1.10f - 0.28f * distNorm + 0.12f * alignDot + fwdSpeedBonus;
		return true;
	}

	// Validates a single ledge grip position (center lip, top depth, bilateral hands,
	// braced vs free hang, and pull-up standing clearance) without probing shimmy neighbors.
	[[nodiscard]] bool validateLedgeCore( const SceneQueryWorld& world, const CharacterBodySpec& body,
										  V3 wallHintCm, V3 wallNormalHint, float topZHint, float refFeetZ,
										  uint32_t layerMask, bool reconfirmFrontWall,
										  TraversalOpportunity& outLedge ) const noexcept {
		outLedge = {};
		const float cosMaxSlope = std::cos( cfg_.maxWalkableTopSlopeDeg * traversal_detail::kDegToRad );
		V3 wallNormal = traversal_detail::safeNormalizeXY( wallNormalHint, V3{ 0.0f, -1.0f, 0.0f } );
		V3 toWall = -wallNormal;
		V3 wallFacePt = wallHintCm;
		uint64_t surfaceId = 0u;

		if ( reconfirmFrontWall ) {
			const float backOff = body.capsuleRadiusCm + 12.0f;
			const float probeZ = topZHint - std::min( 10.0f, std::max( 4.0f, 0.5f * cfg_.probeStepCm ) );
			const V3 rayOrigin{ wallHintCm.x + wallNormal.x * backOff,
								wallHintCm.y + wallNormal.y * backOff, probeZ };
			const SceneQueryHit fHit =
				traversal_detail::castRay( world, rayOrigin, toWall, backOff + 24.0f, layerMask );
			if ( !fHit.hit || fHit.startedPenetrating || std::fabs( fHit.normal.z ) > cfg_.wallMaxUpDot ) {
				return false;
			}
			const V3 newN = traversal_detail::safeNormalizeXY( fHit.normal, wallNormal );
			if ( simd_dot( newN, wallNormal ) < 0.5f ) {
				return false;
			}
			wallNormal = newN;
			toWall = -wallNormal;
			wallFacePt = fHit.pointCm;
			surfaceId = fHit.colliderId;
		}

		const V3 leftDir = traversal_detail::leftOfXY( toWall );
		const V3 rightDir = traversal_detail::rightOfXY( toWall );
		const float targetYaw = traversal_detail::yawFromDirXY( toWall );

		// 1. Trace top surface downward at front lip (below any overhead ceiling)
		const float desiredDownStartZ = topZHint + std::max( 16.0f, cfg_.probeStepCm );
		const V3 frontAirBase{ wallFacePt.x + wallNormal.x * 4.0f, wallFacePt.y + wallNormal.y * 4.0f,
							   topZHint - 6.0f };
		const float downStartZ =
			traversal_detail::clampBelowCeilingZ( world, frontAirBase, desiredDownStartZ, layerMask );
		const float downLen = ( downStartZ - ( topZHint - 24.0f ) );
		if ( downLen <= 4.0f ) {
			return false;
		}

		const float lipInset = std::min( 4.0f, 0.25f * cfg_.ledgeMinTopDepthCm );
		const SceneQueryHit topHit = traversal_detail::castRay(
			world,
			V3{ wallFacePt.x + toWall.x * lipInset, wallFacePt.y + toWall.y * lipInset, downStartZ },
			V3{ 0.0f, 0.0f, -1.0f }, downLen, layerMask );
		if ( !topHit.hit || topHit.startedPenetrating || topHit.normal.z < cosMaxSlope ) {
			return false;
		}
		if ( std::fabs( topHit.pointCm.z - topZHint ) > 20.0f ) {
			return false;
		}
		if ( surfaceId == 0u ) {
			surfaceId = topHit.colliderId;
		}

		const V3 edgePointCm{ wallFacePt.x, wallFacePt.y, topHit.pointCm.z };

		// 2. Verify minimum usable top depth (`ledgeMinTopDepthCm`) and unobstructed finger pocket
		const float depthSampleDist = std::max( 1.0f, cfg_.ledgeMinTopDepthCm - 0.5f );
		const float maxSlopeDrop =
			cfg_.ledgeMinTopDepthCm * std::tan( cfg_.maxWalkableTopSlopeDeg * traversal_detail::kDegToRad ) +
			8.0f;
		const float depthStartZ = std::min( downStartZ, edgePointCm.z + maxSlopeDrop + 6.0f );
		const SceneQueryHit depthHit = traversal_detail::castRay(
			world,
			V3{ edgePointCm.x + toWall.x * depthSampleDist, edgePointCm.y + toWall.y * depthSampleDist,
				depthStartZ },
			V3{ 0.0f, 0.0f, -1.0f }, ( depthStartZ - edgePointCm.z ) + maxSlopeDrop + 8.0f, layerMask );
		if ( !depthHit.hit || depthHit.startedPenetrating || depthHit.normal.z < cosMaxSlope ||
			 std::fabs( depthHit.pointCm.z - edgePointCm.z ) > maxSlopeDrop ) {
			return false;
		}

		// 3. Verify BOTH left and right hand anchors sit on solid edge with no obstruction
		const float halfSpread = 0.5f * body.shoulderWidthCm * cfg_.ledgeHandSpreadFactor;
		const float gripInset = std::min( std::max( 2.0f, body.handGripRadiusCm ),
										  0.35f * cfg_.ledgeMinTopDepthCm );
		const float handSphereR = std::max( 1.5f, 0.7f * body.handGripRadiusCm );

		auto verifyHand = [&]( V3 latOffset, V3& outHandPos ) noexcept -> bool {
			const V3 probeXY{ edgePointCm.x + latOffset.x + toWall.x * gripInset,
							  edgePointCm.y + latOffset.y + toWall.y * gripInset, edgePointCm.z };
			const float hStartZ = std::min( downStartZ, edgePointCm.z + 14.0f );
			const SceneQueryHit hh = traversal_detail::castRay(
				world, V3{ probeXY.x, probeXY.y, hStartZ }, V3{ 0.0f, 0.0f, -1.0f },
				( hStartZ - edgePointCm.z ) + 14.0f, layerMask );
			if ( !hh.hit || hh.startedPenetrating || hh.normal.z < cosMaxSlope ||
				 std::fabs( hh.pointCm.z - edgePointCm.z ) > 10.0f ) {
				return false;
			}
			outHandPos = hh.pointCm;

			// Confirm unobstructed hand approach above the lip
			const float pocketZ = outHandPos.z + handSphereR + 1.5f;
			const float sweepBack = body.handGripRadiusCm + 4.0f;
			const V3 sweepStart{ edgePointCm.x + latOffset.x + wallNormal.x * sweepBack,
								 edgePointCm.y + latOffset.y + wallNormal.y * sweepBack, pocketZ };
			const V3 sweepDelta = toWall * ( sweepBack + gripInset );
			if ( world.sphereCastClosest( sweepStart, handSphereR, sweepDelta, layerMask ).hit ) {
				return false;
			}
			return true;
		};

		V3 leftHandAnchor{};
		V3 rightHandAnchor{};
		if ( !verifyHand( leftDir * halfSpread, leftHandAnchor ) ||
			 !verifyHand( rightDir * halfSpread, rightHandAnchor ) ) {
			return false;
		}

		// 4. Classify HangStyle::Braced vs HangStyle::Free by probing wall below hanging feet/shins
		const V3 hangColXY{ edgePointCm.x + wallNormal.x * body.capsuleRadiusCm,
							edgePointCm.y + wallNormal.y * body.capsuleRadiusCm, edgePointCm.z - 10.0f };
		const SceneQueryHit belowFloorHit = traversal_detail::castRay(
			world, hangColXY, V3{ 0.0f, 0.0f, -1.0f }, body.armReachUpCm, layerMask );
		const float floorMinZ = ( belowFloorHit.hit && !belowFloorHit.startedPenetrating )
									? ( belowFloorHit.pointCm.z + 15.0f )
									: ( edgePointCm.z - body.armReachUpCm * 0.85f );
		const float braceProbeZ =
			std::min( edgePointCm.z - 20.0f,
					  std::max( floorMinZ, edgePointCm.z - body.armReachUpCm * 0.72f ) );
		const V3 braceOrigin{ hangColXY.x, hangColXY.y, braceProbeZ };
		const SceneQueryHit braceHit = traversal_detail::castRay(
			world, braceOrigin, toWall, cfg_.bracedHangWallProbeDistCm, layerMask );
		const bool isBraced =
			braceHit.hit && ( braceHit.startedPenetrating ||
							  std::fabs( braceHit.normal.z ) <= cfg_.wallMaxUpDot );
		const HangStyle hangStyle = isBraced ? HangStyle::Braced : HangStyle::Free;

		// 5. Check standing capsule clearance on top deck (`canPullUp`)
		const float standInset = std::max( cfg_.ledgeMinTopDepthCm, body.capsuleRadiusCm + 6.0f );
		const float standCastStartZ = edgePointCm.z + maxSlopeDrop + 18.0f;
		const SceneQueryHit standFloorHit = traversal_detail::castRay(
			world,
			V3{ edgePointCm.x + toWall.x * standInset, edgePointCm.y + toWall.y * standInset,
				standCastStartZ },
			V3{ 0.0f, 0.0f, -1.0f }, ( standCastStartZ - edgePointCm.z ) + maxSlopeDrop + 24.0f,
			layerMask );

		V3 landingPos = V3{ edgePointCm.x + toWall.x * standInset, edgePointCm.y + toWall.y * standInset,
							edgePointCm.z };
		V3 landingNormal = topHit.normal;
		bool canPullUp = false;
		if ( standFloorHit.hit && !standFloorHit.startedPenetrating &&
			 standFloorHit.normal.z >= cosMaxSlope ) {
			landingPos = standFloorHit.pointCm;
			landingNormal = standFloorHit.normal;
			canPullUp = traversal_detail::hasStandingCapsuleClearance( world, body, landingPos,
																	   landingNormal, layerMask );
		}

		outLedge.surfaceId = surfaceId;
		outLedge.hangStyle = hangStyle;
		outLedge.obstacleHeightCm = edgePointCm.z - refFeetZ;
		outLedge.obstacleDepthCm = cfg_.ledgeMinTopDepthCm;
		outLedge.edgePointCm = edgePointCm;
		outLedge.wallNormal = wallNormal;
		outLedge.surfaceNormal = topHit.normal;
		outLedge.leftHandAnchorCm = leftHandAnchor;
		outLedge.rightHandAnchorCm = rightHandAnchor;
		outLedge.clearanceApexCm =
			V3{ edgePointCm.x + toWall.x * ( 0.5f * cfg_.ledgeMinTopDepthCm ),
				edgePointCm.y + toWall.y * ( 0.5f * cfg_.ledgeMinTopDepthCm ),
				edgePointCm.z + cfg_.vaultClearanceMarginCm };
		outLedge.landingPosCm = landingPos;
		outLedge.landingNormal = landingNormal;
		outLedge.targetYawRad = targetYaw;
		outLedge.canPullUp = canPullUp;
		return true;
	}

	[[nodiscard]] bool probeSingleShimmyHop( const SceneQueryWorld& world, const CharacterBodySpec& body,
											 const TraversalOpportunity& currentHang, float dirSign,
											 float stepCm, uint32_t layerMask,
											 TraversalOpportunity& outNext ) const noexcept {
		outNext = {};
		if ( currentHang.kind == TraversalOpportunityKind::None || !( stepCm > 1e-3f ) ||
			 std::fabs( dirSign ) <= 1e-6f ) {
			return false;
		}

		const V3 wallN =
			traversal_detail::safeNormalizeXY( currentHang.wallNormal, V3{ 0.0f, -1.0f, 0.0f } );
		const V3 toWall = -wallN;
		const V3 latDir =
			( dirSign < 0.0f ) ? traversal_detail::leftOfXY( toWall ) : traversal_detail::rightOfXY( toWall );
		const V3 stepDelta = latDir * stepCm;

		// Ensure hands and hanging torso have an unobstructed lateral path along the wall face
		const float handSweepR = std::max( 1.5f, 0.7f * body.handGripRadiusCm );
		const V3 handStart{ currentHang.edgePointCm.x + wallN.x * ( body.handGripRadiusCm + 4.0f ),
							currentHang.edgePointCm.y + wallN.y * ( body.handGripRadiusCm + 4.0f ),
							currentHang.edgePointCm.z };
		if ( world.sphereCastClosest( handStart, handSweepR, stepDelta, layerMask ).hit ) {
			return false;
		}

		const float torsoSweepR = std::max( 2.0f, 0.7f * body.capsuleRadiusCm );
		const float torsoZ = currentHang.edgePointCm.z - std::max( 35.0f, body.standingHalfHeightCm );
		const V3 torsoStart{ currentHang.edgePointCm.x + wallN.x * ( body.capsuleRadiusCm + 3.0f ),
							 currentHang.edgePointCm.y + wallN.y * ( body.capsuleRadiusCm + 3.0f ), torsoZ };
		if ( world.sphereCastClosest( torsoStart, torsoSweepR, stepDelta, layerMask ).hit ) {
			return false;
		}

		const V3 nextHint = currentHang.edgePointCm + stepDelta;
		const float refFeetZ = ( currentHang.obstacleHeightCm > 1.0f )
								   ? ( currentHang.edgePointCm.z - currentHang.obstacleHeightCm )
								   : ( currentHang.edgePointCm.z - body.armReachUpCm );
		if ( !validateLedgeCore( world, body, nextHint, wallN, currentHang.edgePointCm.z, refFeetZ,
								 layerMask, true, outNext ) ) {
			return false;
		}

		outNext.kind = TraversalOpportunityKind::LedgeCatch;
		outNext.approachPosCm = currentHang.approachPosCm + stepDelta;
		outNext.score = currentHang.score;
		return true;
	}

	[[nodiscard]] bool probeLedgeAndMantle( const SceneQueryWorld& world, const CharacterBodySpec& body,
											const TraversalQueryContext& ctx, V3 fwdXY,
											TraversalOpportunity& outLedge ) const noexcept {
		outLedge = {};
		if ( !ctx.wantVaultOrClimb || ctx.handAvailability == HandAvailability::BothOccupied ||
			 ctx.currentMode == MovementMode::Climbing ) {
			return false;
		}

		const bool isAirborne = ( ctx.currentMode == MovementMode::Airborne );
		const float probeDist =
			isAirborne ? cfg_.airborneForwardProbeDistCm : cfg_.forwardProbeDistCm;
		const float feetZ = ctx.feetPositionCm.z;

		const float minSearchH =
			isAirborne ? cfg_.minLedgeCatchHeightCm
					   : std::min( cfg_.minMantleHeightCm, cfg_.minLedgeCatchHeightCm );
		const float maxSearchH =
			isAirborne ? cfg_.maxLedgeCatchHeightCm
					   : std::max( cfg_.maxMantleHeightCm, cfg_.maxLedgeCatchHeightCm );

		const float stepZ = std::max( 4.0f, 0.5f * cfg_.probeStepCm );
		const float startH = std::max( 12.0f, minSearchH - stepZ );
		const float endH = maxSearchH + stepZ;

		bool hasPrevWall = false;
		SceneQueryHit prevWallHit{};
		float prevWallH = 0.0f;

		auto tryLedgeAtWallHit = [&]( const SceneQueryHit& wallHit, float openH ) noexcept {
			const V3 wallNormal = traversal_detail::safeNormalizeXY( wallHit.normal, -fwdXY );
			const V3 toWall = -wallNormal;
			const float alignDot = simd_dot( toWall, fwdXY );
			if ( alignDot < traversal_detail::kWallApproachMinDot ) {
				return;
			}

			TraversalOpportunity cand{};
			const float topHintZ = feetZ + 0.5f * ( prevWallH + openH );
			if ( !validateLedgeCore( world, body, wallHit.pointCm, wallNormal, topHintZ, feetZ,
									 ctx.collisionLayerMask, false, cand ) ) {
				return;
			}
			cand.surfaceId = wallHit.colliderId;
			cand.approachPosCm = ctx.feetPositionCm;

			const float hCm = cand.obstacleHeightCm;
			if ( !isAirborne && cand.canPullUp && hCm >= cfg_.minMantleHeightCm - 1e-3f &&
				 hCm <= cfg_.maxMantleHeightCm + 1e-3f ) {
				cand.kind = TraversalOpportunityKind::Mantle;
			} else if ( hCm >= cfg_.minLedgeCatchHeightCm - 1e-3f &&
						hCm <= cfg_.maxLedgeCatchHeightCm + 1e-3f ) {
				cand.kind = TraversalOpportunityKind::LedgeCatch;
			} else {
				return;
			}

			// Probe lateral shimmy feasibility at ±shimmyProbeStepCm along ledge tangent
			TraversalOpportunity shimmyTmp{};
			cand.canShimmyLeft = probeSingleShimmyHop( world, body, cand, -1.0f, cfg_.shimmyProbeStepCm,
													   ctx.collisionLayerMask, shimmyTmp );
			cand.canShimmyRight = probeSingleShimmyHop( world, body, cand, +1.0f, cfg_.shimmyProbeStepCm,
														ctx.collisionLayerMask, shimmyTmp );

			const float distNorm =
				std::clamp( wallHit.t / std::max( 1.0f, probeDist ), 0.0f, 1.0f );
			float basePriority = 0.90f;
			if ( cand.kind == TraversalOpportunityKind::Mantle ) {
				basePriority = 0.95f;
			} else if ( isAirborne ) {
				basePriority = 1.15f;
			}
			cand.score = basePriority - 0.25f * distNorm + 0.12f * std::clamp( alignDot, 0.0f, 1.0f );

			if ( traversal_detail::isBetterCandidate( cand, outLedge ) ) {
				outLedge = cand;
			}
		};

		for ( float h = startH; h <= endH + 0.5f; h += stepZ ) {
			const V3 origin{ ctx.feetPositionCm.x, ctx.feetPositionCm.y, feetZ + h };
			const SceneQueryHit curr =
				traversal_detail::castRay( world, origin, fwdXY, probeDist, ctx.collisionLayerMask );
			const bool currIsWall =
				curr.hit && !curr.startedPenetrating && std::fabs( curr.normal.z ) <= cfg_.wallMaxUpDot;

			if ( hasPrevWall ) {
				const bool openAbovePrev =
					!curr.hit || ( !curr.startedPenetrating &&
								   curr.t >= prevWallHit.t + cfg_.ledgeMinTopDepthCm );
				if ( openAbovePrev ) {
					tryLedgeAtWallHit( prevWallHit, h );
					hasPrevWall = false;
				}
			}

			if ( currIsWall ) {
				if ( !hasPrevWall || curr.t <= prevWallHit.t + cfg_.ledgeMinTopDepthCm ) {
					prevWallHit = curr;
					prevWallH = h;
					hasPrevWall = true;
				}
			} else if ( !curr.hit ) {
				hasPrevWall = false;
			}
		}

		return outLedge.kind != TraversalOpportunityKind::None;
	}

	[[nodiscard]] bool probeDropOff( const SceneQueryWorld& world, const CharacterBodySpec& body,
									 const TraversalQueryContext& ctx, V3 fwdXY,
									 TraversalOpportunity& outDropOff ) const noexcept {
		outDropOff = {};
		if ( ctx.currentMode != MovementMode::Grounded && ctx.currentMode != MovementMode::Crouched ) {
			return false;
		}

		const V3 feetPos = ctx.feetPositionCm;

		// Confirm character actually has floor support right under feet (prevents false hits in empty scenes)
		const SceneQueryHit underFeet = traversal_detail::castRay(
			world, V3{ feetPos.x, feetPos.y, feetPos.z + 12.0f }, V3{ 0.0f, 0.0f, -1.0f }, 30.0f,
			ctx.collisionLayerMask );
		if ( !underFeet.hit || underFeet.startedPenetrating ) {
			return false;
		}

		// Ensure path forward to edge is not blocked by a waist-high wall
		const SceneQueryHit blockHit = traversal_detail::castRay(
			world, V3{ feetPos.x, feetPos.y, feetPos.z + 40.0f }, fwdXY, cfg_.dropOffProbeForwardCm,
			ctx.collisionLayerMask );
		if ( blockHit.hit ) {
			return false;
		}

		// Cast downward ahead of feet to detect floor drop-off
		const V3 aheadXY{ feetPos.x + fwdXY.x * cfg_.dropOffProbeForwardCm,
						  feetPos.y + fwdXY.y * cfg_.dropOffProbeForwardCm, feetPos.z };
		const float downStartZ = underFeet.pointCm.z + 20.0f;
		const SceneQueryHit aheadDown = traversal_detail::castRay(
			world, V3{ aheadXY.x, aheadXY.y, downStartZ }, V3{ 0.0f, 0.0f, -1.0f },
			20.0f + cfg_.dropOffMaxProbeDepthCm, ctx.collisionLayerMask );

		float dropHeightCm = cfg_.dropOffMaxProbeDepthCm;
		V3 landingPos{ aheadXY.x, aheadXY.y, underFeet.pointCm.z - cfg_.dropOffMaxProbeDepthCm };
		V3 landingNormal{ 0.0f, 0.0f, 1.0f };
		if ( aheadDown.hit && !aheadDown.startedPenetrating ) {
			dropHeightCm = underFeet.pointCm.z - aheadDown.pointCm.z;
			if ( dropHeightCm < cfg_.dropOffMinHeightCm - 1e-3f ) {
				return false;
			}
			landingPos = aheadDown.pointCm;
			landingNormal = aheadDown.normal;
		}

		// Bisect [0, dropOffProbeForwardCm] to locate exact top floor lip
		float loD = 0.0f;
		float hiD = cfg_.dropOffProbeForwardCm;
		const float edgeRayLen = 15.0f + 0.5f * cfg_.dropOffMinHeightCm;
		for ( int b = 0; b < 5; ++b ) {
			const float midD = 0.5f * ( loD + hiD );
			const V3 sampleOrigin{ feetPos.x + fwdXY.x * midD, feetPos.y + fwdXY.y * midD,
								   underFeet.pointCm.z + 15.0f };
			const SceneQueryHit sh = traversal_detail::castRay(
				world, sampleOrigin, V3{ 0.0f, 0.0f, -1.0f }, edgeRayLen, ctx.collisionLayerMask );
			if ( sh.hit && !sh.startedPenetrating &&
				 ( underFeet.pointCm.z - sh.pointCm.z ) < 0.5f * cfg_.dropOffMinHeightCm ) {
				loD = midD;
			} else {
				hiD = midD;
			}
		}

		const float edgeDist = 0.5f * ( loD + hiD );
		V3 edgePointCm{ feetPos.x + fwdXY.x * edgeDist, feetPos.y + fwdXY.y * edgeDist,
						underFeet.pointCm.z };
		V3 outwardNormal = fwdXY;
		uint64_t surfaceId = underFeet.colliderId;

		// Probe vertical face just below the lip to obtain exact wall normal and lip coordinates
		const V3 faceProbeOrigin{ edgePointCm.x + fwdXY.x * 16.0f, edgePointCm.y + fwdXY.y * 16.0f,
								  underFeet.pointCm.z - 12.0f };
		const SceneQueryHit faceHit = traversal_detail::castRay(
			world, faceProbeOrigin, -fwdXY, 32.0f, ctx.collisionLayerMask );
		if ( faceHit.hit && !faceHit.startedPenetrating &&
			 std::fabs( faceHit.normal.z ) <= cfg_.wallMaxUpDot ) {
			outwardNormal = traversal_detail::safeNormalizeXY( faceHit.normal, fwdXY );
			edgePointCm.x = faceHit.pointCm.x;
			edgePointCm.y = faceHit.pointCm.y;
			surfaceId = faceHit.colliderId;
		}

		const V3 toWall = -outwardNormal;
		const V3 leftDir = traversal_detail::leftOfXY( toWall );
		const V3 rightDir = traversal_detail::rightOfXY( toWall );
		const float halfSpread = 0.5f * body.shoulderWidthCm * cfg_.ledgeHandSpreadFactor;
		const float gripInset =
			std::min( std::max( 2.0f, body.handGripRadiusCm ), 0.35f * cfg_.ledgeMinTopDepthCm );
		V3 leftHandAnchor = edgePointCm + leftDir * halfSpread + toWall * gripInset;
		V3 rightHandAnchor = edgePointCm + rightDir * halfSpread + toWall * gripInset;

		const float distNorm =
			std::clamp( edgeDist / std::max( 1.0f, cfg_.dropOffProbeForwardCm ), 0.0f, 1.0f );

		if ( ctx.wantDropToHang && ctx.handAvailability != HandAvailability::BothOccupied ) {
			// Verify solid top edge under both left and right hands for drop-to-hang grip
			const float cosMaxSlope =
				std::cos( cfg_.maxWalkableTopSlopeDeg * traversal_detail::kDegToRad );
			const SceneQueryHit lhHit = traversal_detail::castRay(
				world, V3{ leftHandAnchor.x, leftHandAnchor.y, edgePointCm.z + 12.0f },
				V3{ 0.0f, 0.0f, -1.0f }, 24.0f, ctx.collisionLayerMask );
			const SceneQueryHit rhHit = traversal_detail::castRay(
				world, V3{ rightHandAnchor.x, rightHandAnchor.y, edgePointCm.z + 12.0f },
				V3{ 0.0f, 0.0f, -1.0f }, 24.0f, ctx.collisionLayerMask );

			if ( lhHit.hit && !lhHit.startedPenetrating && lhHit.normal.z >= cosMaxSlope && rhHit.hit &&
				 !rhHit.startedPenetrating && rhHit.normal.z >= cosMaxSlope ) {
				leftHandAnchor = lhHit.pointCm;
				rightHandAnchor = rhHit.pointCm;

				const float braceDrop = std::min( body.armReachUpCm * 0.72f,
												  std::max( 15.0f, dropHeightCm - 15.0f ) );
				const V3 braceOrigin{ edgePointCm.x + outwardNormal.x * body.capsuleRadiusCm,
									  edgePointCm.y + outwardNormal.y * body.capsuleRadiusCm,
									  edgePointCm.z - braceDrop };
				const SceneQueryHit braceHit = traversal_detail::castRay(
					world, braceOrigin, toWall, cfg_.bracedHangWallProbeDistCm, ctx.collisionLayerMask );
				const bool isBraced =
					braceHit.hit && ( braceHit.startedPenetrating ||
									  std::fabs( braceHit.normal.z ) <= cfg_.wallMaxUpDot );

				const float hangOffset = body.capsuleRadiusCm + 3.0f;
				const float hangFeetZ = edgePointCm.z - std::min( body.armReachUpCm, dropHeightCm );

				outDropOff.kind = TraversalOpportunityKind::LedgeDropToHang;
				outDropOff.hangStyle = isBraced ? HangStyle::Braced : HangStyle::Free;
				outDropOff.surfaceId = surfaceId;
				outDropOff.dropHeightCm = dropHeightCm;
				outDropOff.approachPosCm = feetPos;
				outDropOff.edgePointCm = edgePointCm;
				outDropOff.wallNormal = outwardNormal;
				outDropOff.surfaceNormal = underFeet.normal;
				outDropOff.leftHandAnchorCm = leftHandAnchor;
				outDropOff.rightHandAnchorCm = rightHandAnchor;
				outDropOff.clearanceApexCm =
					V3{ edgePointCm.x + outwardNormal.x * ( 0.5f * body.capsuleRadiusCm ),
						edgePointCm.y + outwardNormal.y * ( 0.5f * body.capsuleRadiusCm ),
						edgePointCm.z + cfg_.vaultClearanceMarginCm };
				outDropOff.landingPosCm =
					V3{ edgePointCm.x + outwardNormal.x * hangOffset,
						edgePointCm.y + outwardNormal.y * hangOffset, hangFeetZ };
				outDropOff.landingNormal = landingNormal;
				outDropOff.targetYawRad = traversal_detail::yawFromDirXY( toWall );
				outDropOff.canPullUp = true;

				TraversalOpportunity shimmyTmp{};
				outDropOff.canShimmyLeft = probeSingleShimmyHop(
					world, body, outDropOff, -1.0f, cfg_.shimmyProbeStepCm, ctx.collisionLayerMask,
					shimmyTmp );
				outDropOff.canShimmyRight = probeSingleShimmyHop(
					world, body, outDropOff, +1.0f, cfg_.shimmyProbeStepCm, ctx.collisionLayerMask,
					shimmyTmp );
				outDropOff.score = 1.05f - 0.20f * distNorm;
				return true;
			}
		}

		outDropOff.kind = TraversalOpportunityKind::DropOff;
		outDropOff.surfaceId = surfaceId;
		outDropOff.dropHeightCm = dropHeightCm;
		outDropOff.approachPosCm = feetPos;
		outDropOff.edgePointCm = edgePointCm;
		outDropOff.wallNormal = outwardNormal;
		outDropOff.surfaceNormal = underFeet.normal;
		outDropOff.leftHandAnchorCm = leftHandAnchor;
		outDropOff.rightHandAnchorCm = rightHandAnchor;
		outDropOff.clearanceApexCm =
			V3{ edgePointCm.x + outwardNormal.x * body.capsuleRadiusCm,
				edgePointCm.y + outwardNormal.y * body.capsuleRadiusCm, edgePointCm.z };
		outDropOff.landingPosCm = landingPos;
		outDropOff.landingNormal = landingNormal;
		outDropOff.targetYawRad = traversal_detail::yawFromDirXY( outwardNormal );
		outDropOff.score = 0.50f - 0.15f * distNorm;
		return true;
	}

public:
	explicit TraversalDetector( const TraversalDetectorConfig& cfg = {} ) : cfg_( cfg ) {
		reserveInitialLadders();
	}

	void setConfig( const TraversalDetectorConfig& cfg ) {
		cfg_ = cfg;
		reserveInitialLadders();
	}

	[[nodiscard]] const TraversalDetectorConfig& config() const noexcept { return cfg_; }

	// Registers a new ladder or updates an existing entry with the same ladderId.
	// Returns false only when cfg_.maxLadders > 0 and adding a new entry would exceed it.
	bool registerLadder( const LadderDescriptor& desc ) {
		for ( LadderDescriptor& existing : ladders_ ) {
			if ( existing.ladderId == desc.ladderId ) {
				existing = desc;
				return true;
			}
		}
		if ( cfg_.maxLadders > 0u && ladders_.size() >= static_cast<size_t>( cfg_.maxLadders ) ) {
			return false;
		}
		ladders_.push_back( desc );
		return true;
	}

	bool unregisterLadder( uint64_t ladderId ) noexcept {
		for ( size_t i = 0u; i < ladders_.size(); ++i ) {
			if ( ladders_[i].ladderId == ladderId ) {
				ladders_.erase( ladders_.begin() + static_cast<std::ptrdiff_t>( i ) );
				return true;
			}
		}
		return false;
	}

	void clearLadders() noexcept { ladders_.clear(); }

	[[nodiscard]] const LadderDescriptor* findLadderById( uint64_t ladderId ) const noexcept {
		for ( const LadderDescriptor& ladder : ladders_ ) {
			if ( ladder.ladderId == ladderId ) {
				return &ladder;
			}
		}
		return nullptr;
	}

	[[nodiscard]] const std::vector<LadderDescriptor>& ladders() const noexcept { return ladders_; }

	// Zero-allocation, lock-free environmental traversal probe across ladders, vaults,
	// ledges/mantles, and drop-offs with deterministic scoring and tie-breaking.
	[[nodiscard]] TraversalDetectionResult detect( const SceneQueryWorld& world,
												   const CharacterBodySpec& body,
												   const TraversalQueryContext& ctx ) const noexcept {
		TraversalDetectionResult res{};
		const V3 fwdXY = traversal_detail::resolveForwardXY( ctx );

		if ( probeLadders( world, body, ctx, fwdXY, res.ladderCandidate ) ) {
			++res.candidateCount;
		}
		if ( probeVault( world, body, ctx, fwdXY, res.vaultCandidate ) ) {
			++res.candidateCount;
		}
		if ( probeLedgeAndMantle( world, body, ctx, fwdXY, res.ledgeCandidate ) ) {
			++res.candidateCount;
		}
		if ( probeDropOff( world, body, ctx, fwdXY, res.dropOffCandidate ) ) {
			++res.candidateCount;
		}

		const TraversalOpportunity* all[4] = {
			&res.ladderCandidate,
			&res.vaultCandidate,
			&res.ledgeCandidate,
			&res.dropOffCandidate,
		};
		for ( const TraversalOpportunity* cand : all ) {
			if ( traversal_detail::isBetterCandidate( *cand, res.best ) ) {
				res.best = *cand;
			}
		}
		res.found = ( res.best.kind != TraversalOpportunityKind::None );
		return res;
	}

	// Zero-allocation live lateral shimmy edge validator while hanging.
	// dirSign < 0.0f probes character-left (+Z x toWall); dirSign > 0.0f probes character-right (toWall x +Z).
	[[nodiscard]] bool probeShimmyStep( const SceneQueryWorld& world, const CharacterBodySpec& body,
										const TraversalOpportunity& currentHang, float dirSign,
										float stepCm, uint32_t layerMask,
										TraversalOpportunity& outNext ) const noexcept {
		if ( !probeSingleShimmyHop( world, body, currentHang, dirSign, stepCm, layerMask, outNext ) ) {
			return false;
		}
		TraversalOpportunity neighborTmp{};
		outNext.canShimmyLeft = probeSingleShimmyHop( world, body, outNext, -1.0f, cfg_.shimmyProbeStepCm,
													  layerMask, neighborTmp );
		outNext.canShimmyRight = probeSingleShimmyHop( world, body, outNext, +1.0f, cfg_.shimmyProbeStepCm,
													   layerMask, neighborTmp );
		return true;
	}

	// Zero-allocation builder converting a TraversalOpportunity into strictly increasing
	// WarpAnchorSpec entries ready for MultiAnchorMotionWarper::preparePlan(...).
	[[nodiscard]] uint32_t
	buildWarpAnchors( const TraversalOpportunity& opp, const TraversalRigMapping& rig,
					  std::span<engine::animation::frontier::WarpAnchorSpec> outAnchors ) const noexcept {
		using engine::animation::frontier::LimbChainDef;
		using engine::animation::frontier::WarpAnchorKind;
		using engine::animation::frontier::WarpAnchorSpec;

		if ( opp.kind == TraversalOpportunityKind::None || outAnchors.empty() ) {
			return 0u;
		}

		const engine::animation::Quat facingRot = traversal_detail::quatFromYaw( opp.targetYawRad );
		uint32_t count = 0u;

		auto emit = [&]( WarpAnchorKind kind, float tNorm, V3 targetPos, uint32_t effBone,
						 const LimbChainDef& ik, bool pinIK, float holdHalf ) noexcept {
			if ( static_cast<size_t>( count ) >= outAnchors.size() ) {
				return;
			}
			WarpAnchorSpec spec{};
			spec.kind = kind;
			spec.normalizedTime = tNorm;
			spec.targetWorldPosCm = targetPos;
			spec.targetWorldRot = facingRot;
			spec.targetRootYawRad = opp.targetYawRad;
			spec.effectorBone = effBone;
			spec.limbIK = ik;
			spec.pinEffectorIK = pinIK && ik.valid;
			spec.lockEffectorRot = false;
			spec.contactHoldHalfWindow = holdHalf;
			outAnchors[count++] = spec;
		};

		const LimbChainDef kNoIK{};

		switch ( opp.kind ) {
			case TraversalOpportunityKind::Vault: {
				const bool rightHandPrimary = ( opp.vaultHand == VaultHandedness::RightHand );
				const uint32_t approachFoot = rightHandPrimary ? rig.leftFootBone : rig.rightFootBone;
				const LimbChainDef& approachLeg = rightHandPrimary ? rig.leftLegIK : rig.rightLegIK;
				const uint32_t landingFoot = rightHandPrimary ? rig.rightFootBone : rig.leftFootBone;
				const LimbChainDef& landingLeg = rightHandPrimary ? rig.rightLegIK : rig.leftLegIK;

				emit( WarpAnchorKind::ApproachFoot, 0.08f, opp.approachPosCm, approachFoot, approachLeg,
					  true, 0.025f );

				if ( opp.vaultHand == VaultHandedness::TwoHanded && outAnchors.size() >= 5u ) {
					emit( WarpAnchorKind::VaultHandContact, 0.32f, opp.leftHandAnchorCm, rig.leftHandBone,
						  rig.leftArmIK, true, 0.04f );
					emit( WarpAnchorKind::VaultHandContact, 0.36f, opp.rightHandAnchorCm,
						  rig.rightHandBone, rig.rightArmIK, true, 0.04f );
				} else if ( rightHandPrimary ) {
					emit( WarpAnchorKind::VaultHandContact, 0.34f, opp.rightHandAnchorCm,
						  rig.rightHandBone, rig.rightArmIK, true, 0.04f );
				} else {
					emit( WarpAnchorKind::VaultHandContact, 0.34f, opp.leftHandAnchorCm, rig.leftHandBone,
						  rig.leftArmIK, true, 0.04f );
				}

				emit( WarpAnchorKind::ClearanceApex, 0.58f, opp.clearanceApexCm, rig.rootBone, kNoIK,
					  false, 0.02f );
				emit( WarpAnchorKind::LandingFoot, 0.88f, opp.landingPosCm, landingFoot, landingLeg, true,
					  0.03f );
				break;
			}

			case TraversalOpportunityKind::Mantle: {
				emit( WarpAnchorKind::ApproachFoot, 0.08f, opp.approachPosCm, rig.leftFootBone,
					  rig.leftLegIK, true, 0.025f );
				if ( outAnchors.size() >= 5u ) {
					emit( WarpAnchorKind::LedgeGrab, 0.32f, opp.leftHandAnchorCm, rig.leftHandBone,
						  rig.leftArmIK, true, 0.04f );
					emit( WarpAnchorKind::LedgeGrab, 0.36f, opp.rightHandAnchorCm, rig.rightHandBone,
						  rig.rightArmIK, true, 0.04f );
				} else {
					emit( WarpAnchorKind::LedgeGrab, 0.34f, opp.leftHandAnchorCm, rig.leftHandBone,
						  rig.leftArmIK, true, 0.04f );
				}
				const V3 mantleApex{ opp.clearanceApexCm.x, opp.clearanceApexCm.y, opp.edgePointCm.z };
				emit( WarpAnchorKind::ClearanceApex, 0.64f, mantleApex, rig.rootBone, kNoIK, false, 0.02f );
				emit( WarpAnchorKind::LandingFoot, 0.90f, opp.landingPosCm, rig.rightFootBone,
					  rig.rightLegIK, true, 0.03f );
				break;
			}

			case TraversalOpportunityKind::LedgeCatch: {
				emit( WarpAnchorKind::ApproachFoot, 0.08f, opp.approachPosCm, rig.rootBone, kNoIK, false,
					  0.02f );
				emit( WarpAnchorKind::LedgeGrab, 0.68f, opp.leftHandAnchorCm, rig.leftHandBone,
					  rig.leftArmIK, true, 0.04f );
				emit( WarpAnchorKind::LedgeGrab, 0.76f, opp.rightHandAnchorCm, rig.rightHandBone,
					  rig.rightArmIK, true, 0.04f );
				break;
			}

			case TraversalOpportunityKind::LedgeDropToHang: {
				emit( WarpAnchorKind::ApproachFoot, 0.08f, opp.approachPosCm, rig.leftFootBone,
					  rig.leftLegIK, true, 0.025f );
				emit( WarpAnchorKind::LedgeGrab, 0.52f, opp.leftHandAnchorCm, rig.leftHandBone,
					  rig.leftArmIK, true, 0.04f );
				emit( WarpAnchorKind::LedgeGrab, 0.58f, opp.rightHandAnchorCm, rig.rightHandBone,
					  rig.rightArmIK, true, 0.04f );
				break;
			}

			case TraversalOpportunityKind::LadderMountBottom: {
				emit( WarpAnchorKind::ApproachFoot, 0.08f, opp.approachPosCm, rig.leftFootBone,
					  rig.leftLegIK, true, 0.025f );
				emit( WarpAnchorKind::LadderRung, 0.46f, opp.leftHandAnchorCm, rig.leftHandBone,
					  rig.leftArmIK, true, 0.04f );
				if ( outAnchors.size() >= 4u ) {
					emit( WarpAnchorKind::LadderRung, 0.54f, opp.rightHandAnchorCm, rig.rightHandBone,
						  rig.rightArmIK, true, 0.04f );
				}
				emit( WarpAnchorKind::LandingFoot, 0.88f, opp.landingPosCm, rig.rightFootBone,
					  rig.rightLegIK, true, 0.03f );
				break;
			}

			case TraversalOpportunityKind::LadderMountTop: {
				emit( WarpAnchorKind::ApproachFoot, 0.08f, opp.approachPosCm, rig.leftFootBone,
					  rig.leftLegIK, true, 0.025f );
				emit( WarpAnchorKind::LadderRung, 0.44f, opp.leftHandAnchorCm, rig.leftHandBone,
					  rig.leftArmIK, true, 0.04f );
				if ( outAnchors.size() >= 4u ) {
					emit( WarpAnchorKind::LadderRung, 0.52f, opp.rightHandAnchorCm, rig.rightHandBone,
						  rig.rightArmIK, true, 0.04f );
				}
				emit( WarpAnchorKind::LandingFoot, 0.88f, opp.landingPosCm, rig.rightFootBone,
					  rig.rightLegIK, true, 0.03f );
				break;
			}

			case TraversalOpportunityKind::LadderAirCatch: {
				emit( WarpAnchorKind::ApproachFoot, 0.10f, opp.approachPosCm, rig.rootBone, kNoIK, false,
					  0.02f );
				emit( WarpAnchorKind::LadderRung, 0.55f, opp.leftHandAnchorCm, rig.leftHandBone,
					  rig.leftArmIK, true, 0.04f );
				if ( outAnchors.size() >= 4u ) {
					emit( WarpAnchorKind::LadderRung, 0.62f, opp.rightHandAnchorCm, rig.rightHandBone,
						  rig.rightArmIK, true, 0.04f );
				}
				emit( WarpAnchorKind::LandingFoot, 0.90f, opp.landingPosCm, rig.rightFootBone,
					  rig.rightLegIK, true, 0.03f );
				break;
			}

			case TraversalOpportunityKind::DropOff: {
				emit( WarpAnchorKind::ApproachFoot, 0.10f, opp.approachPosCm, rig.leftFootBone,
					  rig.leftLegIK, true, 0.025f );
				emit( WarpAnchorKind::LandingFoot, 0.88f, opp.landingPosCm, rig.rightFootBone,
					  rig.rightLegIK, true, 0.03f );
				break;
			}

			case TraversalOpportunityKind::None:
				break;
		}

		return count;
	}
};

} // namespace engine::character
