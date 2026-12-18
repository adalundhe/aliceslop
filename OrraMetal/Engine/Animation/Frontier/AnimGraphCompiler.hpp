#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

namespace engine::animation::frontier {

using engine::animation::AnimationClipData;
using engine::animation::AnimError;
using engine::animation::blendPoses;
using engine::animation::blendPosesMasked;
using engine::animation::computeModelSpaceFK;
using engine::animation::evaluateClip;
using engine::animation::InertializeMode;
using engine::animation::PoseBuffer;
using engine::animation::PoseInertializer;
using engine::animation::Quat;
using engine::animation::quatConj;
using engine::animation::quatMul;
using engine::animation::quatNlerp;
using engine::animation::quatNormalize;
using engine::animation::SkeletonData;
using engine::core::V2;
using engine::core::V3;

// ============================================================================
// OrraMetal Compiled Zero-VM Animation Blend Graph & Layered State Machine
//
// Strictly opt-in composable (0 bytes/cycles when unused), zero virtual calls,
// zero steady-state heap allocations, config-driven capacities (no hardcoded walls):
//   - Fluent AnimGraphBuilder compiles designer animation DAGs + HSMs into a
//     flat, branch-minimal POD instruction tape (sizeof(AnimOp) == 48 B <= 64 B)
//   - Automatic compile-time DAG & HSM hierarchy cycle validation
//   - 2D Cartesian (Bowyer-Watson Delaunay barycentric) & Polar Blend Spaces
//   - 2D Yaw/Pitch Aim Offsets (local-space & mesh-space, arbitrary bone counts)
//   - Per-Bone Masked Layered Blending (lower-body locomotion + upper-body action)
//   - Local-Space & Mesh-Space Additive Pose Layers
//   - Foot-Phase Sync Groups locking gait phase across variable-speed clips
//   - Hierarchical State Machine with C1 PoseInertializer transitions
// ============================================================================

inline constexpr float kFrontierAnimPi = 3.14159265358979323846f;
inline constexpr float kFrontierAnimTwoPi = 6.28318530717958647692f;
inline constexpr int32_t kInvalidAnimIndex = -1;

enum class AnimGraphError : uint8_t {
	None = 0,
	CycleDetected = 1,
	InvalidNodeRef = 2,
	InvalidClipRef = 3,
	InvalidMaskRef = 4,
	InvalidParamRef = 5,
	InvalidSyncGroupRef = 6,
	InvalidStateRef = 7,
	EmptyGraph = 8,
	EmptyBlendSpace = 9,
	BudgetExceeded = 10,
	InvalidSkeleton = 11,
};

struct AnimGraphCompilerConfig {
	uint32_t maxInstructions = 256u;
	uint32_t maxPoseRegisters = 16u;
	uint32_t maxParameters = 32u;
	uint32_t maxBlendSpaceSamples = 32u;
	uint32_t maxSyncGroups = 8u;
	uint32_t maxStates = 32u;
	uint32_t maxTransitions = 64u;
	float defaultTransitionDurationSec = 0.18f;
	float syncPhaseLockStiffness = 1.0f;
	bool enableCycleValidation = true;

