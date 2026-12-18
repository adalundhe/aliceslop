#pragma once
// DeterministicLargeWorldGpuPhysics.hpp — Wave A2 Large-World & GPU-Resident Rigid Physics:
//   1. FP64 World Origin + int64 Sector Grid (sectorMeters = 1024.0) + Island-Local float3
//      Solving: guarantees sub-micrometer (< 1e-6 m) manifold & trajectory repeatability at
//      50,000+ m from world origin, identical to solving at (0, 0, 0).
//   2. Bit-Exact Cross-Run Determinism: zero-atomic stable GPU radix sort + 2-level Blelloch
//      exclusive prefix sum + canonical (bodyA, bodyB, featureKey) contact sorting +
//      deterministic atomic_fetch_min MIS graph coloring + commutative int32 fixed-point
//      Jacobi fallback + bit-exact 64-bit FNV-1a/SplitMix64 state hashing (CPU == GPU).
//   3. Zero-CPU-Roundtrip Metal 3.1 Full GPU-Resident Rigid Pipeline scaling cleanly to
//      100,000+ dynamic debris bodies with zero steady-state CPU heap allocations.

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::physics::frontier {

// ============================================================================
// Strict Mirrored Engine Configuration
// Mirrored at: Engine/Config/Physics/FrontierNext/deterministic_large_world_gpu_physics_config.json
// ============================================================================
struct DeterministicLargeWorldGpuPhysicsConfig {
	uint32_t maxBodies = 131072u;
	uint32_t maxContacts = 262144u;
	uint32_t solverIterations = 4u;
	uint32_t graphColorRounds = 8u;
	uint32_t threadgroupSize = kLargeWorldThreadgroupSize;
	double sectorMeters = 1024.0;
	float gravityZ = -9.80665f;
	float linearDamping = 0.01f;
	float angularDamping = 0.02f;
	float groundPlaneZ = 0.0f;
	float groundFriction = 0.6f;
	float groundRestitution = 0.1f;
	float penetrationSlopM = 0.001f;
	float positionProjectionFraction = 0.25f;
	float speculativeMarginM = 0.005f;
	float worldBoundsHalfExtentM = 256.0f;
	bool enableGroundPlane = true;
	bool enableCanonicalContactSort = true;
	bool enableGraphColoring = true;

	[[nodiscard]] static engine::core::ConfigResult<DeterministicLargeWorldGpuPhysicsConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DeterministicLargeWorldGpuPhysicsConfig c{};
		c.maxBodies = r.requireUint( "max_bodies", 1u, kLargeWorldMaxSupportedElements );
		c.maxContacts = r.requireUint( "max_contacts", 1u, kLargeWorldMaxSupportedElements );
		c.solverIterations = r.requireUint( "solver_iterations", 1u, 64u );
		c.graphColorRounds = r.requireUint( "graph_color_rounds", 1u, kLargeWorldMaxGraphColors );
		c.threadgroupSize = r.requirePowerOfTwoUint( "threadgroup_size", kLargeWorldThreadgroupSize,
													 kLargeWorldThreadgroupSize );
		c.sectorMeters = r.requireDouble( "sector_meters", 1.0, 1048576.0 );
		c.gravityZ = r.requireFloat( "gravity_z", -100.0f, 100.0f );
		c.linearDamping = r.requireFloat( "linear_damping", 0.0f, 10.0f );
		c.angularDamping = r.requireFloat( "angular_damping", 0.0f, 10.0f );
		c.groundPlaneZ = r.requireFloat( "ground_plane_z", -1.0e6f, 1.0e6f );
		c.groundFriction = r.requireFloat( "ground_friction", 0.0f, 5.0f );
		c.groundRestitution = r.requireFloat( "ground_restitution", 0.0f, 1.0f );
		c.penetrationSlopM = r.requireFloat( "penetration_slop_m", 0.0f, 0.1f );
		c.positionProjectionFraction = r.requireFloat( "position_projection_fraction", 0.0f, 1.0f );
		c.speculativeMarginM = r.requireFloat( "speculative_margin_m", 0.0f, 0.5f );
		c.worldBoundsHalfExtentM = r.requireFloat( "world_bounds_half_extent_m", 1.0f, 65536.0f );
		c.enableGroundPlane = r.requireBool( "enable_ground_plane" );
		c.enableCanonicalContactSort = r.requireBool( "enable_canonical_contact_sort" );
		c.enableGraphColoring = r.requireBool( "enable_graph_coloring" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<DeterministicLargeWorldGpuPhysicsConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<DeterministicLargeWorldGpuPhysicsConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DeterministicLargeWorldGpuPhysicsConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DeterministicLargeWorldGpuPhysicsConfig>(
			"Physics/FrontierNext/DeterministicLargeWorldGpuPhysics" );
	}
};

// ============================================================================
// GPU Body Builders, Memory Accounting & Exact CPU Parity State Hash
// ============================================================================
[[nodiscard]] inline GpuRigidBodyState makeGpuSphereState( simd_float3 localPosM,
														   float radiusM,
														   float massKg,
														   simd_float3 velMps = simd_make_float3( 0.0f, 0.0f, 0.0f ),
														   simd_float3 angVelRadS = simd_make_float3( 0.0f, 0.0f, 0.0f ),
														   float friction = 0.6f ) noexcept {
	GpuRigidBodyState b{};
	b.posAndRadius = simd_make_float4( localPosM.x, localPosM.y, localPosM.z, radiusM );
	b.quat = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );
	b.velAndInvMass = simd_make_float4( velMps.x, velMps.y, velMps.z, ( massKg > 0.0f ) ? ( 1.0f / massKg ) : 0.0f );
	b.angVelAndFriction = simd_make_float4( angVelRadS.x, angVelRadS.y, angVelRadS.z, friction );
	return b;
}

[[nodiscard]] inline GpuRigidBodyShape makeGpuSphereShape( float radiusM,
														   float massKg,
														   float restitution = 0.1f ) noexcept {
	GpuRigidBodyShape s{};
	s.halfExtentsAndRestitution = simd_make_float4( radiusM, radiusM, radiusM, restitution );
	if ( massKg > 0.0f && radiusM > 0.0f ) {
		const float invI = 1.0f / ( 0.4f * massKg * radiusM * radiusM );
		s.invInertiaX = invI;
		s.invInertiaY = invI;
		s.invInertiaZ = invI;
		s.shapeKindAndFlags = lw_detail::lwPackShapeMeta( LargeWorldShapeSphere, LargeWorldBodyFlagNone );
	} else {
		s.invInertiaX = 0.0f;
		s.invInertiaY = 0.0f;
		s.invInertiaZ = 0.0f;
		s.shapeKindAndFlags = lw_detail::lwPackShapeMeta( LargeWorldShapeSphere, LargeWorldBodyFlagStatic );
	}
	return s;
}

[[nodiscard]] inline GpuRigidBodyState makeGpuBoxState( simd_float3 localPosM,
														simd_float4 quatXyzw,
														simd_float3 halfExtentsM,
														float massKg,
														simd_float3 velMps = simd_make_float3( 0.0f, 0.0f, 0.0f ),
														simd_float3 angVelRadS = simd_make_float3( 0.0f, 0.0f, 0.0f ),
														float friction = 0.6f ) noexcept {
	GpuRigidBodyState b{};
	const float boundR = std::sqrt( halfExtentsM.x * halfExtentsM.x + halfExtentsM.y * halfExtentsM.y +
									halfExtentsM.z * halfExtentsM.z );
	b.posAndRadius = simd_make_float4( localPosM.x, localPosM.y, localPosM.z, boundR );
	b.quat = lw_detail::lwQuatNormalize( quatXyzw );
	b.velAndInvMass = simd_make_float4( velMps.x, velMps.y, velMps.z, ( massKg > 0.0f ) ? ( 1.0f / massKg ) : 0.0f );
	b.angVelAndFriction = simd_make_float4( angVelRadS.x, angVelRadS.y, angVelRadS.z, friction );
	return b;
}

[[nodiscard]] inline GpuRigidBodyShape makeGpuBoxShape( simd_float3 halfExtentsM,
														float massKg,
														float restitution = 0.1f ) noexcept {
	GpuRigidBodyShape s{};
	s.halfExtentsAndRestitution = simd_make_float4( halfExtentsM.x, halfExtentsM.y, halfExtentsM.z, restitution );
	if ( massKg > 0.0f ) {
		const float sx = 2.0f * halfExtentsM.x;
		const float sy = 2.0f * halfExtentsM.y;
		const float sz = 2.0f * halfExtentsM.z;
		const float ix = ( 1.0f / 12.0f ) * massKg * ( sy * sy + sz * sz );
		const float iy = ( 1.0f / 12.0f ) * massKg * ( sx * sx + sz * sz );
		const float iz = ( 1.0f / 12.0f ) * massKg * ( sx * sx + sy * sy );
		s.invInertiaX = ( ix > 1.0e-12f ) ? ( 1.0f / ix ) : 0.0f;
		s.invInertiaY = ( iy > 1.0e-12f ) ? ( 1.0f / iy ) : 0.0f;
		s.invInertiaZ = ( iz > 1.0e-12f ) ? ( 1.0f / iz ) : 0.0f;
		s.shapeKindAndFlags = lw_detail::lwPackShapeMeta( LargeWorldShapeBox, LargeWorldBodyFlagNone );
	} else {
		s.invInertiaX = 0.0f;
		s.invInertiaY = 0.0f;
		s.invInertiaZ = 0.0f;
		s.shapeKindAndFlags = lw_detail::lwPackShapeMeta( LargeWorldShapeBox, LargeWorldBodyFlagStatic );
	}
	return s;
}

