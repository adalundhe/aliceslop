#pragma once

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

#if defined( __ARM_NEON ) || defined( __aarch64__ )
#include <arm_neon.h>
#endif

namespace engine::rigging {

using engine::animation::PoseBuffer;
using engine::animation::Quat;
using engine::animation::SkeletonData;
using engine::animation::Transform;
using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// OrraMetal Full-Body Multi-Limb Anatomical IK Solver
//
// Hybrid FABRIK + Damped-Least-Squares (Levenberg-Marquardt) Jacobian solver:
//   - Distinguishes anatomical joint kinematics:
//       * Free          (3-DOF root/pelvis)
//       * BallAndSocket (elliptical swing-twist cone limits)
//       * Hinge         (exact 1-DOF knee/elbow/finger projection)
//       * Pivot         (1-DOF axial pronation/supination twist distribution)
//       * Coupled       (scapulohumeral clavicle-scapula-humerus rhythm)
//       * Fixed         (0-DOF rigid attachment)
//   - Simultaneous multi-effector solving: both feet, both hands (2-handed
//     weapons/ladders/vaults), pelvis height, head/gaze aim-at, and
//     center-of-mass balance projection onto the 2D support polygon.
//   - Strictly ZERO heap allocations inside solve() and solveBatchParallel()
//     after workspace.prepare().
//   - 18-core deterministic batch solving via engine::core::allCoreTeam().
// ============================================================================

inline constexpr float kRigPi = 3.14159265358979323846f;

enum class IkError : uint8_t {
	None = 0,
	InvalidSkeleton = 1,
	WorkspaceTooSmall = 2,
	InvalidBoneIndex = 3,
	NonFiniteTarget = 4,
};

struct FullBodyIKConfig {
	uint32_t maxIterations = 16u;
	uint32_t maxEffectors = 32u;
	uint32_t maxTaskRows = 128u;
	uint32_t maxActiveDofs = 512u;
	uint32_t maxChainLength = 64u;
	uint32_t maxSupportVertices = 32u;
	float positionToleranceCm = 0.05f;
	float rotationToleranceRad = 0.005f;
	float dlsDampingLambda = 0.12f;
	float maxStepAngleRad = 0.45f;
	uint32_t fabrikWarmstartIterations = 4u;
	float comBalanceGain = 0.65f;
	float comMaxShiftCm = 18.0f;
	float pelvisHeightStiffness = 0.85f;
	float gazeStiffness = 0.75f;
	bool enableShoulderCoupling = true;
	bool enableTwistDistribution = true;

	[[nodiscard]] static engine::core::ConfigResult<FullBodyIKConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		FullBodyIKConfig cfg{};
		cfg.maxIterations = r.requireUint( "max_iterations", 1u, 4096u );
		cfg.maxEffectors = r.requireUint( "max_effectors", 1u, 1024u );
		cfg.maxTaskRows = r.requireUint( "max_task_rows", 3u, 4096u );
		cfg.maxActiveDofs = r.requireUint( "max_active_dofs", 1u, 16384u );
		cfg.maxChainLength = r.requireUint( "max_chain_length", 2u, 4096u );
		cfg.maxSupportVertices = r.requireUint( "max_support_vertices", 3u, 1024u );
		cfg.positionToleranceCm = r.requireFloat( "position_tolerance_cm", 1e-6f, 1000.f );
		cfg.rotationToleranceRad = r.requireFloat( "rotation_tolerance_rad", 1e-6f, kRigPi );
		cfg.dlsDampingLambda = r.requireFloat( "dls_damping_lambda", 1e-6f, 1000.f );
		cfg.maxStepAngleRad = r.requireFloat( "max_step_angle_rad", 0.001f, kRigPi );
		cfg.fabrikWarmstartIterations = r.requireUint( "fabrik_warmstart_iterations", 0u, 512u );
		cfg.comBalanceGain = r.requireFloat( "com_balance_gain", 0.f, 1.f );
		cfg.comMaxShiftCm = r.requireFloat( "com_max_shift_cm", 0.f, 10000.f );
		cfg.pelvisHeightStiffness = r.requireFloat( "pelvis_height_stiffness", 0.f, 1.f );
		cfg.gazeStiffness = r.requireFloat( "gaze_stiffness", 0.f, 1.f );
		cfg.enableShoulderCoupling = r.requireBool( "enable_shoulder_coupling" );
		cfg.enableTwistDistribution = r.requireBool( "enable_twist_distribution" );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<FullBodyIKConfig>( std::move( st ).error() );
		return engine::core::configOk<FullBodyIKConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FullBodyIKConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FullBodyIKConfig>( "Rigging/FullBodyIK" );
	}
};

enum class JointKind : uint8_t {
	Free = 0,		   // Unconstrained 3-DOF (root/pelvis)
	BallAndSocket = 1, // Elliptical swing-twist cone (hip, shoulder, spine, neck)
	Hinge = 2,		   // Exact 1-DOF hinge (knee, elbow, interphalangeal)
	Pivot = 3,		   // Exact 1-DOF axial twist (forearm pronation/supination, upper-arm roll)
	Coupled = 4,	   // Scapulohumeral / clavicle-scapula coupled rhythm
	Fixed = 5,		   // 0-DOF locked joint
};

struct JointConstraint {
	uint32_t boneIndex = 0u;
	JointKind kind = JointKind::BallAndSocket;

	// Local anatomical frame: primaryAxis = twist or hinge axis; secondaryAxis = swing Y reference.
	V3 primaryAxis{ 0.f, 0.f, 1.f };
	V3 secondaryAxis{ 0.f, 1.f, 0.f };

	// Elliptical swing-twist limits (radians) for BallAndSocket / Coupled.
	float swingLimitYRad = 1.2f;
	float swingLimitZRad = 1.2f;
	float twistMinRad = -0.8f;
	float twistMaxRad = 0.8f;

	// 1-DOF limits (radians) for Hinge / Pivot.
	float hingeMinRad = 0.0f;
	float hingeMaxRad = 2.45f;

	// DLS compliance weight (higher stiffness = moves less under equal effector error).
	float stiffness = 1.0f;

	// Segment mass (kg) for exact Center-of-Mass calculation.
	float boneMassKg = 1.5f;

	// Coupling parameters (JointKind::Coupled, e.g., clavicle driven by upper arm elevation).
	int32_t coupledDriverBone = -1;
	float couplingRatio = 0.33f;
	float couplingThresholdRad = 0.52f; // ~30 deg scapulohumeral engagement threshold

	// Pivot twist distribution (JointKind::Pivot, e.g., forearm twist driven by wrist pronation).
	int32_t twistSourceBone = -1;
	float twistDistributionRatio = 0.5f;
};

enum class EffectorKind : uint8_t {
	Position = 0,
	PositionAndRotation = 1,
	LookAt = 2,
	PelvisHeight = 3,
};

struct IkEffector {
	EffectorKind kind = EffectorKind::Position;
	uint32_t boneIndex = 0u;
	int32_t chainRootBone = -1; // -1 = full body up to root; >=0 limits influence to ancestor chain
	V3 targetPos{};
	Quat targetRot = Quat::identity();
	V3 lookAxisLocal{ 1.f, 0.f, 0.f }; // Forward/gaze axis in bone-local frame for LookAt
	V3 poleTargetPos{};
	bool usePoleTarget = false;
	float posWeight = 1.0f;
	float rotWeight = 0.5f;
	bool active = true;
};

// 2D ground-plane (XY) convex support polygon for CoM balance projection (pre-reservable dynamic storage).
struct SupportPolygon {
	std::vector<V2> vertices{};
	std::vector<V2> hullScratch{};
	uint32_t count = 0u;
	uint32_t maxVertices = 32u; // 0 = unlimited; base default matches FullBodyIKConfig::maxSupportVertices
	float marginCm = 1.5f;		// Safety inset inside polygon edges

	void reserve( uint32_t capacity ) {
		maxVertices = capacity;
		if ( capacity > 0u ) {
			if ( vertices.size() < capacity )
				vertices.resize( capacity );
			if ( hullScratch.size() < size_t( capacity ) * 2u )
				hullScratch.resize( size_t( capacity ) * 2u );
		}
	}