	[[nodiscard]] static engine::core::ConfigResult<AnimGraphCompilerConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AnimGraphCompilerConfig c{};
		c.maxInstructions = r.requireUint( "max_instructions", 1u, 1048576u );
		c.maxPoseRegisters = r.requireUint( "max_pose_registers", 4u, 65535u );
		c.maxParameters = r.requireUint( "max_parameters", 1u, 1048576u );
		c.maxBlendSpaceSamples = r.requireUint( "max_blend_space_samples", 1u, 65536u );
		c.maxSyncGroups = r.requireUint( "max_sync_groups", 1u, 65536u );
		c.maxStates = r.requireUint( "max_states", 1u, 65536u );
		c.maxTransitions = r.requireUint( "max_transitions", 0u, 1048576u );
		c.defaultTransitionDurationSec = r.requireFloat( "default_transition_duration_sec", 0.001f, 30.0f );
		c.syncPhaseLockStiffness = r.requireFloat( "sync_phase_lock_stiffness", 0.0f, 1.0f );
		c.enableCycleValidation = r.requireBool( "enable_cycle_validation" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<AnimGraphCompilerConfig>( std::move( st ).error() );
		return engine::core::configOk<AnimGraphCompilerConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AnimGraphCompilerConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AnimGraphCompilerConfig>( "Animation/Frontier/AnimGraphCompiler" );
	}
};

// ============================================================================
// Flat POD Instruction Tape (48 B/op <= 64 B/op, Trivially Copyable, Zero VTable)
// ============================================================================

enum class AnimOpCode : uint8_t {
	Nop = 0,
	SampleClip = 1,
	Blend1D = 2,
	BlendSpace2D = 3,
	AimOffset = 4,
	LayeredBlendMasked = 5,
	AdditiveLocal = 6,
	AdditiveMeshSpace = 7,
	CopyPose = 8,
};

enum class BlendSpace2DMode : uint8_t {
	CartesianDelaunay = 0,
	Polar = 1,
};

enum class SyncGroupPolicy : uint8_t {
	WeightedFrequency = 0,
	HighestWeightLeader = 1,
};

enum class TransitionCondOp : uint8_t {
	Always = 0,
	ParamGreater = 1,
	ParamLess = 2,
	ParamGreaterEq = 3,
	ParamLessEq = 4,
	ParamEqual = 5,
	Trigger = 6,
	NormalizedTimeGreaterEq = 7,
};

struct alignas( 16 ) AnimOp {
	AnimOpCode opcode = AnimOpCode::Nop;   // 1
	uint8_t flags = 0u;					   // 1 (bit0: meshSpace, bit1: loopingOverride, bit2: useSlerp)
	uint16_t dstReg = 0u;				   // 2 (up to 65,535 pose registers)
	uint16_t srcRegA = 0u;				   // 2
	uint16_t srcRegB = 0u;				   // 2
	uint16_t refReg = 0u;				   // 2
	uint16_t pad0 = 0u;					   // 2
	int32_t paramA = kInvalidAnimIndex;	   // 4 (weight / X / yaw param index)
	int32_t paramB = kInvalidAnimIndex;	   // 4 (Y / pitch / rate param index)
	int32_t auxIndex = kInvalidAnimIndex;  // 4 (clipId, blendSpaceId, aimOffsetId, or maskId)
	int32_t auxIndex2 = kInvalidAnimIndex; // 4 (secondary maskId)
	int32_t syncGroup = kInvalidAnimIndex; // 4
	uint32_t timeSlot = 0u;				   // 4 (local clock index for unsynced clips)
	float constA = 0.0f;				   // 4 (const weight or phase offset)
	float constB = 1.0f;				   // 4 (playback rate or scale)
	uint32_t pad1 = 0u;					   // 4 -> exact 48 bytes!
};
static_assert( sizeof( AnimOp ) == 48 && sizeof( AnimOp ) <= 64 );
static_assert( std::is_trivially_copyable_v<AnimOp> );

// ============================================================================
// Compiled 2D Blend Space (Delaunay Triangulation & Polar Support)
// ============================================================================

struct BlendSpaceSample {
	uint32_t clipIndex = 0u;
	float x = 0.0f;			   // Cartesian X or Polar angleRad
	float y = 0.0f;			   // Cartesian Y or Polar speed/radius
	float phaseOffset = 0.0f;  // Normalized foot-phase offset [0..1)
	float playbackRate = 1.0f; // Authored base rate multiplier
};

struct BlendSpaceTriangle {
	uint32_t i0 = 0u;
	uint32_t i1 = 0u;
	uint32_t i2 = 0u;
};
static_assert( sizeof( BlendSpaceTriangle ) == 12 && std::is_trivially_copyable_v<BlendSpaceTriangle> );

struct CompiledBlendSpace2D {
	BlendSpace2DMode mode = BlendSpace2DMode::CartesianDelaunay;
	int32_t syncGroup = kInvalidAnimIndex;
	uint32_t sampleOffset = 0u;
	uint32_t sampleCount = 0u;
	uint32_t triOffset = 0u;
	uint32_t triCount = 0u;
};

struct BlendSpaceQueryResult {
	uint32_t sampleIndices[3]{ 0u, 0u, 0u };
	float weights[3]{ 1.0f, 0.0f, 0.0f };
	uint32_t activeCount = 0u;
};

struct CompiledAimOffset {
	uint32_t blendSpaceIndex = 0u;
	uint32_t refClipIndex = 0u;
	float refTimeSec = 0.0f;
	int32_t maskIndex = kInvalidAnimIndex;
	bool meshSpace = true;
};

struct CompiledBoneMask {
	uint32_t offset = 0u;
	uint32_t count = 0u;
};

struct CompiledSyncGroup {
	SyncGroupPolicy policy = SyncGroupPolicy::WeightedFrequency;
	float lockStiffness = 1.0f;
};

struct CompiledHsmState {
	int32_t parentState = kInvalidAnimIndex;
	int32_t entrySubState = kInvalidAnimIndex; // >=0 => composite state
	uint32_t opOffset = 0u;
	uint32_t opCount = 0u;
	uint32_t transitionOffset = 0u;
	uint32_t transitionCount = 0u;
	uint16_t outputReg = 0u;
	uint8_t isComposite = 0u;
	uint8_t pad = 0u;
	float nominalDurationSec = 1.0f;
};

struct CompiledHsmTransition {
	int32_t fromState = kInvalidAnimIndex;
	int32_t toState = kInvalidAnimIndex;
	TransitionCondOp condOp = TransitionCondOp::Always;
	InertializeMode inertialMode = InertializeMode::CubicHermite;
	uint16_t priority = 0u;
	int32_t paramIndex = kInvalidAnimIndex;
	float threshold = 0.0f;
	float durationSec = 0.18f;
};

// ============================================================================
// Geometry Helpers: Exact Bowyer-Watson Delaunay & Barycentric Evaluation
// ============================================================================
namespace graph_detail {

inline float wrapUnitPhase( float p ) noexcept {
	float w = std::fmod( p, 1.0f );
	return ( w < 0.0f ) ? ( w + 1.0f ) : w;
}

inline V2 sampleTo2D( const BlendSpaceSample& s, BlendSpace2DMode mode ) noexcept {
	if ( mode == BlendSpace2DMode::Polar ) {
		const float r = std::max( 0.0f, s.y );
		return V2{ r * std::cos( s.x ), r * std::sin( s.x ) };
	}
	return V2{ s.x, s.y };
}

inline V2 queryTo2D( float px, float py, BlendSpace2DMode mode ) noexcept {
	if ( mode == BlendSpace2DMode::Polar ) {
		const float r = std::max( 0.0f, py );
		return V2{ r * std::cos( px ), r * std::sin( px ) };
	}
	return V2{ px, py };
}

inline double cross2D( double ax, double ay, double bx, double by, double cx, double cy ) noexcept {
	return ( bx - ax ) * ( cy - ay ) - ( by - ay ) * ( cx - ax );
}

inline bool inCircumcircle( V2 a, V2 b, V2 c, V2 p ) noexcept {
	const double ax = double( a.x ) - double( p.x );
	const double ay = double( a.y ) - double( p.y );
	const double bx = double( b.x ) - double( p.x );
	const double by = double( b.y ) - double( p.y );
	const double cx = double( c.x ) - double( p.x );
	const double cy = double( c.y ) - double( p.y );

	const double orient = cross2D( a.x, a.y, b.x, b.y, c.x, c.y );
	const double det = ( ax * ax + ay * ay ) * ( bx * cy - cx * by ) -
					   ( bx * bx + by * by ) * ( ax * cy - cx * ay ) +
					   ( cx * cx + cy * cy ) * ( ax * by - bx * ay );
	return ( orient > 0.0 ) ? ( det > 1e-10 ) : ( det < -1e-10 );
}

inline void buildDelaunayTriangles( std::span<const V2> pts, std::vector<BlendSpaceTriangle>& outTris ) {
	const uint32_t n = uint32_t( pts.size() );
	if ( n < 3u )
		return;

	float minX = pts[0].x, maxX = pts[0].x;
	float minY = pts[0].y, maxY = pts[0].y;
	for ( uint32_t i = 1u; i < n; ++i ) {
		minX = std::min( minX, pts[i].x );
		maxX = std::max( maxX, pts[i].x );
		minY = std::min( minY, pts[i].y );
		maxY = std::max( maxY, pts[i].y );
	}
	const float dx = std::max( maxX - minX, 1.0f );
	const float dy = std::max( maxY - minY, 1.0f );
	const float delta = std::max( dx, dy ) * 8.0f;
	const float midX = 0.5f * ( minX + maxX );
	const float midY = 0.5f * ( minY + maxY );

	std::vector<V2> workPts( pts.begin(), pts.end() );
	const uint32_t s0 = n;
	const uint32_t s1 = n + 1u;
	const uint32_t s2 = n + 2u;
	workPts.push_back( V2{ midX - 2.0f * delta, midY - delta } );
	workPts.push_back( V2{ midX + 2.0f * delta, midY - delta } );
	workPts.push_back( V2{ midX, midY + 2.0f * delta } );

	struct Tri {
		uint32_t a, b, c;
		bool bad = false;
	};
	struct Edge {
		uint32_t u, v;
	};

	std::vector<Tri> tris;
	tris.reserve( size_t( n ) * 3u );
	tris.push_back( Tri{ s0, s1, s2, false } );

	std::vector<Edge> polyEdges;
	polyEdges.reserve( 64u );

	for ( uint32_t pi = 0u; pi < n; ++pi ) {
		const V2 p = workPts[pi];
		polyEdges.clear();
		for ( auto& t : tris ) {
			t.bad = inCircumcircle( workPts[t.a], workPts[t.b], workPts[t.c], p );
		}
		for ( size_t ti = 0u; ti < tris.size(); ++ti ) {
			if ( !tris[ti].bad )
				continue;
			const Edge edges[3] = {
				{ tris[ti].a, tris[ti].b },
				{ tris[ti].b, tris[ti].c },
				{ tris[ti].c, tris[ti].a },
			};
			for ( const Edge& e : edges ) {
				bool shared = false;
				for ( size_t tj = 0u; tj < tris.size(); ++tj ) {
					if ( tj == ti || !tris[tj].bad )
						continue;
					const Edge o[3] = {
						{ tris[tj].a, tris[tj].b },
						{ tris[tj].b, tris[tj].c },
						{ tris[tj].c, tris[tj].a },
					};
					for ( const Edge& oe : o ) {
						if ( ( oe.u == e.u && oe.v == e.v ) || ( oe.u == e.v && oe.v == e.u ) ) {
							shared = true;
							break;
						}
					}
					if ( shared )
						break;
				}
				if ( !shared )
					polyEdges.push_back( e );
			}
		}

		tris.erase( std::remove_if( tris.begin(), tris.end(), []( const Tri& t ) { return t.bad; } ),
					tris.end() );

		for ( const Edge& e : polyEdges ) {
			const double area2 =
				cross2D( workPts[e.u].x, workPts[e.u].y, workPts[e.v].x, workPts[e.v].y, p.x, p.y );
			if ( std::fabs( area2 ) < 1e-10 )
				continue;
			if ( area2 > 0.0 )
				tris.push_back( Tri{ e.u, e.v, pi, false } );
			else
				tris.push_back( Tri{ e.v, e.u, pi, false } );
		}
	}

	for ( const Tri& t : tris ) {
		if ( t.a >= s0 || t.b >= s0 || t.c >= s0 )
			continue;
		const double area2 = cross2D( workPts[t.a].x, workPts[t.a].y, workPts[t.b].x, workPts[t.b].y,
									  workPts[t.c].x, workPts[t.c].y );
		if ( std::fabs( area2 ) < 1e-7 )
			continue;
		if ( area2 > 0.0 )
			outTris.push_back( BlendSpaceTriangle{ t.a, t.b, t.c } );
		else
			outTris.push_back( BlendSpaceTriangle{ t.a, t.c, t.b } );
	}
}

inline bool computeBarycentric( V2 a, V2 b, V2 c, V2 p, float& w0, float& w1, float& w2 ) noexcept {
	const float v0x = b.x - a.x;
	const float v0y = b.y - a.y;
	const float v1x = c.x - a.x;
	const float v1y = c.y - a.y;
	const float v2x = p.x - a.x;
	const float v2y = p.y - a.y;
	const float denom = v0x * v1y - v1x * v0y;
	if ( std::fabs( denom ) < 1e-8f )
		return false;
	const float invD = 1.0f / denom;
	w1 = ( v2x * v1y - v1x * v2y ) * invD;
	w2 = ( v0x * v2y - v2x * v0y ) * invD;
	w0 = 1.0f - w1 - w2;
	return true;
}

inline float closestPointOnSegment( V2 a, V2 b, V2 p, float& outT ) noexcept {
	const V2 ab = b - a;
	const float l2 = simd_length_squared( ab );
	outT = ( l2 > 1e-8f ) ? std::clamp( simd_dot( p - a, ab ) / l2, 0.0f, 1.0f ) : 0.0f;
	const V2 q = a + ab * outT;
	return simd_length_squared( p - q );
}

inline BlendSpaceQueryResult evaluateBlendSpace2DWeights( std::span<const BlendSpaceSample> samples,
														  std::span<const V2> coords2D,
														  std::span<const BlendSpaceTriangle> tris,
														  BlendSpace2DMode mode, float paramX,
														  float paramY ) noexcept {
	BlendSpaceQueryResult res{};
	const uint32_t n = uint32_t( samples.size() );
	if ( n == 0u )
		return res;
	if ( n == 1u ) {
		res.sampleIndices[0] = 0u;
		res.weights[0] = 1.0f;
		res.activeCount = 1u;
		return res;
	}

	const V2 q = queryTo2D( paramX, paramY, mode );

	for ( const auto& t : tris ) {
		float w0 = 0.0f, w1 = 0.0f, w2 = 0.0f;
		if ( computeBarycentric( coords2D[t.i0], coords2D[t.i1], coords2D[t.i2], q, w0, w1, w2 ) ) {
			if ( w0 >= -1e-4f && w1 >= -1e-4f && w2 >= -1e-4f ) {
				w0 = std::max( 0.0f, w0 );
				w1 = std::max( 0.0f, w1 );
				w2 = std::max( 0.0f, w2 );
				const float invSum = 1.0f / std::max( 1e-8f, w0 + w1 + w2 );
				res.sampleIndices[0] = t.i0;
				res.sampleIndices[1] = t.i1;
				res.sampleIndices[2] = t.i2;
				res.weights[0] = w0 * invSum;
				res.weights[1] = w1 * invSum;
				res.weights[2] = w2 * invSum;
				res.activeCount = 3u;
				return res;
			}
		}
	}

	float bestDistSq = std::numeric_limits<float>::max();
	uint32_t bestA = 0u, bestB = 0u;
	float bestT = 0.0f;

	if ( !tris.empty() ) {
		for ( const auto& tri : tris ) {
			const uint32_t edges[3][2] = { { tri.i0, tri.i1 }, { tri.i1, tri.i2 }, { tri.i2, tri.i0 } };
			for ( int e = 0; e < 3; ++e ) {
				float t = 0.0f;
				const float d2 = closestPointOnSegment( coords2D[edges[e][0]], coords2D[edges[e][1]], q, t );
				if ( d2 < bestDistSq ) {
					bestDistSq = d2;
					bestA = edges[e][0];
					bestB = edges[e][1];
					bestT = t;
				}
			}
		}
	} else {
		for ( uint32_t i = 0u; i < n; ++i ) {
			for ( uint32_t j = i + 1u; j < n; ++j ) {
				float t = 0.0f;
				const float d2 = closestPointOnSegment( coords2D[i], coords2D[j], q, t );
				if ( d2 < bestDistSq ) {
					bestDistSq = d2;
					bestA = i;
					bestB = j;
					bestT = t;
				}
			}
		}
	}

	res.sampleIndices[0] = bestA;
	res.sampleIndices[1] = bestB;
	res.weights[0] = 1.0f - bestT;
	res.weights[1] = bestT;
	res.weights[2] = 0.0f;
	res.activeCount = 2u;
	return res;
}

// True Mesh-Space Additive Pose Layer supporting ARBITRARY skeleton bone counts
// using pre-allocated scratch4N (size >= 4 * boneCount) with ZERO heap allocations!
inline void applyMeshSpaceAdditive( const SkeletonData& skel, PoseBuffer& baseInOut, const PoseBuffer& additive,
									const PoseBuffer& refPose, float weight, std::span<const float> boneWeights,
									std::span<Quat> scratch4N ) noexcept {
	const uint32_t n =
		std::min( { skel.boneCount(), baseInOut.boneCount, additive.boneCount, refPose.boneCount } );
	const float globalW = std::clamp( weight, 0.0f, 1.0f );
	if ( n == 0u || globalW <= 1e-6f || scratch4N.size() < size_t( n ) * 4u )
		return;

	Quat* baseM = scratch4N.data();
	Quat* addM = baseM + n;
	Quat* refM = addM + n;
	Quat* outM = refM + n;

	for ( uint32_t i = 0u; i < n; ++i ) {
		const int16_t p = skel.parentIndex[i];
		const Quat bLoc = baseInOut.localRot( i );
		const Quat aLoc = additive.localRot( i );
		const Quat rLoc = refPose.localRot( i );
		if ( p < 0 || uint32_t( p ) >= i ) {
			baseM[i] = quatNormalize( bLoc );
			addM[i] = quatNormalize( aLoc );
			refM[i] = quatNormalize( rLoc );
		} else {
			const uint32_t pi = uint32_t( p );
			baseM[i] = quatNormalize( quatMul( baseM[pi], bLoc ) );
			addM[i] = quatNormalize( quatMul( addM[pi], aLoc ) );
			refM[i] = quatNormalize( quatMul( refM[pi], rLoc ) );
		}

		const float mw = boneWeights.empty()
							 ? 1.0f
							 : ( i < boneWeights.size() ? std::clamp( boneWeights[i], 0.0f, 1.0f ) : 0.0f );
		const float w = globalW * mw;

		if ( w <= 1e-6f ) {
			if ( p < 0 || uint32_t( p ) >= i )
				outM[i] = baseM[i];
			else
				outM[i] = quatNormalize( quatMul( outM[uint32_t( p )], bLoc ) );
		} else {
			const Quat dqMesh = quatNormalize( quatMul( addM[i], quatConj( refM[i] ) ) );
			const Quat scaledDq = quatNlerp( Quat::identity(), dqMesh, w );
			outM[i] = quatNormalize( quatMul( scaledDq, baseM[i] ) );
			const Quat newLocal = ( p < 0 || uint32_t( p ) >= i )
									  ? outM[i]
									  : quatNormalize( quatMul( quatConj( outM[uint32_t( p )] ), outM[i] ) );
			const V3 dp = additive.localPos( i ) - refPose.localPos( i );
			const V3 ds = additive.localScale( i ) - refPose.localScale( i );
			baseInOut.setLocal( i, baseInOut.localPos( i ) + dp * w, newLocal,
								baseInOut.localScale( i ) + ds * w );
		}
	}
}

} // namespace graph_detail

// ============================================================================
// Immutable Compiled Animation Graph Asset (Shared Across All Instances!)
// ============================================================================

struct CompiledAnimGraph {
	std::vector<AnimOp> ops;
	std::vector<CompiledBlendSpace2D> blendSpaces;
	std::vector<BlendSpaceSample> blendSpaceSamples;
	std::vector<V2> blendSpaceCoords2D;
	std::vector<BlendSpaceTriangle> blendSpaceTriangles;
	std::vector<CompiledAimOffset> aimOffsets;
	std::vector<CompiledBoneMask> masks;
	std::vector<float> maskWeightsFlat;
	std::vector<CompiledSyncGroup> syncGroups;
	std::vector<CompiledHsmState> states;
	std::vector<CompiledHsmTransition> transitions;
	std::vector<float> defaultParams;