[[nodiscard]] inline GpuLargeWorldSimParams
makeGpuLargeWorldSimParams( const DeterministicLargeWorldGpuPhysicsConfig& cfg,
							uint32_t activeBodyCount,
							float dtS,
							uint32_t stepIndex = 0u ) noexcept {
	const uint32_t safeBodies = std::max<uint32_t>( 1u, activeBodyCount );
	const uint32_t leafBase = std::bit_ceil( safeBodies );
	const uint32_t depth = static_cast<uint32_t>( std::countr_zero( leafBase ) );
	const float halfExt = std::max( 1.0f, cfg.worldBoundsHalfExtentM );
	const float invExt = 1.0f / ( 2.0f * halfExt );

	GpuLargeWorldSimParams p{};
	p.bodyCount = activeBodyCount;
	p.lbvhLeafBase = leafBase;
	p.lbvhDepth = depth;
	p.maxContacts = cfg.maxContacts;
	p.solverIterations = cfg.solverIterations;
	p.graphColorRounds = std::min( cfg.graphColorRounds, kLargeWorldMaxGraphColors );
	p.enableGroundPlane = cfg.enableGroundPlane ? 1u : 0u;
	p.stepIndex = stepIndex;
	p.dtS = dtS;
	p.gravityZ = cfg.gravityZ;
	p.linearDamping = cfg.linearDamping;
	p.angularDamping = cfg.angularDamping;
	p.groundPlaneZ = cfg.groundPlaneZ;
	p.groundFriction = cfg.groundFriction;
	p.groundRestitution = cfg.groundRestitution;
	p.penetrationSlopM = cfg.penetrationSlopM;
	p.positionProjectionFrac = cfg.positionProjectionFraction;
	p.speculativeMarginM = cfg.speculativeMarginM;
	p.worldBoundsMinX = -halfExt;
	p.worldBoundsMinY = -halfExt;
	p.worldBoundsMinZ = -halfExt;
	p.worldBoundsInvExtentX = invExt;
	p.worldBoundsInvExtentY = invExt;
	p.worldBoundsInvExtentZ = invExt;
	return p;
}

struct DeterministicLargeWorldGpuMemoryPlan {
	size_t bodiesBytes = 0u;
	size_t shapesBytes = 0u;
	size_t lbvhBytes = 0u;
	size_t contactsBytes = 0u;
	size_t radixAuxBytes = 0u;
	size_t solverAuxBytes = 0u;
	size_t totalGpuBytes = 0u;
	double bytesPerBodyAllIn = 0.0;
};

[[nodiscard]] inline DeterministicLargeWorldGpuMemoryPlan
computeDeterministicLargeWorldMemoryPlan( const DeterministicLargeWorldGpuPhysicsConfig& cfg ) noexcept {
	DeterministicLargeWorldGpuMemoryPlan m{};
	const size_t nBodies = static_cast<size_t>( cfg.maxBodies );
	const size_t nContacts = static_cast<size_t>( cfg.maxContacts );
	const size_t nSortMax = std::max( nBodies, nContacts );
	const size_t leafBase = static_cast<size_t>( std::bit_ceil( std::max<uint32_t>( 1u, cfg.maxBodies ) ) );
	const size_t maxBlocks = ( nSortMax + 255u ) / 256u;
	const size_t histSlots = std::max<size_t>( 16u, maxBlocks * kLargeWorldRadixBuckets );
	const size_t maxScanL1Blocks = std::max<size_t>( 512u, ( histSlots + 511u ) / 512u );

	m.bodiesBytes = nBodies * sizeof( GpuRigidBodyState );
	m.shapesBytes = nBodies * sizeof( GpuRigidBodyShape );
	m.lbvhBytes = ( nBodies + 2u * leafBase ) * sizeof( GpuLbvhNode );
	m.contactsBytes = 2u * nContacts * sizeof( GpuDeterministicContact );
	m.radixAuxBytes = ( 5u * nSortMax + 2u * histSlots + maxScanL1Blocks ) * sizeof( uint32_t );
	m.solverAuxBytes = nBodies * 7u * sizeof( uint32_t ) +
					   ( ( nBodies + 255u ) / 256u ) * ( sizeof( uint64_t ) + sizeof( uint32_t ) ) +
					   sizeof( GpuColorRangeState ) + kLwIndirectSlotCount * sizeof( GpuIndirectDispatchArgs ) + 128u;
	m.totalGpuBytes =
		m.bodiesBytes + m.shapesBytes + m.lbvhBytes + m.contactsBytes + m.radixAuxBytes + m.solverAuxBytes;
	m.bytesPerBodyAllIn = ( nBodies > 0u ) ? ( static_cast<double>( m.totalGpuBytes ) / static_cast<double>( nBodies ) )
										   : 0.0;
	return m;
}

// Exact CPU mirror of gpuHashBodiesPerBlock + gpuFinalizeStateHash (0-bit discrepancy!).
[[nodiscard]] inline GpuStateHashResult
computeCpuBodyStateHash64( std::span<const GpuRigidBodyState> bodies ) noexcept {
	const uint32_t bodyCount = static_cast<uint32_t>( bodies.size() );
	const uint32_t numBlocks = ( bodyCount + 255u ) / 256u;
	uint64_t finalH = lw_detail::lwFnv1aMixU32( lw_detail::kLwFnv1aOffsetBasis64, bodyCount );
	uint32_t totalNonFin = 0u;

	for ( uint32_t b = 0u; b < numBlocks; ++b ) {
		const uint32_t base = b * 256u;
		const uint32_t blockLen = std::min<uint32_t>( 256u, bodyCount - base );
		uint64_t bh = lw_detail::kLwFnv1aOffsetBasis64;
		for ( uint32_t k = 0u; k < blockLen; ++k ) {
			uint32_t nonFin = 0u;
			const uint64_t bodyH = lw_detail::lwHashBodyState64( bodies[base + k], base + k, nonFin );
			bh = lw_detail::lwFnv1aMixU64( bh, bodyH );
			totalNonFin += nonFin;
		}
		finalH = lw_detail::lwFnv1aMixU64( finalH, lw_detail::lwSplitMix64( bh ) );
	}

	GpuStateHashResult out{};
	out.stateHash64 = lw_detail::lwSplitMix64( finalH );
	out.hashedBodyCount = bodyCount;
	out.nonFiniteCount = totalNonFin;
	return out;
}

// ============================================================================
// FP64 Large-World + int64 Sector Grid -> Island-Local float3 Solver (Zero-Alloc)
// ============================================================================
class LargeWorldIslandController {
	DeterministicLargeWorldGpuPhysicsConfig cfg_{};
	LargeWorldCoord islandOrigin_{};
	uint32_t bodyCount_ = 0u;
	uint32_t activeContactCount_ = 0u;
	uint32_t contactOverflowCount_ = 0u;
	GpuStateHashResult lastHash_{};

	std::vector<LargeWorldCoord> worldCoords_{};
	std::vector<GpuRigidBodyState> localBodies_{};
	std::vector<GpuRigidBodyShape> shapes_{};
	std::vector<simd_float3> preStepLocalPos_{};
	std::vector<GpuDeterministicContact> contacts_{};
	std::vector<uint32_t> bodyClaims_{};