	void configure( const FullBodyIKConfig& cfg ) { reserve( cfg.maxSupportVertices ); }

	void clear() noexcept { count = 0u; }

	void addVertex( V2 p ) {
		if ( maxVertices > 0u && count >= maxVertices )
			return;
		if ( count < vertices.size() ) {
			vertices[count++] = p;
		} else {
			vertices.push_back( p );
			++count;
		}
	}

	// Build a convex hull in CCW order from the current vertices (O(n log n), 0 allocs once reserved).
	void buildConvexHull() {
		if ( count <= 2u )
			return;
		// Lexicographic sort by (x, y)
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
		if ( hullScratch.size() < size_t( count ) * 2u )
			hullScratch.resize( size_t( count ) * 2u );
		uint32_t k = 0u;
		for ( uint32_t i = 0u; i < count; ++i ) {
			while ( k >= 2u && cross2( hullScratch[k - 2u], hullScratch[k - 1u], vertices[i] ) <= 0.f )
				--k;
			hullScratch[k++] = vertices[i];
		}
		const uint32_t lower = k + 1u;
		for ( uint32_t i = count; i-- > 0u; ) {
			while ( k >= lower && cross2( hullScratch[k - 2u], hullScratch[k - 1u], vertices[i] ) <= 0.f )
				--k;
			hullScratch[k++] = vertices[i];
		}
		const uint32_t hullCount = ( k > 1u ) ? ( k - 1u ) : k;
		const uint32_t cappedCount = ( maxVertices > 0u ) ? std::min( hullCount, maxVertices ) : hullCount;
		for ( uint32_t i = 0u; i < cappedCount; ++i )
			vertices[i] = hullScratch[i];
		count = cappedCount;
	}

	// Returns true if point p lies inside the CCW convex polygon; writes closest boundary point otherwise.
	bool containsOrProject( V2 p, V2& outClosest ) const noexcept {
		if ( count == 0u ) {
			outClosest = p;
			return true;
		}
		if ( count == 1u ) {
			outClosest = vertices[0];
			return simd_length_squared( p - vertices[0] ) <= 1e-6f;
		}
		if ( count == 2u ) {
			const V2 ab = vertices[1] - vertices[0];
			const float lenSq = simd_length_squared( ab );
			const float t =
				( lenSq > 1e-8f ) ? std::clamp( simd_dot( p - vertices[0], ab ) / lenSq, 0.f, 1.f ) : 0.f;
			outClosest = vertices[0] + ab * t;
			return simd_length_squared( p - outClosest ) <= 1e-6f;
		}

		// Compute centroid for inward safety margin inset
		V2 centroid{ 0.f, 0.f };
		for ( uint32_t i = 0u; i < count; ++i )
			centroid += vertices[i];
		centroid *= ( 1.f / float( count ) );

		bool inside = true;
		float bestDistSq = std::numeric_limits<float>::max();
		V2 bestPt = centroid;

		for ( uint32_t i = 0u; i < count; ++i ) {
			const V2 a = vertices[i];
			const V2 b = vertices[( i + 1u ) % count];
			const V2 edge = b - a;
			// Outward normal for CCW polygon is (edge.y, -edge.x)
			const float side = edge.x * ( p.y - a.y ) - edge.y * ( p.x - a.x );
			if ( side < 0.f )
				inside = false;
			const float lenSq = simd_length_squared( edge );
			const float t = ( lenSq > 1e-8f ) ? std::clamp( simd_dot( p - a, edge ) / lenSq, 0.f, 1.f ) : 0.f;
			const V2 q = a + edge * t;
			const float dSq = simd_length_squared( p - q );
			if ( dSq < bestDistSq ) {
				bestDistSq = dSq;
				bestPt = q;
			}
		}

		if ( inside ) {
			outClosest = p;
			return true;
		}
		// Gently pull projected point inward by marginCm toward polygon centroid
		const V2 toCenter = centroid - bestPt;
		const float distCenter = simd_length( toCenter );
		if ( distCenter > 1e-4f && marginCm > 0.f ) {
			const float inset = std::min( marginCm, distCenter * 0.5f );
			outClosest = bestPt + toCenter * ( inset / distCenter );
		} else {
			outClosest = bestPt;
		}
		return false;
	}
};

