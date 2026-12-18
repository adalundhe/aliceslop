#pragma once

// ============================================================================
// OrraMetal Frontier Euphoria-Class Dynamic Balance, Capture-Point Stumble
// Stepping, Reflexive Fall-Bracing & Physical Grab/Drag/Pin Solver
//
// Core capabilities:
//   1. Zero-Moment-Point / Instantaneous Capture-Point (ICP) Stumble Reflex:
//        x_cp = x_com + v_com / sqrt(g / h_com)
//      Evaluated live against the dynamic 2D convex foot support polygon
//      (pre-reserved from config; zero hardcoded vertex/limb/anchor ceilings!).
//      - Balanced: ankle/hip stance strategy & upright posture regulation.
//      - StumbleStepping: 1-N physical recovery stumble steps across flat ground,
//        slopes, or multi-step staircases + angular-momentum arm windmilling &
//        upper-torso counter-twist to arrest tip-over.
//      - FallBracing: gated through BiomechanicalToneSolver's neural reflex delay
//        ring buffer (immediate/alert vs 140-220 ms dazed vs suppressed when
//        unconscious). Extends arms/palms toward nearest floor OR wall impact
//        surface with eccentric shock-absorbing spring-dampers + chin-to-chest
//        head tuck (< 0.5x limp head impact velocity!).
//   2. Physical Ledge/Railing Clinging, Grabbing, Dragging & Pinning
//      (`RagdollGrabSolver`):
//      - Clasps nearby railings, ledges, barrel rims, or opponent limbs with real
//        grip-force break thresholds (F_pull > F_gripMax releases cleanly!).
//      - Supports kinematic dragging, slinging, and pinning bodies across stairs
//        and uneven terrain with zero steady-state heap allocations.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::physics::ragdoll::frontier {

// ============================================================================
// Mirrored Configuration (Zero Arbitrary Hard Limits!)
// ============================================================================

struct EuphoriaBalanceControllerConfig {
	uint32_t initialSupportVertexCapacity = 32u;
	uint32_t initialGrabAnchorCapacity = 64u;
	uint32_t initialLimbChainCapacity = 16u;
	float gravityMps2 = 9.80665f;
	float minComHeightCm = 30.0f;
	float maxSoleGapCm = 8.0f;
	float supportMarginCm = 1.5f;
	float stumbleTriggerMarginCm = 2.0f;
	float maxRecoverableCpDistCm = 105.0f;
	uint32_t maxConsecutiveStumbleSteps = 6u;
	float minUprightDotForRecovery = 0.55f;
	float minPelvisHeightRatioForRecovery = 0.52f;
	float stepOvershootCm = 16.0f;
	float maxStepReachCm = 68.0f;
	float stepSwingDurationS = 0.22f;
	float stepLiftClearanceCm = 14.0f;
	float stanceSupportKpNPerM = 3200.0f;
	float stanceSupportKdNsPerM = 420.0f;
	float stanceMaxForceN = 1800.0f;
	float uprightTorqueKpNm = 260.0f;
	float uprightTorqueKdNms = 48.0f;
	float uprightMaxTorqueNm = 240.0f;
	float windmillGain = 42.0f;
	float windmillMaxTorqueNm = 65.0f;
	float torsoCounterTwistGain = 36.0f;
	float braceReachSpeedMps = 5.5f;
	float braceArmStiffnessNPerM = 2600.0f;
	float braceArmDampingNsPerM = 380.0f;
	float braceArmMaxForceN = 950.0f;
	float braceHeadTuckAngleRad = 0.78f;
	float braceHeadTuckStiffnessNm = 95.0f;
	float braceHeadTuckDampingNms = 16.0f;
	float braceWallProbeDistCm = 120.0f;
	float grabReachRadiusCm = 55.0f;
	float grabDefaultMaxForceN = 680.0f;
	float grabSpringStiffnessNPerM = 5500.0f;
	float grabSpringDampingNsPerM = 420.0f;
	float grabReleaseCooldownS = 0.35f;
	float grabEnduranceDrainPerNS = 0.00025f;