	static void solveContactCpuParity( GpuDeterministicContact& c,
									   GpuRigidBodyState& bA,
									   const GpuRigidBodyShape& sA,
									   GpuRigidBodyState& bB,
									   const GpuRigidBodyShape& sB,
									   float dtS,
									   float slopM,
									   float posProjFrac ) noexcept {
		ORRA_LW_NO_FP_CONTRACT
		const float invMassA = bA.velAndInvMass.w;
		const float invMassB = bB.velAndInvMass.w;
		if ( invMassA <= 0.0f && invMassB <= 0.0f ) {
			return;
		}
		const simd_float3 n = simd_make_float3( c.normalAndFriction.x, c.normalAndFriction.y, c.normalAndFriction.z );
		const float mu = c.normalAndFriction.w;
		const simd_float3 pt =
			simd_make_float3( c.pointAndPenetration.x, c.pointAndPenetration.y, c.pointAndPenetration.z );
		const float pen = c.pointAndPenetration.w;
		const float restit = c.impulsesAndRestitution.w;

		const simd_float3 posA = simd_make_float3( bA.posAndRadius.x, bA.posAndRadius.y, bA.posAndRadius.z );
		const simd_float3 posB = simd_make_float3( bB.posAndRadius.x, bB.posAndRadius.y, bB.posAndRadius.z );
		const simd_float3 rA = pt - posA;
		const simd_float3 rB = pt - posB;

		const lw_detail::LwMat3 rotA = lw_detail::lwQuatToMat3( bA.quat );
		const lw_detail::LwMat3 rotB = lw_detail::lwQuatToMat3( bB.quat );

		simd_float3 vA = simd_make_float3( bA.velAndInvMass.x, bA.velAndInvMass.y, bA.velAndInvMass.z );
		simd_float3 wA = simd_make_float3( bA.angVelAndFriction.x, bA.angVelAndFriction.y, bA.angVelAndFriction.z );
		simd_float3 vB = simd_make_float3( bB.velAndInvMass.x, bB.velAndInvMass.y, bB.velAndInvMass.z );
		simd_float3 wB = simd_make_float3( bB.angVelAndFriction.x, bB.angVelAndFriction.y, bB.angVelAndFriction.z );

		const simd_float3 rAxN = lw_detail::lwCross3( rA, n );
		const simd_float3 rBxN = lw_detail::lwCross3( rB, n );
		const simd_float3 invIrAxN =
			( invMassA > 0.0f ) ? lw_detail::lwApplyWorldInvInertia( rotA, sA, rAxN ) : simd_make_float3( 0.0f, 0.0f, 0.0f );
		const simd_float3 invIrBxN =
			( invMassB > 0.0f ) ? lw_detail::lwApplyWorldInvInertia( rotB, sB, rBxN ) : simd_make_float3( 0.0f, 0.0f, 0.0f );
		const float kNormal =
			invMassA + invMassB + lw_detail::lwDot3( rAxN, invIrAxN ) + lw_detail::lwDot3( rBxN, invIrBxN );
		if ( kNormal <= 1.0e-12f ) {
			return;
		}

		const simd_float3 vRel0 =
			( vA + lw_detail::lwCross3( wA, rA ) ) - ( vB + lw_detail::lwCross3( wB, rB ) );
		const float vn = lw_detail::lwDot3( vRel0, n );
		float bias = 0.0f;
		if ( pen > slopM ) {
			bias = posProjFrac * ( pen - slopM ) / std::max( dtS, 1.0e-4f );
		} else if ( pen < 0.0f ) {
			bias = pen / std::max( dtS, 1.0e-4f );
		}
		if ( pen >= 0.0f && restit > 0.0f && vn < -1.0f ) {
			bias = std::max( bias, -restit * vn );
		}

		const float dLambdaN = -( vn - bias ) / kNormal;
		const float oldN = c.impulsesAndRestitution.x;
		const float newN = std::max( 0.0f, oldN + dLambdaN );
		const float appliedN = newN - oldN;
		c.impulsesAndRestitution.x = newN;

		if ( appliedN != 0.0f ) {
			const simd_float3 pN = n * appliedN;
			if ( invMassA > 0.0f ) {
				vA += pN * invMassA;
				wA += invIrAxN * appliedN;
			}
			if ( invMassB > 0.0f ) {
				vB -= pN * invMassB;
				wB -= invIrBxN * appliedN;
			}
		}

		if ( mu > 0.0f && newN > 0.0f ) {
			simd_float3 t1{};
			simd_float3 t2{};
			lw_detail::lwBuildOrthonormalBasis( n, t1, t2 );
			const simd_float3 vRelT =
				( vA + lw_detail::lwCross3( wA, rA ) ) - ( vB + lw_detail::lwCross3( wB, rB ) );
			const float vt1 = lw_detail::lwDot3( vRelT, t1 );
			const float vt2 = lw_detail::lwDot3( vRelT, t2 );

			const simd_float3 rAxT1 = lw_detail::lwCross3( rA, t1 );
			const simd_float3 rBxT1 = lw_detail::lwCross3( rB, t1 );
			const simd_float3 invIrAxT1 = ( invMassA > 0.0f ) ? lw_detail::lwApplyWorldInvInertia( rotA, sA, rAxT1 )
															  : simd_make_float3( 0.0f, 0.0f, 0.0f );
			const simd_float3 invIrBxT1 = ( invMassB > 0.0f ) ? lw_detail::lwApplyWorldInvInertia( rotB, sB, rBxT1 )
															  : simd_make_float3( 0.0f, 0.0f, 0.0f );
			const float kT1 =
				invMassA + invMassB + lw_detail::lwDot3( rAxT1, invIrAxT1 ) + lw_detail::lwDot3( rBxT1, invIrBxT1 );

			const simd_float3 rAxT2 = lw_detail::lwCross3( rA, t2 );
			const simd_float3 rBxT2 = lw_detail::lwCross3( rB, t2 );
			const simd_float3 invIrAxT2 = ( invMassA > 0.0f ) ? lw_detail::lwApplyWorldInvInertia( rotA, sA, rAxT2 )
															  : simd_make_float3( 0.0f, 0.0f, 0.0f );
			const simd_float3 invIrBxT2 = ( invMassB > 0.0f ) ? lw_detail::lwApplyWorldInvInertia( rotB, sB, rBxT2 )
															  : simd_make_float3( 0.0f, 0.0f, 0.0f );
			const float kT2 =
				invMassA + invMassB + lw_detail::lwDot3( rAxT2, invIrAxT2 ) + lw_detail::lwDot3( rBxT2, invIrBxT2 );

			const float oldT1 = c.impulsesAndRestitution.y;
			const float oldT2 = c.impulsesAndRestitution.z;
			float trialT1 = ( kT1 > 1.0e-12f ) ? ( oldT1 - vt1 / kT1 ) : oldT1;
			float trialT2 = ( kT2 > 1.0e-12f ) ? ( oldT2 - vt2 / kT2 ) : oldT2;

			const float maxF = mu * newN;
			const float magSq = trialT1 * trialT1 + trialT2 * trialT2;
			if ( magSq > maxF * maxF ) {
				const float mag = std::sqrt( magSq );
				const float scale = ( mag > 1.0e-15f ) ? ( maxF / mag ) : 0.0f;
				trialT1 *= scale;
				trialT2 *= scale;
			}
			const float dT1 = trialT1 - oldT1;
			const float dT2 = trialT2 - oldT2;
			c.impulsesAndRestitution.y = trialT1;
			c.impulsesAndRestitution.z = trialT2;

			const simd_float3 pT = t1 * dT1 + t2 * dT2;
			if ( invMassA > 0.0f ) {
				vA += pT * invMassA;
				wA += invIrAxT1 * dT1 + invIrAxT2 * dT2;
			}
			if ( invMassB > 0.0f ) {
				vB -= pT * invMassB;
				wB -= invIrBxT1 * dT1 + invIrBxT2 * dT2;
			}
		}

		if ( invMassA > 0.0f ) {
			bA.velAndInvMass = simd_make_float4( vA.x, vA.y, vA.z, invMassA );
			bA.angVelAndFriction = simd_make_float4( wA.x, wA.y, wA.z, bA.angVelAndFriction.w );
		}
		if ( invMassB > 0.0f ) {
			bB.velAndInvMass = simd_make_float4( vB.x, vB.y, vB.z, invMassB );
			bB.angVelAndFriction = simd_make_float4( wB.x, wB.y, wB.z, bB.angVelAndFriction.w );
		}
	}

public:
	explicit LargeWorldIslandController( const DeterministicLargeWorldGpuPhysicsConfig& cfg = {},
										 uint32_t reserveBodies = 256u,
										 uint32_t reserveContacts = 2048u )
		: cfg_( cfg ) {
		const uint32_t capB = std::max<uint32_t>( 1u, reserveBodies );
		const uint32_t capC = std::max<uint32_t>( 1u, reserveContacts );
		worldCoords_.resize( capB );
		localBodies_.resize( capB );
		shapes_.resize( capB );
		preStepLocalPos_.resize( capB );
		bodyClaims_.resize( capB, kLargeWorldUncolored );
		contacts_.resize( capC );
	}

	void setIslandOriginMeters( const LargeWorldDouble3& originWorldM ) noexcept {
		islandOrigin_ = LargeWorldCoord::fromWorldMeters( originWorldM, cfg_.sectorMeters );
	}

	[[nodiscard]] const LargeWorldCoord& islandOrigin() const noexcept { return islandOrigin_; }
	[[nodiscard]] uint32_t bodyCount() const noexcept { return bodyCount_; }
	[[nodiscard]] uint32_t activeContactCount() const noexcept { return activeContactCount_; }
	[[nodiscard]] uint32_t contactOverflowCount() const noexcept { return contactOverflowCount_; }
	[[nodiscard]] const GpuStateHashResult& lastStateHash() const noexcept { return lastHash_; }

	void clearBodies() noexcept {
		bodyCount_ = 0u;
		activeContactCount_ = 0u;
		contactOverflowCount_ = 0u;
	}

	[[nodiscard]] uint32_t addBody( const LargeWorldDouble3& worldPosM,
									const GpuRigidBodyState& localStateTemplate,
									const GpuRigidBodyShape& shape ) noexcept {
		if ( bodyCount_ >= static_cast<uint32_t>( worldCoords_.size() ) ) {
			return kLargeWorldUncolored;
		}
		const uint32_t idx = bodyCount_++;
		worldCoords_[idx] = LargeWorldCoord::fromWorldMeters( worldPosM, cfg_.sectorMeters );
		GpuRigidBodyState st = localStateTemplate;
		const simd_float3 loc = worldCoords_[idx].relativeFloat3( islandOrigin_, cfg_.sectorMeters );
		st.posAndRadius = simd_make_float4( loc.x, loc.y, loc.z, localStateTemplate.posAndRadius.w );
		localBodies_[idx] = st;
		shapes_[idx] = shape;
		return idx;
	}

	[[nodiscard]] const LargeWorldCoord& worldCoord( uint32_t idx ) const noexcept { return worldCoords_[idx]; }
	[[nodiscard]] LargeWorldDouble3 worldPositionMeters( uint32_t idx ) const noexcept {
		return worldCoords_[idx].toWorldMeters( cfg_.sectorMeters );
	}
	[[nodiscard]] LargeWorldDouble3 relativeToOriginMeters( uint32_t idx ) const noexcept {
		return worldCoords_[idx].relativeMeters( islandOrigin_, cfg_.sectorMeters );
	}
	[[nodiscard]] const GpuRigidBodyState& localBody( uint32_t idx ) const noexcept { return localBodies_[idx]; }
	[[nodiscard]] std::span<const GpuDeterministicContact> activeContacts() const noexcept {
		return std::span<const GpuDeterministicContact>( contacts_.data(), activeContactCount_ );
	}