// ============================================================================
// Anatomical Joint Math (Swing-Twist Decomposition & Exact Limit Projection)
// ============================================================================
namespace ik_math {

inline V3 safeNormalize( V3 v, V3 fallback = V3{ 0.f, 0.f, 1.f } ) noexcept {
	const float l2 = simd_length_squared( v );
	if ( !( l2 > 1e-12f && std::isfinite( l2 ) ) )
		return fallback;
	return v * ( 1.f / std::sqrt( l2 ) );
}

inline bool isFinite3( V3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

inline bool isFiniteQuat( Quat q ) noexcept {
	return std::isfinite( q.x ) && std::isfinite( q.y ) && std::isfinite( q.z ) && std::isfinite( q.w );
}

// Orthonormal frame (twistAxis, swingY, swingZ) from primary + secondary hints.
inline void makeJointFrame( V3 primaryHint, V3 secondaryHint, V3& outPrimary, V3& outY, V3& outZ ) noexcept {
	outPrimary = safeNormalize( primaryHint, V3{ 0.f, 0.f, 1.f } );
	V3 proj = secondaryHint - outPrimary * simd_dot( secondaryHint, outPrimary );
	if ( simd_length_squared( proj ) < 1e-6f ) {
		const V3 ref = ( std::fabs( outPrimary.y ) < 0.9f ) ? V3{ 0.f, 1.f, 0.f } : V3{ 1.f, 0.f, 0.f };
		proj = ref - outPrimary * simd_dot( ref, outPrimary );
	}
	outY = safeNormalize( proj, V3{ 0.f, 1.f, 0.f } );
	outZ = safeNormalize( simd_cross( outPrimary, outY ), V3{ 1.f, 0.f, 0.f } );
}

// Exact swing-twist decomposition: q = qSwing * qTwist where qTwist rotates purely around unit `twistAxis`.
inline void decomposeSwingTwist( Quat q, V3 twistAxis, Quat& outSwing, Quat& outTwist,
								 float& outTwistAngleRad ) noexcept {
	using namespace engine::animation;
	q = quatNormalize( q );
	if ( q.w < 0.f ) {
		q.x = -q.x;
		q.y = -q.y;
		q.z = -q.z;
		q.w = -q.w;
	}
	const V3 axis = safeNormalize( twistAxis, V3{ 0.f, 0.f, 1.f } );
	const V3 v{ q.x, q.y, q.z };
	const float proj = simd_dot( v, axis );
	const V3 p = axis * proj;
	const float tNormSq = simd_length_squared( p ) + q.w * q.w;
	if ( tNormSq < 1e-12f ) {
		outTwist = Quat::identity();
		outTwistAngleRad = 0.f;
		outSwing = q;
		return;
	}
	const float inv = 1.f / std::sqrt( tNormSq );
	outTwist = Quat{ p.x * inv, p.y * inv, p.z * inv, q.w * inv };
	outTwistAngleRad = 2.f * std::atan2( proj * inv, outTwist.w );
	outSwing = quatNormalize( quatMul( q, quatConj( outTwist ) ) );
}

// Clamp a bone's local rotation against its anatomical JointConstraint relative to bindRot.
// Returns the pre-clamp normalized violation ratio (0 = center, 1 = limit edge, >1 = clamped excess).
inline float enforceJointConstraint( Quat bindRot, Quat& inOutLocalRot, const JointConstraint& c ) noexcept {
	using namespace engine::animation;
	const Quat qBind = quatNormalize( bindRot );
	const Quat qLocal = quatNormalize( inOutLocalRot );
	if ( c.kind == JointKind::Free )
		return 0.f;
	if ( c.kind == JointKind::Fixed ) {
		const float viol = quatAngleBetween( qBind, qLocal ) / 0.05f;
		inOutLocalRot = qBind;
		return viol;
	}

	const Quat qDelta = quatNormalize( quatMul( quatConj( qBind ), qLocal ) );
	V3 axisX{}, axisY{}, axisZ{};
	makeJointFrame( c.primaryAxis, c.secondaryAxis, axisX, axisY, axisZ );

	if ( c.kind == JointKind::Hinge || c.kind == JointKind::Pivot ) {
		// Exact 1-DOF projection: discard ALL off-axis rotation and clamp pure axial angle.
		Quat swing{}, twist{};
		float angle = 0.f;
		decomposeSwingTwist( qDelta, axisX, swing, twist, angle );
		const float lo = ( c.kind == JointKind::Hinge ) ? c.hingeMinRad : c.twistMinRad;
		const float hi = ( c.kind == JointKind::Hinge ) ? c.hingeMaxRad : c.twistMaxRad;
		const float clamped = std::clamp( angle, lo, hi );
		const float halfSpan = std::max( 0.5f * ( hi - lo ), 1e-4f );
		const float mid = 0.5f * ( lo + hi );
		const float swingLeak = quatAngleBetween( Quat::identity(), swing );
		const float ratio = std::max( std::fabs( angle - mid ) / halfSpan, swingLeak / 0.15f );
		inOutLocalRot = quatNormalize( quatMul( qBind, quatFromAxisAngle( axisX, clamped ) ) );
		return ratio;
	}

	// BallAndSocket or Coupled: elliptical swing cone + bounded twist.
	Quat qSwing{}, qTwist{};
	float twistAngle = 0.f;
	decomposeSwingTwist( qDelta, axisX, qSwing, qTwist, twistAngle );

	const float clampedTwist = std::clamp( twistAngle, c.twistMinRad, c.twistMaxRad );
	const float twistSpan = std::max( 0.5f * ( c.twistMaxRad - c.twistMinRad ), 1e-4f );
	const float twistMid = 0.5f * ( c.twistMinRad + c.twistMaxRad );
	const float twistRatio = std::fabs( twistAngle - twistMid ) / twistSpan;

	const V3 swingRotVec = quatToRotVec( qSwing );
	float sy = simd_dot( swingRotVec, axisY );
	float sz = simd_dot( swingRotVec, axisZ );
	const float limY = std::max( c.swingLimitYRad, 1e-4f );
	const float limZ = std::max( c.swingLimitZRad, 1e-4f );
	const float ellipse = std::sqrt( ( sy / limY ) * ( sy / limY ) + ( sz / limZ ) * ( sz / limZ ) );
	if ( ellipse > 1.f ) {
		const float invE = 1.f / ellipse;
		sy *= invE;
		sz *= invE;
	}
	const Quat clampedSwing = rotVecToQuat( axisY * sy + axisZ * sz );
	const Quat clampedTwistQ = quatFromAxisAngle( axisX, clampedTwist );
	inOutLocalRot = quatNormalize( quatMul( qBind, quatMul( clampedSwing, clampedTwistQ ) ) );
	return std::max( ellipse, twistRatio );
}

// Compute quaternion rotation aligning unit direction `fromDir` to unit direction `toDir`.
inline Quat quatFromTo( V3 fromDir, V3 toDir ) noexcept {
	using namespace engine::animation;
	const V3 a = safeNormalize( fromDir, V3{ 1.f, 0.f, 0.f } );
	const V3 b = safeNormalize( toDir, V3{ 1.f, 0.f, 0.f } );
	const float d = std::clamp( simd_dot( a, b ), -1.f, 1.f );
	if ( d > 0.99999f )
		return Quat::identity();
	if ( d < -0.99999f ) {
		const V3 orthoRef = ( std::fabs( a.x ) < 0.9f ) ? V3{ 1.f, 0.f, 0.f } : V3{ 0.f, 1.f, 0.f };
		return quatFromAxisAngle( safeNormalize( simd_cross( a, orthoRef ) ), kRigPi );
	}
	const V3 axis = simd_cross( a, b );
	return quatNormalize( Quat{ axis.x, axis.y, axis.z, 1.f + d } );
}

// Solve symmetric positive-definite linear system A * x = b (dim x dim) in double precision via Cholesky.
inline bool solveCholesky( const double* A, const double* b, double* x, double* L, uint32_t dim ) noexcept {
	for ( uint32_t i = 0u; i < dim; ++i ) {
		for ( uint32_t j = 0u; j <= i; ++j ) {
			double sum = A[i * dim + j];
			for ( uint32_t k = 0u; k < j; ++k )
				sum -= L[i * dim + k] * L[j * dim + k];
			if ( i == j ) {
				if ( !( sum > 1e-12 && std::isfinite( sum ) ) )
					return false;
				L[i * dim + j] = std::sqrt( sum );
			} else {
				L[i * dim + j] = sum / L[j * dim + j];
			}
		}
		for ( uint32_t j = i + 1u; j < dim; ++j )
			L[i * dim + j] = 0.0;
	}
	// Forward substitution L * y = b
	for ( uint32_t i = 0u; i < dim; ++i ) {
		double sum = b[i];
		for ( uint32_t k = 0u; k < i; ++k )
			sum -= L[i * dim + k] * x[k];
		x[i] = sum / L[i * dim + i];
	}
	// Back substitution L^T * x = y
	for ( uint32_t i = dim; i-- > 0u; ) {
		double sum = x[i];
		for ( uint32_t k = i + 1u; k < dim; ++k )
			sum -= L[k * dim + i] * x[k];
		x[i] = sum / L[i * dim + i];
	}
	return true;
}

} // namespace ik_math

// ============================================================================
// Pre-Allocated Zero-Allocation Solver Workspace & Request/Result Structs
// ============================================================================

struct FullBodyIKRequest {
	std::vector<IkEffector> effectors{};
	uint32_t effectorCount = 0u;
	uint32_t maxEffectors = 32u; // 0 = unlimited; base default matches FullBodyIKConfig::maxEffectors

	uint32_t pelvisBoneIndex = 0u;
	bool enablePelvisHeightAdjust = false;
	float desiredPelvisHeightCm = 0.f;

	bool enableComBalance = false;
	SupportPolygon supportPolygon{};

	void reserve( uint32_t capacity ) {
		maxEffectors = capacity;
		if ( capacity > 0u && effectors.size() < capacity )
			effectors.resize( capacity );
	}

	void configure( const FullBodyIKConfig& cfg ) {
		reserve( cfg.maxEffectors );
		supportPolygon.configure( cfg );
	}

	void clearEffectors() noexcept { effectorCount = 0u; }

	bool addEffector( const IkEffector& eff ) {
		if ( maxEffectors > 0u && effectorCount >= maxEffectors )
			return false;
		if ( effectorCount < effectors.size() ) {
			effectors[effectorCount++] = eff;
		} else {
			effectors.push_back( eff );
			++effectorCount;
		}
		return true;
	}
};

struct FullBodyIKResult {
	uint32_t iterationsUsed = 0u;
	float maxPositionErrorCm = 0.f;
	float maxRotationErrorRad = 0.f;
	V3 centerOfMassCm{};
	V2 projectedComXY{};
	bool comInsideSupport = true;
	float maxJointViolationRatio = 0.f;
	bool converged = false;
};

struct FullBodyIKWorkspace {
	uint32_t boneCap = 0u;
	uint32_t effectorCap = 0u;
	uint32_t taskRowCap = 0u;
	uint32_t activeDofCap = 0u;
	uint32_t chainLenCap = 0u;

	std::vector<JointConstraint> constraints;
	std::vector<uint8_t> hasConstraint;
	std::vector<float> boneViolationRatio;
	std::vector<uint8_t> boneActiveMask;
	std::vector<int32_t> boneToDofCol; // -1 if inactive
	std::vector<uint32_t> dofBoneIndex;
	std::vector<uint8_t> ancestorMatrix; // [effectorIdx * boneCap + boneIdx]

	// Pre-allocated config-sized DLS matrices (float J + double Cholesky A -> 0 allocs in solve()!)
	std::vector<float> J;
	std::vector<float> invStiff;
	std::vector<double> errVec;
	std::vector<double> A;
	std::vector<double> cholL;
	std::vector<double> dualY;
	std::vector<float> dq;

	// Pre-allocated config-sized FABRIK scratch buffers
	std::vector<uint32_t> chainBones;
	std::vector<V3> chainPos;
	std::vector<float> chainLen;