	uint32_t requiredPoseRegisters = 0u; // Peak live registers + 3 scratch
	uint32_t timeSlotCount = 0u;
	uint32_t parameterCount = 0u;
	int32_t rootState = 0;
	uint32_t rootOpOffset = 0u;
	uint32_t rootOpCount = 0u;
	uint16_t rootOutputReg = 0u;

	size_t memoryBytes() const noexcept {
		return sizeof( CompiledAnimGraph ) + ops.size() * sizeof( AnimOp ) +
			   blendSpaces.size() * sizeof( CompiledBlendSpace2D ) +
			   blendSpaceSamples.size() * sizeof( BlendSpaceSample ) +
			   blendSpaceCoords2D.size() * sizeof( V2 ) +
			   blendSpaceTriangles.size() * sizeof( BlendSpaceTriangle ) +
			   aimOffsets.size() * sizeof( CompiledAimOffset ) + masks.size() * sizeof( CompiledBoneMask ) +
			   maskWeightsFlat.size() * sizeof( float ) + syncGroups.size() * sizeof( CompiledSyncGroup ) +
			   states.size() * sizeof( CompiledHsmState ) +
			   transitions.size() * sizeof( CompiledHsmTransition ) + defaultParams.size() * sizeof( float );
	}

	std::span<const float> maskWeights( int32_t maskIdx ) const noexcept {
		if ( maskIdx < 0 || size_t( maskIdx ) >= masks.size() )
			return {};
		const auto& m = masks[size_t( maskIdx )];
		return std::span<const float>( maskWeightsFlat.data() + m.offset, m.count );
	}

	BlendSpaceQueryResult queryBlendSpace( uint32_t bsIdx, float px, float py ) const noexcept {
		if ( bsIdx >= blendSpaces.size() )
			return {};
		const auto& bs = blendSpaces[bsIdx];
		return graph_detail::evaluateBlendSpace2DWeights(
			std::span<const BlendSpaceSample>( blendSpaceSamples.data() + bs.sampleOffset, bs.sampleCount ),
			std::span<const V2>( blendSpaceCoords2D.data() + bs.sampleOffset, bs.sampleCount ),
			std::span<const BlendSpaceTriangle>( blendSpaceTriangles.data() + bs.triOffset, bs.triCount ),
			bs.mode, px, py );
	}
};

// ============================================================================
// Fluent AnimGraphBuilder (Compiles DAG + HSM -> Flat POD Tape with Cycle Check)
// ============================================================================

class AnimGraphBuilder {
	struct NodeDef {
		AnimOpCode opcode = AnimOpCode::Nop;
		int32_t inputA = kInvalidAnimIndex;
		int32_t inputB = kInvalidAnimIndex;
		int32_t inputRef = kInvalidAnimIndex;
		int32_t paramA = kInvalidAnimIndex;
		int32_t paramB = kInvalidAnimIndex;
		int32_t auxIndex = kInvalidAnimIndex;
		int32_t auxIndex2 = kInvalidAnimIndex;
		int32_t syncGroup = kInvalidAnimIndex;
		float constA = 0.0f;
		float constB = 1.0f;
		uint8_t flags = 0u;
	};

	struct BlendSpaceDef {
		BlendSpace2DMode mode = BlendSpace2DMode::CartesianDelaunay;
		int32_t syncGroup = kInvalidAnimIndex;
		std::vector<BlendSpaceSample> samples;
	};

	struct StateDef {
		int32_t parentState = kInvalidAnimIndex;
		int32_t entrySubState = kInvalidAnimIndex;
		int32_t rootNode = kInvalidAnimIndex;
		float nominalDurationSec = 1.0f;
	};

	AnimGraphCompilerConfig cfg_{};
	std::vector<float> params_;
	std::vector<NodeDef> nodes_;
	std::vector<BlendSpaceDef> blendSpaces_;
	std::vector<CompiledAimOffset> aimOffsets_;
	std::vector<std::vector<float>> masks_;
	std::vector<CompiledSyncGroup> syncGroups_;
	std::vector<StateDef> states_;
	std::vector<CompiledHsmTransition> transitions_;
	int32_t entryState_ = kInvalidAnimIndex;
	int32_t singleGraphRoot_ = kInvalidAnimIndex;

	bool hasNodeCycle( int32_t nodeIdx, std::vector<uint8_t>& color ) const noexcept {
		if ( nodeIdx < 0 || size_t( nodeIdx ) >= nodes_.size() )
			return false;
		if ( color[size_t( nodeIdx )] == 1u )
			return true;
		if ( color[size_t( nodeIdx )] == 2u )
			return false;
		color[size_t( nodeIdx )] = 1u;
		const auto& n = nodes_[size_t( nodeIdx )];
		if ( hasNodeCycle( n.inputA, color ) || hasNodeCycle( n.inputB, color ) ||
			 hasNodeCycle( n.inputRef, color ) ) {
			return true;
		}
		color[size_t( nodeIdx )] = 2u;
		return false;
	}