	// Zero-allocation FP64-anchored island-local float3 step.
	void stepIslandLocal( float dtS ) noexcept {
		ORRA_LW_NO_FP_CONTRACT
		if ( bodyCount_ == 0u || dtS <= 0.0f ) {
			return;
		}

		// 1. Project exact FP64 + int64 sector coordinates into island-local float3 and integrate forces.
		const float linDamp = 1.0f / ( 1.0f + cfg_.linearDamping * dtS );
		const float angDamp = 1.0f / ( 1.0f + cfg_.angularDamping * dtS );
		for ( uint32_t i = 0u; i < bodyCount_; ++i ) {
			const simd_float3 loc = worldCoords_[i].relativeFloat3( islandOrigin_, cfg_.sectorMeters );
			preStepLocalPos_[i] = loc;
			localBodies_[i].posAndRadius = simd_make_float4( loc.x, loc.y, loc.z, localBodies_[i].posAndRadius.w );
			if ( localBodies_[i].velAndInvMass.w > 0.0f ) {
				localBodies_[i].velAndInvMass.x *= linDamp;
				localBodies_[i].velAndInvMass.y *= linDamp;
				localBodies_[i].velAndInvMass.z = ( localBodies_[i].velAndInvMass.z + cfg_.gravityZ * dtS ) * linDamp;
				localBodies_[i].angVelAndFriction.x *= angDamp;
				localBodies_[i].angVelAndFriction.y *= angDamp;
				localBodies_[i].angVelAndFriction.z *= angDamp;
			}
		}

		// 2. Deterministic canonical narrowphase (bodyA < bodyB) using exact shared lwCollideBodiesLocal().
		const uint32_t maxC = static_cast<uint32_t>( contacts_.size() );
		activeContactCount_ = 0u;
		contactOverflowCount_ = 0u;
		for ( uint32_t i = 0u; i < bodyCount_; ++i ) {
			for ( uint32_t j = i + 1u; j < bodyCount_; ++j ) {
				if ( localBodies_[i].velAndInvMass.w <= 0.0f && localBodies_[j].velAndInvMass.w <= 0.0f ) {
					continue;
				}
				simd_float3 nBA{};
				simd_float3 pt{};
				float pen = 0.0f;
				uint32_t feat = 0u;
				if ( lw_detail::lwCollideBodiesLocal( localBodies_[i], shapes_[i], localBodies_[j], shapes_[j],
													  cfg_.speculativeMarginM, nBA, pt, pen, feat ) ) {
					if ( activeContactCount_ < maxC ) {
						GpuDeterministicContact c{};
						c.bodyA = i;
						c.bodyB = j;
						c.featureKey = feat;
						c.color = kLargeWorldUncolored;
						c.pointAndPenetration = simd_make_float4( pt.x, pt.y, pt.z, pen );
						const float combMu = std::sqrt(
							std::max( 0.0f, localBodies_[i].angVelAndFriction.w * localBodies_[j].angVelAndFriction.w ) );
						const float combRest = std::max( shapes_[i].halfExtentsAndRestitution.w,
														 shapes_[j].halfExtentsAndRestitution.w );
						c.normalAndFriction = simd_make_float4( nBA.x, nBA.y, nBA.z, combMu );
						c.impulsesAndRestitution = simd_make_float4( 0.0f, 0.0f, 0.0f, combRest );
						contacts_[activeContactCount_++] = c;
					} else {
						++contactOverflowCount_;
					}
				}
			}
		}

		// 3. Canonical sort by (bodyA, bodyB, featureKey) — strictly in-place, zero alloc.
		if ( cfg_.enableCanonicalContactSort && activeContactCount_ > 1u ) {
			std::sort( contacts_.begin(), contacts_.begin() + static_cast<std::ptrdiff_t>( activeContactCount_ ),
					   []( const GpuDeterministicContact& a, const GpuDeterministicContact& b ) noexcept {
						   if ( a.bodyA != b.bodyA ) {
							   return a.bodyA < b.bodyA;
						   }
						   if ( a.bodyB != b.bodyB ) {
							   return a.bodyB < b.bodyB;
						   }
						   return a.featureKey < b.featureKey;
					   } );
		}

		// 4. Deterministic canonical min-index MIS graph coloring (identical to GPU!).
		const uint32_t colorRounds = std::min( cfg_.graphColorRounds, kLargeWorldMaxGraphColors );
		for ( uint32_t col = 0u; col < colorRounds; ++col ) {
			for ( uint32_t bi = 0u; bi < bodyCount_; ++bi ) {
				bodyClaims_[bi] = kLargeWorldUncolored;
			}
			for ( uint32_t ci = 0u; ci < activeContactCount_; ++ci ) {
				const GpuDeterministicContact& c = contacts_[ci];
				if ( c.color != kLargeWorldUncolored ) {
					continue;
				}
				if ( localBodies_[c.bodyA].velAndInvMass.w > 0.0f ) {
					bodyClaims_[c.bodyA] = std::min( bodyClaims_[c.bodyA], ci );
				}
				if ( localBodies_[c.bodyB].velAndInvMass.w > 0.0f ) {
					bodyClaims_[c.bodyB] = std::min( bodyClaims_[c.bodyB], ci );
				}
			}
			for ( uint32_t ci = 0u; ci < activeContactCount_; ++ci ) {
				GpuDeterministicContact& c = contacts_[ci];
				if ( c.color != kLargeWorldUncolored ) {
					continue;
				}
				const bool dynA = ( localBodies_[c.bodyA].velAndInvMass.w > 0.0f );
				const bool dynB = ( localBodies_[c.bodyB].velAndInvMass.w > 0.0f );
				if ( ( !dynA || bodyClaims_[c.bodyA] == ci ) && ( !dynB || bodyClaims_[c.bodyB] == ci ) ) {
					c.color = col;
				}
			}
		}
		for ( uint32_t ci = 0u; ci < activeContactCount_; ++ci ) {
			if ( contacts_[ci].color == kLargeWorldUncolored ) {
				contacts_[ci].color = kLargeWorldJacobiFallbackColor;
			}
		}

		// 5. Graph-colored sequential impulse solve.
		for ( uint32_t iter = 0u; iter < cfg_.solverIterations; ++iter ) {
			for ( uint32_t col = 0u; col <= colorRounds; ++col ) {
				const uint32_t targetCol = ( col < colorRounds ) ? col : kLargeWorldJacobiFallbackColor;
				for ( uint32_t ci = 0u; ci < activeContactCount_; ++ci ) {
					GpuDeterministicContact& c = contacts_[ci];
					if ( c.color != targetCol ) {
						continue;
					}
					solveContactCpuParity( c, localBodies_[c.bodyA], shapes_[c.bodyA], localBodies_[c.bodyB],
										   shapes_[c.bodyB], dtS, cfg_.penetrationSlopM,
										   cfg_.positionProjectionFraction );
				}
			}
		}

		// 6. Symplectic integration in island-local float3 + exact commit back to FP64 LargeWorldCoord!
		for ( uint32_t i = 0u; i < bodyCount_; ++i ) {
			GpuRigidBodyState& b = localBodies_[i];
			if ( b.velAndInvMass.w <= 0.0f ) {
				continue;
			}
			const GpuRigidBodyShape& s = shapes_[i];
			b.posAndRadius.x += b.velAndInvMass.x * dtS;
			b.posAndRadius.y += b.velAndInvMass.y * dtS;
			b.posAndRadius.z += b.velAndInvMass.z * dtS;

			const simd_float3 halfRot =
				simd_make_float3( 0.5f * dtS * b.angVelAndFriction.x, 0.5f * dtS * b.angVelAndFriction.y,
								  0.5f * dtS * b.angVelAndFriction.z );
			b.quat = lw_detail::lwQuatNormalize( lw_detail::lwQuatMul( lw_detail::lwQuatExpHalf( halfRot ), b.quat ) );

			if ( cfg_.enableGroundPlane ) {
				float supportZ = s.halfExtentsAndRestitution.x;
				if ( lw_detail::lwShapeKind( s ) == LargeWorldShapeBox ) {
					const lw_detail::LwMat3 R = lw_detail::lwQuatToMat3( b.quat );
					supportZ = std::abs( R.c0.z ) * s.halfExtentsAndRestitution.x +
							   std::abs( R.c1.z ) * s.halfExtentsAndRestitution.y +
							   std::abs( R.c2.z ) * s.halfExtentsAndRestitution.z;
				}
				const float minZ = cfg_.groundPlaneZ + supportZ;
				if ( b.posAndRadius.z < minZ ) {
					b.posAndRadius.z = minZ;
					const float vz = b.velAndInvMass.z;
					if ( vz < 0.0f ) {
						const float rest = std::max( s.halfExtentsAndRestitution.w, cfg_.groundRestitution );
						const float postVz = ( vz < -1.0f ) ? ( -rest * vz ) : 0.0f;
						const float normalDv = postVz - vz;
						b.velAndInvMass.z = postVz;
						const float mu = std::sqrt( std::max( 0.0f, b.angVelAndFriction.w * cfg_.groundFriction ) );
						const float maxTangDv = mu * normalDv;
						const float vx = b.velAndInvMass.x;
						const float vy = b.velAndInvMass.y;
						const float speedSq = vx * vx + vy * vy;
						if ( speedSq > 1.0e-12f && maxTangDv > 0.0f ) {
							const float speed = std::sqrt( speedSq );
							const float scale = std::max( 0.0f, 1.0f - maxTangDv / speed );
							b.velAndInvMass.x = vx * scale;
							b.velAndInvMass.y = vy * scale;
						}
					}
				}
			}

			const simd_float3 newLocalPos = simd_make_float3( b.posAndRadius.x, b.posAndRadius.y, b.posAndRadius.z );
			const simd_float3 deltaLocal = newLocalPos - preStepLocalPos_[i];
			worldCoords_[i].addLocalDelta( deltaLocal, cfg_.sectorMeters );
		}

		lastHash_ = computeCpuBodyStateHash64( std::span<const GpuRigidBodyState>( localBodies_.data(), bodyCount_ ) );
	}
};

// ============================================================================
// Live Metal 3.1 Zero-CPU-Roundtrip Full GPU-Resident Pipeline Runner
// ============================================================================
#ifdef __OBJC__

namespace lw_metal_detail {

inline bool readTextFileWithFallbacks( std::string_view relPath, std::string& outText ) {
	const std::array<std::string, 3> candidates{
		std::string( relPath ),
		std::string( "OrraMetal/" ) + std::string( relPath ),
		std::string( "../" ) + std::string( relPath ),
	};
	for ( const std::string& p : candidates ) {
		std::ifstream f( p, std::ios::binary );
		if ( f.good() ) {
			outText.assign( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
			return true;
		}
	}
	return false;
}

[[nodiscard]] inline id<MTLLibrary> compileDeterministicLargeWorldMetalLibrary( id<MTLDevice> gpu,
																				std::string& outError ) {
	std::string headerSrc;
	std::string metalSrc;
	if ( !readTextFileWithFallbacks( "Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.h", headerSrc ) ) {
		outError = "Failed to read DeterministicLargeWorldGpuPhysics.h";
		return nil;
	}
	if ( !readTextFileWithFallbacks( "Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.metal", metalSrc ) ) {
		outError = "Failed to read DeterministicLargeWorldGpuPhysics.metal";
		return nil;
	}
	if ( headerSrc.starts_with( "#pragma once" ) ) {
		const size_t nl = headerSrc.find( '\n' );
		if ( nl != std::string::npos ) {
			headerSrc.erase( 0u, nl + 1u );
		}
	}
	const std::string combined = headerSrc + "\n#line 1\n" + metalSrc + "\n";

	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	}
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif
	NSError* err = nil;
	NSString* nsSrc = [[NSString alloc] initWithBytes:combined.data()
											   length:combined.size()
											 encoding:NSUTF8StringEncoding];
	id<MTLLibrary> lib = [gpu newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		outError = ( err != nil && err.localizedDescription != nil ) ? err.localizedDescription.UTF8String
																	 : "Unknown Metal compilation error";
	}
	return lib;
}

} // namespace lw_metal_detail

class DeterministicLargeWorldGpuRunner {
	DeterministicLargeWorldGpuPhysicsConfig cfg_{};
	DeterministicLargeWorldGpuMemoryPlan memPlan_{};
	uint32_t activeBodyCount_ = 0u;
	uint64_t gpuBufferAllocCount_ = 0ull;
	bool initialized_ = false;

	id<MTLDevice> gpu_ = nil;
	id<MTLLibrary> library_ = nil;