	size_t memoryBytes() const noexcept {
		return sizeof( FullBodyIKWorkspace ) + constraints.capacity() * sizeof( JointConstraint ) +
			   hasConstraint.capacity() + boneViolationRatio.capacity() * sizeof( float ) +
			   boneActiveMask.capacity() + boneToDofCol.capacity() * sizeof( int32_t ) +
			   dofBoneIndex.capacity() * sizeof( uint32_t ) + ancestorMatrix.capacity() +
			   J.capacity() * sizeof( float ) + invStiff.capacity() * sizeof( float ) +
			   errVec.capacity() * sizeof( double ) + A.capacity() * sizeof( double ) +
			   cholL.capacity() * sizeof( double ) + dualY.capacity() * sizeof( double ) +
			   dq.capacity() * sizeof( float ) + chainBones.capacity() * sizeof( uint32_t ) +
			   chainPos.capacity() * sizeof( V3 ) + chainLen.capacity() * sizeof( float );
	}

	void prepare( const SkeletonData& skel, const FullBodyIKConfig& cfg = {} ) {
		const uint32_t n = skel.boneCount();
		boneCap = n;
		effectorCap = std::max<uint32_t>( 1u, cfg.maxEffectors );
		taskRowCap = std::max<uint32_t>( 3u, cfg.maxTaskRows );
		activeDofCap = ( n > 0u ) ? std::max<uint32_t>( 1u, std::min<uint32_t>( n, cfg.maxActiveDofs ) )
								  : std::max<uint32_t>( 1u, cfg.maxActiveDofs );
		chainLenCap = ( n > 0u ) ? std::max<uint32_t>( 2u, std::min<uint32_t>( n, cfg.maxChainLength ) )
								 : std::max<uint32_t>( 2u, cfg.maxChainLength );

		constraints.resize( n );
		hasConstraint.assign( n, 0u );
		boneViolationRatio.assign( n, 0.f );
		boneActiveMask.assign( n, 0u );
		boneToDofCol.assign( n, -1 );
		dofBoneIndex.assign( activeDofCap, 0u );
		ancestorMatrix.assign( size_t( effectorCap ) * size_t( n ), 0u );

		J.assign( size_t( taskRowCap ) * size_t( activeDofCap ) * 3u, 0.f );
		invStiff.assign( size_t( activeDofCap ) * 3u, 1.f );
		errVec.assign( taskRowCap, 0.0 );
		A.assign( size_t( taskRowCap ) * size_t( taskRowCap ), 0.0 );
		cholL.assign( size_t( taskRowCap ) * size_t( taskRowCap ), 0.0 );
		dualY.assign( taskRowCap, 0.0 );
		dq.assign( size_t( activeDofCap ) * 3u, 0.f );

		chainBones.assign( chainLenCap, 0u );
		chainPos.assign( chainLenCap, V3{} );
		chainLen.assign( chainLenCap, 0.f );

		for ( uint32_t i = 0u; i < n; ++i ) {
			constraints[i] = JointConstraint{};
			constraints[i].boneIndex = i;
			constraints[i].kind = ( i == 0u ) ? JointKind::Free : JointKind::BallAndSocket;
		}
	}

	void setConstraint( const JointConstraint& c ) noexcept {
		if ( c.boneIndex < boneCap ) {
			constraints[c.boneIndex] = c;
			hasConstraint[c.boneIndex] = 1u;
		}
	}

	std::span<const float> jointViolations() const noexcept { return boneViolationRatio; }
};

// ============================================================================
// Full-Body Anatomical IK Solver
// ============================================================================

class FullBodyIKSolver {
	FullBodyIKConfig cfg_{};

	static V3 modelDeltaToParentLocal( const SkeletonData& skel, const PoseBuffer& pose, uint32_t boneIdx,
									   V3 modelDelta ) noexcept {
		using namespace engine::animation;
		const int16_t p = skel.parentIndex[boneIdx];
		if ( p < 0 || uint32_t( p ) >= pose.boneCount )
			return modelDelta;
		const uint32_t pu = uint32_t( p );
		const Quat pRot = pose.modelRot( pu );
		const V3 pScale{ pose.modelScaleX[pu], pose.modelScaleY[pu], pose.modelScaleZ[pu] };
		const V3 invScale{
			( std::fabs( pScale.x ) > 1e-6f ) ? ( 1.f / pScale.x ) : 1.f,
			( std::fabs( pScale.y ) > 1e-6f ) ? ( 1.f / pScale.y ) : 1.f,
			( std::fabs( pScale.z ) > 1e-6f ) ? ( 1.f / pScale.z ) : 1.f,
		};
		return quatRotate( quatConj( pRot ), modelDelta ) * invScale;
	}

	static V3 computeCenterOfMass( const SkeletonData& skel, const PoseBuffer& pose,
								   const FullBodyIKWorkspace& ws ) noexcept {
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		V3 acc{ 0.f, 0.f, 0.f };
		float totalMass = 0.f;
		for ( uint32_t i = 0u; i < n; ++i ) {
			const float m = ( i < ws.boneCap ) ? std::max( 0.f, ws.constraints[i].boneMassKg ) : 1.f;
			acc += pose.modelPos( i ) * m;
			totalMass += m;
		}
		return ( totalMass > 1e-5f ) ? ( acc * ( 1.f / totalMass ) ) : pose.modelPos( 0u );
	}

	static void applyShoulderCoupling( const SkeletonData& skel, PoseBuffer& pose,
									   const FullBodyIKWorkspace& ws ) noexcept {
		using namespace engine::animation;
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		for ( uint32_t i = 0u; i < n; ++i ) {
			const auto& c = ws.constraints[i];
			if ( c.kind != JointKind::Coupled || c.coupledDriverBone < 0 ||
				 uint32_t( c.coupledDriverBone ) >= n ) {
				continue;
			}
			const uint32_t drv = uint32_t( c.coupledDriverBone );
			const Quat drvDelta =
				quatNormalize( quatMul( quatConj( skel.bindRot[drv] ), pose.localRot( drv ) ) );
			const V3 drvVec = quatToRotVec( drvDelta );
			const float mag = simd_length( drvVec );
			if ( mag > c.couplingThresholdRad && mag > 1e-5f ) {
				const float excess = ( mag - c.couplingThresholdRad ) * c.couplingRatio;
				const Quat coupledQ = rotVecToQuat( drvVec * ( excess / mag ) );
				Quat targetLocal = quatNormalize( quatMul( skel.bindRot[i], coupledQ ) );
				(void)ik_math::enforceJointConstraint( skel.bindRot[i], targetLocal, c );
				pose.setLocal( i, pose.localPos( i ), targetLocal, pose.localScale( i ) );
			}
		}
	}

	static void applyTwistDistribution( const SkeletonData& skel, PoseBuffer& pose,
										const FullBodyIKWorkspace& ws ) noexcept {
		using namespace engine::animation;
		const uint32_t n = std::min( skel.boneCount(), pose.boneCount );
		for ( uint32_t i = 0u; i < n; ++i ) {
			const auto& c = ws.constraints[i];
			if ( c.kind != JointKind::Pivot || c.twistSourceBone < 0 || uint32_t( c.twistSourceBone ) >= n )
				continue;
			const uint32_t src = uint32_t( c.twistSourceBone );
			const Quat srcDelta =
				quatNormalize( quatMul( quatConj( skel.bindRot[src] ), pose.localRot( src ) ) );
			Quat swing{}, twist{};
			float twistAngle = 0.f;
			ik_math::decomposeSwingTwist( srcDelta, c.primaryAxis, swing, twist, twistAngle );
			const float distributed =
				std::clamp( twistAngle * c.twistDistributionRatio, c.twistMinRad, c.twistMaxRad );
			const Quat outLocal =
				quatNormalize( quatMul( skel.bindRot[i], quatFromAxisAngle( c.primaryAxis, distributed ) ) );
			pose.setLocal( i, pose.localPos( i ), outLocal, pose.localScale( i ) );
		}
	}