	fx::Result<uint16_t, AnimGraphError> emitSubgraph( int32_t rootNode, CompiledAnimGraph& out,
													   uint32_t& outOpStart, uint32_t& outOpCount ) const {
		if ( rootNode < 0 || size_t( rootNode ) >= nodes_.size() )
			return fx::Result<uint16_t, AnimGraphError>::failure( AnimGraphError::InvalidNodeRef );

		std::vector<int32_t> order;
		std::vector<uint8_t> visited( nodes_.size(), 0u );
		auto dfs = [&]( auto&& self, int32_t u ) -> AnimGraphError {
			if ( u < 0 || size_t( u ) >= nodes_.size() )
				return AnimGraphError::InvalidNodeRef;
			if ( visited[size_t( u )] == 1u )
				return AnimGraphError::CycleDetected;
			if ( visited[size_t( u )] == 2u )
				return AnimGraphError::None;
			visited[size_t( u )] = 1u;
			const auto& nd = nodes_[size_t( u )];
			if ( nd.inputA != kInvalidAnimIndex ) {
				if ( auto err = self( self, nd.inputA ); err != AnimGraphError::None )
					return err;
			}
			if ( nd.inputB != kInvalidAnimIndex ) {
				if ( auto err = self( self, nd.inputB ); err != AnimGraphError::None )
					return err;
			}
			if ( nd.inputRef != kInvalidAnimIndex ) {
				if ( auto err = self( self, nd.inputRef ); err != AnimGraphError::None )
					return err;
			}
			visited[size_t( u )] = 2u;
			order.push_back( u );
			return AnimGraphError::None;
		};
		if ( auto err = dfs( dfs, rootNode ); err != AnimGraphError::None )
			return fx::Result<uint16_t, AnimGraphError>::failure( err );

		std::vector<int32_t> lastUse( nodes_.size(), -1 );
		for ( int32_t step = 0; step < int32_t( order.size() ); ++step ) {
			const auto& nd = nodes_[size_t( order[size_t( step )] )];
			if ( nd.inputA != kInvalidAnimIndex )
				lastUse[size_t( nd.inputA )] = step;
			if ( nd.inputB != kInvalidAnimIndex )
				lastUse[size_t( nd.inputB )] = step;
			if ( nd.inputRef != kInvalidAnimIndex )
				lastUse[size_t( nd.inputRef )] = step;
		}
		lastUse[size_t( rootNode )] = int32_t( order.size() );

		const uint32_t maxUsable =
			( cfg_.maxPoseRegisters > 3u ) ? std::min<uint32_t>( cfg_.maxPoseRegisters - 3u, 65532u ) : 1u;
		std::vector<int32_t> nodeReg( nodes_.size(), kInvalidAnimIndex );
		std::vector<uint8_t> regInUse( maxUsable, 0u );
		uint32_t peakRegs = 0u;

		auto allocReg = [&]() -> int32_t {
			for ( uint32_t r = 0u; r < maxUsable; ++r ) {
				if ( !regInUse[r] ) {
					regInUse[r] = 1u;
					peakRegs = std::max( peakRegs, r + 1u );
					return int32_t( r );
				}
			}
			return kInvalidAnimIndex;
		};

		outOpStart = uint32_t( out.ops.size() );

		for ( int32_t step = 0; step < int32_t( order.size() ); ++step ) {
			const int32_t u = order[size_t( step )];
			const auto& nd = nodes_[size_t( u )];

			const int32_t rA = ( nd.inputA != kInvalidAnimIndex ) ? nodeReg[size_t( nd.inputA )] : 0;
			const int32_t rB = ( nd.inputB != kInvalidAnimIndex ) ? nodeReg[size_t( nd.inputB )] : 0;
			const int32_t rRef = ( nd.inputRef != kInvalidAnimIndex ) ? nodeReg[size_t( nd.inputRef )] : 0;

			if ( ( nd.inputA != kInvalidAnimIndex && ( rA < 0 || size_t( rA ) >= regInUse.size() ) ) ||
				 ( nd.inputB != kInvalidAnimIndex && ( rB < 0 || size_t( rB ) >= regInUse.size() ) ) ||
				 ( nd.inputRef != kInvalidAnimIndex && ( rRef < 0 || size_t( rRef ) >= regInUse.size() ) ) ) {
				return fx::Result<uint16_t, AnimGraphError>::failure( AnimGraphError::CycleDetected );
			}

			const bool freeA = ( nd.inputA != kInvalidAnimIndex && lastUse[size_t( nd.inputA )] == step );
			const bool freeB = ( nd.inputB != kInvalidAnimIndex && lastUse[size_t( nd.inputB )] == step );
			const bool freeRef = ( nd.inputRef != kInvalidAnimIndex && lastUse[size_t( nd.inputRef )] == step );
			const bool protectBAndRef =
				( nd.opcode == AnimOpCode::AdditiveLocal || nd.opcode == AnimOpCode::AdditiveMeshSpace );

			if ( !protectBAndRef ) {
				if ( freeA )
					regInUse[size_t( rA )] = 0u;
				if ( freeB )
					regInUse[size_t( rB )] = 0u;
				if ( freeRef )
					regInUse[size_t( rRef )] = 0u;
			} else if ( freeA && !( nd.inputB != kInvalidAnimIndex && rB == rA ) &&
						!( nd.inputRef != kInvalidAnimIndex && rRef == rA ) ) {
				regInUse[size_t( rA )] = 0u;
			}

			const int32_t dst = allocReg();
			if ( dst == kInvalidAnimIndex )
				return fx::Result<uint16_t, AnimGraphError>::failure( AnimGraphError::BudgetExceeded );
			nodeReg[size_t( u )] = dst;

			if ( protectBAndRef ) {
				if ( freeA && rA != dst )
					regInUse[size_t( rA )] = 0u;
				if ( freeB && rB != dst )
					regInUse[size_t( rB )] = 0u;
				if ( freeRef && rRef != dst )
					regInUse[size_t( rRef )] = 0u;
			}

			AnimOp op{};
			op.opcode = nd.opcode;
			op.flags = nd.flags;
			op.dstReg = uint16_t( dst );
			op.srcRegA = uint16_t( rA );
			op.srcRegB = uint16_t( rB );
			op.refReg = uint16_t( rRef );
			op.paramA = nd.paramA;
			op.paramB = nd.paramB;
			op.auxIndex = nd.auxIndex;
			op.auxIndex2 = nd.auxIndex2;
			op.syncGroup = nd.syncGroup;
			op.constA = nd.constA;
			op.constB = nd.constB;
			if ( nd.opcode == AnimOpCode::SampleClip || nd.opcode == AnimOpCode::BlendSpace2D ) {
				op.timeSlot = out.timeSlotCount++;
			}

			if ( out.ops.size() >= cfg_.maxInstructions )
				return fx::Result<uint16_t, AnimGraphError>::failure( AnimGraphError::BudgetExceeded );
			out.ops.push_back( op );
		}

		outOpCount = uint32_t( out.ops.size() - outOpStart );
		out.requiredPoseRegisters = std::max( out.requiredPoseRegisters, peakRegs + 3u );
		return fx::Result<uint16_t, AnimGraphError>::success( uint16_t( nodeReg[size_t( rootNode )] ) );
	}

public:
	explicit AnimGraphBuilder( AnimGraphCompilerConfig cfg = {} ) noexcept : cfg_( cfg ) {}

	int32_t addParameter( float defaultValue = 0.0f ) {
		const int32_t id = int32_t( params_.size() );
		params_.push_back( defaultValue );
		return id;
	}

	int32_t addBoneMask( std::span<const float> weights ) {
		const int32_t id = int32_t( masks_.size() );
		masks_.emplace_back( weights.begin(), weights.end() );
		return id;
	}

	int32_t addSyncGroup( SyncGroupPolicy policy = SyncGroupPolicy::WeightedFrequency,
						  float stiffness = -1.0f ) {
		const int32_t id = int32_t( syncGroups_.size() );
		syncGroups_.push_back(
			CompiledSyncGroup{ policy, ( stiffness >= 0.0f ) ? stiffness : cfg_.syncPhaseLockStiffness } );
		return id;
	}

	int32_t addBlendSpace2DDef( BlendSpace2DMode mode, std::span<const BlendSpaceSample> samples,
								int32_t syncGroup = kInvalidAnimIndex ) {
		const int32_t id = int32_t( blendSpaces_.size() );
		BlendSpaceDef def{};
		def.mode = mode;
		def.syncGroup = syncGroup;
		def.samples.assign( samples.begin(), samples.end() );
		blendSpaces_.push_back( std::move( def ) );
		return id;
	}

	int32_t addAimOffsetDef( int32_t blendSpaceId, uint32_t refClipIndex, float refTimeSec = 0.0f,
							 int32_t maskIndex = kInvalidAnimIndex, bool meshSpace = true ) {
		if ( blendSpaceId < 0 )
			return kInvalidAnimIndex;
		const int32_t id = int32_t( aimOffsets_.size() );
		aimOffsets_.push_back(
			CompiledAimOffset{ uint32_t( blendSpaceId ), refClipIndex, refTimeSec, maskIndex, meshSpace } );
		return id;
	}

	int32_t clipNode( uint32_t clipIndex, int32_t syncGroup = kInvalidAnimIndex, float phaseOffset = 0.0f,
					  float playbackRate = 1.0f ) {
		NodeDef nd{};
		nd.opcode = AnimOpCode::SampleClip;
		nd.auxIndex = int32_t( clipIndex );
		nd.syncGroup = syncGroup;
		nd.constA = phaseOffset;
		nd.constB = playbackRate;
		nodes_.push_back( nd );
		return int32_t( nodes_.size() - 1u );
	}

	int32_t blend1DNode( int32_t inputA, int32_t inputB, int32_t weightParam = kInvalidAnimIndex,
						 float constWeight = 0.5f ) {
		NodeDef nd{};
		nd.opcode = AnimOpCode::Blend1D;
		nd.inputA = inputA;
		nd.inputB = inputB;
		nd.paramA = weightParam;
		nd.constA = constWeight;
		nodes_.push_back( nd );
		return int32_t( nodes_.size() - 1u );
	}