	[[nodiscard]] static engine::core::ConfigResult<EuphoriaBalanceControllerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EuphoriaBalanceControllerConfig c{};
		c.initialSupportVertexCapacity = r.requireUintAtLeast( "initial_support_vertex_capacity", 3u );
		c.initialGrabAnchorCapacity = r.requireUintAtLeast( "initial_grab_anchor_capacity", 1u );
		c.initialLimbChainCapacity = r.requireUintAtLeast( "initial_limb_chain_capacity", 1u );
		c.gravityMps2 = r.requireFloatAtLeast( "gravity_mps2", 0.01f );
		c.minComHeightCm = r.requireFloatAtLeast( "min_com_height_cm", 1.0f );
		c.maxSoleGapCm = r.requireFloatAtLeast( "max_sole_gap_cm", 0.0f );
		c.supportMarginCm = r.requireFloatAtLeast( "support_margin_cm", 0.0f );
		c.stumbleTriggerMarginCm = r.requireFloatAtLeast( "stumble_trigger_margin_cm", 0.0f );
		c.maxRecoverableCpDistCm = r.requireFloatAtLeast( "max_recoverable_cp_dist_cm", 1.0f );
		c.maxConsecutiveStumbleSteps = r.requireUintAtLeast( "max_consecutive_stumble_steps", 1u );
		c.minUprightDotForRecovery = r.requireFloat( "min_upright_dot_for_recovery", -1.0f, 1.0f );
		c.minPelvisHeightRatioForRecovery =
			r.requireFloat( "min_pelvis_height_ratio_for_recovery", 0.05f, 1.0f );
		c.stepOvershootCm = r.requireFloatAtLeast( "step_overshoot_cm", 0.0f );
		c.maxStepReachCm = r.requireFloatAtLeast( "max_step_reach_cm", 5.0f );
		c.stepSwingDurationS = r.requireFloatAtLeast( "step_swing_duration_s", 0.02f );
		c.stepLiftClearanceCm = r.requireFloatAtLeast( "step_lift_clearance_cm", 0.0f );
		c.stanceSupportKpNPerM = r.requireFloatAtLeast( "stance_support_kp_n_per_m", 0.0f );
		c.stanceSupportKdNsPerM = r.requireFloatAtLeast( "stance_support_kd_ns_per_m", 0.0f );
		c.stanceMaxForceN = r.requireFloatAtLeast( "stance_max_force_n", 0.0f );
		c.uprightTorqueKpNm = r.requireFloatAtLeast( "upright_torque_kp_nm", 0.0f );
		c.uprightTorqueKdNms = r.requireFloatAtLeast( "upright_torque_kd_nms", 0.0f );
		c.uprightMaxTorqueNm = r.requireFloatAtLeast( "upright_max_torque_nm", 0.0f );
		c.windmillGain = r.requireFloatAtLeast( "windmill_gain", 0.0f );
		c.windmillMaxTorqueNm = r.requireFloatAtLeast( "windmill_max_torque_nm", 0.0f );
		c.torsoCounterTwistGain = r.requireFloatAtLeast( "torso_counter_twist_gain", 0.0f );
		c.braceReachSpeedMps = r.requireFloatAtLeast( "brace_reach_speed_mps", 0.1f );
		c.braceArmStiffnessNPerM = r.requireFloatAtLeast( "brace_arm_stiffness_n_per_m", 0.0f );
		c.braceArmDampingNsPerM = r.requireFloatAtLeast( "brace_arm_damping_ns_per_m", 0.0f );
		c.braceArmMaxForceN = r.requireFloatAtLeast( "brace_arm_max_force_n", 0.0f );
		c.braceHeadTuckAngleRad = r.requireFloat( "brace_head_tuck_angle_rad", 0.0f, 1.5f );
		c.braceHeadTuckStiffnessNm = r.requireFloatAtLeast( "brace_head_tuck_stiffness_nm", 0.0f );
		c.braceHeadTuckDampingNms = r.requireFloatAtLeast( "brace_head_tuck_damping_nms", 0.0f );
		c.braceWallProbeDistCm = r.requireFloatAtLeast( "brace_wall_probe_dist_cm", 1.0f );
		c.grabReachRadiusCm = r.requireFloatAtLeast( "grab_reach_radius_cm", 1.0f );
		c.grabDefaultMaxForceN = r.requireFloatAtLeast( "grab_default_max_force_n", 1.0f );
		c.grabSpringStiffnessNPerM = r.requireFloatAtLeast( "grab_spring_stiffness_n_per_m", 0.0f );
		c.grabSpringDampingNsPerM = r.requireFloatAtLeast( "grab_spring_damping_ns_per_m", 0.0f );
		c.grabReleaseCooldownS = r.requireFloatAtLeast( "grab_release_cooldown_s", 0.0f );
		c.grabEnduranceDrainPerNS = r.requireFloatAtLeast( "grab_endurance_drain_per_n_s", 0.0f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EuphoriaBalanceControllerConfig>( std::move( st ).error() );
		return engine::core::configOk<EuphoriaBalanceControllerConfig>( std::move( c ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EuphoriaBalanceControllerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EuphoriaBalanceControllerConfig>(
			"Physics/Ragdoll/Frontier/EuphoriaBalanceController" );
	}
};

// ============================================================================
// 1. Dynamic 2D Convex Support Polygon (Pre-Reserved, Zero Steady-State Allocs)
// ============================================================================

struct DynamicSupportPolygon {
	std::vector<V2> vertices{};
	std::vector<V2> work{};
	uint32_t count = 0u;
	float marginCm = 1.5f;

	void reserve( uint32_t capacity ) {
		const uint32_t cap = std::max<uint32_t>( 4u, capacity );
		if ( cap > std::numeric_limits<uint32_t>::max() / 2u )
			throw std::length_error( "Support contour index overflow" );
		if ( cap > 32u && work.size() < size_t( cap ) * 2 )
			work.resize( size_t( cap ) * 2 );
		if ( vertices.size() < cap )
			vertices.resize( cap );
	}

	void clear() noexcept { count = 0u; }

	void addVertex( V2 p ) noexcept {
		if ( count < vertices.size() )
			vertices[count++] = p;
	}

	// Reserve large contours once. A normal two-foot patch fits on the stack.
	void buildConvexHull() noexcept {
		if ( count <= 2u )
			return;
		for ( uint32_t i = 1u; i < count; ++i ) {
			const V2 key = vertices[i];
			uint32_t j = i;
			while ( j > 0u && ( vertices[j - 1u].x > key.x ||
								( vertices[j - 1u].x == key.x && vertices[j - 1u].y > key.y ) ) ) {
				vertices[j] = vertices[j - 1u];
				--j;
			}
			vertices[j] = key;
		}
		auto cross2 = []( V2 o, V2 a, V2 b ) noexcept {
			return ( a.x - o.x ) * ( b.y - o.y ) - ( a.y - o.y ) * ( b.x - o.x );
		};
		V2 stackHull[64]{};
		V2* hull = count <= 32u ? stackHull : work.data();
		const uint32_t sCap = count * 2u;
		uint32_t k = 0u;
		for ( uint32_t i = 0u; i < count && k < sCap; ++i ) {
			while ( k >= 2u && cross2( hull[k - 2u], hull[k - 1u], vertices[i] ) <= 0.0f )
				--k;
			hull[k++] = vertices[i];
		}
		const uint32_t lower = k + 1u;
		for ( uint32_t i = count; i-- > 0u && k < sCap; ) {
			while ( k >= lower && cross2( hull[k - 2u], hull[k - 1u], vertices[i] ) <= 0.0f )
				--k;
			hull[k++] = vertices[i];
		}
		const uint32_t hullN = std::min<uint32_t>( ( k > 1u ) ? ( k - 1u ) : k, uint32_t( vertices.size() ) );
		for ( uint32_t i = 0u; i < hullN; ++i )
			vertices[i] = hull[i];
		count = hullN;
	}

	// Returns true if `p` is inside support polygon; sets `outDistOutsideCm` (>0 when outside) and closest
	// point.
	bool evaluate( V2 p, V2& outClosest, float& outDistOutsideCm ) const noexcept {
		if ( count == 0u ) {
			outClosest = p;
			outDistOutsideCm = 1e4f;
			return false;
		}
		if ( count == 1u ) {
			outClosest = vertices[0];
			outDistOutsideCm = simd_length( p - vertices[0] );
			return outDistOutsideCm <= marginCm;
		}
		if ( count == 2u ) {
			const V2 ab = vertices[1] - vertices[0];
			const float l2 = simd_length_squared( ab );
			const float t =
				( l2 > 1e-8f ) ? std::clamp( simd_dot( p - vertices[0], ab ) / l2, 0.0f, 1.0f ) : 0.0f;
			outClosest = vertices[0] + ab * t;
			outDistOutsideCm = simd_length( p - outClosest );
			return outDistOutsideCm <= marginCm;
		}

		bool inside = true;
		float bestDistSq = std::numeric_limits<float>::max();
		V2 bestPt = vertices[0];
		for ( uint32_t i = 0u; i < count; ++i ) {
			const V2 a = vertices[i];
			const V2 b = vertices[( i + 1u ) % count];
			const V2 e = b - a;
			if ( e.x * ( p.y - a.y ) - e.y * ( p.x - a.x ) < 0.0f )
				inside = false;
			const float l2 = simd_length_squared( e );
			const float t = ( l2 > 1e-8f ) ? std::clamp( simd_dot( p - a, e ) / l2, 0.0f, 1.0f ) : 0.0f;
			const V2 q = a + e * t;
			const float d2 = simd_length_squared( p - q );
			if ( d2 < bestDistSq ) {
				bestDistSq = d2;
				bestPt = q;
			}
		}
		if ( inside ) {
			outClosest = p;
			outDistOutsideCm = 0.0f;
			return true;
		}
		outClosest = bestPt;
		outDistOutsideCm = std::sqrt( std::max( bestDistSq, 0.0f ) );
		return outDistOutsideCm <= marginCm;
	}

	[[nodiscard]] V2 centroid() const noexcept {
		if ( count == 0u )
			return V2{ 0.0f, 0.0f };
		V2 acc{ 0.0f, 0.0f };
		for ( uint32_t i = 0u; i < count; ++i )
			acc += vertices[i];
		return acc * ( 1.0f / float( count ) );
	}

	[[nodiscard]] size_t memoryBytes() const noexcept { return sizeof( DynamicSupportPolygon ) + heapBytes(); }
	[[nodiscard]] size_t heapBytes() const noexcept {
		return ( vertices.capacity() + work.capacity() ) * sizeof( V2 );
	}
};

// ============================================================================
// 2. Physical Ledge/Railing Clinging, Grabbing, Dragging & Pinning Solver
// ============================================================================

enum class GrabAnchorKind : uint8_t {
	RailingSegment = 0,
	LedgeEdge = 1,
	PropRim = 2,
	OpponentLimb = 3,
	DragOrPinTarget = 4,
};

struct GrabAnchor {
	uint32_t id = 0u;
	GrabAnchorKind kind = GrabAnchorKind::RailingSegment;
	V3 pointACm{};
	V3 pointBCm{};
	V3 gripNormal{ 0.0f, 0.0f, 1.0f };
	V3 anchorVelMps{};
	float maxGripForceOverrideN = 0.0f; // 0 = use config default (or unbreakable for DragOrPinTarget if 0)
	uint32_t pinnedBoneIndex = kInvalidBoneIndex;
	bool active = true;
};

struct GrabHandState {
	uint32_t boneIndex = kInvalidBoneIndex;
	uint32_t anchorId = 0u;
	bool grabbing = false;
	bool releasedByOverload = false;
	V3 worldGrabPointCm{};
	float currentPullForceN = 0.0f;
	float peakPullForceN = 0.0f;
	float gripEndurance01 = 1.0f;
	float releaseCooldownS = 0.0f;
};

class RagdollGrabSolver {
	uint32_t anchorCapacityHint_ = 64u;
	std::vector<GrabAnchor> anchors_{};
	std::vector<GrabHandState> hands_{};

	static V3 closestPointOnSegment( V3 p, V3 a, V3 b ) noexcept {
		const V3 ab = b - a;
		const float l2 = simd_length_squared( ab );
		if ( l2 <= 1e-8f )
			return a;
		const float t = std::clamp( simd_dot( p - a, ab ) / l2, 0.0f, 1.0f );
		return a + ab * t;
	}

	const GrabAnchor* findAnchorById( uint32_t id, std::span<const GrabAnchor> extraAnchors ) const noexcept {
		for ( const auto& a : anchors_ ) {
			if ( a.active && a.id == id )
				return &a;
		}
		for ( const auto& a : extraAnchors ) {
			if ( a.active && a.id == id )
				return &a;
		}
		return nullptr;
	}

public:
	void configure( const EuphoriaBalanceControllerConfig& cfg, const RagdollArchetype& arch ) {
		anchorCapacityHint_ = cfg.initialGrabAnchorCapacity;
		anchors_.clear();
		// Lazy anchor storage: 0 heap bytes on crowd ragdolls unless private anchors are added!
		hands_.clear();
		uint32_t handCount = 0u;
		if ( arch.map.handL < arch.bones.size() )
			++handCount;
		if ( arch.map.handR < arch.bones.size() )
			++handCount;
		hands_.reserve( std::max( handCount, cfg.initialLimbChainCapacity ) );
		if ( arch.map.handL < arch.bones.size() ) {
			GrabHandState h{};
			h.boneIndex = arch.map.handL;
			hands_.push_back( h );
		}
		if ( arch.map.handR < arch.bones.size() ) {
			GrabHandState h{};
			h.boneIndex = arch.map.handR;
			hands_.push_back( h );
		}
	}

	void resetHands() noexcept {
		for ( auto& h : hands_ ) {
			h.grabbing = false;
			h.releasedByOverload = false;
			h.anchorId = 0u;
			h.currentPullForceN = 0.0f;
			h.peakPullForceN = 0.0f;
			h.gripEndurance01 = 1.0f;
			h.releaseCooldownS = 0.0f;
		}
	}

	void clearAnchors() noexcept { anchors_.clear(); }

	uint32_t addAnchor( const GrabAnchor& anchor ) {
		if ( anchors_.capacity() == 0u && anchorCapacityHint_ > 0u )
			anchors_.reserve( anchorCapacityHint_ );
		GrabAnchor copy = anchor;
		if ( copy.id == 0u )
			copy.id = uint32_t( anchors_.size() ) + 1u;
		anchors_.push_back( copy );
		return copy.id;
	}

	bool updateAnchorPose( uint32_t id, V3 pointACm, V3 pointBCm, V3 velMps ) noexcept {
		for ( auto& a : anchors_ ) {
			if ( a.id == id ) {
				a.pointACm = pointACm;
				a.pointBCm = pointBCm;
				a.anchorVelMps = velMps;
				return true;
			}
		}
		return false;
	}

	void setAnchorActive( uint32_t id, bool active ) noexcept {
		for ( auto& a : anchors_ ) {
			if ( a.id == id ) {
				a.active = active;
				return;
			}
		}
	}

	// Step physical hand grabbing, railing clinging, dragging, and pinning into `ctrl`.
	// Accepts optional shared `worldAnchors` so crowd ragdolls never duplicate world railings!
	uint32_t step( RagdollPoseSoA& pose, const RagdollArchetype& arch,
				   const EuphoriaBalanceControllerConfig& cfg, const BiomechanicalToneSolver* tone,
				   RagdollControlBuffer& ctrl, float dt, bool seekReflexiveGrab,
				   std::span<const GrabAnchor> worldAnchors = {} ) noexcept {
		if ( dt <= 0.0f || ( anchors_.empty() && worldAnchors.empty() ) )
			return 0u;

		const bool canGrab = !tone || tone->reflexesEnabled();
		uint32_t activeCount = 0u;

		auto processDragAnchor = [&]( const GrabAnchor& a ) noexcept {
			if ( !a.active || a.kind != GrabAnchorKind::DragOrPinTarget )
				return;
			const uint32_t bIdx = ( a.pinnedBoneIndex < pose.boneCount ) ? a.pinnedBoneIndex : arch.map.pelvis;
			if ( bIdx >= pose.boneCount || bIdx >= arch.bones.size() || bIdx >= ctrl.extForceN.size() )
				return;
			const V3 targetPt = closestPointOnSegment( pose.pos( bIdx ), a.pointACm, a.pointBCm );
			const V3 posErrM = ( targetPt - pose.pos( bIdx ) ) * kRagdollCmToM;
			const V3 velErrMps = a.anchorVelMps - pose.vel( bIdx );
			V3 fDrag = posErrM * cfg.grabSpringStiffnessNPerM + velErrMps * cfg.grabSpringDampingNsPerM;
			const float fMag = simd_length( fDrag );
			if ( a.maxGripForceOverrideN > 0.0f && fMag > a.maxGripForceOverrideN )
				return;
			const float maxStableDrag = 6000.0f;
			if ( fMag > maxStableDrag )
				fDrag *= ( maxStableDrag / fMag );
			ctrl.extForceN[bIdx] += fDrag;
			const int32_t parent = arch.bones[bIdx].parentBone;
			if ( parent >= 0 && uint32_t( parent ) < pose.boneCount &&
				 uint32_t( parent ) < ctrl.extForceN.size() )
				ctrl.extForceN[uint32_t( parent )] += fDrag * 0.35f;
			++activeCount;
		};
		for ( const auto& a : anchors_ )
			processDragAnchor( a );
		for ( const auto& a : worldAnchors )
			processDragAnchor( a );

		// 2. Handle reflexive & active hand clinging to railings, ledges, barrels, and opponent limbs.
		for ( auto& h : hands_ ) {
			if ( h.boneIndex >= pose.boneCount || h.boneIndex >= ctrl.extForceN.size() )
				continue;
			if ( h.releaseCooldownS > 0.0f )
				h.releaseCooldownS = std::max( 0.0f, h.releaseCooldownS - dt );

			const BoneToneState bt = tone ? tone->boneTone( h.boneIndex ) : BoneToneState{};

			if ( !h.grabbing ) {
				h.currentPullForceN = 0.0f;
				if ( !canGrab || !seekReflexiveGrab || h.releaseCooldownS > 0.0f )
					continue;
				const V3 handPos = pose.pos( h.boneIndex );
				float bestDist = cfg.grabReachRadiusCm;
				uint32_t bestId = 0u;
				V3 bestPt{};
				auto testAnchorList = [&]( std::span<const GrabAnchor> list ) noexcept {
					for ( const auto& a : list ) {
						if ( !a.active || a.kind == GrabAnchorKind::DragOrPinTarget )
							continue;
						const V3 pt = closestPointOnSegment( handPos, a.pointACm, a.pointBCm );
						const float d = simd_length( pt - handPos );
						if ( d < bestDist ) {
							bestDist = d;
							bestId = a.id;
							bestPt = pt;
						}
					}
				};
				testAnchorList( anchors_ );
				testAnchorList( worldAnchors );
				if ( bestId != 0u ) {
					h.grabbing = true;
					h.releasedByOverload = false;
					h.anchorId = bestId;
					h.worldGrabPointCm = bestPt;
					h.gripEndurance01 = 1.0f;
				}
			}

			if ( h.grabbing ) {
				const GrabAnchor* anchor = findAnchorById( h.anchorId, worldAnchors );
				if ( !anchor || !canGrab || bt.maxTorqueScale < 0.05f ) {
					h.grabbing = false;
					h.currentPullForceN = 0.0f;
					h.releaseCooldownS = cfg.grabReleaseCooldownS;
					continue;
				}

				const V3 targetPt =
					closestPointOnSegment( h.worldGrabPointCm, anchor->pointACm, anchor->pointBCm );
				h.worldGrabPointCm = targetPt;

				const V3 handPos = pose.pos( h.boneIndex );
				const V3 handVel = pose.vel( h.boneIndex );
				const V3 posErrM = ( targetPt - handPos ) * kRagdollCmToM;
				const V3 velErrMps = anchor->anchorVelMps - handVel;
				V3 fHand = posErrM * ( cfg.grabSpringStiffnessNPerM * 0.05f ) +
						   velErrMps * ( cfg.grabSpringDampingNsPerM * 0.06f );
				const float fhMag = simd_length( fHand );
				if ( fhMag > 110.0f )
					fHand *= ( 110.0f / fhMag );

				const uint32_t thoraxIdx = arch.map.thorax;
				V3 fSupportTorso{};
				if ( thoraxIdx < pose.boneCount ) {
					const V3 thoraxVel = pose.vel( thoraxIdx );
					const V3 toAnchor = targetPt - pose.pos( thoraxIdx );
					const float armDistCm = simd_length( toAnchor );
					if ( armDistCm > 1e-3f ) {
						const V3 dirToAnchor = toAnchor * ( 1.0f / armDistCm );
						const float vAway =
							std::max( 0.0f, -simd_dot( thoraxVel - anchor->anchorVelMps, dirToAnchor ) );
						const float stretchM = std::max( 0.0f, ( armDistCm - 54.0f ) * kRagdollCmToM );
						const float tensionN = stretchM * ( cfg.grabSpringStiffnessNPerM * 0.45f ) +
											   vAway * ( cfg.grabSpringDampingNsPerM * 0.65f );
						fSupportTorso = dirToAnchor * tensionN;
						if ( targetPt.z >= pose.pos( thoraxIdx ).z - 40.0f )
							fSupportTorso.z += arch.totalMassKg * cfg.gravityMps2 * 0.50f;
						fSupportTorso += ( anchor->anchorVelMps - thoraxVel ) * 110.0f;
					}
				}

				const float pullMagN = simd_length( fSupportTorso );
				h.currentPullForceN = pullMagN;
				h.peakPullForceN = std::max( h.peakPullForceN, pullMagN );

				const float baseMaxF = ( anchor->maxGripForceOverrideN > 0.0f ) ? anchor->maxGripForceOverrideN
																				: cfg.grabDefaultMaxForceN;
				const float effectiveMaxF =
					baseMaxF * std::max( bt.maxTorqueScale, 0.1f ) * std::max( 0.25f, h.gripEndurance01 );

				if ( pullMagN > effectiveMaxF ) {
					h.grabbing = false;
					h.releasedByOverload = true;
					h.currentPullForceN = 0.0f;
					h.releaseCooldownS = cfg.grabReleaseCooldownS;
					continue;
				}

				h.gripEndurance01 =
					std::max( 0.0f, h.gripEndurance01 - pullMagN * cfg.grabEnduranceDrainPerNS * dt );

				ctrl.extForceN[h.boneIndex] += fHand;
				if ( thoraxIdx < pose.boneCount && thoraxIdx < ctrl.extForceN.size() )
					ctrl.extForceN[thoraxIdx] += fSupportTorso * 0.72f;
				if ( arch.map.pelvis < pose.boneCount && arch.map.pelvis < ctrl.extForceN.size() )
					ctrl.extForceN[arch.map.pelvis] += fSupportTorso * 0.28f;
				++activeCount;
			}
		}

		return activeCount;
	}

	[[nodiscard]] bool isAnyHandGrabbing() const noexcept {
		for ( const auto& h : hands_ ) {
			if ( h.grabbing )
				return true;
		}
		return false;
	}

	[[nodiscard]] bool anyReleasedByOverload() const noexcept {
		for ( const auto& h : hands_ ) {
			if ( h.releasedByOverload )
				return true;
		}
		return false;
	}

	[[nodiscard]] std::span<const GrabHandState> hands() const noexcept { return hands_; }
	[[nodiscard]] std::span<const GrabAnchor> anchors() const noexcept { return anchors_; }

	[[nodiscard]] size_t memoryBytes() const noexcept { return sizeof( RagdollGrabSolver ) + heapBytes(); }
	[[nodiscard]] size_t heapBytes() const noexcept {
		return anchors_.capacity() * sizeof( GrabAnchor ) + hands_.capacity() * sizeof( GrabHandState );
	}
};

// ============================================================================
// 3. Euphoria-Class Capture-Point Stumble, Arm Windmilling & Fall-Bracing
// ============================================================================

enum class BalanceRegime : uint8_t {
	Balanced = 0,
	StumbleStepping = 1,
	FallBracing = 2,
	GrabbingArrest = 3,
	Limp = 4,
};

struct EuphoriaTelemetry {
	BalanceRegime regime = BalanceRegime::Balanced;
	V3 comPosCm{};
	V3 comVelMps{};
	V2 capturePointXYCm{};
	V2 supportClosestXYCm{};
	float comHeightCm = 0.0f;
	uint32_t supportVertices = 0;
	bool leftGrounded = false;
	bool rightGrounded = false;
	float cpDistOutsideCm = 0.0f;
	float pelvisUprightDot = 1.0f;
	uint32_t stumbleStepsTaken = 0u;
	bool swingLegIsLeft = false;
	float swingPhase01 = 0.0f;
	V3 activeStepTargetCm{};
	float windmillTorqueNm = 0.0f;
	float torsoCounterTwistNm = 0.0f;
	bool braceReflexActive = false;
	bool braceTargetIsWall = false;
	float braceActivationTimeS = -1.0f;
	float headTuckAngleRad = 0.0f;
	float peakHeadSpeedMps = 0.0f;
	uint32_t activeGrabHands = 0u;
};

// Use the same envelope for motor-driven limbs and a kinematic foot
// following the controller's measured goal. Endpoint clearance is exact.
struct StumbleSwing {
	float progress;
	float arch;
	[[nodiscard]] static StumbleSwing sample( float phase ) noexcept {
		const float u = std::clamp( phase, 0.0f, 1.0f );
		return { u * u * ( 3.0f - 2.0f * u ), u > 0.f && u < 1.f ? std::sin( kRagdollPi * u ) : 0.f };
	}
	[[nodiscard]] V3 targetCm( V3 first, V3 last, float liftCm ) const noexcept {
		const float up = ( std::abs( last.z - first.z ) + liftCm ) * arch;
		return first + ( last - first ) * progress + V3{ 0.f, 0.f, up };
	}
};

class EuphoriaBalanceController {
	EuphoriaBalanceControllerConfig cfg_{};
	DynamicSupportPolygon supportPoly_{};
	// Foot-local material sites are copied once at character binding. A
	// measured sole always has precedence, even with zero live contacts.
	std::array<std::vector<V3>, 2> soleLocalCm_{};
	RagdollGrabSolver grabSolver_{};

	BalanceRegime regime_ = BalanceRegime::Balanced;
	uint32_t stumbleStepsTaken_ = 0u;
	bool steppingActive_ = false;
	bool swingIsLeft_ = false;
	float stepPhase_ = 0.0f;
	V3 stepStartCm_{};
	V3 stepTargetCm_{};
	float windmillPhase_ = 0.0f;

	// Neural-latency-gated fall brace state
	bool fallThreatSubmitted_ = false;
	bool braceReflexActive_ = false;
	float braceActivationTimeS_ = -1.0f;
	float fallThreatDetectedTimeS_ = -1.0f;
	bool braceTargetIsWall_ = false;
	V3 braceSurfacePointCm_{};
	V3 braceSurfaceNormal_{ 0.0f, 0.0f, 1.0f };

	float peakHeadSpeedMps_ = 0.0f;
	EuphoriaTelemetry lastTelemetry_{};

	// Compute mass-weighted CoM position (cm), CoM velocity (m/s), and centroidal angular momentum (kg*m^2/s).
	static void computeMassKinematics( const RagdollPoseSoA& pose, const RagdollArchetype& arch, V3& outComCm,
									   V3& outComVelMps, V3& outAngMom ) noexcept {
		const uint32_t n = std::min<uint32_t>( pose.boneCount, uint32_t( arch.bones.size() ) );
		V3 pAcc{};
		V3 vAcc{};
		float mTot = 0.0f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			const float m = arch.bones[i].massKg;
			pAcc += pose.pos( i ) * m;
			vAcc += pose.vel( i ) * m;
			mTot += m;
		}
		if ( mTot <= 1e-5f ) {
			outComCm = V3{};
			outComVelMps = V3{};
			outAngMom = V3{};
			return;
		}
		const float invM = 1.0f / mTot;
		outComCm = pAcc * invM;
		outComVelMps = vAcc * invM;

		V3 L{};
		for ( uint32_t i = 0u; i < n; ++i ) {
			const float m = arch.bones[i].massKg;
			const V3 rM = ( pose.pos( i ) - outComCm ) * kRagdollCmToM;
			const V3 vRel = pose.vel( i ) - outComVelMps;
			L += simd_cross( rM, vRel * m );
		}
		outAngMom = L;
	}

	// Build 2D convex support polygon from grounded feet (plus optional stance footprint pad).
	void buildSupportPolygon( const RagdollPoseSoA& pose, const RagdollArchetype& arch,
							  const EnvironmentSurfaceQuery& env, bool& outLeftGrounded, bool& outRightGrounded,
							  float& outSupportZCm ) noexcept {
		supportPoly_.clear();
		supportPoly_.marginCm = cfg_.supportMarginCm;
		outLeftGrounded = false;
		outRightGrounded = false;
		float zAcc = 0.0f;
		int zCount = 0;

		auto tryAddFoot = [&]( uint32_t footIdx, bool isSwinging, bool& outGrounded ) noexcept {
			if ( footIdx >= pose.boneCount || footIdx >= arch.bones.size() || isSwinging )
				return;
			const auto& b = arch.bones[footIdx];
			const V3 p = pose.pos( footIdx );
			const V4 q = pose.rot( footIdx );
			const auto& sites = soleLocalCm_[footIdx == arch.map.footR];
			if ( !sites.empty() ) {
				for ( const V3 local : sites ) {
					const V3 station = p + ragdoll_math::quatRotate( q, local );
					const auto terrain = env.sampleGround( station.x, station.y );
					if ( !( station.z - terrain.heightZCm <= cfg_.maxSoleGapCm ) )
						continue;
					supportPoly_.addVertex( station.xy );
					outGrounded = true;
					zAcc += terrain.heightZCm;
					++zCount;
				}
				return;
			}
			const V3 axW = ragdoll_math::quatRotate( q, b.capsule.localAxis );
			const V3 latW = ragdoll_math::safeNormalize( simd_cross( V3{ 0.0f, 0.0f, 1.0f }, axW ),
														 V3{ 0.0f, 1.0f, 0.0f } );
			const SurfaceSample surf = env.sampleGround( p.x, p.y );
			const float soleHeight = p.z - b.capsule.radiusCm - surf.heightZCm;
			if ( soleHeight <= cfg_.maxSoleGapCm ) {
				outGrounded = true;
				zAcc += surf.heightZCm;
				++zCount;
				const V3 toe = p + axW * ( b.capsule.halfLengthCm + b.capsule.radiusCm );
				const V3 heel = p - axW * ( b.capsule.halfLengthCm + b.capsule.radiusCm );
				const float hw = b.capsule.radiusCm;
				supportPoly_.addVertex( V2{ toe.x + latW.x * hw, toe.y + latW.y * hw } );
				supportPoly_.addVertex( V2{ toe.x - latW.x * hw, toe.y - latW.y * hw } );
				supportPoly_.addVertex( V2{ heel.x + latW.x * hw, heel.y + latW.y * hw } );
				supportPoly_.addVertex( V2{ heel.x - latW.x * hw, heel.y - latW.y * hw } );
			}
		};

		const bool leftSwinging = steppingActive_ && swingIsLeft_;
		const bool rightSwinging = steppingActive_ && !swingIsLeft_;
		tryAddFoot( arch.map.footL, leftSwinging, outLeftGrounded );
		tryAddFoot( arch.map.footR, rightSwinging, outRightGrounded );

		if ( zCount > 0 ) {
			outSupportZCm = zAcc / float( zCount );
		} else {
			const V3 pel = ( arch.map.pelvis < pose.boneCount ) ? pose.pos( arch.map.pelvis ) : V3{};
			outSupportZCm = env.sampleGround( pel.x, pel.y ).heightZCm;
		}
		supportPoly_.buildConvexHull();
	}

public:
	void configure( const EuphoriaBalanceControllerConfig& cfg, const RagdollArchetype& arch,
					std::span<const V3> leftSoleCm = {}, std::span<const V3> rightSoleCm = {} ) {
		if ( !std::isfinite( cfg.maxSoleGapCm ) || cfg.maxSoleGapCm < 0.f ||
			 !std::isfinite( cfg.stepSwingDurationS ) || cfg.stepSwingDurationS <= 0.f )
			throw std::invalid_argument( "Invalid stance geometry or duration" );
		if ( ( !leftSoleCm.empty() &&
			   ( arch.map.footL >= arch.bones.size() || arch.map.thighL >= arch.bones.size() ) ) ||
			 ( !rightSoleCm.empty() &&
			   ( arch.map.footR >= arch.bones.size() || arch.map.thighR >= arch.bones.size() ) ) )
			throw std::invalid_argument( "Unbound contact sole" );
		const size_t left = leftSoleCm.empty() ? 4 : leftSoleCm.size();
		const size_t right = rightSoleCm.empty() ? 4 : rightSoleCm.size();
		constexpr size_t maxCount = std::numeric_limits<uint32_t>::max() / 2u;
		if ( left > maxCount || right > maxCount - left )
			throw std::length_error( "Ragdoll support hull index overflow" );
		for ( const auto sole : { leftSoleCm, rightSoleCm } )
			for ( const V3 p : sole )
				if ( !std::isfinite( simd_length_squared( p ) ) )
					throw std::invalid_argument( "Invalid sole support site" );
		cfg_ = cfg;
		soleLocalCm_[0].assign( leftSoleCm.begin(), leftSoleCm.end() );
		soleLocalCm_[1].assign( rightSoleCm.begin(), rightSoleCm.end() );
		supportPoly_.reserve( std::max( uint32_t( left + right ), cfg.initialSupportVertexCapacity ) );
		grabSolver_.configure( cfg, arch );
		reset();
	}

	void reset() noexcept {
		regime_ = BalanceRegime::Balanced;
		stumbleStepsTaken_ = 0u;
		steppingActive_ = false;
		swingIsLeft_ = false;
		stepPhase_ = 0.0f;
		stepStartCm_ = V3{};
		stepTargetCm_ = V3{};
		windmillPhase_ = 0.0f;
		fallThreatSubmitted_ = false;
		braceReflexActive_ = false;
		braceActivationTimeS_ = -1.0f;
		fallThreatDetectedTimeS_ = -1.0f;
		braceTargetIsWall_ = false;
		braceSurfacePointCm_ = V3{};
		braceSurfaceNormal_ = V3{ 0.0f, 0.0f, 1.0f };
		peakHeadSpeedMps_ = 0.0f;
		lastTelemetry_ = EuphoriaTelemetry{};
		grabSolver_.resetHands();
	}

	RagdollGrabSolver& grabSolver() noexcept { return grabSolver_; }
	const RagdollGrabSolver& grabSolver() const noexcept { return grabSolver_; }

	[[nodiscard]] const EuphoriaTelemetry& telemetry() const noexcept { return lastTelemetry_; }
	[[nodiscard]] BalanceRegime regime() const noexcept { return regime_; }
	[[nodiscard]] float fallThreatDetectedTimeS() const noexcept { return fallThreatDetectedTimeS_; }
	[[nodiscard]] float braceActivationTimeS() const noexcept { return braceActivationTimeS_; }

	// Step Euphoria dynamic balance, capture-point stumble-stepping, arm windmilling,
	// reflexive fall-bracing + chin tuck, and physical railing/ledge grabbing into `ctrl`!
	// Zero heap allocations.
	void step( RagdollPoseSoA& pose, const RagdollArchetype& arch, const EnvironmentSurfaceQuery& env,
			   BiomechanicalToneSolver& tone, RagdollControlBuffer& ctrl, float dt ) noexcept {
		if ( dt <= 0.0f || pose.boneCount == 0u )
			return;

		ctrl.clearForcesAndResetTargets( arch );

		// 1. Live CoM, Capture Point & Centroidal Angular Momentum
		V3 comPosCm{};
		V3 comVelMps{};
		V3 angMom{};
		computeMassKinematics( pose, arch, comPosCm, comVelMps, angMom );

		bool leftGrounded = false;
		bool rightGrounded = false;
		float supportZCm = 0.0f;
		buildSupportPolygon( pose, arch, env, leftGrounded, rightGrounded, supportZCm );

		const float hComCm = std::max( cfg_.minComHeightCm, comPosCm.z - supportZCm );
		const float hComM = hComCm * kRagdollCmToM;
		const float omega0 = std::sqrt( cfg_.gravityMps2 / std::max( hComM, 0.05f ) );
		const V2 xCpCm{
			comPosCm.x + ( comVelMps.x / omega0 ) * kRagdollMToCm,
			comPosCm.y + ( comVelMps.y / omega0 ) * kRagdollMToCm,
		};

		V2 closestSupportXY{};
		float cpDistOutsideCm = 0.0f;
		const bool cpInside = supportPoly_.evaluate( xCpCm, closestSupportXY, cpDistOutsideCm );

		const uint32_t pelvisIdx = arch.map.pelvis;
		const uint32_t thoraxIdx = arch.map.thorax;
		const uint32_t headIdx = arch.map.head;
		const V3 pelvisPos = ( pelvisIdx < pose.boneCount ) ? pose.pos( pelvisIdx ) : comPosCm;
		const V4 pelvisRot =
			( pelvisIdx < pose.boneCount ) ? pose.rot( pelvisIdx ) : ragdoll_math::quatIdentity();
		const V3 pelvisUpW = ragdoll_math::quatRotate( pelvisRot, arch.pelvisUpLocal );
		const float uprightDot = pelvisUpW.z;
		const float pelvisHeightAboveGround =
			pelvisPos.z - env.sampleGround( pelvisPos.x, pelvisPos.y ).heightZCm;
		const float pelvisHeightRatio =
			pelvisHeightAboveGround / std::max( arch.standingPelvisHeightCm, 10.0f );

		if ( headIdx < pose.boneCount )
			peakHeadSpeedMps_ = std::max( peakHeadSpeedMps_, simd_length( pose.vel( headIdx ) ) );

		// 2. Evaluate Physical Railing / Ledge / Drag Grabbing first!
		const bool fallingOrStumbling = ( !cpInside && cpDistOutsideCm > cfg_.stumbleTriggerMarginCm ) ||
										( regime_ != BalanceRegime::Balanced );
		const uint32_t activeGrabs = grabSolver_.step( pose, arch, cfg_, &tone, ctrl, dt, fallingOrStumbling );

		EuphoriaTelemetry tel{};
		tel.supportVertices = supportPoly_.count;
		tel.leftGrounded = leftGrounded;
		tel.rightGrounded = rightGrounded;
		tel.comPosCm = comPosCm;
		tel.comVelMps = comVelMps;
		tel.capturePointXYCm = xCpCm;
		tel.supportClosestXYCm = closestSupportXY;
		tel.comHeightCm = hComCm;
		tel.cpDistOutsideCm = cpDistOutsideCm;
		tel.pelvisUprightDot = uprightDot;
		tel.stumbleStepsTaken = stumbleStepsTaken_;
		tel.activeGrabHands = activeGrabs;
		tel.peakHeadSpeedMps = peakHeadSpeedMps_;

		// 3. Unconscious / Dead -> Limp (tone solver drives neurogenic spasm -> relaxation)
		if ( !tone.reflexesEnabled() ) {
			regime_ = BalanceRegime::Limp;
			steppingActive_ = false;
			braceReflexActive_ = false;
			tel.regime = regime_;
			lastTelemetry_ = tel;
			return;
		}

		// 4. If clinging to a railing/ledge, prioritize arrested hang/stabilization!
		if ( grabSolver_.isAnyHandGrabbing() ) {
			regime_ = BalanceRegime::GrabbingArrest;
			steppingActive_ = false;
			tel.regime = regime_;
			lastTelemetry_ = tel;
			return;
		}

		// 5. Regime Selection: Balanced vs StumbleStepping vs Irrecoverable FallBracing
		const float comHorizSpeed = std::sqrt( comVelMps.x * comVelMps.x + comVelMps.y * comVelMps.y );
		const bool leftLegHealthy = tone.zoneInjury( AnatomicalZone::LeftKnee ) < 0.75f;
		const bool rightLegHealthy = tone.zoneInjury( AnatomicalZone::RightKnee ) < 0.75f;
		const bool anyLegHealthy = leftLegHealthy || rightLegHealthy;

		const bool irrecoverable =
			( cpDistOutsideCm > cfg_.maxRecoverableCpDistCm ) ||
			( uprightDot < cfg_.minUprightDotForRecovery ) ||
			( pelvisHeightRatio < cfg_.minPelvisHeightRatioForRecovery ) ||
			( stumbleStepsTaken_ >= cfg_.maxConsecutiveStumbleSteps && !cpInside && comHorizSpeed > 0.6f ) ||
			( !leftGrounded && !rightGrounded && !steppingActive_ && comVelMps.z < -1.5f ) || !anyLegHealthy;

		if ( irrecoverable || regime_ == BalanceRegime::FallBracing ) {
			regime_ = BalanceRegime::FallBracing;
			steppingActive_ = false;

			// Push fall-impact sensory stimulus into neural delay ring ONCE on fall onset!
			if ( !fallThreatSubmitted_ ) {
				fallThreatSubmitted_ = true;
				fallThreatDetectedTimeS_ = tone.simTimeS();
				const V3 threatDir = ragdoll_math::safeNormalize(
					V3{ comVelMps.x, comVelMps.y, std::min( comVelMps.z, -1.5f ) }, V3{ 0.0f, 0.0f, -1.0f } );
				tone.submitStimulus( NeuralStimulusKind::FallImpactThreat, comPosCm, comVelMps, threatDir,
									 cpDistOutsideCm );
			}

			// Poll matured reflex from neural delay ring buffer (delays ~180 ms when Dazed!)
			if ( !braceReflexActive_ ) {
				NeuralReflexEvent ev{};
				while ( tone.pollReflex( ev ) ) {
					if ( ev.kind == NeuralStimulusKind::FallImpactThreat ) {
						braceReflexActive_ = true;
						braceActivationTimeS_ = tone.simTimeS();
					}
				}
			}

			if ( braceReflexActive_ ) {
				// Predict nearest impending impact surface: Wall vs Ground!
				const V3 thoraxPos = ( thoraxIdx < pose.boneCount ) ? pose.pos( thoraxIdx ) : comPosCm;
				const V3 thoraxVel = ( thoraxIdx < pose.boneCount ) ? pose.vel( thoraxIdx ) : comVelMps;
				const V4 thoraxRot = ( thoraxIdx < pose.boneCount ) ? pose.rot( thoraxIdx ) : pelvisRot;
				const WallSample wall = env.sampleNearestWall( thoraxPos, cfg_.braceWallProbeDistCm );
				const float approachWallMps = wall.hit ? ( -simd_dot( thoraxVel, wall.normal ) ) : 0.0f;
				const float tWall =
					( wall.hit && approachWallMps > 0.5f )
						? ( std::max( wall.signedDistCm, 1.0f ) * kRagdollCmToM / approachWallMps )
						: 1e6f;
				const SurfaceSample gSurf =
					env.sampleGround( thoraxPos.x + thoraxVel.x * 25.0f, thoraxPos.y + thoraxVel.y * 25.0f );
				const float hAbove = std::max( 0.0f, thoraxPos.z - gSurf.heightZCm ) * kRagdollCmToM;
				const float vzDown = std::max( 0.5f, -thoraxVel.z );
				const float tGround = hAbove / vzDown;

				if ( wall.hit && tWall < tGround && wall.signedDistCm < cfg_.braceWallProbeDistCm ) {
					braceTargetIsWall_ = true;
					braceSurfacePointCm_ = wall.closestPointCm;
					braceSurfaceNormal_ = wall.normal;
				} else {
					braceTargetIsWall_ = false;
					// Clamp horizontal palm placement lead within anatomical arm reach (~32 cm)
					// so hands plant directly under/ahead of the falling shoulders and absorb impact FIRST!
					V2 horizLead{ thoraxVel.x * 8.0f, thoraxVel.y * 8.0f };
					const float leadLen = simd_length( horizLead );
					if ( leadLen > 32.0f )
						horizLead *= ( 32.0f / leadLen );
					const float targetX = thoraxPos.x + horizLead.x;
					const float targetY = thoraxPos.y + horizLead.y;
					const SurfaceSample plantSurf = env.sampleGround( targetX, targetY );
					braceSurfacePointCm_ = V3{ targetX, targetY, plantSurf.heightZCm };
					braceSurfaceNormal_ = plantSurf.normal;
				}

				// Extend both arms/palms toward impending impact surface & shock-absorb on approach!
				const V3 surfN = braceSurfaceNormal_;
				const V3 lateral = ragdoll_math::safeNormalize(
					simd_cross( surfN, ragdoll_math::safeNormalize( V3{ thoraxVel.x, thoraxVel.y, 0.1f },
																	V3{ 1.0f, 0.0f, 0.0f } ) ),
					V3{ 0.0f, 1.0f, 0.0f } );

				const uint32_t armHands[2] = { arch.map.handL, arch.map.handR };
				const uint32_t armUppers[2] = { arch.map.upperArmL, arch.map.upperArmR };
				const uint32_t armForearms[2] = { arch.map.forearmL, arch.map.forearmR };
				const float sideSigns[2] = { 1.0f, -1.0f };

				for ( int side = 0; side < 2; ++side ) {
					const uint32_t hIdx = armHands[side];
					const uint32_t uIdx = armUppers[side];
					const uint32_t fIdx = armForearms[side];
					if ( hIdx >= pose.boneCount || uIdx >= pose.boneCount || fIdx >= pose.boneCount ||
						 fIdx >= arch.bones.size() )
						continue;
					const BoneToneState armTone = tone.boneTone( uIdx );
					const float toneScale = std::max( armTone.maxTorqueScale, 0.15f );

					const V3 palmTargetCm =
						braceSurfacePointCm_ + lateral * ( sideSigns[side] * 18.0f ) + surfN * 4.0f;
					// Drive shoulder flexion (~85 deg toward impact surface) + partial elbow cushion bend (~30
					// deg)
					const V3 toSurfLocal = ragdoll_math::quatRotateInv(
						thoraxRot, ragdoll_math::safeNormalize( palmTargetCm - pose.pos( uIdx ) ) );
					const V4 shoulderTarget = ragdoll_math::quatFromTo( V3{ 0.0f, 0.0f, -1.0f }, toSurfLocal );
					ctrl.targetRelRot[uIdx] = shoulderTarget;
					ctrl.motorWeight[uIdx] = 1.6f;
					ctrl.targetRelRot[fIdx] =
						ragdoll_math::quatFromAxisAngle( arch.bones[fIdx].envelope.primaryAxisLocal, 0.45f );
					ctrl.motorWeight[fIdx] = 1.4f;

					// Reach hands actively toward impending surface
					const V3 handPos = pose.pos( hIdx );
					const V3 handToSurf = palmTargetCm - handPos;
					const float distToTargetCm = simd_length( handToSurf );
					if ( distToTargetCm > 2.0f ) {
						const V3 reachDir = handToSurf * ( 1.0f / distToTargetCm );
						const V3 vDes = reachDir * cfg_.braceReachSpeedMps;
						V3 fReach = ( vDes - pose.vel( hIdx ) ) * ( 38.0f * toneScale );
						const float maxReachF = 160.0f * toneScale;
						const float fLen = simd_length( fReach );
						if ( fLen > maxReachF )
							fReach *= ( maxReachF / fLen );
						ctrl.extForceN[hIdx] += fReach;
						if ( thoraxIdx < pose.boneCount )
							ctrl.extForceN[thoraxIdx] -= fReach * 0.5f;
					}

					// Eccentric arm-brace shock absorption once palms reach the impact surface!
					// Full anatomical arm reach (~65-85 cm shoulder-to-palm) engages eccentric braking early
					// and decelerates thorax, lumbar, pelvis, and head smoothly before skull contact.
					const float handClearanceCm = simd_dot( handPos - braceSurfacePointCm_, surfN );
					const float thoraxClearanceCm = simd_dot( thoraxPos - braceSurfacePointCm_, surfN );
					if ( handClearanceCm < 48.0f && thoraxClearanceCm < 92.0f ) {
						const float armCompressM =
							std::max( 0.0f, ( 86.0f - thoraxClearanceCm ) * kRagdollCmToM );
						const float approachMps = std::max( 0.0f, -simd_dot( thoraxVel, surfN ) );
						const float fMag = std::min( cfg_.braceArmMaxForceN * toneScale,
													 cfg_.braceArmStiffnessNPerM * armCompressM +
														 cfg_.braceArmDampingNsPerM * approachMps );
						const V3 fCushion = surfN * fMag;
						if ( thoraxIdx < pose.boneCount )
							ctrl.extForceN[thoraxIdx] += fCushion * 0.55f;
						if ( arch.map.lumbar < pose.boneCount )
							ctrl.extForceN[arch.map.lumbar] += fCushion * 0.25f;
						if ( pelvisIdx < pose.boneCount )
							ctrl.extForceN[pelvisIdx] += fCushion * 0.20f;
						// Damp tangential slide through bracing palms
						const V3 vTang = thoraxVel - surfN * simd_dot( thoraxVel, surfN );
						if ( thoraxIdx < pose.boneCount )
							ctrl.extForceN[thoraxIdx] -= vTang * ( 130.0f * toneScale );
					}
				}

				// Reflexive Chin-to-Chest Head Tuck + protective upper-spine curl!
				const uint32_t neckIdx = arch.map.neck;
				if ( neckIdx < pose.boneCount && headIdx < pose.boneCount ) {
					const float tuckRad = cfg_.braceHeadTuckAngleRad;
					// Determine tuck pitch direction: if falling backward (supine), tuck chin firmly
					// toward sternum (+Y rotation lifts occiput away from ground!).
					const V3 thoraxFwdW = ragdoll_math::quatRotate( thoraxRot, arch.pelvisForwardLocal );
					const float fwdIntoImpact = simd_dot( thoraxFwdW, -surfN );
					const float pitchSign = ( fwdIntoImpact > 0.2f ) ? -0.65f : 1.0f;
					const V4 tuckQ =
						ragdoll_math::quatFromAxisAngle( V3{ 0.0f, 1.0f, 0.0f }, tuckRad * pitchSign );
					ctrl.targetRelRot[neckIdx] = tuckQ;
					ctrl.targetRelRot[headIdx] = tuckQ;
					ctrl.motorWeight[neckIdx] = 2.4f;
					ctrl.motorWeight[headIdx] = 2.4f;

					// Active cervical tuck + upper-thoracic curl lifting head away from impending surface
					const V3 headVel = pose.vel( headIdx );
					const float headApproach = std::max( 0.0f, -simd_dot( headVel, surfN ) );
					const float headHeight = simd_dot( pose.pos( headIdx ) - braceSurfacePointCm_, surfN );
					if ( headHeight < 95.0f ) {
						const float tuckForce =
							std::min( 380.0f, cfg_.braceHeadTuckStiffnessNm * 1.8f +
												  headApproach * cfg_.braceHeadTuckDampingNms * 5.0f );
						ctrl.extForceN[headIdx] += surfN * tuckForce;
						ctrl.extForceN[neckIdx] += surfN * ( tuckForce * 0.35f );
						if ( thoraxIdx < pose.boneCount )
							ctrl.extForceN[thoraxIdx] -= surfN * ( tuckForce * 0.25f );
					}
					tel.headTuckAngleRad = tuckRad;
				}
			}

			tel.regime = regime_;
			tel.braceReflexActive = braceReflexActive_;
			tel.braceTargetIsWall = braceTargetIsWall_;
			tel.braceActivationTimeS = braceActivationTimeS_;
			lastTelemetry_ = tel;
			return;
		}

		// 6. Capture-Point Stumble-Stepping Reflex vs Balanced Stance!
		const bool hasStumbleFeet =
			( arch.map.footL < pose.boneCount && arch.map.footR < pose.boneCount &&
			  arch.map.footL < arch.bones.size() && arch.map.footR < arch.bones.size() );
		if ( hasStumbleFeet && !steppingActive_ && !cpInside &&
			 cpDistOutsideCm > cfg_.stumbleTriggerMarginCm ) {
			// Initiate a physical recovery stumble step!
			steppingActive_ = true;
			stepPhase_ = 0.0f;
			regime_ = BalanceRegime::StumbleStepping;

			// Choose swing leg: alternate across multi-step stumbles; on first step choose trailing/unloaded
			// leg or healthy leg if one knee is injured.
			if ( stumbleStepsTaken_ == 0u ) {
				const V2 stepDir2 = ragdoll_math::safeNormalize(
										V3{ xCpCm.x - closestSupportXY.x, xCpCm.y - closestSupportXY.y, 0.0f },
										V3{ 1.0f, 0.0f, 0.0f } )
										.xy;
				const V3 fL = pose.pos( arch.map.footL );
				const V3 fR = pose.pos( arch.map.footR );
				const float progL = fL.x * stepDir2.x + fL.y * stepDir2.y;
				const float progR = fR.x * stepDir2.x + fR.y * stepDir2.y;
				// Keep the only grounded foot as the support. For a lateral
				// transfer use the outside boot when a trailing step would
				// cross the planted shin. In-line steps keep the trailing leg.
				swingIsLeft_ = ( progL <= progR );
				const V2 lateral = ragdoll_math::quatRotate( pelvisRot, -arch.pelvisRightLocal ).xy;
				const V2 forward = ragdoll_math::quatRotate( pelvisRot, arch.pelvisForwardLocal ).xy;
				const float across = simd_dot( stepDir2, lateral );
				if ( std::abs( across ) > std::abs( simd_dot( stepDir2, forward ) ) )
					swingIsLeft_ = across > 0.f;
				if ( leftGrounded != rightGrounded )
					swingIsLeft_ = !leftGrounded;
				if ( !leftLegHealthy )
					swingIsLeft_ = false;
				else if ( !rightLegHealthy )
					swingIsLeft_ = true;
			} else {
				swingIsLeft_ = !swingIsLeft_;
				if ( swingIsLeft_ && !leftLegHealthy )
					swingIsLeft_ = false;
				else if ( !swingIsLeft_ && !rightLegHealthy )
					swingIsLeft_ = true;
			}

			const uint32_t swingFootIdx = swingIsLeft_ ? arch.map.footL : arch.map.footR;
			stepStartCm_ = pose.pos( swingFootIdx );

			// Compute Capture-Point overshoot target projected onto terrain/slope/stairs!
			const V2 cpDelta = xCpCm - V2{ pelvisPos.x, pelvisPos.y };
			const float cpLen = simd_length( cpDelta );
			const V2 dir = ( cpLen > 1e-3f ) ? ( cpDelta * ( 1.0f / cpLen ) ) : V2{ 1.0f, 0.0f };
			const float desiredReach = std::min( cpLen + cfg_.stepOvershootCm, cfg_.maxStepReachCm );
			// Preserve natural hip lateral stance width so legs never scissor
			const auto thigh = swingIsLeft_ ? arch.map.thighL : arch.map.thighR;
			const V3 hip =
				thigh < arch.bones.size()
					? arch.bones[thigh].localAnchorParentCm
					: ragdoll_math::quatRotate( ragdoll_math::quatConj( pelvisRot ), stepStartCm_ - pelvisPos );
			const V3 latWorld = ragdoll_math::quatRotate(
				pelvisRot, arch.pelvisRightLocal * simd_dot( hip, arch.pelvisRightLocal ) );
			const float targetX = pelvisPos.x + dir.x * desiredReach + latWorld.x;
			const float targetY = pelvisPos.y + dir.y * desiredReach + latWorld.y;
			const SurfaceSample landSurf = env.sampleGround( targetX, targetY );
			stepTargetCm_ =
				V3{ targetX, targetY, landSurf.heightZCm + arch.bones[swingFootIdx].capsule.radiusCm };
		}

		// Compute healthy left/right leg stance scaling (respects asymmetric knee/ankle injury!).
		const float leftLegScale =
			tone.boneTone( arch.map.shinL ).stiffnessScale * tone.boneTone( arch.map.thighL ).stiffnessScale;
		const float rightLegScale =
			tone.boneTone( arch.map.shinR ).stiffnessScale * tone.boneTone( arch.map.thighR ).stiffnessScale;

		// 7. Apply Stance-Leg Vertical Support & Upright Balance Regulation (obeys injury asymmetry!)
		const float activeSupportScale = steppingActive_ ? ( swingIsLeft_ ? rightLegScale : leftLegScale )
														 : ( 0.5f * ( leftLegScale + rightLegScale ) );

		if ( ( leftGrounded || rightGrounded ) && pelvisIdx < pose.boneCount ) {
			const SurfaceSample underPelvis = env.sampleGround( pelvisPos.x, pelvisPos.y );
			const float desiredPelvisZCm =
				underPelvis.heightZCm + arch.standingPelvisHeightCm * ( 0.85f + 0.15f * activeSupportScale );
			const float zErrM = ( desiredPelvisZCm - pelvisPos.z ) * kRagdollCmToM;
			const float vzMps = pose.vel( pelvisIdx ).z;

			// Anti-gravity stance leg extension + PD height control scaled by injured leg health!
			float fZ =
				arch.totalMassKg * cfg_.gravityMps2 * std::min( 1.0f, activeSupportScale * 1.15f ) +
				( cfg_.stanceSupportKpNPerM * zErrM - cfg_.stanceSupportKdNsPerM * vzMps ) * activeSupportScale;
			fZ = std::clamp( fZ, 0.0f, cfg_.stanceMaxForceN * std::max( activeSupportScale, 0.1f ) );

			// Distribute vertical support to pelvis & thorax (keep upright spine loaded naturally)
			ctrl.extForceN[pelvisIdx].z += fZ * 0.65f;
			if ( thoraxIdx < pose.boneCount )
				ctrl.extForceN[thoraxIdx].z += fZ * 0.35f;

			// Asymmetric knee injury produces authentic unilateral lateral tilt/buckling toward the injured
			// side!
			const float legDiff = rightLegScale - leftLegScale; // >0 means left leg is injured/weak!
			if ( std::abs( legDiff ) > 0.12f ) {
				const V3 sideLeft = ragdoll_math::quatRotate( pelvisRot, V3{ 0.0f, 1.0f, 0.0f } );
				const V3 buckleRollAxis = ragdoll_math::quatRotate( pelvisRot, arch.pelvisForwardLocal );
				// Weak left leg drops left hip (+Y side drops -> negative roll around +X, pelvis drifts +Y)
				ctrl.extForceN[pelvisIdx] += sideLeft * ( legDiff * 140.0f );
				ctrl.extTorqueNm[pelvisIdx] += buckleRollAxis * ( -legDiff * 95.0f );
				if ( legDiff > 0.12f && arch.map.shinL < pose.boneCount &&
					 arch.map.shinL < arch.bones.size() ) {
					// Injured left knee gives way into flexion under body weight
					ctrl.targetRelRot[arch.map.shinL] = ragdoll_math::quatFromAxisAngle(
						arch.bones[arch.map.shinL].envelope.primaryAxisLocal, 1.15f * legDiff );
				} else if ( legDiff < -0.12f && arch.map.shinR < pose.boneCount &&
							arch.map.shinR < arch.bones.size() ) {
					ctrl.targetRelRot[arch.map.shinR] = ragdoll_math::quatFromAxisAngle(
						arch.bones[arch.map.shinR].envelope.primaryAxisLocal, 1.15f * ( -legDiff ) );
				}
			}

			// Horizontal braking & CoM capture regulation when feet are planted
			const V2 supportCenter = supportPoly_.centroid();
			const V2 horizErrM{ ( supportCenter.x - comPosCm.x ) * kRagdollCmToM,
								( supportCenter.y - comPosCm.y ) * kRagdollCmToM };
			const float horizBrakeGain = steppingActive_ ? 0.45f : 1.0f;
			V2 fHoriz{
				( horizErrM.x * 950.0f - comVelMps.x * 260.0f ) * activeSupportScale * horizBrakeGain,
				( horizErrM.y * 950.0f - comVelMps.y * 260.0f ) * activeSupportScale * horizBrakeGain,
			};
			const float maxHorizF = 480.0f * activeSupportScale;
			const float fhLen = simd_length( fHoriz );
			if ( fhLen > maxHorizF && maxHorizF > 0.0f )
				fHoriz *= ( maxHorizF / fhLen );
			ctrl.extForceN[pelvisIdx].x += fHoriz.x * 0.7f;
			ctrl.extForceN[pelvisIdx].y += fHoriz.y * 0.7f;
			if ( thoraxIdx < pose.boneCount ) {
				ctrl.extForceN[thoraxIdx].x += fHoriz.x * 0.3f;
				ctrl.extForceN[thoraxIdx].y += fHoriz.y * 0.3f;
			}

			// Upright trunk orientation torque (keeps pelvis/thorax aligned with +Z world up)
			const V3 tiltErrAxis = simd_cross( pelvisUpW, V3{ 0.0f, 0.0f, 1.0f } );
			V3 uprightTau =
				( tiltErrAxis * cfg_.uprightTorqueKpNm - pose.angVel( pelvisIdx ) * cfg_.uprightTorqueKdNms ) *
				activeSupportScale;
			const float utLen = simd_length( uprightTau );
			const float maxUt = cfg_.uprightMaxTorqueNm * activeSupportScale;
			if ( utLen > maxUt && maxUt > 0.0f )
				uprightTau *= ( maxUt / utLen );
			ctrl.extTorqueNm[pelvisIdx] += uprightTau;
			if ( thoraxIdx < pose.boneCount ) {
				const V3 thoraxUp = ragdoll_math::quatRotate( pose.rot( thoraxIdx ), arch.pelvisUpLocal );
				const V3 tErr = simd_cross( thoraxUp, V3{ 0.0f, 0.0f, 1.0f } );
				V3 tTau = ( tErr * ( cfg_.uprightTorqueKpNm * 0.75f ) -
							pose.angVel( thoraxIdx ) * ( cfg_.uprightTorqueKdNms * 0.75f ) ) *
						  activeSupportScale;
				const float tl = simd_length( tTau );
				if ( tl > maxUt && maxUt > 0.0f )
					tTau *= ( maxUt / tl );
				ctrl.extTorqueNm[thoraxIdx] += tTau;
			}
		}

		// 8. Execute Active Stumble Step Swing + Angular-Momentum Arm Windmilling + Torso Counter-Twist!
		if ( steppingActive_ ) {
			regime_ = BalanceRegime::StumbleStepping;
			stepPhase_ = std::min( 1.0f, stepPhase_ + dt / cfg_.stepSwingDurationS );

			const uint32_t swingThigh = swingIsLeft_ ? arch.map.thighL : arch.map.thighR;
			const uint32_t swingShin = swingIsLeft_ ? arch.map.shinL : arch.map.shinR;
			const uint32_t swingFoot = swingIsLeft_ ? arch.map.footL : arch.map.footR;

			const float u = stepPhase_;
			const auto swing = StumbleSwing::sample( u );
			const V3 footGoalCm = swing.targetCm( stepStartCm_, stepTargetCm_, cfg_.stepLiftClearanceCm );

			// Drive swing hip flexion + knee clearance bend + foot placement guidance
			const V3 stepVec = stepTargetCm_ - pelvisPos;
			const float pitchFwd =
				std::clamp( std::atan2( stepVec.x, std::max( 25.0f, -stepVec.z ) ), -0.5f, 1.05f );
			const float kneeBend = 0.72f * std::sin( kRagdollPi * u ) + 0.12f;
			if ( swingThigh < pose.boneCount ) {
				ctrl.targetRelRot[swingThigh] = ragdoll_math::quatFromAxisAngle(
					V3{ 0.0f, -1.0f, 0.0f }, pitchFwd + 0.35f * std::sin( kRagdollPi * u ) );
				ctrl.motorWeight[swingThigh] = 1.8f;
			}
			if ( swingShin < pose.boneCount && swingShin < arch.bones.size() ) {
				ctrl.targetRelRot[swingShin] = ragdoll_math::quatFromAxisAngle(
					arch.bones[swingShin].envelope.primaryAxisLocal, kneeBend );
				ctrl.motorWeight[swingShin] = 1.6f;
			}
			if ( swingFoot < pose.boneCount ) {
				const V3 fErrM = ( footGoalCm - pose.pos( swingFoot ) ) * kRagdollCmToM;
				V3 fSwing = fErrM * 1200.0f - pose.vel( swingFoot ) * 65.0f;
				const float fsLen = simd_length( fSwing );
				if ( fsLen > 320.0f )
					fSwing *= ( 320.0f / fsLen );
				ctrl.extForceN[swingFoot] += fSwing;
				if ( swingShin < pose.boneCount )
					ctrl.extForceN[swingShin] += fSwing * 0.45f;
				// Action-reaction balance on pelvis
				if ( pelvisIdx < pose.boneCount )
					ctrl.extForceN[pelvisIdx] -= fSwing * 0.15f;
			}

			// Angular-Momentum Arm Windmilling & Torso Counter-Twist!
			windmillPhase_ += dt * 11.5f;
			const float tipMag =
				std::min( 1.0f, cpDistOutsideCm / std::max( cfg_.maxRecoverableCpDistCm * 0.6f, 1.0f ) );
			const float windmillMagNm =
				std::min( cfg_.windmillMaxTorqueNm, cfg_.windmillGain * ( 0.45f + tipMag ) );
			const float armPitchL = 1.25f + 0.75f * std::sin( windmillPhase_ );
			const float armPitchR = 1.25f + 0.75f * std::sin( windmillPhase_ + kRagdollPi );
			if ( arch.map.upperArmL < pose.boneCount ) {
				ctrl.targetRelRot[arch.map.upperArmL] = ragdoll_math::quatMul(
					ragdoll_math::quatFromAxisAngle( V3{ 0.0f, -1.0f, 0.0f }, armPitchL ),
					ragdoll_math::quatFromAxisAngle( V3{ 1.0f, 0.0f, 0.0f }, 0.65f ) );
				ctrl.extTorqueNm[arch.map.upperArmL] += V3{ 0.0f, -windmillMagNm * 0.5f, 0.0f };
			}
			if ( arch.map.upperArmR < pose.boneCount ) {
				ctrl.targetRelRot[arch.map.upperArmR] = ragdoll_math::quatMul(
					ragdoll_math::quatFromAxisAngle( V3{ 0.0f, -1.0f, 0.0f }, armPitchR ),
					ragdoll_math::quatFromAxisAngle( V3{ -1.0f, 0.0f, 0.0f }, 0.65f ) );
				ctrl.extTorqueNm[arch.map.upperArmR] += V3{ 0.0f, -windmillMagNm * 0.5f, 0.0f };
			}
			// Equal-and-opposite angular-momentum reaction torque on thorax opposing forward tip-over!
			const V3 fallAxis = ragdoll_math::safeNormalize(
				simd_cross( V3{ 0.0f, 0.0f, 1.0f }, V3{ comVelMps.x, comVelMps.y, 0.0f } ),
				V3{ 0.0f, 1.0f, 0.0f } );
			const float counterTwistNm =
				std::min( cfg_.windmillMaxTorqueNm, cfg_.torsoCounterTwistGain * ( 0.35f + tipMag ) );
			if ( thoraxIdx < pose.boneCount ) {
				ctrl.extTorqueNm[thoraxIdx] -= fallAxis * ( windmillMagNm * 0.85f );
				ctrl.extTorqueNm[thoraxIdx].z += ( swingIsLeft_ ? -1.0f : 1.0f ) * counterTwistNm;
			}
			tel.windmillTorqueNm = windmillMagNm;
			tel.torsoCounterTwistNm = counterTwistNm;
			tel.swingLegIsLeft = swingIsLeft_;
			tel.swingPhase01 = stepPhase_;
			tel.activeStepTargetCm = stepTargetCm_;

			// Complete stumble step once swing phase finishes (foot planted!)
			if ( stepPhase_ >= 1.0f ) {
				steppingActive_ = false;
				++stumbleStepsTaken_;
				tel.stumbleStepsTaken = stumbleStepsTaken_;
			}
		} else {
			regime_ = BalanceRegime::Balanced;
			if ( cpInside && comHorizSpeed < 0.25f )
				stumbleStepsTaken_ = 0u;
		}

		tel.regime = regime_;
		tel.braceReflexActive = braceReflexActive_;
		tel.braceTargetIsWall = braceTargetIsWall_;
		tel.braceActivationTimeS = braceActivationTimeS_;
		lastTelemetry_ = tel;
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return sizeof( EuphoriaBalanceController ) + supportPoly_.heapBytes() + grabSolver_.heapBytes() +
			   ( soleLocalCm_[0].capacity() + soleLocalCm_[1].capacity() ) * sizeof( V3 );
	}
};

} // namespace engine::physics::ragdoll::frontier