	// FABRIK warm-start on a single limb chain (root -> ... -> effector) for fast large-displacement reach.
	void warmStartChainFabrik( const SkeletonData& skel, PoseBuffer& pose, const IkEffector& eff,
							   FullBodyIKWorkspace& ws ) const noexcept {
		using namespace engine::animation;
		if ( cfg_.fabrikWarmstartIterations == 0u || eff.kind == EffectorKind::LookAt ||
			 eff.kind == EffectorKind::PelvisHeight ) {
			return;
		}
		uint32_t len = 0u;
		int32_t cur = int32_t( eff.boneIndex );
		while ( cur >= 0 && len < ws.chainLenCap ) {
			ws.chainBones[len++] = uint32_t( cur );
			if ( eff.chainRootBone >= 0 && cur == eff.chainRootBone )
				break;
			cur = skel.parentIndex[size_t( cur )];
		}
		if ( len < 2u )
			return;
		// Reverse so index 0 is chain root and index len-1 is effector tip.
		for ( uint32_t i = 0u; i < len / 2u; ++i )
			std::swap( ws.chainBones[i], ws.chainBones[len - 1u - i] );

		for ( uint32_t i = 0u; i < len; ++i )
			ws.chainPos[i] = pose.modelPos( ws.chainBones[i] );
		float totalLen = 0.f;
		for ( uint32_t i = 0u; i + 1u < len; ++i ) {
			ws.chainLen[i] = simd_length( ws.chainPos[i + 1u] - ws.chainPos[i] );
			totalLen += ws.chainLen[i];
		}
		if ( totalLen < 1e-4f )
			return;

		const V3 rootAnchor = ws.chainPos[0];
		const V3 goal = eff.targetPos;

		// Break straight-limb Hinge singularities (e.g. straight leg/arm needing compression)
		// using the exact anatomical hinge flexion plane before FABRIK iterations!
		if ( len >= 3u ) {
			const uint32_t midIdx = len / 2u;
			const uint32_t midBone = ws.chainBones[midIdx];
			const auto& midC = ws.constraints[midBone];
			const float goalDist = simd_length( goal - rootAnchor );
			if ( midC.kind == JointKind::Hinge && goalDist < totalLen * 0.999f ) {
				const V3 d0 =
					ik_math::safeNormalize( ws.chainPos[midIdx] - ws.chainPos[0], V3{ 0.f, 0.f, -1.f } );
				const V3 d1 =
					ik_math::safeNormalize( ws.chainPos[len - 1u] - ws.chainPos[midIdx], V3{ 0.f, 0.f, -1.f } );
				if ( simd_dot( d0, d1 ) > 0.985f ) {
					const V3 hingeWorld =
						quatRotate( pose.modelRot( midBone ), ik_math::safeNormalize( midC.primaryAxis ) );
					const float flexSign = ( ( midC.hingeMinRad + midC.hingeMaxRad ) >= 0.f ) ? 1.f : -1.f;
					const V3 bulgeDir = ik_math::safeNormalize( simd_cross( d1, hingeWorld ) * flexSign );
					const float bendOffset = std::max(
						totalLen * 0.12f,
						std::sqrt( std::max( 0.f, totalLen * totalLen - goalDist * goalDist ) ) * 0.5f );
					ws.chainPos[midIdx] += bulgeDir * bendOffset;
				}
			}
		}

		for ( uint32_t iter = 0u; iter < cfg_.fabrikWarmstartIterations; ++iter ) {
			// Backward pass (tip -> root)
			ws.chainPos[len - 1u] = goal;
			for ( uint32_t i = len - 1u; i-- > 0u; ) {
				const V3 dir =
					ik_math::safeNormalize( ws.chainPos[i] - ws.chainPos[i + 1u], V3{ 0.f, 0.f, 1.f } );
				ws.chainPos[i] = ws.chainPos[i + 1u] + dir * ws.chainLen[i];
			}
			// Forward pass (root -> tip)
			ws.chainPos[0] = rootAnchor;
			for ( uint32_t i = 0u; i + 1u < len; ++i ) {
				V3 dir = ik_math::safeNormalize( ws.chainPos[i + 1u] - ws.chainPos[i], V3{ 0.f, 0.f, -1.f } );
				if ( eff.usePoleTarget && len >= 3u && i == 0u ) {
					// Nudge mid-joint gently toward pole vector plane
					const V3 rootToTip = ik_math::safeNormalize( goal - rootAnchor, V3{ 0.f, 0.f, -1.f } );
					const V3 toPole = eff.poleTargetPos - rootAnchor;
					const V3 poleOrtho = toPole - rootToTip * simd_dot( toPole, rootToTip );
					if ( simd_length_squared( poleOrtho ) > 1e-6f ) {
						const V3 poleDir = ik_math::safeNormalize( poleOrtho );
						const V3 curOrtho = dir - rootToTip * simd_dot( dir, rootToTip );
						if ( simd_dot( curOrtho, poleDir ) < 0.f ) {
							dir = ik_math::safeNormalize( dir + poleDir * 0.35f );
						}
					}
				}
				ws.chainPos[i + 1u] = ws.chainPos[i] + dir * ws.chainLen[i];
			}
		}

		// Convert FABRIK target positions back into local bone rotations with anatomical clamping.
		for ( uint32_t i = 0u; i + 1u < len; ++i ) {
			const uint32_t b = ws.chainBones[i];
			const uint32_t child = ws.chainBones[i + 1u];
			const auto& c = ws.constraints[b];
			if ( c.kind == JointKind::Fixed )
				continue;
			const V3 curDir = pose.modelPos( child ) - pose.modelPos( b );
			const V3 desDir = ws.chainPos[i + 1u] - pose.modelPos( b );
			if ( simd_length_squared( curDir ) < 1e-8f || simd_length_squared( desDir ) < 1e-8f )
				continue;
			const Quat worldDelta = ik_math::quatFromTo( curDir, desDir );
			const Quat curModelRot = pose.modelRot( b );
			const Quat desiredModelRot = quatNormalize( quatMul( worldDelta, curModelRot ) );
			const int16_t p = skel.parentIndex[b];
			const Quat parentModelRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
			Quat newLocal = quatNormalize( quatMul( quatConj( parentModelRot ), desiredModelRot ) );
			(void)ik_math::enforceJointConstraint( skel.bindRot[b], newLocal, c );
			pose.setLocal( b, pose.localPos( b ), newLocal, pose.localScale( b ) );
			computeModelSpaceFK( skel, pose );
		}
	}

public:
	FullBodyIKSolver() = default;
	explicit FullBodyIKSolver( FullBodyIKConfig cfg ) noexcept : cfg_( cfg ) {}

	const FullBodyIKConfig& config() const noexcept { return cfg_; }
	void setConfig( FullBodyIKConfig cfg ) noexcept { cfg_ = cfg; }