	int32_t blendSpace2DNode( int32_t blendSpaceId, int32_t paramX, int32_t paramY ) {
		NodeDef nd{};
		nd.opcode = AnimOpCode::BlendSpace2D;
		nd.auxIndex = blendSpaceId;
		nd.paramA = paramX;
		nd.paramB = paramY;
		if ( blendSpaceId >= 0 && size_t( blendSpaceId ) < blendSpaces_.size() )
			nd.syncGroup = blendSpaces_[size_t( blendSpaceId )].syncGroup;
		nodes_.push_back( nd );
		return int32_t( nodes_.size() - 1u );
	}

	int32_t aimOffsetNode( int32_t baseNode, int32_t aimOffsetId, int32_t yawParam, int32_t pitchParam,
						   float weight = 1.0f ) {
		NodeDef nd{};
		nd.opcode = AnimOpCode::AimOffset;
		nd.inputA = baseNode;
		nd.auxIndex = aimOffsetId;
		nd.paramA = yawParam;
		nd.paramB = pitchParam;
		nd.constA = weight;
		nodes_.push_back( nd );
		return int32_t( nodes_.size() - 1u );
	}

	int32_t layeredBlendMaskedNode( int32_t baseNode, int32_t layerNode, int32_t maskIndex,
									int32_t weightParam = kInvalidAnimIndex, float constWeight = 1.0f ) {
		NodeDef nd{};
		nd.opcode = AnimOpCode::LayeredBlendMasked;
		nd.inputA = baseNode;
		nd.inputB = layerNode;
		nd.auxIndex = maskIndex;
		nd.paramA = weightParam;
		nd.constA = constWeight;
		nodes_.push_back( nd );
		return int32_t( nodes_.size() - 1u );
	}

	int32_t additiveNode( int32_t baseNode, int32_t additivePoseNode, int32_t refPoseNode, bool meshSpace,
						  int32_t maskIndex = kInvalidAnimIndex, int32_t weightParam = kInvalidAnimIndex,
						  float constWeight = 1.0f ) {
		NodeDef nd{};
		nd.opcode = meshSpace ? AnimOpCode::AdditiveMeshSpace : AnimOpCode::AdditiveLocal;
		nd.inputA = baseNode;
		nd.inputB = additivePoseNode;
		nd.inputRef = refPoseNode;
		nd.auxIndex = maskIndex;
		nd.paramA = weightParam;
		nd.constA = constWeight;
		nd.flags = meshSpace ? 1u : 0u;
		nodes_.push_back( nd );
		return int32_t( nodes_.size() - 1u );
	}

	void wireNodeInputA( int32_t nodeIdx, int32_t newInputA ) {
		if ( nodeIdx >= 0 && size_t( nodeIdx ) < nodes_.size() )
			nodes_[size_t( nodeIdx )].inputA = newInputA;
	}

	void setRootNode( int32_t rootNode ) noexcept { singleGraphRoot_ = rootNode; }

	int32_t addState( int32_t rootNode, int32_t parentState = kInvalidAnimIndex,
					  float nominalDurationSec = 1.0f ) {
		const int32_t id = int32_t( states_.size() );
		states_.push_back( StateDef{ parentState, kInvalidAnimIndex, rootNode, nominalDurationSec } );
		if ( entryState_ == kInvalidAnimIndex )
			entryState_ = id;
		return id;
	}

	int32_t addCompositeState( int32_t entrySubState, int32_t parentState = kInvalidAnimIndex ) {
		const int32_t id = int32_t( states_.size() );
		states_.push_back( StateDef{ parentState, entrySubState, kInvalidAnimIndex, 1.0f } );
		if ( entryState_ == kInvalidAnimIndex )
			entryState_ = id;
		return id;
	}

	void setStateParent( int32_t stateId, int32_t parentState ) {
		if ( stateId >= 0 && size_t( stateId ) < states_.size() )
			states_[size_t( stateId )].parentState = parentState;
	}

	void setEntryState( int32_t stateId ) noexcept { entryState_ = stateId; }

	void addTransition( int32_t fromState, int32_t toState, TransitionCondOp condOp,
						int32_t paramIndex = kInvalidAnimIndex, float threshold = 0.0f,
						float durationSec = -1.0f, InertializeMode mode = InertializeMode::CubicHermite,
						uint16_t priority = 0u ) {
		CompiledHsmTransition tr{};
		tr.fromState = fromState;
		tr.toState = toState;
		tr.condOp = condOp;
		tr.inertialMode = mode;
		tr.priority = priority;
		tr.paramIndex = paramIndex;
		tr.threshold = threshold;
		tr.durationSec = ( durationSec >= 0.0f ) ? durationSec : cfg_.defaultTransitionDurationSec;
		transitions_.push_back( tr );
	}

	[[nodiscard]] fx::Result<CompiledAnimGraph, AnimGraphError> compile() const {
		if ( nodes_.empty() )
			return fx::Result<CompiledAnimGraph, AnimGraphError>::failure( AnimGraphError::EmptyGraph );
		if ( params_.size() > cfg_.maxParameters || syncGroups_.size() > cfg_.maxSyncGroups ||
			 states_.size() > cfg_.maxStates || transitions_.size() > cfg_.maxTransitions ) {
			return fx::Result<CompiledAnimGraph, AnimGraphError>::failure( AnimGraphError::BudgetExceeded );
		}

		if ( cfg_.enableCycleValidation ) {
			std::vector<uint8_t> color( nodes_.size(), 0u );
			for ( int32_t i = 0; i < int32_t( nodes_.size() ); ++i ) {
				if ( color[size_t( i )] == 0u && hasNodeCycle( i, color ) )
					return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
						AnimGraphError::CycleDetected );
			}
		}

		for ( const auto& nd : nodes_ ) {
			auto validNode = [&]( int32_t idx ) {
				return idx == kInvalidAnimIndex || ( idx >= 0 && size_t( idx ) < nodes_.size() );
			};
			if ( !validNode( nd.inputA ) || !validNode( nd.inputB ) || !validNode( nd.inputRef ) )
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure( AnimGraphError::InvalidNodeRef );
			if ( nd.paramA != kInvalidAnimIndex && ( nd.paramA < 0 || size_t( nd.paramA ) >= params_.size() ) )
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
					AnimGraphError::InvalidParamRef );
			if ( nd.paramB != kInvalidAnimIndex && ( nd.paramB < 0 || size_t( nd.paramB ) >= params_.size() ) )
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
					AnimGraphError::InvalidParamRef );
			if ( nd.syncGroup != kInvalidAnimIndex &&
				 ( nd.syncGroup < 0 || size_t( nd.syncGroup ) >= syncGroups_.size() ) ) {
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
					AnimGraphError::InvalidSyncGroupRef );
			}
			if ( nd.opcode == AnimOpCode::LayeredBlendMasked ) {
				if ( nd.auxIndex < 0 || size_t( nd.auxIndex ) >= masks_.size() )
					return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
						AnimGraphError::InvalidMaskRef );
			} else if ( nd.opcode == AnimOpCode::BlendSpace2D ) {
				if ( nd.auxIndex < 0 || size_t( nd.auxIndex ) >= blendSpaces_.size() )
					return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
						AnimGraphError::EmptyBlendSpace );
			} else if ( nd.opcode == AnimOpCode::AimOffset ) {
				if ( nd.auxIndex < 0 || size_t( nd.auxIndex ) >= aimOffsets_.size() )
					return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
						AnimGraphError::EmptyBlendSpace );
				const auto& ao = aimOffsets_[size_t( nd.auxIndex )];
				if ( ao.blendSpaceIndex >= blendSpaces_.size() )
					return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
						AnimGraphError::EmptyBlendSpace );
				if ( ao.maskIndex != kInvalidAnimIndex &&
					 ( ao.maskIndex < 0 || size_t( ao.maskIndex ) >= masks_.size() ) ) {
					return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
						AnimGraphError::InvalidMaskRef );
				}
			}
		}

		for ( const auto& ao : aimOffsets_ ) {
			if ( ao.blendSpaceIndex >= blendSpaces_.size() )
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
					AnimGraphError::EmptyBlendSpace );
			if ( ao.maskIndex != kInvalidAnimIndex &&
				 ( ao.maskIndex < 0 || size_t( ao.maskIndex ) >= masks_.size() ) ) {
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure( AnimGraphError::InvalidMaskRef );
			}
		}

		for ( size_t s = 0u; s < states_.size(); ++s ) {
			if ( states_[s].parentState != kInvalidAnimIndex &&
				 ( states_[s].parentState < 0 || size_t( states_[s].parentState ) >= states_.size() ) ) {
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
					AnimGraphError::InvalidStateRef );
			}
			if ( states_[s].entrySubState != kInvalidAnimIndex &&
				 ( states_[s].entrySubState < 0 || size_t( states_[s].entrySubState ) >= states_.size() ) ) {
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
					AnimGraphError::InvalidStateRef );
			}
			if ( cfg_.enableCycleValidation ) {
				int32_t cur = states_[s].parentState;
				for ( size_t hops = 0u; cur != kInvalidAnimIndex; ++hops ) {
					if ( cur == int32_t( s ) || hops > states_.size() )
						return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
							AnimGraphError::CycleDetected );
					cur = states_[size_t( cur )].parentState;
				}
				cur = states_[s].entrySubState;
				for ( size_t hops = 0u; cur != kInvalidAnimIndex; ++hops ) {
					if ( cur == int32_t( s ) || hops > states_.size() )
						return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
							AnimGraphError::CycleDetected );
					cur = states_[size_t( cur )].entrySubState;
				}
			}
		}

		CompiledAnimGraph out{};
		out.defaultParams = params_;
		out.parameterCount = uint32_t( params_.size() );
		out.syncGroups = syncGroups_;
		out.aimOffsets = aimOffsets_;

		for ( const auto& m : masks_ ) {
			CompiledBoneMask cm{};
			cm.offset = uint32_t( out.maskWeightsFlat.size() );
			cm.count = uint32_t( m.size() );
			out.maskWeightsFlat.insert( out.maskWeightsFlat.end(), m.begin(), m.end() );
			out.masks.push_back( cm );
		}

		for ( const auto& bs : blendSpaces_ ) {
			if ( bs.samples.empty() )
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
					AnimGraphError::EmptyBlendSpace );
			if ( bs.samples.size() > cfg_.maxBlendSpaceSamples )
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure( AnimGraphError::BudgetExceeded );

			CompiledBlendSpace2D cbs{};
			cbs.mode = bs.mode;
			cbs.syncGroup = bs.syncGroup;
			cbs.sampleOffset = uint32_t( out.blendSpaceSamples.size() );
			cbs.sampleCount = uint32_t( bs.samples.size() );
			cbs.triOffset = uint32_t( out.blendSpaceTriangles.size() );

			std::vector<V2> coords( bs.samples.size() );
			for ( size_t i = 0u; i < bs.samples.size(); ++i ) {
				out.blendSpaceSamples.push_back( bs.samples[i] );
				coords[i] = graph_detail::sampleTo2D( bs.samples[i], bs.mode );
				out.blendSpaceCoords2D.push_back( coords[i] );
			}
			graph_detail::buildDelaunayTriangles( coords, out.blendSpaceTriangles );
			cbs.triCount = uint32_t( out.blendSpaceTriangles.size() - cbs.triOffset );
			out.blendSpaces.push_back( cbs );
		}

		if ( !states_.empty() ) {
			out.states.resize( states_.size() );
			for ( size_t s = 0u; s < states_.size(); ++s ) {
				CompiledHsmState cs{};
				cs.parentState = states_[s].parentState;
				cs.entrySubState = states_[s].entrySubState;
				cs.nominalDurationSec = std::max( 1e-3f, states_[s].nominalDurationSec );
				if ( states_[s].entrySubState != kInvalidAnimIndex ) {
					cs.isComposite = 1u;
				} else {
					auto regRes = emitSubgraph( states_[s].rootNode, out, cs.opOffset, cs.opCount );
					if ( !regRes )
						return fx::Result<CompiledAnimGraph, AnimGraphError>::failure( regRes.error() );
					cs.outputReg = regRes.value();
				}
				out.states[s] = cs;
			}

			for ( size_t s = 0u; s < states_.size(); ++s ) {
				out.states[s].transitionOffset = uint32_t( out.transitions.size() );
				std::vector<CompiledHsmTransition> bucket;
				for ( const auto& tr : transitions_ ) {
					if ( tr.fromState == int32_t( s ) ) {
						if ( tr.toState < 0 || size_t( tr.toState ) >= states_.size() )
							return fx::Result<CompiledAnimGraph, AnimGraphError>::failure(
								AnimGraphError::InvalidStateRef );
						bucket.push_back( tr );
					}
				}
				std::stable_sort( bucket.begin(), bucket.end(),
								  []( const CompiledHsmTransition& a, const CompiledHsmTransition& b ) {
									  return a.priority > b.priority;
								  } );
				out.transitions.insert( out.transitions.end(), bucket.begin(), bucket.end() );
				out.states[s].transitionCount = uint32_t( bucket.size() );
			}

			out.rootState = ( entryState_ >= 0 && size_t( entryState_ ) < states_.size() ) ? entryState_ : 0;
		} else {
			const int32_t rootN =
				( singleGraphRoot_ != kInvalidAnimIndex ) ? singleGraphRoot_ : int32_t( nodes_.size() - 1u );
			auto regRes = emitSubgraph( rootN, out, out.rootOpOffset, out.rootOpCount );
			if ( !regRes )
				return fx::Result<CompiledAnimGraph, AnimGraphError>::failure( regRes.error() );
			out.rootOutputReg = regRes.value();
			out.rootState = kInvalidAnimIndex;
		}

		out.requiredPoseRegisters = std::max<uint32_t>( out.requiredPoseRegisters, 4u );
		return fx::Result<CompiledAnimGraph, AnimGraphError>::success( std::move( out ) );
	}
};