	// Compute pipelines
	id<MTLComputePipelineState> psoInitStep_ = nil;
	id<MTLComputePipelineState> psoIntegrateForces_ = nil;
	id<MTLComputePipelineState> psoMortonAabbs_ = nil;
	id<MTLComputePipelineState> psoRadixHist_ = nil;
	id<MTLComputePipelineState> psoScanL1_ = nil;
	id<MTLComputePipelineState> psoScanL2_ = nil;
	id<MTLComputePipelineState> psoScanAdd_ = nil;
	id<MTLComputePipelineState> psoRadixScatter_ = nil;
	id<MTLComputePipelineState> psoLbvhInitLeaves_ = nil;
	id<MTLComputePipelineState> psoLbvhBuildLevel_ = nil;
	id<MTLComputePipelineState> psoLbvhNarrowphase_ = nil;
	id<MTLComputePipelineState> psoPrepareContactSort_ = nil;
	id<MTLComputePipelineState> psoBuildContactKeysLo_ = nil;
	id<MTLComputePipelineState> psoExtractContactKeysHi_ = nil;
	id<MTLComputePipelineState> psoGatherContacts_ = nil;
	id<MTLComputePipelineState> psoClearClaims_ = nil;
	id<MTLComputePipelineState> psoGraphColorClaim_ = nil;
	id<MTLComputePipelineState> psoGraphColorCommit_ = nil;
	id<MTLComputePipelineState> psoAssignJacobi_ = nil;
	id<MTLComputePipelineState> psoBuildContactColorKeys_ = nil;
	id<MTLComputePipelineState> psoGatherColorContacts_ = nil;
	id<MTLComputePipelineState> psoPrepareColorSolverArgs_ = nil;
	id<MTLComputePipelineState> psoSolveColor_ = nil;
	id<MTLComputePipelineState> psoSolveJacobi_ = nil;
	id<MTLComputePipelineState> psoApplyJacobi_ = nil;
	id<MTLComputePipelineState> psoIntegratePos_ = nil;
	id<MTLComputePipelineState> psoHashBlocks_ = nil;
	id<MTLComputePipelineState> psoFinalizeHash_ = nil;

	// Preallocated GPU buffers (zero runtime allocations!)
	id<MTLBuffer> bodiesBuf_ = nil;
	id<MTLBuffer> shapesBuf_ = nil;
	id<MTLBuffer> bodyAabbsBuf_ = nil;
	id<MTLBuffer> lbvhNodesBuf_ = nil;
	id<MTLBuffer> rawContactsBuf_ = nil;
	id<MTLBuffer> sortedContactsBuf_ = nil;
	id<MTLBuffer> keysBufA_ = nil;
	id<MTLBuffer> keysBufB_ = nil;
	id<MTLBuffer> valsBufA_ = nil;
	id<MTLBuffer> valsBufB_ = nil;
	id<MTLBuffer> localRanksBuf_ = nil;
	id<MTLBuffer> histBuf_ = nil;
	id<MTLBuffer> scannedHistBuf_ = nil;
	id<MTLBuffer> blockSumsBuf_ = nil;
	id<MTLBuffer> bodyClaimsBuf_ = nil;
	id<MTLBuffer> jacobiAccumBuf_ = nil;
	id<MTLBuffer> countersBuf_ = nil;
	id<MTLBuffer> bodySortRuntimeBuf_ = nil;
	id<MTLBuffer> contactSortRuntimeBuf_ = nil;
	id<MTLBuffer> colorRangesBuf_ = nil;
	id<MTLBuffer> indirectArgsBuf_ = nil;
	id<MTLBuffer> hashBlockBuf_ = nil;
	id<MTLBuffer> hashNonFinBlockBuf_ = nil;
	id<MTLBuffer> hashResultBuf_ = nil;
	size_t sortMaxAllocated_ = 0u;
	size_t scanL1Allocated_ = 0u;
	std::vector<GpuRigidBodyState> preStepSnapshot_{};

#if __has_feature( objc_arc )
	bool makePso( NSString* fnName, __strong id<MTLComputePipelineState>& outPso, std::string& outError ) {
#else
	bool makePso( NSString* fnName, id<MTLComputePipelineState>& outPso, std::string& outError ) {
#endif
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			outError = std::string( "Missing Metal kernel function: " ) + fnName.UTF8String;
			return false;
		}
		NSError* err = nil;
		outPso = [gpu_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			outError = std::string( "Failed to build PSO for " ) + fnName.UTF8String + ": " +
					   ( ( err != nil && err.localizedDescription != nil ) ? err.localizedDescription.UTF8String
																		   : "unknown error" );
			return false;
		}
		return true;
	}