	// Zero-heap-allocation full-body multi-limb anatomical IK solve!
	fx::Result<FullBodyIKResult, IkError> solve( const SkeletonData& skel, const FullBodyIKRequest& req,
												 PoseBuffer& pose, FullBodyIKWorkspace& ws ) const noexcept {
		using namespace engine::animation;
		const uint32_t n = skel.boneCount();
		if ( n == 0u || pose.boneCount < n )
			return fx::Result<FullBodyIKResult, IkError>::failure( IkError::InvalidSkeleton );
		if ( ws.boneCap < n || req.effectorCount > ws.effectorCap || req.effectorCount > req.effectors.size() )
			return fx::Result<FullBodyIKResult, IkError>::failure( IkError::WorkspaceTooSmall );

		for ( uint32_t e = 0u; e < req.effectorCount; ++e ) {
			const auto& eff = req.effectors[e];
			if ( !eff.active )
				continue;
			if ( eff.boneIndex >= n )
				return fx::Result<FullBodyIKResult, IkError>::failure( IkError::InvalidBoneIndex );
			if ( !ik_math::isFinite3( eff.targetPos ) || !ik_math::isFiniteQuat( eff.targetRot ) )
				return fx::Result<FullBodyIKResult, IkError>::failure( IkError::NonFiniteTarget );
		}

		FullBodyIKResult out{};
		computeModelSpaceFK( skel, pose );

		// 1. Optional pelvis height adjustment & Center-of-Mass support-polygon balance projection.
		if ( req.pelvisBoneIndex < n ) {
			if ( req.enablePelvisHeightAdjust ) {
				const float curZ = pose.modelPos( req.pelvisBoneIndex ).z;
				const V3 modelDelta{ 0.f, 0.f, ( req.desiredPelvisHeightCm - curZ ) * cfg_.pelvisHeightStiffness };
				const V3 pPos = pose.localPos( req.pelvisBoneIndex ) +
								modelDeltaToParentLocal( skel, pose, req.pelvisBoneIndex, modelDelta );
				pose.setLocal( req.pelvisBoneIndex, pPos, pose.localRot( req.pelvisBoneIndex ),
							   pose.localScale( req.pelvisBoneIndex ) );
				computeModelSpaceFK( skel, pose );
			}
			if ( req.enableComBalance && req.supportPolygon.count > 0u ) {
				const V3 com = computeCenterOfMass( skel, pose, ws );
				V2 projected{};
				const bool inside = req.supportPolygon.containsOrProject( V2{ com.x, com.y }, projected );
				out.comInsideSupport = inside;
				if ( !inside ) {
					V2 delta = ( projected - V2{ com.x, com.y } ) * cfg_.comBalanceGain;
					const float dLen = simd_length( delta );
					if ( dLen > cfg_.comMaxShiftCm && dLen > 1e-5f )
						delta *= ( cfg_.comMaxShiftCm / dLen );
					const V3 modelDelta{ delta.x, delta.y, 0.f };
					const V3 pPos = pose.localPos( req.pelvisBoneIndex ) +
									modelDeltaToParentLocal( skel, pose, req.pelvisBoneIndex, modelDelta );
					pose.setLocal( req.pelvisBoneIndex, pPos, pose.localRot( req.pelvisBoneIndex ),
								   pose.localScale( req.pelvisBoneIndex ) );
					computeModelSpaceFK( skel, pose );
				}
			}
		}

		// 2. FABRIK warm-start on limb sub-chains with explicit chain roots.
		for ( uint32_t e = 0u; e < req.effectorCount; ++e ) {
			const auto& eff = req.effectors[e];
			if ( eff.active && eff.chainRootBone >= 0 )
				warmStartChainFabrik( skel, pose, eff, ws );
		}

		// 3. Build active DOF bone list & effector-ancestor incidence matrix (0 allocs).
		std::fill( ws.boneActiveMask.begin(), ws.boneActiveMask.begin() + n, uint8_t( 0u ) );
		std::fill( ws.boneToDofCol.begin(), ws.boneToDofCol.begin() + n, -1 );
		std::fill( ws.ancestorMatrix.begin(), ws.ancestorMatrix.begin() + size_t( req.effectorCount ) * n,
				   uint8_t( 0u ) );

		for ( uint32_t e = 0u; e < req.effectorCount; ++e ) {
			const auto& eff = req.effectors[e];
			if ( !eff.active )
				continue;
			int32_t cur = int32_t( eff.boneIndex );
			while ( cur >= 0 && uint32_t( cur ) < n ) {
				const auto kind = ws.constraints[uint32_t( cur )].kind;
				// Position & PelvisHeight effectors are driven by ancestors strictly above tip;
				// Rotation/LookAt also include tip.
				const bool includeSelf =
					( uint32_t( cur ) != eff.boneIndex ) || ( eff.kind == EffectorKind::PositionAndRotation ) ||
					( eff.kind == EffectorKind::LookAt );
				if ( includeSelf && kind != JointKind::Fixed && kind != JointKind::Pivot ) {
					ws.ancestorMatrix[size_t( e ) * n + uint32_t( cur )] = 1u;
					ws.boneActiveMask[uint32_t( cur )] = 1u;
				}
				if ( eff.chainRootBone >= 0 && cur == eff.chainRootBone )
					break;
				cur = skel.parentIndex[size_t( cur )];
			}
		}

		uint32_t activeBones = 0u;
		for ( uint32_t b = 0u; b < n && activeBones < ws.activeDofCap; ++b ) {
			if ( ws.boneActiveMask[b] ) {
				ws.boneToDofCol[b] = int32_t( activeBones );
				ws.dofBoneIndex[activeBones] = b;
				++activeBones;
			}
		}
		const uint32_t numCols = activeBones * 3u;

		// 4. Coupled Full-Body Damped-Least-Squares (Levenberg-Marquardt) Iterations.
		// Scale damping into cm-lever space (~15 cm characteristic limb lever) for smooth convergence near
		// limits.
		const double lam = double( cfg_.dlsDampingLambda ) * 15.0;
		const double lambdaSq = lam * lam;

		auto applyFreeRootPelvisHeightSteps = [&]() noexcept {
			for ( uint32_t e = 0u; e < req.effectorCount; ++e ) {
				const auto& eff = req.effectors[e];
				if ( !eff.active || eff.kind != EffectorKind::PelvisHeight )
					continue;
				if ( ws.constraints[eff.boneIndex].kind != JointKind::Free )
					continue;
				const uint8_t* ancRow = ws.ancestorMatrix.data() + size_t( e ) * n;
				bool hasActiveAncestor = false;
				for ( uint32_t c = 0u; c < activeBones; ++c ) {
					const uint32_t b = ws.dofBoneIndex[c];
					if ( ancRow[b] && b != eff.boneIndex ) {
						hasActiveAncestor = true;
						break;
					}
				}
				if ( hasActiveAncestor )
					continue;
				const float errZ = eff.targetPos.z - pose.modelPos( eff.boneIndex ).z;
				if ( std::fabs( errZ ) <= cfg_.positionToleranceCm )
					continue;
				const float gain = std::clamp( eff.posWeight * cfg_.pelvisHeightStiffness, 0.f, 1.f );
				const V3 localDz =
					modelDeltaToParentLocal( skel, pose, eff.boneIndex, V3{ 0.f, 0.f, errZ * gain } );
				pose.setLocal( eff.boneIndex, pose.localPos( eff.boneIndex ) + localDz,
							   pose.localRot( eff.boneIndex ), pose.localScale( eff.boneIndex ) );
			}
		};

		for ( uint32_t iter = 0u; iter < cfg_.maxIterations; ++iter ) {
			out.iterationsUsed = iter + 1u;
			uint32_t row = 0u;
			float maxPosErr = 0.f;
			float maxRotErr = 0.f;
			bool hasPendingRootPelvisStep = false;

			// Assemble Jacobian J (row x numCols) and weighted residual error vector e.
			for ( uint32_t e = 0u; e < req.effectorCount; ++e ) {
				const auto& eff = req.effectors[e];
				if ( !eff.active )
					continue;
				const V3 effPos = pose.modelPos( eff.boneIndex );
				const Quat effRot = pose.modelRot( eff.boneIndex );
				const uint8_t* ancRow = ws.ancestorMatrix.data() + size_t( e ) * n;

				if ( eff.kind == EffectorKind::Position || eff.kind == EffectorKind::PositionAndRotation ) {
					if ( row + 3u > ws.taskRowCap )
						break;
					const V3 err = eff.targetPos - effPos;
					const float errLen = simd_length( err );
					maxPosErr = std::max( maxPosErr, errLen );
					const double w = double( std::max( 0.f, eff.posWeight ) );
					ws.errVec[row + 0u] = double( err.x ) * w;
					ws.errVec[row + 1u] = double( err.y ) * w;
					ws.errVec[row + 2u] = double( err.z ) * w;

					for ( uint32_t c = 0u; c < activeBones; ++c ) {
						const uint32_t b = ws.dofBoneIndex[c];
						float* j0 = &ws.J[( row + 0u ) * numCols + c * 3u];
						float* j1 = &ws.J[( row + 1u ) * numCols + c * 3u];
						float* j2 = &ws.J[( row + 2u ) * numCols + c * 3u];
						if ( !ancRow[b] || b == eff.boneIndex ) {
							j0[0] = j0[1] = j0[2] = 0.f;
							j1[0] = j1[1] = j1[2] = 0.f;
							j2[0] = j2[1] = j2[2] = 0.f;
							continue;
						}
						// Cross product J_col_k = axis_k x (effPos - jointPos)
						const V3 r = effPos - pose.modelPos( b );
						const int16_t p = skel.parentIndex[b];
						const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
						const auto& jc = ws.constraints[b];
						V3 a0{}, a1{}, a2{};
						if ( jc.kind == JointKind::Hinge ) {
							a0 = quatRotate( pose.modelRot( b ), ik_math::safeNormalize( jc.primaryAxis ) );
							a1 = V3{ 0.f, 0.f, 0.f };
							a2 = V3{ 0.f, 0.f, 0.f };
						} else {
							a0 = quatRotate( pRot, V3{ 1.f, 0.f, 0.f } );
							a1 = quatRotate( pRot, V3{ 0.f, 1.f, 0.f } );
							a2 = quatRotate( pRot, V3{ 0.f, 0.f, 1.f } );
						}
						const V3 c0 = simd_cross( a0, r );
						const V3 c1 = simd_cross( a1, r );
						const V3 c2 = simd_cross( a2, r );
						const float wf = float( w );
						j0[0] = c0.x * wf;
						j0[1] = c1.x * wf;
						j0[2] = c2.x * wf;
						j1[0] = c0.y * wf;
						j1[1] = c1.y * wf;
						j1[2] = c2.y * wf;
						j2[0] = c0.z * wf;
						j2[1] = c1.z * wf;
						j2[2] = c2.z * wf;
					}
					row += 3u;
				}

				if ( eff.kind == EffectorKind::PositionAndRotation ) {
					if ( row + 3u > ws.taskRowCap )
						break;
					const Quat dqErr = quatNormalize( quatMul( eff.targetRot, quatConj( effRot ) ) );
					const V3 rotErr = quatToRotVec( dqErr );
					maxRotErr = std::max( maxRotErr, simd_length( rotErr ) );
					// Scale angular rows to cm-comparable magnitude (~25 cm lever equivalent)
					const double w = double( std::max( 0.f, eff.rotWeight ) ) * 25.0;
					ws.errVec[row + 0u] = double( rotErr.x ) * w;
					ws.errVec[row + 1u] = double( rotErr.y ) * w;
					ws.errVec[row + 2u] = double( rotErr.z ) * w;

					for ( uint32_t c = 0u; c < activeBones; ++c ) {
						const uint32_t b = ws.dofBoneIndex[c];
						float* j0 = &ws.J[( row + 0u ) * numCols + c * 3u];
						float* j1 = &ws.J[( row + 1u ) * numCols + c * 3u];
						float* j2 = &ws.J[( row + 2u ) * numCols + c * 3u];
						if ( !ancRow[b] ) {
							j0[0] = j0[1] = j0[2] = 0.f;
							j1[0] = j1[1] = j1[2] = 0.f;
							j2[0] = j2[1] = j2[2] = 0.f;
							continue;
						}
						const int16_t p = skel.parentIndex[b];
						const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
						const auto& jc = ws.constraints[b];
						V3 a0{}, a1{}, a2{};
						if ( jc.kind == JointKind::Hinge ) {
							a0 = quatRotate( pose.modelRot( b ), ik_math::safeNormalize( jc.primaryAxis ) );
							a1 = V3{ 0.f, 0.f, 0.f };
							a2 = V3{ 0.f, 0.f, 0.f };
						} else {
							a0 = quatRotate( pRot, V3{ 1.f, 0.f, 0.f } );
							a1 = quatRotate( pRot, V3{ 0.f, 1.f, 0.f } );
							a2 = quatRotate( pRot, V3{ 0.f, 0.f, 1.f } );
						}
						const float wf = float( w );
						j0[0] = a0.x * wf;
						j0[1] = a1.x * wf;
						j0[2] = a2.x * wf;
						j1[0] = a0.y * wf;
						j1[1] = a1.y * wf;
						j1[2] = a2.y * wf;
						j2[0] = a0.z * wf;
						j2[1] = a1.z * wf;
						j2[2] = a2.z * wf;
					}
					row += 3u;
				}

				if ( eff.kind == EffectorKind::LookAt ) {
					if ( row + 3u > ws.taskRowCap )
						break;
					const V3 curLook = quatRotate( effRot, ik_math::safeNormalize( eff.lookAxisLocal ) );
					const V3 desLook = ik_math::safeNormalize( eff.targetPos - effPos, curLook );
					const Quat aimQ = ik_math::quatFromTo( curLook, desLook );
					const V3 aimErr = quatToRotVec( aimQ );
					maxRotErr = std::max( maxRotErr, simd_length( aimErr ) );
					const double w = double( std::max( 0.f, eff.rotWeight ) * cfg_.gazeStiffness ) * 25.0;
					ws.errVec[row + 0u] = double( aimErr.x ) * w;
					ws.errVec[row + 1u] = double( aimErr.y ) * w;
					ws.errVec[row + 2u] = double( aimErr.z ) * w;

					for ( uint32_t c = 0u; c < activeBones; ++c ) {
						const uint32_t b = ws.dofBoneIndex[c];
						float* j0 = &ws.J[( row + 0u ) * numCols + c * 3u];
						float* j1 = &ws.J[( row + 1u ) * numCols + c * 3u];
						float* j2 = &ws.J[( row + 2u ) * numCols + c * 3u];
						if ( !ancRow[b] ) {
							j0[0] = j0[1] = j0[2] = 0.f;
							j1[0] = j1[1] = j1[2] = 0.f;
							j2[0] = j2[1] = j2[2] = 0.f;
							continue;
						}
						const int16_t p = skel.parentIndex[b];
						const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
						const auto& jc = ws.constraints[b];
						V3 a0{}, a1{}, a2{};
						if ( jc.kind == JointKind::Hinge ) {
							a0 = quatRotate( pose.modelRot( b ), ik_math::safeNormalize( jc.primaryAxis ) );
							a1 = V3{ 0.f, 0.f, 0.f };
							a2 = V3{ 0.f, 0.f, 0.f };
						} else {
							a0 = quatRotate( pRot, V3{ 1.f, 0.f, 0.f } );
							a1 = quatRotate( pRot, V3{ 0.f, 1.f, 0.f } );
							a2 = quatRotate( pRot, V3{ 0.f, 0.f, 1.f } );
						}
						const float wf = float( w );
						j0[0] = a0.x * wf;
						j0[1] = a1.x * wf;
						j0[2] = a2.x * wf;
						j1[0] = a0.y * wf;
						j1[1] = a1.y * wf;
						j1[2] = a2.y * wf;
						j2[0] = a0.z * wf;
						j2[1] = a1.z * wf;
						j2[2] = a2.z * wf;
					}
					row += 3u;
				}

				if ( eff.kind == EffectorKind::PelvisHeight ) {
					if ( row + 1u > ws.taskRowCap )
						break;
					const float errZ = eff.targetPos.z - effPos.z;
					maxPosErr = std::max( maxPosErr, std::fabs( errZ ) );
					const double w = double( std::max( 0.f, eff.posWeight ) * cfg_.pelvisHeightStiffness );
					ws.errVec[row] = double( errZ ) * w;

					bool hasActiveAncestor = false;
					for ( uint32_t c = 0u; c < activeBones; ++c ) {
						const uint32_t b = ws.dofBoneIndex[c];
						float* jz = &ws.J[row * numCols + c * 3u];
						if ( !ancRow[b] || b == eff.boneIndex ) {
							jz[0] = jz[1] = jz[2] = 0.f;
							continue;
						}
						hasActiveAncestor = true;
						const V3 r = effPos - pose.modelPos( b );
						const int16_t p = skel.parentIndex[b];
						const Quat pRot = ( p >= 0 ) ? pose.modelRot( uint32_t( p ) ) : Quat::identity();
						const auto& jc = ws.constraints[b];
						V3 a0{}, a1{}, a2{};
						if ( jc.kind == JointKind::Hinge ) {
							a0 = quatRotate( pose.modelRot( b ), ik_math::safeNormalize( jc.primaryAxis ) );
							a1 = V3{ 0.f, 0.f, 0.f };
							a2 = V3{ 0.f, 0.f, 0.f };
						} else {
							a0 = quatRotate( pRot, V3{ 1.f, 0.f, 0.f } );
							a1 = quatRotate( pRot, V3{ 0.f, 1.f, 0.f } );
							a2 = quatRotate( pRot, V3{ 0.f, 0.f, 1.f } );
						}
						const V3 c0 = simd_cross( a0, r );
						const V3 c1 = simd_cross( a1, r );
						const V3 c2 = simd_cross( a2, r );
						const float wf = float( w );
						jz[0] = c0.z * wf;
						jz[1] = c1.z * wf;
						jz[2] = c2.z * wf;
					}
					if ( hasActiveAncestor ) {
						row += 1u;
					} else if ( ws.constraints[eff.boneIndex].kind == JointKind::Free &&
								std::fabs( errZ ) > cfg_.positionToleranceCm ) {
						hasPendingRootPelvisStep = true;
					}
				}
			}

			out.maxPositionErrorCm = maxPosErr;
			out.maxRotationErrorRad = maxRotErr;
			if ( maxPosErr <= cfg_.positionToleranceCm && maxRotErr <= cfg_.rotationToleranceRad ) {
				out.converged = true;
				break;
			}
			if ( row == 0u || numCols == 0u ) {
				if ( hasPendingRootPelvisStep ) {
					applyFreeRootPelvisHeightSteps();
					computeModelSpaceFK( skel, pose );
					continue;
				}
				out.converged = true;
				break;
			}

			// Inverse-stiffness diagonal compliance weights W^-1
			for ( uint32_t c = 0u; c < activeBones; ++c ) {
				const uint32_t b = ws.dofBoneIndex[c];
				const float invS = 1.f / std::max( 0.05f, ws.constraints[b].stiffness );
				ws.invStiff[c * 3u + 0u] = invS;
				ws.invStiff[c * 3u + 1u] = invS;
				ws.invStiff[c * 3u + 2u] = invS;
			}

			// Form dual normal matrix A = J * W^-1 * J^T + lambda^2 * I  (row x row, double precision
			// accumulation)
			for ( uint32_t r0 = 0u; r0 < row; ++r0 ) {
				const float* jRow0 = &ws.J[r0 * numCols];
				for ( uint32_t r1 = 0u; r1 <= r0; ++r1 ) {
					const float* jRow1 = &ws.J[r1 * numCols];
					double sum = 0.0;
					for ( uint32_t k = 0u; k < numCols; ++k )
						sum += double( jRow0[k] ) * double( ws.invStiff[k] ) * double( jRow1[k] );
					if ( r0 == r1 )
						sum += lambdaSq;
					ws.A[r0 * row + r1] = sum;
					ws.A[r1 * row + r0] = sum;
				}
			}

			if ( !ik_math::solveCholesky( ws.A.data(), ws.errVec.data(), ws.dualY.data(), ws.cholL.data(),
										  row ) )
				break;

			// Compute step dq = W^-1 * J^T * y
			for ( uint32_t k = 0u; k < numCols; ++k ) {
				double sum = 0.0;
				for ( uint32_t r = 0u; r < row; ++r )
					sum += double( ws.J[r * numCols + k] ) * ws.dualY[r];
				ws.dq[k] = float( sum ) * ws.invStiff[k];
			}

			// Integrate angle increments with anatomical joint clamping!
			for ( uint32_t c = 0u; c < activeBones; ++c ) {
				const uint32_t b = ws.dofBoneIndex[c];
				const auto& jc = ws.constraints[b];
				Quat updated{};
				if ( jc.kind == JointKind::Hinge ) {
					const float ang =
						std::clamp( float( ws.dq[c * 3u + 0u] ), -cfg_.maxStepAngleRad, cfg_.maxStepAngleRad );
					const Quat stepQ = quatFromAxisAngle( ik_math::safeNormalize( jc.primaryAxis ), ang );
					updated = quatNormalize( quatMul( pose.localRot( b ), stepQ ) );
				} else {
					V3 dRot{ float( ws.dq[c * 3u + 0u] ), float( ws.dq[c * 3u + 1u] ),
							 float( ws.dq[c * 3u + 2u] ) };
					const float mag = simd_length( dRot );
					if ( mag > cfg_.maxStepAngleRad && mag > 1e-6f )
						dRot *= ( cfg_.maxStepAngleRad / mag );
					const Quat stepQ = rotVecToQuat( dRot );
					updated = quatNormalize( quatMul( stepQ, pose.localRot( b ) ) );
				}
				ws.boneViolationRatio[b] = ik_math::enforceJointConstraint( skel.bindRot[b], updated, jc );
				pose.setLocal( b, pose.localPos( b ), updated, pose.localScale( b ) );
			}

			if ( hasPendingRootPelvisStep )
				applyFreeRootPelvisHeightSteps();

			if ( cfg_.enableShoulderCoupling )
				applyShoulderCoupling( skel, pose, ws );

			computeModelSpaceFK( skel, pose );
		}

		// 5. Final anatomical constraint audit + forearm/upper-arm twist distribution + FK + CoM summary.
		if ( cfg_.enableTwistDistribution )
			applyTwistDistribution( skel, pose, ws );

		float maxViol = 0.f;
		for ( uint32_t b = 0u; b < n; ++b ) {
			Quat q = pose.localRot( b );
			const float v = ik_math::enforceJointConstraint( skel.bindRot[b], q, ws.constraints[b] );
			ws.boneViolationRatio[b] = v;
			maxViol = std::max( maxViol, v );
			pose.setLocal( b, pose.localPos( b ), q, pose.localScale( b ) );
		}
		computeModelSpaceFK( skel, pose );

		// Re-measure final post-clamp effector errors accurately.
		float finalPosErr = 0.f;
		float finalRotErr = 0.f;
		for ( uint32_t e = 0u; e < req.effectorCount; ++e ) {
			const auto& eff = req.effectors[e];
			if ( !eff.active )
				continue;
			if ( eff.kind == EffectorKind::Position || eff.kind == EffectorKind::PositionAndRotation )
				finalPosErr =
					std::max( finalPosErr, simd_length( eff.targetPos - pose.modelPos( eff.boneIndex ) ) );
			if ( eff.kind == EffectorKind::PositionAndRotation )
				finalRotErr =
					std::max( finalRotErr, quatAngleBetween( eff.targetRot, pose.modelRot( eff.boneIndex ) ) );
			if ( eff.kind == EffectorKind::LookAt ) {
				const V3 curLook =
					quatRotate( pose.modelRot( eff.boneIndex ), ik_math::safeNormalize( eff.lookAxisLocal ) );
				const V3 desLook =
					ik_math::safeNormalize( eff.targetPos - pose.modelPos( eff.boneIndex ), curLook );
				finalRotErr =
					std::max( finalRotErr, std::acos( std::clamp( simd_dot( curLook, desLook ), -1.f, 1.f ) ) );
			}
			if ( eff.kind == EffectorKind::PelvisHeight )
				finalPosErr =
					std::max( finalPosErr, std::fabs( eff.targetPos.z - pose.modelPos( eff.boneIndex ).z ) );
		}

		out.maxPositionErrorCm = finalPosErr;
		out.maxRotationErrorRad = finalRotErr;
		out.converged = ( finalPosErr <= cfg_.positionToleranceCm && finalRotErr <= cfg_.rotationToleranceRad );
		out.maxJointViolationRatio = maxViol;
		out.centerOfMassCm = computeCenterOfMass( skel, pose, ws );
		out.comInsideSupport = req.supportPolygon.containsOrProject(
			V2{ out.centerOfMassCm.x, out.centerOfMassCm.y }, out.projectedComXY );
		return fx::Result<FullBodyIKResult, IkError>::success( out );
	}

	// Deterministic 18-core batched character IK solving (zero heap allocations, 1T == 18T bitwise identical).
	void solveBatchParallel( const SkeletonData& skel, std::span<const FullBodyIKRequest> requests,
							 std::span<PoseBuffer*> poses, std::span<FullBodyIKWorkspace> workspaces,
							 std::span<fx::Result<FullBodyIKResult, IkError>> outResults,
							 uint32_t maxThreads = 0u ) const {
		const size_t count =
			std::min( { requests.size(), poses.size(), workspaces.size(), outResults.size() } );
		if ( count == 0u )
			return;
		engine::core::allCoreTeam().parallelForDeterministic(
			count,
			[&]( size_t i ) {
				if ( poses[i] == nullptr ) {
					outResults[i] = fx::Result<FullBodyIKResult, IkError>::failure( IkError::InvalidSkeleton );
					return;
				}
				outResults[i] = solve( skel, requests[i], *poses[i], workspaces[i] );
			},
			maxThreads );
	}
};

} // namespace engine::rigging