// ============================================================================
// Zero-Allocation Runtime Instance (Executes Flat POD Tape Directly)
// ============================================================================

class AnimGraphInstance {
	const CompiledAnimGraph* graph_ = nullptr;
	const SkeletonData* skeleton_ = nullptr;
	std::span<const AnimationClipData* const> clips_{};

	std::vector<PoseBuffer> poseRegs_;
	std::vector<Quat> meshAddScratch_; // Pre-allocated 4*boneCount for arbitrary bone counts (0 hot allocs!)
	PoseBuffer prevPose_;
	PoseBuffer currPoseCache_;
	PoseBuffer transDstCurr_;
	PoseBuffer transDstNext_;
	PoseInertializer inertializer_;

	std::vector<float> params_;
	std::vector<uint8_t> triggers_;
	std::vector<float> timeSlots_;
	std::vector<float> syncPhases_;
	std::vector<float> syncFreqNum_;
	std::vector<float> syncWeightDen_;
	std::vector<float> syncLeaderWeight_;
	std::vector<float> syncLeaderFreq_;
	std::vector<float> lastSampledSyncPhase_;

	int32_t activeState_ = kInvalidAnimIndex;
	float stateTimeSec_ = 0.0f;
	float lastDtSec_ = 1.0f / 60.0f;
	bool hasPrevPose_ = false;
	uint32_t transitionCount_ = 0u;

	int32_t resolveLeafState( int32_t st ) const noexcept {
		if ( !graph_ || st < 0 || size_t( st ) >= graph_->states.size() )
			return kInvalidAnimIndex;
		int32_t cur = st;
		for ( size_t hops = 0u; hops <= graph_->states.size(); ++hops ) {
			if ( !graph_->states[size_t( cur )].isComposite )
				return cur;
			cur = graph_->states[size_t( cur )].entrySubState;
			if ( cur < 0 || size_t( cur ) >= graph_->states.size() )
				return kInvalidAnimIndex;
		}
		return kInvalidAnimIndex;
	}

	float readParam( int32_t idx, float fallback ) const noexcept {
		return ( idx >= 0 && size_t( idx ) < params_.size() ) ? params_[size_t( idx )] : fallback;
	}

	static void copyPoseBuffer( const PoseBuffer& src, PoseBuffer& dst ) noexcept {
		const uint32_t n = std::min( src.paddedCount, dst.paddedCount );
		const size_t bytes = size_t( n ) * sizeof( float );
		std::memcpy( dst.posX.data(), src.posX.data(), bytes );
		std::memcpy( dst.posY.data(), src.posY.data(), bytes );
		std::memcpy( dst.posZ.data(), src.posZ.data(), bytes );
		std::memcpy( dst.rotX.data(), src.rotX.data(), bytes );
		std::memcpy( dst.rotY.data(), src.rotY.data(), bytes );
		std::memcpy( dst.rotZ.data(), src.rotZ.data(), bytes );
		std::memcpy( dst.rotW.data(), src.rotW.data(), bytes );
		std::memcpy( dst.scaleX.data(), src.scaleX.data(), bytes );
		std::memcpy( dst.scaleY.data(), src.scaleY.data(), bytes );
		std::memcpy( dst.scaleZ.data(), src.scaleZ.data(), bytes );
	}

	void accumulateSyncContribution( int32_t groupIdx, float weight, float clipDurationSec,
									 float playbackRate ) noexcept {
		if ( groupIdx < 0 || size_t( groupIdx ) >= syncPhases_.size() || weight <= 1e-6f )
			return;
		const float dur = std::max( 1e-3f, clipDurationSec );
		const float freq = std::max( 0.0f, playbackRate ) / dur;
		const size_t g = size_t( groupIdx );
		syncFreqNum_[g] += weight * freq;
		syncWeightDen_[g] += weight;
		if ( weight > syncLeaderWeight_[g] ) {
			syncLeaderWeight_[g] = weight;
			syncLeaderFreq_[g] = freq;
		}
	}

	void evaluateBlendSpaceInto( uint32_t bsIdx, float px, float py, float timeOffsetSec, uint16_t dstReg,
								 uint16_t scratchA, uint16_t scratchB, bool recordSync ) noexcept {
		const auto& bs = graph_->blendSpaces[bsIdx];
		const BlendSpaceQueryResult q = graph_->queryBlendSpace( bsIdx, px, py );
		if ( q.activeCount == 0u ) {
			poseRegs_[dstReg].setBindPose( *skeleton_ );
			return;
		}

		auto sampleOne = [&]( uint32_t localIdx, float weight, PoseBuffer& target ) noexcept {
			const auto& sm = graph_->blendSpaceSamples[bs.sampleOffset + localIdx];
			if ( sm.clipIndex >= clips_.size() || !clips_[sm.clipIndex] ) {
				target.setBindPose( *skeleton_ );
				return;
			}
			const auto& clip = *clips_[sm.clipIndex];
			float sampleT = 0.0f;
			if ( bs.syncGroup >= 0 && size_t( bs.syncGroup ) < syncPhases_.size() ) {
				const float groupPhase = syncPhases_[size_t( bs.syncGroup )];
				const float phase = graph_detail::wrapUnitPhase(
					groupPhase + sm.phaseOffset +
					( clip.durationSec > 1e-4f ? ( timeOffsetSec * sm.playbackRate / clip.durationSec )
											   : 0.0f ) );
				sampleT = phase * clip.durationSec;
				if ( recordSync && bs.sampleOffset + localIdx < lastSampledSyncPhase_.size() )
					lastSampledSyncPhase_[bs.sampleOffset + localIdx] = phase;
				(void)weight;
			} else {
				sampleT = ( stateTimeSec_ + timeOffsetSec ) * sm.playbackRate;
			}
			evaluateClip( clip, sampleT, target, false );
		};

		if ( q.activeCount == 1u ) {
			sampleOne( q.sampleIndices[0], q.weights[0], poseRegs_[dstReg] );
			return;
		}
		if ( q.activeCount == 2u ) {
			sampleOne( q.sampleIndices[0], q.weights[0], poseRegs_[scratchA] );
			sampleOne( q.sampleIndices[1], q.weights[1], poseRegs_[scratchB] );
			blendPoses( poseRegs_[scratchA], poseRegs_[scratchB], q.weights[1], poseRegs_[dstReg] );
			return;
		}
		sampleOne( q.sampleIndices[0], q.weights[0], poseRegs_[scratchA] );
		sampleOne( q.sampleIndices[1], q.weights[1], poseRegs_[scratchB] );
		const float w01 = q.weights[0] + q.weights[1];
		if ( w01 > 1e-6f ) {
			blendPoses( poseRegs_[scratchA], poseRegs_[scratchB], q.weights[1] / w01, poseRegs_[dstReg] );
			if ( q.weights[2] > 1e-6f ) {
				sampleOne( q.sampleIndices[2], q.weights[2], poseRegs_[scratchA] );
				blendPoses( poseRegs_[dstReg], poseRegs_[scratchA], q.weights[2], poseRegs_[dstReg] );
			}
		} else {
			sampleOne( q.sampleIndices[2], q.weights[2], poseRegs_[dstReg] );
		}
	}