	void encodeDirectRadixPasses( id<MTLComputeCommandEncoder> enc,
								  uint32_t numPasses,
								  uint32_t numBlocks,
								  uint32_t scanL1Blocks ) const noexcept {
		const MTLSize tg256 = MTLSizeMake( kLargeWorldThreadgroupSize, 1u, 1u );
		for ( uint32_t pass = 0u; pass < numPasses; ++pass ) {
			const uint32_t shift = pass * kLargeWorldRadixBits;
			const bool even = ( ( pass & 1u ) == 0u );
			id<MTLBuffer> kIn = even ? keysBufA_ : keysBufB_;
			id<MTLBuffer> vIn = even ? valsBufA_ : valsBufB_;
			id<MTLBuffer> kOut = even ? keysBufB_ : keysBufA_;
			id<MTLBuffer> vOut = even ? valsBufB_ : valsBufA_;

			[enc setComputePipelineState:psoRadixHist_];
			[enc setBuffer:kIn offset:0u atIndex:0u];
			[enc setBuffer:histBuf_ offset:0u atIndex:1u];
			[enc setBuffer:localRanksBuf_ offset:0u atIndex:2u];
			[enc setBuffer:bodySortRuntimeBuf_ offset:0u atIndex:3u];
			[enc setBytes:&shift length:sizeof( shift ) atIndex:4u];
			[enc dispatchThreadgroups:MTLSizeMake( numBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoScanL1_];
			[enc setBuffer:histBuf_ offset:0u atIndex:0u];
			[enc setBuffer:scannedHistBuf_ offset:0u atIndex:1u];
			[enc setBuffer:blockSumsBuf_ offset:0u atIndex:2u];
			[enc setBuffer:bodySortRuntimeBuf_ offset:0u atIndex:3u];
			[enc dispatchThreadgroups:MTLSizeMake( scanL1Blocks, 1u, 1u ) threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoScanL2_];
			[enc setBuffer:blockSumsBuf_ offset:0u atIndex:0u];
			[enc setBuffer:bodySortRuntimeBuf_ offset:0u atIndex:1u];
			[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoScanAdd_];
			[enc setBuffer:scannedHistBuf_ offset:0u atIndex:0u];
			[enc setBuffer:blockSumsBuf_ offset:0u atIndex:1u];
			[enc setBuffer:bodySortRuntimeBuf_ offset:0u atIndex:2u];
			[enc dispatchThreadgroups:MTLSizeMake( scanL1Blocks, 1u, 1u ) threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoRadixScatter_];
			[enc setBuffer:kIn offset:0u atIndex:0u];
			[enc setBuffer:vIn offset:0u atIndex:1u];
			[enc setBuffer:localRanksBuf_ offset:0u atIndex:2u];
			[enc setBuffer:scannedHistBuf_ offset:0u atIndex:3u];
			[enc setBuffer:kOut offset:0u atIndex:4u];
			[enc setBuffer:vOut offset:0u atIndex:5u];
			[enc setBuffer:bodySortRuntimeBuf_ offset:0u atIndex:6u];
			[enc setBytes:&shift length:sizeof( shift ) atIndex:7u];
			[enc dispatchThreadgroups:MTLSizeMake( numBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];
		}
	}

	void encodeIndirectContactRadixPasses( id<MTLComputeCommandEncoder> enc, uint32_t numPasses ) const noexcept {
		const MTLSize tg256 = MTLSizeMake( kLargeWorldThreadgroupSize, 1u, 1u );
		const NSUInteger offElems = kLwIndirectContactElems * sizeof( GpuIndirectDispatchArgs );
		const NSUInteger offScanL1 = kLwIndirectContactScanL1 * sizeof( GpuIndirectDispatchArgs );
		const NSUInteger offScanL2 = kLwIndirectContactScanL2 * sizeof( GpuIndirectDispatchArgs );

		for ( uint32_t pass = 0u; pass < numPasses; ++pass ) {
			const uint32_t shift = pass * kLargeWorldRadixBits;
			const bool even = ( ( pass & 1u ) == 0u );
			id<MTLBuffer> kIn = even ? keysBufA_ : keysBufB_;
			id<MTLBuffer> vIn = even ? valsBufA_ : valsBufB_;
			id<MTLBuffer> kOut = even ? keysBufB_ : keysBufA_;
			id<MTLBuffer> vOut = even ? valsBufB_ : valsBufA_;

			[enc setComputePipelineState:psoRadixHist_];
			[enc setBuffer:kIn offset:0u atIndex:0u];
			[enc setBuffer:histBuf_ offset:0u atIndex:1u];
			[enc setBuffer:localRanksBuf_ offset:0u atIndex:2u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
			[enc setBytes:&shift length:sizeof( shift ) atIndex:4u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offElems
								  threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoScanL1_];
			[enc setBuffer:histBuf_ offset:0u atIndex:0u];
			[enc setBuffer:scannedHistBuf_ offset:0u atIndex:1u];
			[enc setBuffer:blockSumsBuf_ offset:0u atIndex:2u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offScanL1
								  threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoScanL2_];
			[enc setBuffer:blockSumsBuf_ offset:0u atIndex:0u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:1u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offScanL2
								  threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoScanAdd_];
			[enc setBuffer:scannedHistBuf_ offset:0u atIndex:0u];
			[enc setBuffer:blockSumsBuf_ offset:0u atIndex:1u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:2u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offScanL1
								  threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoRadixScatter_];
			[enc setBuffer:kIn offset:0u atIndex:0u];
			[enc setBuffer:vIn offset:0u atIndex:1u];
			[enc setBuffer:localRanksBuf_ offset:0u atIndex:2u];
			[enc setBuffer:scannedHistBuf_ offset:0u atIndex:3u];
			[enc setBuffer:kOut offset:0u atIndex:4u];
			[enc setBuffer:vOut offset:0u atIndex:5u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:6u];
			[enc setBytes:&shift length:sizeof( shift ) atIndex:7u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offElems
								  threadsPerThreadgroup:tg256];
		}
	}

public:
	bool initialize( id<MTLDevice> gpu,
					 const DeterministicLargeWorldGpuPhysicsConfig& cfg,
					 id<MTLLibrary> precompiledLib,
					 std::string& outError ) {
		initialized_ = false;
		gpu_ = gpu;
		cfg_ = cfg;
		memPlan_ = computeDeterministicLargeWorldMemoryPlan( cfg );
		if ( gpu_ == nil ) {
			outError = "Null MTLDevice";
			return false;
		}
		library_ = ( precompiledLib != nil )
					   ? precompiledLib
					   : lw_metal_detail::compileDeterministicLargeWorldMetalLibrary( gpu_, outError );
		if ( library_ == nil ) {
			return false;
		}

		if ( !makePso( @"gpuInitBodyStepAndCounters", psoInitStep_, outError ) ||
			 !makePso( @"gpuIntegrateForces", psoIntegrateForces_, outError ) ||
			 !makePso( @"gpuComputeMortonAndAabbs", psoMortonAabbs_, outError ) ||
			 !makePso( @"gpuRadixBlockHistogram", psoRadixHist_, outError ) ||
			 !makePso( @"gpuScanExclusiveBlock", psoScanL1_, outError ) ||
			 !makePso( @"gpuScanExclusiveSingleBlock", psoScanL2_, outError ) ||
			 !makePso( @"gpuScanAddBlockOffsets", psoScanAdd_, outError ) ||
			 !makePso( @"gpuRadixScatter", psoRadixScatter_, outError ) ||
			 !makePso( @"gpuLbvhInitLeaves", psoLbvhInitLeaves_, outError ) ||
			 !makePso( @"gpuLbvhBuildLevel", psoLbvhBuildLevel_, outError ) ||
			 !makePso( @"gpuLbvhNarrowphase", psoLbvhNarrowphase_, outError ) ||
			 !makePso( @"gpuPrepareContactSortArgs", psoPrepareContactSort_, outError ) ||
			 !makePso( @"gpuBuildContactSortKeysLo", psoBuildContactKeysLo_, outError ) ||
			 !makePso( @"gpuExtractContactKeysHi", psoExtractContactKeysHi_, outError ) ||
			 !makePso( @"gpuGatherSortedContacts", psoGatherContacts_, outError ) ||
			 !makePso( @"gpuClearBodyClaims", psoClearClaims_, outError ) ||
			 !makePso( @"gpuGraphColorClaim", psoGraphColorClaim_, outError ) ||
			 !makePso( @"gpuGraphColorCommit", psoGraphColorCommit_, outError ) ||
			 !makePso( @"gpuAssignJacobiFallback", psoAssignJacobi_, outError ) ||
			 !makePso( @"gpuBuildContactColorKeys", psoBuildContactColorKeys_, outError ) ||
			 !makePso( @"gpuGatherColorCompactedContacts", psoGatherColorContacts_, outError ) ||
			 !makePso( @"gpuPrepareColorSolverArgs", psoPrepareColorSolverArgs_, outError ) ||
			 !makePso( @"gpuSolveContactColor", psoSolveColor_, outError ) ||
			 !makePso( @"gpuSolveContactsJacobiFallback", psoSolveJacobi_, outError ) ||
			 !makePso( @"gpuApplyJacobiAccum", psoApplyJacobi_, outError ) ||
			 !makePso( @"gpuIntegratePositions", psoIntegratePos_, outError ) ||
			 !makePso( @"gpuHashBodiesPerBlock", psoHashBlocks_, outError ) ||
			 !makePso( @"gpuFinalizeStateHash", psoFinalizeHash_, outError ) ) {
			return false;
		}

		const size_t nBodies = static_cast<size_t>( cfg_.maxBodies );
		const size_t nContacts = static_cast<size_t>( cfg_.maxContacts );
		const size_t nSortMax = std::max( nBodies, nContacts );
		const size_t leafBase = static_cast<size_t>( std::bit_ceil( std::max<uint32_t>( 1u, cfg_.maxBodies ) ) );
		const size_t maxBlocks = std::max<size_t>( 1u, ( nSortMax + 255u ) / 256u );
		const size_t histSlots = std::max<size_t>( 16u, maxBlocks * kLargeWorldRadixBuckets );
		const size_t maxScanL1Blocks = std::max<size_t>( 512u, ( histSlots + 511u ) / 512u );
		const size_t hashBlocks = std::max<size_t>( 1u, ( nBodies + 255u ) / 256u );
		sortMaxAllocated_ = nSortMax;
		scanL1Allocated_ = maxScanL1Blocks;

		gpuBufferAllocCount_ = 0ull;
		auto allocShared = [&]( size_t bytes ) -> id<MTLBuffer> {
			++gpuBufferAllocCount_;
			return [gpu_ newBufferWithLength:std::max<size_t>( 16u, bytes ) options:MTLResourceStorageModeShared];
		};
		auto allocPrivate = [&]( size_t bytes ) -> id<MTLBuffer> {
			++gpuBufferAllocCount_;
			return [gpu_ newBufferWithLength:std::max<size_t>( 16u, bytes ) options:MTLResourceStorageModePrivate];
		};

		bodiesBuf_ = allocShared( nBodies * sizeof( GpuRigidBodyState ) );
		shapesBuf_ = allocShared( nBodies * sizeof( GpuRigidBodyShape ) );
		bodyAabbsBuf_ = allocPrivate( nBodies * sizeof( GpuLbvhNode ) );
		lbvhNodesBuf_ = allocPrivate( 2u * leafBase * sizeof( GpuLbvhNode ) );
		rawContactsBuf_ = allocPrivate( nContacts * sizeof( GpuDeterministicContact ) );
		sortedContactsBuf_ = allocPrivate( nContacts * sizeof( GpuDeterministicContact ) );
		keysBufA_ = allocPrivate( nSortMax * sizeof( uint32_t ) );
		keysBufB_ = allocPrivate( nSortMax * sizeof( uint32_t ) );
		valsBufA_ = allocPrivate( nSortMax * sizeof( uint32_t ) );
		valsBufB_ = allocPrivate( nSortMax * sizeof( uint32_t ) );
		localRanksBuf_ = allocPrivate( nSortMax * sizeof( uint32_t ) );
		histBuf_ = allocPrivate( histSlots * sizeof( uint32_t ) );
		scannedHistBuf_ = allocPrivate( histSlots * sizeof( uint32_t ) );
		blockSumsBuf_ = allocPrivate( maxScanL1Blocks * sizeof( uint32_t ) );
		bodyClaimsBuf_ = allocPrivate( nBodies * sizeof( uint32_t ) );
		jacobiAccumBuf_ = allocPrivate( nBodies * 6u * sizeof( int32_t ) );
		countersBuf_ = allocShared( sizeof( GpuLargeWorldCounters ) );
		bodySortRuntimeBuf_ = allocPrivate( sizeof( GpuRadixRuntimeState ) );
		contactSortRuntimeBuf_ = allocPrivate( sizeof( GpuRadixRuntimeState ) );
		colorRangesBuf_ = allocPrivate( sizeof( GpuColorRangeState ) );
		indirectArgsBuf_ = allocPrivate( kLwIndirectSlotCount * sizeof( GpuIndirectDispatchArgs ) );
		hashBlockBuf_ = allocPrivate( hashBlocks * sizeof( uint64_t ) );
		hashNonFinBlockBuf_ = allocPrivate( hashBlocks * sizeof( uint32_t ) );
		hashResultBuf_ = allocShared( sizeof( GpuStateHashResult ) );

		if ( bodiesBuf_ == nil || shapesBuf_ == nil || bodyAabbsBuf_ == nil || lbvhNodesBuf_ == nil ||
			 rawContactsBuf_ == nil || sortedContactsBuf_ == nil || keysBufA_ == nil || keysBufB_ == nil ||
			 valsBufA_ == nil || valsBufB_ == nil || localRanksBuf_ == nil || histBuf_ == nil ||
			 scannedHistBuf_ == nil || blockSumsBuf_ == nil || bodyClaimsBuf_ == nil || jacobiAccumBuf_ == nil ||
			 countersBuf_ == nil || bodySortRuntimeBuf_ == nil || contactSortRuntimeBuf_ == nil ||
			 colorRangesBuf_ == nil || indirectArgsBuf_ == nil || hashBlockBuf_ == nil ||
			 hashNonFinBlockBuf_ == nil || hashResultBuf_ == nil ) {
			outError = "Failed to allocate GPU buffers for DeterministicLargeWorldGpuRunner";
			return false;
		}
		initialized_ = true;
		return true;
	}

	// Host grow hook when contactOverflowCount > 0 so contacts are NEVER silently dropped.
	bool ensureContactCapacity( uint32_t requiredContacts, std::string& outError ) {
		if ( !initialized_ || gpu_ == nil ) {
			outError = "DeterministicLargeWorldGpuRunner not initialized";
			return false;
		}
		if ( requiredContacts <= cfg_.maxContacts ) {
			return true;
		}
		const uint32_t newContacts = std::max( requiredContacts, cfg_.maxContacts * 2u );
		const size_t nContacts = static_cast<size_t>( newContacts );
		const size_t nSortMax = std::max<size_t>( cfg_.maxBodies, nContacts );
		const size_t maxBlocks = std::max<size_t>( 1u, ( nSortMax + 255u ) / 256u );
		const size_t histSlots = std::max<size_t>( 16u, maxBlocks * kLargeWorldRadixBuckets );
		const size_t maxScanL1Blocks = std::max<size_t>( 512u, ( histSlots + 511u ) / 512u );

		auto allocPrivate = [&]( size_t bytes ) -> id<MTLBuffer> {
			++gpuBufferAllocCount_;
			return [gpu_ newBufferWithLength:std::max<size_t>( 16u, bytes ) options:MTLResourceStorageModePrivate];
		};

		id<MTLBuffer> newRaw = allocPrivate( nContacts * sizeof( GpuDeterministicContact ) );
		id<MTLBuffer> newSorted = allocPrivate( nContacts * sizeof( GpuDeterministicContact ) );
		if ( newRaw == nil || newSorted == nil ) {
			outError = "Failed growing contact buffers for DeterministicLargeWorldGpuRunner";
			return false;
		}
		rawContactsBuf_ = newRaw;
		sortedContactsBuf_ = newSorted;

		if ( nSortMax > sortMaxAllocated_ ) {
			id<MTLBuffer> kA = allocPrivate( nSortMax * sizeof( uint32_t ) );
			id<MTLBuffer> kB = allocPrivate( nSortMax * sizeof( uint32_t ) );
			id<MTLBuffer> vA = allocPrivate( nSortMax * sizeof( uint32_t ) );
			id<MTLBuffer> vB = allocPrivate( nSortMax * sizeof( uint32_t ) );
			id<MTLBuffer> lr = allocPrivate( nSortMax * sizeof( uint32_t ) );
			id<MTLBuffer> hB = allocPrivate( histSlots * sizeof( uint32_t ) );
			id<MTLBuffer> sH = allocPrivate( histSlots * sizeof( uint32_t ) );
			if ( kA == nil || kB == nil || vA == nil || vB == nil || lr == nil || hB == nil || sH == nil ) {
				outError = "Failed growing radix sort buffers for DeterministicLargeWorldGpuRunner";
				return false;
			}
			keysBufA_ = kA;
			keysBufB_ = kB;
			valsBufA_ = vA;
			valsBufB_ = vB;
			localRanksBuf_ = lr;
			histBuf_ = hB;
			scannedHistBuf_ = sH;
			sortMaxAllocated_ = nSortMax;
		}
		if ( maxScanL1Blocks > scanL1Allocated_ ) {
			id<MTLBuffer> bS = allocPrivate( maxScanL1Blocks * sizeof( uint32_t ) );
			if ( bS == nil ) {
				outError = "Failed growing scan blockSums buffer for DeterministicLargeWorldGpuRunner";
				return false;
			}
			blockSumsBuf_ = bS;
			scanL1Allocated_ = maxScanL1Blocks;
		}

		cfg_.maxContacts = newContacts;
		memPlan_ = computeDeterministicLargeWorldMemoryPlan( cfg_ );
		return true;
	}

	[[nodiscard]] bool isInitialized() const noexcept { return initialized_; }
	[[nodiscard]] id<MTLLibrary> library() const noexcept { return library_; }
	[[nodiscard]] const DeterministicLargeWorldGpuMemoryPlan& memoryPlan() const noexcept { return memPlan_; }
	[[nodiscard]] uint32_t activeBodyCount() const noexcept { return activeBodyCount_; }
	[[nodiscard]] uint64_t gpuBufferAllocCount() const noexcept { return gpuBufferAllocCount_; }

	bool uploadInitialState( std::span<const GpuRigidBodyState> bodies,
							 std::span<const GpuRigidBodyShape> shapes ) noexcept {
		if ( !initialized_ || bodies.size() != shapes.size() || bodies.size() > cfg_.maxBodies ) {
			return false;
		}
		activeBodyCount_ = static_cast<uint32_t>( bodies.size() );
		if ( activeBodyCount_ > 0u ) {
			std::memcpy( bodiesBuf_.contents, bodies.data(), activeBodyCount_ * sizeof( GpuRigidBodyState ) );
			std::memcpy( shapesBuf_.contents, shapes.data(), activeBodyCount_ * sizeof( GpuRigidBodyShape ) );
		}
		std::memset( countersBuf_.contents, 0, sizeof( GpuLargeWorldCounters ) );
		std::memset( hashResultBuf_.contents, 0, sizeof( GpuStateHashResult ) );
		return true;
	}

	// Encodes an entire physics step onto `cmd` with ZERO CPU roundtrips and ZERO C++ allocations!
	void encodeStep( id<MTLCommandBuffer> cmd, float dtS, uint32_t stepIndex ) const noexcept {
		if ( !initialized_ || activeBodyCount_ == 0u ) {
			return;
		}
		const GpuLargeWorldSimParams params = makeGpuLargeWorldSimParams( cfg_, activeBodyCount_, dtS, stepIndex );
		const uint32_t numBodyBlocks = ( activeBodyCount_ + 255u ) / 256u;
		const uint32_t bodyHistSize = numBodyBlocks * kLargeWorldRadixBuckets;
		const uint32_t bodyScanL1Blocks = ( bodyHistSize + 511u ) / 512u;
		const MTLSize tg256 = MTLSizeMake( kLargeWorldThreadgroupSize, 1u, 1u );
		const NSUInteger offElems = kLwIndirectContactElems * sizeof( GpuIndirectDispatchArgs );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

		// 1. Reset counters & initialize body radix sort runtime state (32-padded TG).
		[enc setComputePipelineState:psoInitStep_];
		[enc setBuffer:countersBuf_ offset:0u atIndex:0u];
		[enc setBuffer:bodySortRuntimeBuf_ offset:0u atIndex:1u];
		[enc setBytes:&params length:sizeof( params ) atIndex:2u];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];

		// 2. Integrate forces + clear Jacobi accumulators.
		[enc setComputePipelineState:psoIntegrateForces_];
		[enc setBuffer:bodiesBuf_ offset:0u atIndex:0u];
		[enc setBuffer:jacobiAccumBuf_ offset:0u atIndex:1u];
		[enc setBytes:&params length:sizeof( params ) atIndex:2u];
		[enc dispatchThreadgroups:MTLSizeMake( numBodyBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];

		// 3. Compute island-local AABBs & 30-bit Morton codes.
		[enc setComputePipelineState:psoMortonAabbs_];
		[enc setBuffer:bodiesBuf_ offset:0u atIndex:0u];
		[enc setBuffer:shapesBuf_ offset:0u atIndex:1u];
		[enc setBuffer:keysBufA_ offset:0u atIndex:2u];
		[enc setBuffer:valsBufA_ offset:0u atIndex:3u];
		[enc setBuffer:bodyAabbsBuf_ offset:0u atIndex:4u];
		[enc setBytes:&params length:sizeof( params ) atIndex:5u];
		[enc dispatchThreadgroups:MTLSizeMake( numBodyBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];

		// 4. Deterministic 8-pass 4-bit GPU radix sort on Morton codes (even passes -> result in valsBufA_).
		encodeDirectRadixPasses( enc, 8u, numBodyBlocks, bodyScanL1Blocks );

		// 5. Lock-free Balanced Morton LBVH build (leaf init + bottom-up levels).
		const uint32_t leafBlocks = ( params.lbvhLeafBase + 255u ) / 256u;
		[enc setComputePipelineState:psoLbvhInitLeaves_];
		[enc setBuffer:valsBufA_ offset:0u atIndex:0u];
		[enc setBuffer:bodyAabbsBuf_ offset:0u atIndex:1u];
		[enc setBuffer:lbvhNodesBuf_ offset:0u atIndex:2u];
		[enc setBytes:&params length:sizeof( params ) atIndex:3u];
		[enc dispatchThreadgroups:MTLSizeMake( leafBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];

		[enc setComputePipelineState:psoLbvhBuildLevel_];
		[enc setBuffer:lbvhNodesBuf_ offset:0u atIndex:0u];
		for ( uint32_t levelSize = params.lbvhLeafBase >> 1u; levelSize >= 1u; levelSize >>= 1u ) {
			const uint32_t levelBlocks = ( levelSize + 255u ) / 256u;
			[enc setBytes:&levelSize length:sizeof( levelSize ) atIndex:1u];
			[enc dispatchThreadgroups:MTLSizeMake( levelBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];
		}

		// 6. LBVH traversal + exact Sphere/OBB narrowphase -> rawContactsBuf_.
		[enc setComputePipelineState:psoLbvhNarrowphase_];
		[enc setBuffer:bodiesBuf_ offset:0u atIndex:0u];
		[enc setBuffer:shapesBuf_ offset:0u atIndex:1u];
		[enc setBuffer:valsBufA_ offset:0u atIndex:2u];
		[enc setBuffer:lbvhNodesBuf_ offset:0u atIndex:3u];
		[enc setBuffer:rawContactsBuf_ offset:0u atIndex:4u];
		[enc setBuffer:countersBuf_ offset:0u atIndex:5u];
		[enc setBytes:&params length:sizeof( params ) atIndex:6u];
		[enc dispatchThreadgroups:MTLSizeMake( numBodyBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];

		// 7. 32-padded GPU indirect dispatch builder (ZERO CPU readback!).
		[enc setComputePipelineState:psoPrepareContactSort_];
		[enc setBuffer:countersBuf_ offset:0u atIndex:0u];
		[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:1u];
		[enc setBuffer:indirectArgsBuf_ offset:0u atIndex:2u];
		[enc setBytes:&params length:sizeof( params ) atIndex:3u];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];

		// 8. Canonical indirect GPU contact sort by (bodyA, bodyB, featureKey).
		[enc setComputePipelineState:psoBuildContactKeysLo_];
		[enc setBuffer:rawContactsBuf_ offset:0u atIndex:0u];
		[enc setBuffer:keysBufA_ offset:0u atIndex:1u];
		[enc setBuffer:valsBufA_ offset:0u atIndex:2u];
		[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
		[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
							   indirectBufferOffset:offElems
							  threadsPerThreadgroup:tg256];

		if ( cfg_.enableCanonicalContactSort ) {
			// Sort by (bodyB[23:0], featureKey[7:0]): 8 passes (32 bits, even -> valsBufA_).
			encodeIndirectContactRadixPasses( enc, 8u );

			// Extract keyHi = bodyA in current stable order.
			[enc setComputePipelineState:psoExtractContactKeysHi_];
			[enc setBuffer:rawContactsBuf_ offset:0u atIndex:0u];
			[enc setBuffer:valsBufA_ offset:0u atIndex:1u];
			[enc setBuffer:keysBufA_ offset:0u atIndex:2u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offElems
								  threadsPerThreadgroup:tg256];

			// Stable sort by bodyA[23:0]: 6 passes (24 bits -> 16.7M bodies, even -> valsBufA_).
			encodeIndirectContactRadixPasses( enc, 6u );
		}

		// Gather canonically sorted contacts into sortedContactsBuf_.
		[enc setComputePipelineState:psoGatherContacts_];
		[enc setBuffer:rawContactsBuf_ offset:0u atIndex:0u];
		[enc setBuffer:valsBufA_ offset:0u atIndex:1u];
		[enc setBuffer:sortedContactsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
		[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
							   indirectBufferOffset:offElems
							  threadsPerThreadgroup:tg256];

		// 9. Deterministic canonical min-index MIS graph coloring.
		const uint32_t colorRounds = cfg_.enableGraphColoring ? params.graphColorRounds : 0u;
		for ( uint32_t col = 0u; col < colorRounds; ++col ) {
			[enc setComputePipelineState:psoClearClaims_];
			[enc setBuffer:bodyClaimsBuf_ offset:0u atIndex:0u];
			[enc setBytes:&params length:sizeof( params ) atIndex:1u];
			[enc dispatchThreadgroups:MTLSizeMake( numBodyBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoGraphColorClaim_];
			[enc setBuffer:sortedContactsBuf_ offset:0u atIndex:0u];
			[enc setBuffer:bodiesBuf_ offset:0u atIndex:1u];
			[enc setBuffer:bodyClaimsBuf_ offset:0u atIndex:2u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offElems
								  threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoGraphColorCommit_];
			[enc setBuffer:sortedContactsBuf_ offset:0u atIndex:0u];
			[enc setBuffer:bodiesBuf_ offset:0u atIndex:1u];
			[enc setBuffer:bodyClaimsBuf_ offset:0u atIndex:2u];
			[enc setBuffer:countersBuf_ offset:0u atIndex:3u];
			[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:4u];
			[enc setBytes:&col length:sizeof( col ) atIndex:5u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offElems
								  threadsPerThreadgroup:tg256];
		}

		[enc setComputePipelineState:psoAssignJacobi_];
		[enc setBuffer:sortedContactsBuf_ offset:0u atIndex:0u];
		[enc setBuffer:countersBuf_ offset:0u atIndex:1u];
		[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:2u];
		[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
							   indirectBufferOffset:offElems
							  threadsPerThreadgroup:tg256];

		// 9.5. Deterministic stable 1-pass color compaction into contiguous [colorOffset[c], +colorCount[c])
		//      ranges (reusing rawContactsBuf_) + per-color & Jacobi indirect dispatch args.
		[enc setComputePipelineState:psoBuildContactColorKeys_];
		[enc setBuffer:sortedContactsBuf_ offset:0u atIndex:0u];
		[enc setBuffer:keysBufA_ offset:0u atIndex:1u];
		[enc setBuffer:valsBufA_ offset:0u atIndex:2u];
		[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
		[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
							   indirectBufferOffset:offElems
							  threadsPerThreadgroup:tg256];

		// 1 single 4-bit radix pass (even=true -> writes sorted indices to valsBufB_ & prefix offsets to scannedHistBuf_).
		encodeIndirectContactRadixPasses( enc, 1u );

		[enc setComputePipelineState:psoGatherColorContacts_];
		[enc setBuffer:sortedContactsBuf_ offset:0u atIndex:0u];
		[enc setBuffer:valsBufB_ offset:0u atIndex:1u];
		[enc setBuffer:rawContactsBuf_ offset:0u atIndex:2u];
		[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:3u];
		[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
							   indirectBufferOffset:offElems
							  threadsPerThreadgroup:tg256];

		[enc setComputePipelineState:psoPrepareColorSolverArgs_];
		[enc setBuffer:contactSortRuntimeBuf_ offset:0u atIndex:0u];
		[enc setBuffer:scannedHistBuf_ offset:0u atIndex:1u];
		[enc setBuffer:colorRangesBuf_ offset:0u atIndex:2u];
		[enc setBuffer:indirectArgsBuf_ offset:0u atIndex:3u];
		[enc setBytes:&params length:sizeof( params ) atIndex:4u];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];

		// 10. Conflict-free compacted graph-colored Gauss-Seidel + zero-skipping indirect Jacobi solver.
		const NSUInteger offJacobiSolve = kLwIndirectJacobiSolve * sizeof( GpuIndirectDispatchArgs );
		const NSUInteger offJacobiApply = kLwIndirectJacobiApply * sizeof( GpuIndirectDispatchArgs );
		for ( uint32_t iter = 0u; iter < params.solverIterations; ++iter ) {
			for ( uint32_t col = 0u; col < colorRounds; ++col ) {
				const NSUInteger offCol = ( kLwIndirectColor0 + col ) * sizeof( GpuIndirectDispatchArgs );
				[enc setComputePipelineState:psoSolveColor_];
				[enc setBuffer:rawContactsBuf_ offset:0u atIndex:0u];
				[enc setBuffer:bodiesBuf_ offset:0u atIndex:1u];
				[enc setBuffer:shapesBuf_ offset:0u atIndex:2u];
				[enc setBuffer:colorRangesBuf_ offset:0u atIndex:3u];
				[enc setBytes:&params length:sizeof( params ) atIndex:4u];
				[enc setBytes:&col length:sizeof( col ) atIndex:5u];
				[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
									   indirectBufferOffset:offCol
									  threadsPerThreadgroup:tg256];
			}

			[enc setComputePipelineState:psoSolveJacobi_];
			[enc setBuffer:rawContactsBuf_ offset:0u atIndex:0u];
			[enc setBuffer:bodiesBuf_ offset:0u atIndex:1u];
			[enc setBuffer:shapesBuf_ offset:0u atIndex:2u];
			[enc setBuffer:jacobiAccumBuf_ offset:0u atIndex:3u];
			[enc setBuffer:colorRangesBuf_ offset:0u atIndex:4u];
			[enc setBytes:&params length:sizeof( params ) atIndex:5u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offJacobiSolve
								  threadsPerThreadgroup:tg256];

			[enc setComputePipelineState:psoApplyJacobi_];
			[enc setBuffer:bodiesBuf_ offset:0u atIndex:0u];
			[enc setBuffer:jacobiAccumBuf_ offset:0u atIndex:1u];
			[enc setBytes:&params length:sizeof( params ) atIndex:2u];
			[enc dispatchThreadgroupsWithIndirectBuffer:indirectArgsBuf_
								   indirectBufferOffset:offJacobiApply
								  threadsPerThreadgroup:tg256];
		}

		// 11. Symplectic position + quaternion exponential-map integration + ground plane.
		[enc setComputePipelineState:psoIntegratePos_];
		[enc setBuffer:bodiesBuf_ offset:0u atIndex:0u];
		[enc setBuffer:shapesBuf_ offset:0u atIndex:1u];
		[enc setBytes:&params length:sizeof( params ) atIndex:2u];
		[enc dispatchThreadgroups:MTLSizeMake( numBodyBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];

		[enc endEncoding];
	}

	void encodeComputeStateHash( id<MTLCommandBuffer> cmd ) const noexcept {
		if ( !initialized_ ) {
			return;
		}
		const uint32_t bodyCount = activeBodyCount_;
		const uint32_t numBlocks = ( bodyCount + 255u ) / 256u;
		const MTLSize tg256 = MTLSizeMake( kLargeWorldThreadgroupSize, 1u, 1u );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( numBlocks > 0u ) {
			[enc setComputePipelineState:psoHashBlocks_];
			[enc setBuffer:bodiesBuf_ offset:0u atIndex:0u];
			[enc setBuffer:hashBlockBuf_ offset:0u atIndex:1u];
			[enc setBuffer:hashNonFinBlockBuf_ offset:0u atIndex:2u];
			[enc setBytes:&bodyCount length:sizeof( bodyCount ) atIndex:3u];
			[enc dispatchThreadgroups:MTLSizeMake( numBlocks, 1u, 1u ) threadsPerThreadgroup:tg256];
		}

		[enc setComputePipelineState:psoFinalizeHash_];
		[enc setBuffer:hashBlockBuf_ offset:0u atIndex:0u];
		[enc setBuffer:hashNonFinBlockBuf_ offset:0u atIndex:1u];
		[enc setBuffer:hashResultBuf_ offset:0u atIndex:2u];
		[enc setBytes:&bodyCount length:sizeof( bodyCount ) atIndex:3u];
		[enc setBytes:&numBlocks length:sizeof( numBlocks ) atIndex:4u];
		[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];

		[enc endEncoding];
	}

	// Executes `stepCount` physics steps back-to-back in ONE command buffer with ZERO CPU readback per step!
	bool runStepsZeroRoundtrip( id<MTLCommandQueue> queue, uint32_t stepCount, float dtS ) const noexcept {
		if ( !initialized_ || queue == nil ) {
			return false;
		}
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( cmd == nil ) {
			return false;
		}
		for ( uint32_t s = 0u; s < stepCount; ++s ) {
			encodeStep( cmd, dtS, s );
		}
		encodeComputeStateHash( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		return ( cmd.status == MTLCommandBufferStatusCompleted );
	}

	// Host overflow-guarded step: detects contactOverflowCount > 0, grows contact/sort buffers, and re-runs
	// from the pre-step snapshot so NO contacts are EVER silently dropped (zero tunneling!).
	bool runStepWithOverflowGuard( id<MTLCommandQueue> queue, float dtS, uint32_t stepIndex, std::string& outError ) {
		if ( !initialized_ || queue == nil || activeBodyCount_ == 0u ) {
			return initialized_ && queue != nil;
		}
		if ( preStepSnapshot_.size() < activeBodyCount_ ) {
			preStepSnapshot_.resize( activeBodyCount_ );
		}
		std::memcpy( preStepSnapshot_.data(), bodiesBuf_.contents,
					 static_cast<size_t>( activeBodyCount_ ) * sizeof( GpuRigidBodyState ) );

		constexpr uint32_t kMaxGrowAttempts = 4u;
		for ( uint32_t attempt = 0u; attempt < kMaxGrowAttempts; ++attempt ) {
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			if ( cmd == nil ) {
				outError = "Failed creating MTLCommandBuffer in runStepWithOverflowGuard";
				return false;
			}
			encodeStep( cmd, dtS, stepIndex );
			encodeComputeStateHash( cmd );
			[cmd commit];
			[cmd waitUntilCompleted];
			if ( cmd.status != MTLCommandBufferStatusCompleted ) {
				outError = "GPU command buffer failed in runStepWithOverflowGuard";
				return false;
			}
			const GpuLargeWorldCounters cnt = readCounters();
			if ( cnt.contactOverflowCount == 0u ) {
				return true;
			}
			if ( attempt + 1u >= kMaxGrowAttempts ) {
				outError = "Contact buffer overflow persisted after maximum grow retries";
				return false;
			}
			// Restore exact pre-step body state, grow contact buffers, and re-run deterministically.
			std::memcpy( bodiesBuf_.contents, preStepSnapshot_.data(),
						 static_cast<size_t>( activeBodyCount_ ) * sizeof( GpuRigidBodyState ) );
			const uint32_t required = cnt.rawContactCount + std::max<uint32_t>( 1024u, cnt.contactOverflowCount );
			if ( !ensureContactCapacity( required, outError ) ) {
				return false;
			}
		}
		return false;
	}

	[[nodiscard]] uint32_t lastContactOverflowCount() const noexcept {
		return readCounters().contactOverflowCount;
	}

	[[nodiscard]] bool hasContactOverflow() const noexcept {
		return readCounters().contactOverflowCount > 0u;
	}

	[[nodiscard]] GpuStateHashResult readStateHash() const noexcept {
		GpuStateHashResult out{};
		if ( hashResultBuf_ != nil ) {
			std::memcpy( &out, hashResultBuf_.contents, sizeof( out ) );
		}
		return out;
	}

	[[nodiscard]] GpuLargeWorldCounters readCounters() const noexcept {
		GpuLargeWorldCounters out{};
		if ( countersBuf_ != nil ) {
			std::memcpy( &out, countersBuf_.contents, sizeof( out ) );
		}
		return out;
	}

	[[nodiscard]] std::span<const GpuRigidBodyState> bodyContents() const noexcept {
		if ( bodiesBuf_ == nil || activeBodyCount_ == 0u ) {
			return {};
		}
		return std::span<const GpuRigidBodyState>( static_cast<const GpuRigidBodyState*>( bodiesBuf_.contents ),
												   activeBodyCount_ );
	}
};

#endif // __OBJC__

} // namespace engine::physics::frontier