	void executeTape( uint32_t opOffset, uint32_t opCount, float timeOffsetSec, bool recordSync ) noexcept {
		const uint16_t scratchA = uint16_t( poseRegs_.size() - 3u );
		const uint16_t scratchB = uint16_t( poseRegs_.size() - 2u );
		const uint16_t scratchC = uint16_t( poseRegs_.size() - 1u );

		for ( uint32_t i = 0u; i < opCount; ++i ) {
			const AnimOp& op = graph_->ops[size_t( opOffset ) + i];
			switch ( op.opcode ) {
				case AnimOpCode::Nop:
					break;
				case AnimOpCode::SampleClip: {
					if ( op.auxIndex < 0 || size_t( op.auxIndex ) >= clips_.size() ||
						 !clips_[size_t( op.auxIndex )] ) {
						poseRegs_[op.dstReg].setBindPose( *skeleton_ );
						break;
					}
					const auto& clip = *clips_[size_t( op.auxIndex )];
					const float rate = readParam( op.paramB, op.constB );
					float t = 0.0f;
					if ( op.syncGroup >= 0 && size_t( op.syncGroup ) < syncPhases_.size() ) {
						const float ph = graph_detail::wrapUnitPhase(
							syncPhases_[size_t( op.syncGroup )] + op.constA +
							( clip.durationSec > 1e-4f ? ( timeOffsetSec * rate / clip.durationSec ) : 0.0f ) );
						t = ph * clip.durationSec;
					} else {
						const float baseT =
							( op.timeSlot < timeSlots_.size() ) ? timeSlots_[op.timeSlot] : stateTimeSec_;
						t = baseT + timeOffsetSec * rate;
					}
					evaluateClip( clip, t, poseRegs_[op.dstReg], ( op.flags & 4u ) != 0u );
					break;
				}
				case AnimOpCode::Blend1D: {
					const float w = std::clamp( readParam( op.paramA, op.constA ), 0.0f, 1.0f );
					blendPoses( poseRegs_[op.srcRegA], poseRegs_[op.srcRegB], w, poseRegs_[op.dstReg] );
					break;
				}
				case AnimOpCode::BlendSpace2D: {
					const float px = readParam( op.paramA, 0.0f );
					const float py = readParam( op.paramB, 0.0f );
					evaluateBlendSpaceInto( uint32_t( op.auxIndex ), px, py, timeOffsetSec, op.dstReg, scratchA,
											scratchB, recordSync );
					break;
				}
				case AnimOpCode::AimOffset: {
					if ( op.dstReg != op.srcRegA )
						copyPoseBuffer( poseRegs_[op.srcRegA], poseRegs_[op.dstReg] );
					const auto& ao = graph_->aimOffsets[size_t( op.auxIndex )];
					const float yaw = readParam( op.paramA, 0.0f );
					const float pitch = readParam( op.paramB, 0.0f );
					evaluateBlendSpaceInto( ao.blendSpaceIndex, yaw, pitch, 0.0f, scratchC, scratchA, scratchB,
											false );
					if ( ao.refClipIndex < clips_.size() && clips_[ao.refClipIndex] ) {
						evaluateClip( *clips_[ao.refClipIndex], ao.refTimeSec, poseRegs_[scratchB], false );
					} else {
						poseRegs_[scratchB].setBindPose( *skeleton_ );
					}
					const auto mask = graph_->maskWeights( ao.maskIndex );
					if ( ao.meshSpace ) {
						graph_detail::applyMeshSpaceAdditive( *skeleton_, poseRegs_[op.dstReg],
															  poseRegs_[scratchC], poseRegs_[scratchB],
															  op.constA, mask, meshAddScratch_ );
					} else {
						applyAdditivePose( poseRegs_[op.dstReg], poseRegs_[scratchC], poseRegs_[scratchB],
										   op.constA, mask );
					}
					break;
				}
				case AnimOpCode::LayeredBlendMasked: {
					const float w = std::clamp( readParam( op.paramA, op.constA ), 0.0f, 1.0f );
					const auto mask = graph_->maskWeights( op.auxIndex );
					blendPosesMasked( poseRegs_[op.srcRegA], poseRegs_[op.srcRegB], mask, w,
									  poseRegs_[op.dstReg] );
					break;
				}
				case AnimOpCode::AdditiveLocal: {
					if ( op.dstReg != op.srcRegA )
						copyPoseBuffer( poseRegs_[op.srcRegA], poseRegs_[op.dstReg] );
					const float w = std::clamp( readParam( op.paramA, op.constA ), 0.0f, 1.0f );
					const auto mask = graph_->maskWeights( op.auxIndex );
					applyAdditivePose( poseRegs_[op.dstReg], poseRegs_[op.srcRegB], poseRegs_[op.refReg], w,
									   mask );
					break;
				}
				case AnimOpCode::AdditiveMeshSpace: {
					if ( op.dstReg != op.srcRegA )
						copyPoseBuffer( poseRegs_[op.srcRegA], poseRegs_[op.dstReg] );
					const float w = std::clamp( readParam( op.paramA, op.constA ), 0.0f, 1.0f );
					const auto mask = graph_->maskWeights( op.auxIndex );
					graph_detail::applyMeshSpaceAdditive( *skeleton_, poseRegs_[op.dstReg],
														  poseRegs_[op.srcRegB], poseRegs_[op.refReg], w, mask,
														  meshAddScratch_ );
					break;
				}
				case AnimOpCode::CopyPose: {
					if ( op.dstReg != op.srcRegA )
						copyPoseBuffer( poseRegs_[op.srcRegA], poseRegs_[op.dstReg] );
					break;
				}
			}
		}
	}

	bool checkCondition( const CompiledHsmTransition& tr, float normStateTime ) const noexcept {
		const float val = readParam( tr.paramIndex, 0.0f );
		switch ( tr.condOp ) {
			case TransitionCondOp::Always:
				return true;
			case TransitionCondOp::ParamGreater:
				return val > tr.threshold;
			case TransitionCondOp::ParamLess:
				return val < tr.threshold;
			case TransitionCondOp::ParamGreaterEq:
				return val >= tr.threshold;
			case TransitionCondOp::ParamLessEq:
				return val <= tr.threshold;
			case TransitionCondOp::ParamEqual:
				return std::fabs( val - tr.threshold ) <= 1e-4f;
			case TransitionCondOp::Trigger:
				return tr.paramIndex >= 0 && size_t( tr.paramIndex ) < triggers_.size() &&
					   triggers_[size_t( tr.paramIndex )] != 0u;
			case TransitionCondOp::NormalizedTimeGreaterEq:
				return normStateTime >= tr.threshold;
		}
		return false;
	}

	void advanceClocksAndSyncGroups( uint32_t opOffset, uint32_t opCount, float dtSec ) noexcept {
		std::fill( syncFreqNum_.begin(), syncFreqNum_.end(), 0.0f );
		std::fill( syncWeightDen_.begin(), syncWeightDen_.end(), 0.0f );
		std::fill( syncLeaderWeight_.begin(), syncLeaderWeight_.end(), -1.0f );
		std::fill( syncLeaderFreq_.begin(), syncLeaderFreq_.end(), 0.0f );

		for ( uint32_t i = 0u; i < opCount; ++i ) {
			const AnimOp& op = graph_->ops[size_t( opOffset ) + i];
			if ( op.opcode == AnimOpCode::SampleClip ) {
				const float rate = readParam( op.paramB, op.constB );
				if ( op.syncGroup >= 0 && op.auxIndex >= 0 && size_t( op.auxIndex ) < clips_.size() &&
					 clips_[size_t( op.auxIndex )] ) {
					accumulateSyncContribution( op.syncGroup, 1.0f, clips_[size_t( op.auxIndex )]->durationSec,
												rate );
				} else if ( op.timeSlot < timeSlots_.size() ) {
					timeSlots_[op.timeSlot] += dtSec * rate;
				}
			} else if ( op.opcode == AnimOpCode::BlendSpace2D ) {
				const auto& bs = graph_->blendSpaces[size_t( op.auxIndex )];
				if ( bs.syncGroup >= 0 ) {
					const float px = readParam( op.paramA, 0.0f );
					const float py = readParam( op.paramB, 0.0f );
					const auto q = graph_->queryBlendSpace( uint32_t( op.auxIndex ), px, py );
					for ( uint32_t k = 0u; k < q.activeCount; ++k ) {
						const auto& sm = graph_->blendSpaceSamples[bs.sampleOffset + q.sampleIndices[k]];
						if ( sm.clipIndex < clips_.size() && clips_[sm.clipIndex] ) {
							accumulateSyncContribution( bs.syncGroup, q.weights[k],
														clips_[sm.clipIndex]->durationSec, sm.playbackRate );
						}
					}
				}
			}
		}

		for ( size_t g = 0u; g < syncPhases_.size(); ++g ) {
			float freq = 0.0f;
			if ( graph_->syncGroups[g].policy == SyncGroupPolicy::HighestWeightLeader &&
				 syncLeaderWeight_[g] > 0.0f ) {
				freq = syncLeaderFreq_[g];
			} else if ( syncWeightDen_[g] > 1e-6f ) {
				freq = syncFreqNum_[g] / syncWeightDen_[g];
			}
			syncPhases_[g] = graph_detail::wrapUnitPhase( syncPhases_[g] + dtSec * freq );
		}
	}

	void evaluateHsmTransitions( float dtSec ) noexcept {
		if ( !graph_ || graph_->states.empty() || activeState_ == kInvalidAnimIndex )
			return;
		const float dur = graph_->states[size_t( activeState_ )].nominalDurationSec;
		const float normT = ( dur > 1e-4f ) ? ( stateTimeSec_ / dur ) : 0.0f;

		int32_t checkSt = activeState_;
		const CompiledHsmTransition* chosen = nullptr;
		for ( size_t hops = 0u; checkSt != kInvalidAnimIndex && hops <= graph_->states.size(); ++hops ) {
			const auto& st = graph_->states[size_t( checkSt )];
			for ( uint32_t t = 0u; t < st.transitionCount; ++t ) {
				const auto& tr = graph_->transitions[size_t( st.transitionOffset ) + t];
				if ( checkCondition( tr, normT ) ) {
					chosen = &tr;
					break;
				}
			}
			if ( chosen )
				break;
			checkSt = st.parentState;
		}
		if ( !chosen )
			return;

		const int32_t nextLeaf = resolveLeafState( chosen->toState );
		if ( nextLeaf == kInvalidAnimIndex || nextLeaf == activeState_ )
			return;

		if ( chosen->condOp == TransitionCondOp::Trigger && chosen->paramIndex >= 0 &&
			 size_t( chosen->paramIndex ) < triggers_.size() ) {
			triggers_[size_t( chosen->paramIndex )] = 0u;
		}

		const auto& nextSt = graph_->states[size_t( nextLeaf )];
		activeState_ = nextLeaf;
		stateTimeSec_ = 0.0f;
		std::fill( timeSlots_.begin(), timeSlots_.end(), 0.0f );
		++transitionCount_;

		if ( hasPrevPose_ && chosen->durationSec > 1e-4f ) {
			const float probeDt = std::max( dtSec, 1.0f / 120.0f );
			executeTape( nextSt.opOffset, nextSt.opCount, 0.0f, false );
			copyPoseBuffer( poseRegs_[nextSt.outputReg], transDstCurr_ );
			executeTape( nextSt.opOffset, nextSt.opCount, probeDt, false );
			copyPoseBuffer( poseRegs_[nextSt.outputReg], transDstNext_ );
			// prevPose_ and currPoseCache_ record post-inertialized output poses from evaluate();
			// pass srcAlreadyInertialized=true so chained SpringDamper transitions compute exact
			// residual deltas without double-counting the live offset & velocity.
			inertializer_.beginTransition( prevPose_, currPoseCache_, std::max( lastDtSec_, 1.0f / 120.0f ),
										   transDstCurr_, transDstNext_, probeDt, chosen->durationSec,
										   chosen->inertialMode, /*srcAlreadyInertialized=*/true );
		} else {
			inertializer_.reset();
			hasPrevPose_ = false;
		}
	}

public:
	fx::Result<fx::Unit, AnimGraphError> bind( const CompiledAnimGraph* graph, const SkeletonData* skeleton,
											   std::span<const AnimationClipData* const> clips ) {
		if ( !graph || !skeleton || !skeleton->validate() )
			return fx::Result<fx::Unit, AnimGraphError>::failure( AnimGraphError::InvalidSkeleton );
		graph_ = graph;
		skeleton_ = skeleton;
		clips_ = clips;

		const uint32_t bones = skeleton->boneCount();
		const uint32_t regCount = std::max<uint32_t>( graph->requiredPoseRegisters, 4u );
		poseRegs_.resize( regCount );
		for ( auto& p : poseRegs_ ) {
			p.resize( bones );
			p.setBindPose( *skeleton );
		}
		meshAddScratch_.assign( size_t( bones ) * 4u, Quat::identity() );
		prevPose_.resize( bones );
		currPoseCache_.resize( bones );
		transDstCurr_.resize( bones );
		transDstNext_.resize( bones );
		prevPose_.setBindPose( *skeleton );
		currPoseCache_.setBindPose( *skeleton );
		inertializer_.reserve( bones );
		inertializer_.reset();

		params_ = graph->defaultParams;
		triggers_.assign( graph->parameterCount, 0u );
		timeSlots_.assign( graph->timeSlotCount, 0.0f );
		syncPhases_.assign( graph->syncGroups.size(), 0.0f );
		syncFreqNum_.assign( graph->syncGroups.size(), 0.0f );
		syncWeightDen_.assign( graph->syncGroups.size(), 0.0f );
		syncLeaderWeight_.assign( graph->syncGroups.size(), -1.0f );
		syncLeaderFreq_.assign( graph->syncGroups.size(), 0.0f );
		lastSampledSyncPhase_.assign( graph->blendSpaceSamples.size(), 0.0f );

		activeState_ = ( graph->rootState != kInvalidAnimIndex ) ? resolveLeafState( graph->rootState )
																 : kInvalidAnimIndex;
		stateTimeSec_ = 0.0f;
		lastDtSec_ = 1.0f / 60.0f;
		hasPrevPose_ = false;
		transitionCount_ = 0u;
		return fx::Result<fx::Unit, AnimGraphError>::success( fx::Unit{} );
	}

	void setParam( int32_t paramIdx, float value ) noexcept {
		if ( paramIdx >= 0 && size_t( paramIdx ) < params_.size() )
			params_[size_t( paramIdx )] = value;
	}

	void fireTrigger( int32_t paramIdx ) noexcept {
		if ( paramIdx >= 0 && size_t( paramIdx ) < triggers_.size() )
			triggers_[size_t( paramIdx )] = 1u;
	}

	void setSyncGroupPhase( int32_t groupIdx, float phase01 ) noexcept {
		if ( groupIdx >= 0 && size_t( groupIdx ) < syncPhases_.size() )
			syncPhases_[size_t( groupIdx )] = graph_detail::wrapUnitPhase( phase01 );
	}

	float syncGroupPhase( int32_t groupIdx ) const noexcept {
		return ( groupIdx >= 0 && size_t( groupIdx ) < syncPhases_.size() ) ? syncPhases_[size_t( groupIdx )]
																			: 0.0f;
	}

	float lastBlendSpaceSamplePhase( uint32_t globalSampleIdx ) const noexcept {
		return ( globalSampleIdx < lastSampledSyncPhase_.size() ) ? lastSampledSyncPhase_[globalSampleIdx]
																  : 0.0f;
	}

	int32_t activeState() const noexcept { return activeState_; }
	bool isInertializing() const noexcept { return inertializer_.isActive(); }
	uint32_t transitionCount() const noexcept { return transitionCount_; }

	void evaluate( float dtSec, PoseBuffer& outPose, bool computeFK = true ) noexcept {
		if ( !graph_ || !skeleton_ || outPose.boneCount < skeleton_->boneCount() )
			return;
		const float dt = std::max( 0.0f, dtSec );

		if ( !graph_->states.empty() ) {
			evaluateHsmTransitions( dt );
		}

		uint32_t opOff = graph_->rootOpOffset;
		uint32_t opCnt = graph_->rootOpCount;
		uint16_t outReg = graph_->rootOutputReg;
		if ( activeState_ != kInvalidAnimIndex && size_t( activeState_ ) < graph_->states.size() ) {
			const auto& st = graph_->states[size_t( activeState_ )];
			opOff = st.opOffset;
			opCnt = st.opCount;
			outReg = st.outputReg;
		}

		stateTimeSec_ += dt;
		advanceClocksAndSyncGroups( opOff, opCnt, dt );
		executeTape( opOff, opCnt, 0.0f, true );

		copyPoseBuffer( poseRegs_[outReg], outPose );
		if ( inertializer_.isActive() ) {
			inertializer_.apply( outPose, dt );
		}

		// Record post-inertialized output poses so chained transitions (CubicHermite or SpringDamper)
		// measure exact C1 position & velocity continuity via srcAlreadyInertialized=true.
		if ( hasPrevPose_ )
			copyPoseBuffer( currPoseCache_, prevPose_ );
		else
			copyPoseBuffer( outPose, prevPose_ );
		copyPoseBuffer( outPose, currPoseCache_ );
		hasPrevPose_ = true;
		lastDtSec_ = ( dt > 1e-6f ) ? dt : lastDtSec_;

		if ( computeFK )
			computeModelSpaceFK( *skeleton_, outPose );
	}

	size_t instanceMemoryBytes() const noexcept {
		size_t bytes = sizeof( AnimGraphInstance ) + meshAddScratch_.size() * sizeof( Quat );
		for ( const auto& p : poseRegs_ )
			bytes += size_t( p.paddedCount ) * 20u * sizeof( float );
		bytes += size_t( prevPose_.paddedCount ) * 20u * sizeof( float ) * 4u;
		bytes += params_.size() * sizeof( float ) + timeSlots_.size() * sizeof( float ) +
				 syncPhases_.size() * 5u * sizeof( float );
		return bytes;
	}
};

} // namespace engine::animation::frontier
