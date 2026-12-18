// Comprehensive Verification & M5 Max Benchmark Suite for OrraMetal's
// Rigging, Procedural Geometry, Cook Validator & Character Workbench Pipeline:
//   1. Strict mirrored JSON config loading via ConfigRegistry for all 8 headers
//   2. FullBodyIK: anatomical hinge/pivot/ball-and-socket/coupled shoulder limits,
//      two-handed weapon grip + feet + gaze + CoM support-polygon balance,
//      ZERO heap allocations in solve(), and deterministic 18-core batch solving!
//   3. ControlRig: hydraulic piston, matrix-exponential spring chain, twist distribution,
//      aim/orient/parent constraints, breathing ribs, torsion, cycle rejection,
//      JSON loader, Graph compile.py export bridge, ZERO heap allocations in evaluate()!
//   4. RbfCorrectives: all 4 kernels (Gaussian, Multiquadric, ThinPlateSpline,
//      CompactWendlandC2), quaternion geodesic + swing-twist metrics, exact authored-pose
//      interpolation, ZERO-alloc NEON evaluation, vertex-exact SparseDeltaMesh NEON!
//   5. Retargeter: cross-skeleton proportional retargeting (different leg lengths &
//      spine bone counts) preserving foot-floor contact & hand grip with ZERO allocs!
//   6. MeshProcessor: <=64v/<=124t spatial meshlets + conservative normal cones,
//      QEM Auto-LOD preserving UV/material/boundary seams & skin weight sum == 1.0,
//      stress-aligned Voronoi pre-fracture watertight chunks + inertia + DestructionSystem!
//   7. ColliderFitter: PCA tight capsules & OBBs + 3D Quickhull convex hull containment
//      + skinned hitbox suite & JSON export!
//   8. AssetValidator: valid full package pass + 100% deliberate-omission canary suite!
//   9. CharacterWorkbench: True Side View, Multi-Angle 2x2 quad view, joint-limit &
//      skin-weight heatmaps, CoM plumb/support overlays, strict PoseBook separation,
//      JSON/CSV comparison strips!
//  10. Optional `--validate-orck <path>` & `--export-control-rig-graph <path>` modes
//      used by Python DCC bridge parity tests for true C++ <-> Python round-trip!

#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Geometry/ColliderFitter.hpp"
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Rigging/ControlRig.hpp"
#include "Engine/Rigging/FullBodyIK.hpp"
#include "Engine/Rigging/RbfCorrectives.hpp"
#include "Engine/Rigging/Retargeter.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/Tools/CharacterWorkbench.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>
#include <new>
#include <string>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	if ( void* p = std::malloc( sz ? sz : 1u ) )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

using namespace engine::animation;
using namespace engine::cooker;
using namespace engine::core;
using namespace engine::geometry;
using namespace engine::rigging;
using namespace engine::telemetry;
using namespace engine::tools;
namespace fx = engine::fx;

namespace {

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "RiggingGeometryPipelineTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

Uuid makeTestUuid( uint8_t tag ) noexcept {
	Uuid u{};
	for ( size_t i = 0u; i < 16u; ++i )
		u.bytes[i] = uint8_t( ( tag * 31u + i * 17u + 1u ) & 0xFFu );
	return u;
}

// Build a clean 17-bone anatomical humanoid skeleton in OrraMetal Z-up cm:
//   0: pelvis (0,0,96)
//   1: spine0 (0,0,16)   2: spine1 (0,0,18)   3: chest (0,0,18)   4: neck (0,0,10)   5: head (0,0,14)
//   6: hip_l (0,10,-4)   7: knee_l (0,0,-44)  8: foot_l (0,0,-48)
//   9: hip_r (0,-10,-4) 10: knee_r (0,0,-44) 11: foot_r (0,0,-48)
//  12: clav_l (0,6,12)  13: shld_l (0,14,0)  14: elbow_l (0,28,0) 15: twist_l (0,14,0) 16: hand_l (0,14,0)
//  17: clav_r (0,-6,12) 18: shld_r (0,-14,0) 19: elbow_r (0,-28,0) 20: hand_r (0,-28,0)
SkeletonData makeHumanoidSkeleton( float scale = 1.f ) {
	SkeletonData s{};
	s.parentIndex = {
		-1, // 0 pelvis
		0,	// 1 spine0
		1,	// 2 spine1
		2,	// 3 chest
		3,	// 4 neck
		4,	// 5 head
		0,	// 6 hip_l
		6,	// 7 knee_l
		7,	// 8 foot_l
		0,	// 9 hip_r
		9,	// 10 knee_r
		10, // 11 foot_r
		3,	// 12 clav_l
		12, // 13 shld_l
		13, // 14 elbow_l
		14, // 15 forearm_twist_l
		15, // 16 hand_l
		3,	// 17 clav_r
		17, // 18 shld_r
		18, // 19 elbow_r
		19, // 20 hand_r
	};
	s.bindPos = {
		V3{ 0.f, 0.f, 96.f } * scale,	V3{ 0.f, 0.f, 16.f } * scale,  V3{ 0.f, 0.f, 18.f } * scale,
		V3{ 0.f, 0.f, 18.f } * scale,	V3{ 0.f, 0.f, 10.f } * scale,  V3{ 0.f, 0.f, 14.f } * scale,
		V3{ 0.f, 10.f, -4.f } * scale,	V3{ 0.f, 0.f, -44.f } * scale, V3{ 0.f, 0.f, -48.f } * scale,
		V3{ 0.f, -10.f, -4.f } * scale, V3{ 0.f, 0.f, -44.f } * scale, V3{ 0.f, 0.f, -48.f } * scale,
		V3{ 0.f, 6.f, 12.f } * scale,	V3{ 0.f, 14.f, 0.f } * scale,  V3{ 0.f, 28.f, 0.f } * scale,
		V3{ 0.f, 14.f, 0.f } * scale,	V3{ 0.f, 14.f, 0.f } * scale,  V3{ 0.f, -6.f, 12.f } * scale,
		V3{ 0.f, -14.f, 0.f } * scale,	V3{ 0.f, -28.f, 0.f } * scale, V3{ 0.f, -28.f, 0.f } * scale,
	};
	s.bindRot.assign( s.parentIndex.size(), Quat::identity() );
	s.bindScale.assign( s.parentIndex.size(), V3{ 1.f, 1.f, 1.f } );
	s.computeInverseBindPose();
	return s;
}

void configureHumanoidJoints( FullBodyIKWorkspace& ws ) {
	// Knees (7, 10): exact 1-DOF Hinges about +Y axis [0, 2.4 rad] (no hyperextension, no sideways wobble!)
	for ( uint32_t knee : { 7u, 10u } ) {
		JointConstraint jc{};
		jc.boneIndex = knee;
		jc.kind = JointKind::Hinge;
		jc.primaryAxis = V3{ 0.f, 1.f, 0.f };
		jc.hingeMinRad = 0.0f;
		jc.hingeMaxRad = 2.4f;
		jc.stiffness = 1.0f;
		jc.boneMassKg = 3.2f;
		ws.setConstraint( jc );
	}
	// Elbows (14, 19): exact 1-DOF Hinges about +Z axis
	{
		JointConstraint jc{};
		jc.boneIndex = 14u;
		jc.kind = JointKind::Hinge;
		jc.primaryAxis = V3{ 0.f, 0.f, 1.f };
		jc.hingeMinRad = -2.45f;
		jc.hingeMaxRad = 0.0f;
		jc.stiffness = 0.9f;
		jc.boneMassKg = 1.4f;
		ws.setConstraint( jc );

		jc.boneIndex = 19u;
		jc.hingeMinRad = 0.0f;
		jc.hingeMaxRad = 2.45f;
		ws.setConstraint( jc );
	}
	// Forearm pivot twist bone (15) driven by hand (16) pronation/supination (50% distribution!)
	{
		JointConstraint jc{};
		jc.boneIndex = 15u;
		jc.kind = JointKind::Pivot;
		jc.primaryAxis = V3{ 0.f, 1.f, 0.f };
		jc.twistMinRad = -1.3f;
		jc.twistMaxRad = 1.3f;
		jc.twistSourceBone = 16;
		jc.twistDistributionRatio = 0.5f;
		ws.setConstraint( jc );
	}
	// Coupled left clavicle (12) driven by left shoulder (13) elevation (scapulohumeral rhythm!)
	{
		JointConstraint jc{};
		jc.boneIndex = 12u;
		jc.kind = JointKind::Coupled;
		jc.primaryAxis = V3{ 0.f, 1.f, 0.f };
		jc.swingLimitYRad = 0.45f;
		jc.swingLimitZRad = 0.45f;
		jc.twistMinRad = -0.3f;
		jc.twistMaxRad = 0.3f;
		jc.coupledDriverBone = 13;
		jc.couplingRatio = 0.35f;
		jc.couplingThresholdRad = 0.4f;
		jc.stiffness = 2.5f;
		ws.setConstraint( jc );
	}
	// Shoulders (13, 18): real human glenohumeral ball-and-socket (~140 deg abduction/flexion cone!)
	for ( uint32_t shld : { 13u, 18u } ) {
		JointConstraint jc{};
		jc.boneIndex = shld;
		jc.kind = JointKind::BallAndSocket;
		jc.primaryAxis = V3{ 0.f, ( shld == 13u ) ? 1.f : -1.f, 0.f };
		jc.secondaryAxis = V3{ 1.f, 0.f, 0.f };
		jc.swingLimitYRad = 2.4f;
		jc.swingLimitZRad = 2.4f;
		jc.twistMinRad = -1.4f;
		jc.twistMaxRad = 1.4f;
		jc.stiffness = 1.0f;
		jc.boneMassKg = 2.1f;
		ws.setConstraint( jc );
	}
	// Spine stiffer than limbs
	for ( uint32_t sp : { 1u, 2u, 3u } ) {
		JointConstraint jc{};
		jc.boneIndex = sp;
		jc.kind = JointKind::BallAndSocket;
		jc.primaryAxis = V3{ 0.f, 0.f, 1.f };
		jc.swingLimitYRad = 0.5f;
		jc.swingLimitZRad = 0.5f;
		jc.twistMinRad = -0.45f;
		jc.twistMaxRad = 0.45f;
		jc.stiffness = 3.0f;
		jc.boneMassKg = 9.0f;
		ws.setConstraint( jc );
	}
}

// Build a watertight closed outward-wound subdivided box or sphere mesh for geometry tests.
EditableMesh makeClosedBoxMesh( V3 center, V3 half, uint32_t matSlot = 0u, uint16_t bone = 0u ) {
	EditableMesh m{};
	const float x0 = center.x - half.x, x1 = center.x + half.x;
	const float y0 = center.y - half.y, y1 = center.y + half.y;
	const float z0 = center.z - half.z, z1 = center.z + half.z;
	const V3 corners[8] = {
		V3{ x0, y0, z0 }, V3{ x1, y0, z0 }, V3{ x1, y1, z0 }, V3{ x0, y1, z0 },
		V3{ x0, y0, z1 }, V3{ x1, y0, z1 }, V3{ x1, y1, z1 }, V3{ x0, y1, z1 },
	};
	for ( int i = 0; i < 8; ++i ) {
		SkinnedVertex v{};
		v.pos = corners[i];
		v.normal = simd_normalize( corners[i] - center );
		v.tangent = V4{ 1.f, 0.f, 0.f, 1.f };
		v.uv = V2{ float( i % 2 ), float( ( i / 2 ) % 2 ) };
		v.boneIndices[0] = bone;
		v.boneWeights[0] = 1.f;
		v.materialSlot = matSlot;
		m.vertices.push_back( v );
	}
	m.indices = {
		0, 2, 1, 0, 3, 2, // -Z
		4, 5, 6, 4, 6, 7, // +Z
		0, 1, 5, 0, 5, 4, // -Y
		2, 3, 7, 2, 7, 6, // +Y
		1, 2, 6, 1, 6, 5, // +X
		3, 0, 4, 3, 4, 7, // -X
	};
	m.triangleMaterialSlots.assign( 12u, matSlot );
	return m;
}

EditableMesh makeSkinnedGridPatch( uint32_t nx, uint32_t ny, float sizeCm ) {
	EditableMesh m{};
	for ( uint32_t j = 0u; j <= ny; ++j ) {
		for ( uint32_t i = 0u; i <= nx; ++i ) {
			const float u = float( i ) / float( nx );
			const float v = float( j ) / float( ny );
			SkinnedVertex sv{};
			sv.pos = V3{ ( u - 0.5f ) * sizeCm, ( v - 0.5f ) * sizeCm,
						 2.5f * std::sin( u * 3.14159f ) * std::sin( v * 3.14159f ) };
			sv.normal = V3{ 0.f, 0.f, 1.f };
			sv.tangent = V4{ 1.f, 0.f, 0.f, 1.f };
			sv.uv = V2{ u, v };
			sv.boneIndices[0] = 0u;
			sv.boneIndices[1] = 1u;
			sv.boneIndices[2] = 2u;
			sv.boneWeights[0] = 1.f - u;
			sv.boneWeights[1] = u * ( 1.f - v );
			sv.boneWeights[2] = u * v;
			sv.normalizeWeights();
			sv.materialSlot = ( i < nx / 2u ) ? 0u : 1u;
			m.vertices.push_back( sv );
		}
	}
	const uint32_t stride = nx + 1u;
	for ( uint32_t j = 0u; j < ny; ++j ) {
		for ( uint32_t i = 0u; i < nx; ++i ) {
			const uint32_t v00 = j * stride + i;
			const uint32_t v10 = v00 + 1u;
			const uint32_t v01 = v00 + stride;
			const uint32_t v11 = v01 + 1u;
			const uint32_t mat = ( i < nx / 2u ) ? 0u : 1u;
			m.indices.insert( m.indices.end(), { v00, v10, v11, v00, v11, v01 } );
			m.triangleMaterialSlots.push_back( mat );
			m.triangleMaterialSlots.push_back( mat );
		}
	}
	return m;
}

void testAllMirroredConfigs() {
	ConfigRegistry reg{};
	auto c0 = FullBodyIKConfig::loadDefaultConfig( reg );
	auto c1 = ControlRigConfig::loadDefaultConfig( reg );
	auto c2 = RbfCorrectivesConfig::loadDefaultConfig( reg );
	auto c3 = RetargeterConfig::loadDefaultConfig( reg );
	auto c4 = MeshProcessorConfig::loadDefaultConfig( reg );
	auto c5 = ColliderFitterConfig::loadDefaultConfig( reg );
	auto c6 = AssetValidatorConfig::loadDefaultConfig( reg );
	auto c7 = CharacterWorkbenchConfig::loadDefaultConfig( reg );
	require( bool( c0 ), "FullBodyIKConfig failed to load" );
	require( bool( c1 ), "ControlRigConfig failed to load" );
	require( bool( c2 ), "RbfCorrectivesConfig failed to load" );
	require( bool( c3 ), "RetargeterConfig failed to load" );
	require( bool( c4 ), "MeshProcessorConfig failed to load" );
	require( bool( c5 ), "ColliderFitterConfig failed to load" );
	require( bool( c6 ), "AssetValidatorConfig failed to load" );
	require( bool( c7 ), "CharacterWorkbenchConfig failed to load" );
	std::printf( "[PASS] Mirrored strict JSON configs loaded (8/8)\n" );
}

void testFullBodyIK() {
	const SkeletonData skel = makeHumanoidSkeleton( 1.0f );
	FullBodyIKWorkspace ws{};
	ws.prepare( skel );
	configureHumanoidJoints( ws );

	PoseBuffer pose{};
	pose.resize( skel.boneCount() );
	pose.setBindPose( skel );
	// Apply 90 deg pronation twist on left wrist (16) to verify pivot twist distribution onto bone 15!
	pose.setLocal( 16u, skel.bindPos[16], quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 1.2f ) );
	computeModelSpaceFK( skel, pose );

	FullBodyIKRequest req{};
	req.pelvisBoneIndex = 0u;
	req.enablePelvisHeightAdjust = true;
	req.desiredPelvisHeightCm = 88.f; // Slight athletic knee bend so both feet plant comfortably!
	req.enableComBalance = true;
	req.supportPolygon.addVertex( V2{ -10.f, -18.f } );
	req.supportPolygon.addVertex( V2{ 16.f, -18.f } );
	req.supportPolygon.addVertex( V2{ 16.f, 18.f } );
	req.supportPolygon.addVertex( V2{ -10.f, 18.f } );
	req.supportPolygon.buildConvexHull();

	// Two-handed weapon grip in front of chest + planted feet + head gaze target!
	IkEffector leftFoot{};
	leftFoot.kind = EffectorKind::Position;
	leftFoot.boneIndex = 8u;
	leftFoot.chainRootBone = 6;
	leftFoot.targetPos = V3{ 6.f, 12.f, 0.f };
	leftFoot.poleTargetPos = V3{ 35.f, 12.f, 50.f };
	leftFoot.usePoleTarget = true;
	leftFoot.posWeight = 1.4f;
	req.addEffector( leftFoot );

	IkEffector rightFoot{};
	rightFoot.kind = EffectorKind::Position;
	rightFoot.boneIndex = 11u;
	rightFoot.chainRootBone = 9;
	rightFoot.targetPos = V3{ -4.f, -12.f, 0.f };
	rightFoot.poleTargetPos = V3{ 35.f, -12.f, 50.f };
	rightFoot.usePoleTarget = true;
	rightFoot.posWeight = 1.4f;
	req.addEffector( rightFoot );

	IkEffector leftHand{};
	leftHand.kind = EffectorKind::Position;
	leftHand.boneIndex = 16u;
	leftHand.chainRootBone = 13;
	leftHand.targetPos = V3{ 32.f, 8.f, 126.f };
	leftHand.posWeight = 1.0f;
	req.addEffector( leftHand );

	IkEffector rightHand{};
	rightHand.kind = EffectorKind::Position;
	rightHand.boneIndex = 20u;
	rightHand.chainRootBone = 18;
	rightHand.targetPos = V3{ 36.f, -4.f, 124.f };
	rightHand.posWeight = 1.0f;
	req.addEffector( rightHand );

	IkEffector gaze{};
	gaze.kind = EffectorKind::LookAt;
	gaze.boneIndex = 5u;
	gaze.chainRootBone = 4;
	gaze.targetPos = V3{ 120.f, 25.f, 175.f };
	gaze.lookAxisLocal = V3{ 1.f, 0.f, 0.f };
	gaze.rotWeight = 0.8f;
	req.addEffector( gaze );

	FullBodyIKConfig cfg{};
	cfg.maxIterations = 24u;
	FullBodyIKSolver solver( cfg );

	// Verify ZERO heap allocations in solve()!
	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	auto res = solver.solve( skel, req, pose, ws );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "FullBodyIK::solve performed heap allocation!" );
	require( bool( res ), "FullBodyIK::solve returned error" );
	if ( res.value().maxPositionErrorCm >= 1.5f ) {
		for ( uint32_t e = 0u; e < req.effectorCount; ++e ) {
			const auto& ef = req.effectors[e];
			const V3 cur = pose.modelPos( ef.boneIndex );
			std::fprintf( stderr, "  eff[%u] bone=%u target=(%.2f,%.2f,%.2f) got=(%.2f,%.2f,%.2f) err=%.3f\n",
						  e, ef.boneIndex, ef.targetPos.x, ef.targetPos.y, ef.targetPos.z, cur.x, cur.y, cur.z,
						  simd_length( ef.targetPos - cur ) );
		}
	}
	require( res.value().maxPositionErrorCm < 1.5f, "FullBodyIK effector position error too large" );
	require( res.value().comInsideSupport, "Center of mass should stay inside support polygon" );

	// Verify exact 1-DOF Hinge enforcement on left knee (bone 7): zero off-axis swing!
	{
		Quat swing{}, twist{};
		float kneeAng = 0.f;
		ik_math::decomposeSwingTwist( pose.localRot( 7u ), V3{ 0.f, 1.f, 0.f }, swing, twist, kneeAng );
		require( quatAngleBetween( Quat::identity(), swing ) < 1e-4f, "Knee hinge leaked off-axis rotation!" );
		require( kneeAng >= -1e-4f && kneeAng <= 2.4f + 1e-4f, "Knee hinge violated [0, 2.4] limit!" );
	}
	// Verify Pivot forearm twist distribution (bone 15 received 50% of wrist twist ~0.6 rad!)
	{
		Quat swing{}, twist{};
		float twistAng = 0.f;
		ik_math::decomposeSwingTwist( pose.localRot( 15u ), V3{ 0.f, 1.f, 0.f }, swing, twist, twistAng );
		require( std::fabs( twistAng - 0.6f ) < 0.05f, "Forearm pivot twist distribution mismatch!" );
	}

	// Verify 18-core deterministic batch solving (1T == NT bitwise exact + benchmark!)
	constexpr size_t kBatchChars = 256u;
	std::vector<FullBodyIKRequest> reqs( kBatchChars, req );
	std::vector<PoseBuffer> poses1T( kBatchChars );
	std::vector<PoseBuffer> posesNT( kBatchChars );
	std::vector<PoseBuffer*> ptrs1T( kBatchChars ), ptrsNT( kBatchChars );
	std::vector<FullBodyIKWorkspace> ws1T( kBatchChars ), wsNT( kBatchChars );
	std::vector<fx::Result<FullBodyIKResult, IkError>> out1T(
		kBatchChars, fx::Result<FullBodyIKResult, IkError>::success( {} ) );
	std::vector<fx::Result<FullBodyIKResult, IkError>> outNT(
		kBatchChars, fx::Result<FullBodyIKResult, IkError>::success( {} ) );
	for ( size_t i = 0u; i < kBatchChars; ++i ) {
		reqs[i].effectors[2].targetPos.z = 118.f + float( i % 16u );
		poses1T[i].resize( skel.boneCount() );
		poses1T[i].setBindPose( skel );
		posesNT[i].resize( skel.boneCount() );
		posesNT[i].setBindPose( skel );
		ptrs1T[i] = &poses1T[i];
		ptrsNT[i] = &posesNT[i];
		ws1T[i].prepare( skel );
		configureHumanoidJoints( ws1T[i] );
		wsNT[i].prepare( skel );
		configureHumanoidJoints( wsNT[i] );
	}

	constexpr uint32_t kParallelThreads = 18u;
	const auto t0 = std::chrono::steady_clock::now();
	solver.solveBatchParallel( skel, reqs, ptrs1T, ws1T, out1T, 1u );
	const auto t1 = std::chrono::steady_clock::now();

	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	solver.solveBatchParallel( skel, reqs, ptrsNT, wsNT, outNT, kParallelThreads );
	gTrackAllocs.store( false );
	const auto t2 = std::chrono::steady_clock::now();

	require( gAllocCount.load() == 0u, "FullBodyIK batch solve performed heap allocation!" );
	auto fBitsEq = []( float a, float b ) noexcept -> bool {
		return std::bit_cast<uint32_t>( a ) == std::bit_cast<uint32_t>( b );
	};
	for ( size_t i = 0u; i < kBatchChars; ++i ) {
		require( bool( out1T[i] ) == bool( outNT[i] ), "1T vs 18T batch FullBodyIK status mismatch!" );
		if ( out1T[i] ) {
			const auto& r1 = out1T[i].value();
			const auto& rN = outNT[i].value();
			require( r1.converged == rN.converged && r1.iterationsUsed == rN.iterationsUsed &&
						 fBitsEq( r1.maxPositionErrorCm, rN.maxPositionErrorCm ) &&
						 fBitsEq( r1.maxRotationErrorRad, rN.maxRotationErrorRad ) &&
						 fBitsEq( r1.maxJointViolationRatio, rN.maxJointViolationRatio ),
					 "1T vs 18T batch FullBodyIK result summary mismatch!" );
		}
		for ( uint32_t b = 0u; b < skel.boneCount(); ++b ) {
			const V3 lp1 = poses1T[i].localPos( b );
			const V3 lpN = posesNT[i].localPos( b );
			const Quat lr1 = poses1T[i].localRot( b );
			const Quat lrN = posesNT[i].localRot( b );
			const V3 mp1 = poses1T[i].modelPos( b );
			const V3 mpN = posesNT[i].modelPos( b );
			const Quat mr1 = poses1T[i].modelRot( b );
			const Quat mrN = posesNT[i].modelRot( b );
			require( fBitsEq( lp1.x, lpN.x ) && fBitsEq( lp1.y, lpN.y ) && fBitsEq( lp1.z, lpN.z ) &&
						 fBitsEq( lr1.x, lrN.x ) && fBitsEq( lr1.y, lrN.y ) && fBitsEq( lr1.z, lrN.z ) &&
						 fBitsEq( lr1.w, lrN.w ) && fBitsEq( mp1.x, mpN.x ) && fBitsEq( mp1.y, mpN.y ) &&
						 fBitsEq( mp1.z, mpN.z ) && fBitsEq( mr1.x, mrN.x ) && fBitsEq( mr1.y, mrN.y ) &&
						 fBitsEq( mr1.z, mrN.z ) && fBitsEq( mr1.w, mrN.w ),
					 "1T vs 18T batch FullBodyIK per-bone transform mismatch!" );
		}
	}
	const double ms1T = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
	const double msNT = std::chrono::duration<double, std::milli>( t2 - t1 ).count();
	const uint32_t actualThreads = std::min( kParallelThreads, allCoreTeam().maxThreads() );
	std::printf( "[PASS] FullBodyIK (err=%.3f cm, 0 allocs, joint=%zu B/bone, ws=%.1f KiB, %zu chars: 1T=%.2f "
				 "ms, %uT=%.2f ms, %.2fx speedup)\n",
				 res.value().maxPositionErrorCm, sizeof( JointConstraint ), double( ws.memoryBytes() ) / 1024.0,
				 kBatchChars, ms1T, actualThreads, msNT, ms1T / std::max( msNT, 0.001 ) );
}

void testControlRig( const char* exportGraphPath = nullptr ) {
	// 8-bone mechanical + secondary rig:
	// 0: root, 1: chest, 2: anchor_b (moves), 3: piston_cyl, 4: piston_rod (child of cyl),
	// 5: pendant_spring, 6: wrist_driver, 7: forearm_twist
	SkeletonData skel{};
	skel.parentIndex = { -1, 0, 1, 1, 3, 1, 1, 1 };
	skel.bindPos = {
		V3{ 0.f, 0.f, 0.f },  V3{ 0.f, 0.f, 100.f }, V3{ 30.f, 0.f, 20.f }, V3{ 0.f, 0.f, 20.f },
		V3{ 15.f, 0.f, 0.f }, V3{ 0.f, 10.f, 15.f }, V3{ 0.f, 25.f, 0.f },	V3{ 0.f, 12.f, 0.f },
	};
	skel.bindRot.assign( 8u, Quat::identity() );
	skel.bindScale.assign( 8u, V3{ 1.f, 1.f, 1.f } );
	skel.computeInverseBindPose();

	// 1. Verify cycle detection fails cleanly!
	{
		ControlRigBuilder cyc{};
		cyc.addAim( 3u, 4u );
		cyc.addAim( 4u, 3u );
		auto cycRes = cyc.compile( skel );
		require( !cycRes && cycRes.error() == ControlRigError::CyclicDependency,
				 "ControlRig failed to detect cyclic constraint!" );
	}

	// 2. Build full procedural rig with hydraulic piston, spring pendant, breathing, torsion & twist!
	ControlRigBuilder b{};
	const uint16_t regPhase = b.addScalarInput( "breathPhase", 0.f );
	const uint16_t regExert = b.addScalarInput( "exertion", 0.5f );
	const uint16_t regYaw = b.addScalarInput( "spineYaw", 0.4f );
	const uint16_t regScaledYaw = b.addScalarInput( "scaledYaw", 0.f );
	b.addRemapScalar( regYaw, regScaledYaw, -1.f, 1.f, -0.5f, 0.5f, true );
	b.addTorsionBone( 1u, regScaledYaw, V3{ 0.f, 0.f, 1.f }, 1.0f, 0.5f );
	b.addBreathingRibs( 1u, regPhase, regExert, V3{ 1.f, 0.f, 0.35f }, 0.8f, 0.04f );
	b.addHydraulicPiston( 3u, 4u, 2u, V3{ 1.f, 0.f, 0.f }, 5.f, 40.f );
	b.addSpringBone( 5u, 14.f, 0.72f, 0.2f, 0.8f, V3{ 0.f, 0.f, -12.f } );
	b.addTwistDistribution( 7u, 6u, 0.5f, V3{ 0.f, 1.f, 0.f } );

	auto compiledRes = b.compile( skel );
	require( bool( compiledRes ), "ControlRig compilation failed" );
	const CompiledControlRig rig = std::move( compiledRes ).value();

	// Verify Graph JSON export is valid strict RFC 8259 JSON!
	const std::string graphJson = rig.exportToGraphJson( "HeroSecondaryRig" );
	auto parsedGraph = parseConfigJson( graphJson, "<ControlRigGraph>" );
	require( bool( parsedGraph ), "ControlRig::exportToGraphJson produced invalid JSON!" );
	if ( exportGraphPath != nullptr ) {
		std::ofstream ofs( exportGraphPath );
		ofs << graphJson;
	}

	// Verify JSON loader round-trip!
	const char* rigJsonText = R"({
		"scalar_inputs": [{"name": "breathPhase", "default": 0.0}, {"name": "exertion", "default": 0.3}],
		"ops": [
			{"type": "hydraulic_piston", "cylinder_bone": 3, "rod_bone": 4, "anchor_bone": 2, "min_ext_cm": 5.0, "max_ext_cm": 40.0},
			{"type": "spring", "target_bone": 5, "omega": 14.0, "zeta": 0.72},
			{"type": "twist", "target_bone": 7, "source_bone": 6, "ratio": 0.5, "axis": [0, 1, 0]}
		]
	})";
	auto parsedRigJson = parseConfigJson( rigJsonText );
	require( bool( parsedRigJson ), "ControlRig JSON test parse failed" );
	auto jsonCompiled = ControlRigBuilder::fromJson( parsedRigJson.value().asObject(), skel );
	require( bool( jsonCompiled ), "ControlRigBuilder::fromJson failed" );

	ControlRigInstance inst{};
	inst.bind( &rig );
	PoseBuffer pose{};
	pose.resize( skel.boneCount() );
	pose.setBindPose( skel );
	// Move piston anchor to distance 25 cm and twist wrist by 1.0 rad
	pose.setLocal( 2u, V3{ 25.f, 0.f, 20.f }, Quat::identity() );
	pose.setLocal( 6u, skel.bindPos[6], quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 1.0f ) );
	inst.setScalar( "breathPhase", 1.570796f );
	inst.setScalar( "exertion", 0.8f );

	// Verify ZERO heap allocations during hot evaluate()!
	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	for ( int f = 0; f < 10; ++f )
		inst.evaluate( skel, pose, 1.f / 60.f );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "ControlRigInstance::evaluate performed heap allocation!" );

	// Verify hydraulic piston rod reached exact anchor distance (~25 cm)!
	const float rodDist = simd_length( pose.modelPos( 4u ) - pose.modelPos( 3u ) );
	require( std::fabs( rodDist - 25.f ) < 0.5f, "Hydraulic piston extension mismatch!" );

	// Benchmark 10,000 ControlRig evaluations on M5 Max!
	const auto t0 = std::chrono::steady_clock::now();
	for ( int i = 0; i < 10000; ++i )
		inst.evaluate( skel, pose, 1.f / 60.f );
	const auto t1 = std::chrono::steady_clock::now();
	const double usPerEval = std::chrono::duration<double, std::micro>( t1 - t0 ).count() / 10000.0;
	std::printf( "[PASS] ControlRig (piston=%.2f cm, %zu B/op, compiled=%zu B, 0 allocs, %.2f us/eval)\n",
				 rodDist, sizeof( RigInstruction ), rig.memoryBytes(), usPerEval );
}

void testRbfCorrectives() {
	const std::vector<RbfDriverBone> drivers = { { 13u, 1.0f, V3{ 0.f, 1.f, 0.f } } };
	const std::vector<std::string> targets = { "shld_up_90", "shld_fwd_90", "shld_back_45", "shld_twist_60" };
	const std::vector<RbfPoseSample> poses = {
		{ "rest", { Quat::identity() }, { 0.f, 0.f, 0.f, 0.f } },
		{ "up_90", { quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, 1.5708f ) }, { 1.f, 0.f, 0.f, 0.f } },
		{ "fwd_90", { quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, 1.5708f ) }, { 0.f, 1.f, 0.f, 0.f } },
		{ "back_45", { quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, -0.7854f ) }, { 0.f, 0.f, 1.f, 0.f } },
		{ "twist_60", { quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 1.0472f ) }, { 0.f, 0.f, 0.f, 1.f } },
	};

	// Verify EXACT interpolation across ALL 4 RBF kernels!
	for ( RbfKernel k : { RbfKernel::Gaussian, RbfKernel::Multiquadric, RbfKernel::ThinPlateSpline,
						  RbfKernel::CompactWendlandC2 } ) {
		auto sRes =
			RbfCorrectiveSolver::build( drivers, targets, poses, RbfCorrectivesConfig{}, 2.0f, k, true );
		require( bool( sRes ), "RbfCorrectiveSolver::build failed" );
		const auto& solver = sRes.value();

		std::array<float, 4> outW{};
		for ( const auto& sample : poses ) {
			gAllocCount.store( 0u );
			gTrackAllocs.store( true );
			solver.evaluateRots( sample.driverLocalRots, outW, false );
			gTrackAllocs.store( false );
			require( gAllocCount.load() == 0u, "RbfCorrectiveSolver::evaluateRots allocated!" );
			for ( size_t t = 0u; t < targets.size(); ++t ) {
				require( std::fabs( outW[t] - sample.targetWeights[t] ) < 1e-3f,
						 "RBF exact interpolation at authored pose failed!" );
			}
		}
	}

	// Verify vertex-exact SparseDeltaMesh NEON accumulation (10,000 vertices, sparse shoulder/facial sculpts)!
	constexpr uint32_t kVerts = 10000u;
	SoADeformMesh mesh{};
	mesh.resize( kVerts );
	for ( uint32_t i = 0u; i < kVerts; ++i ) {
		mesh.posX[i] = float( i % 100u );
		mesh.posY[i] = float( i / 100u );
		mesh.posZ[i] = 0.f;
	}
	std::vector<V3> dense0( kVerts, V3{} ), dense1( kVerts, V3{} );
	for ( uint32_t i = 200u; i < 600u; ++i )
		dense0[i] = V3{ 0.5f, -0.25f, 1.25f }; // Contiguous block (NEON fast path!)
	for ( uint32_t i = 1000u; i < 1800u; i += 3u )
		dense1[i] = V3{ -0.4f, 0.8f, 0.2f }; // Indexed sparse block!

	SparseDeltaMesh sdm( kVerts );
	require( bool( sdm.addTarget( SparseDeltaTarget::buildFromDense( "shld_up_90", dense0 ) ) ),
			 "addTarget 0 failed" );
	require( bool( sdm.addTarget( SparseDeltaTarget::buildFromDense( "shld_fwd_90", dense1 ) ) ),
			 "addTarget 1 failed" );

	const std::array<float, 2> w{ 0.75f, 0.5f };
	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	sdm.applyDeltasNeon( w, mesh );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "SparseDeltaMesh::applyDeltasNeon allocated!" );

	// Check vertex-for-vertex exact match!
	require( std::fabs( mesh.posZ[300] - ( 1.25f * 0.75f ) ) < 1e-5f, "Contiguous NEON delta mismatch!" );
	require( std::fabs( mesh.posY[1000] - ( 10.f + 0.8f * 0.5f ) ) < 1e-5f, "Sparse NEON delta mismatch!" );
	require( std::fabs( mesh.posZ[50] ) < 1e-6f, "Untouched vertex was modified!" );

	const auto t0 = std::chrono::steady_clock::now();
	for ( int i = 0; i < 10000; ++i )
		sdm.applyDeltasNeon( w, mesh );
	const auto t1 = std::chrono::steady_clock::now();
	const double usPerApply = std::chrono::duration<double, std::micro>( t1 - t0 ).count() / 10000.0;
	const float ratioF32 = sdm.compressionRatioVsDense();
	const float ratioQ16 =
		float( sdm.denseBaselineBytes() ) / float( std::max<size_t>( 1u, sdm.quantizedSparseBytes() ) );
	require( ratioF32 >= 20.f, "Sparse RBF delta compression ratio should be >= 20x vs dense UE morphs!" );
	std::printf( "[PASS] RbfCorrectives (4/4 kernels exact, 0 allocs, sparse=%zu B [%.1fx vs UE dense %zu B], "
				 "q16=%zu B [%.1fx], %.2f us/eval)\n",
				 sdm.memoryBytes(), ratioF32, sdm.denseBaselineBytes(), sdm.quantizedSparseBytes(), ratioQ16,
				 usPerApply );
}

void testRetargeter() {
	const SkeletonData srcSkel = makeHumanoidSkeleton( 1.0f );	// 172 cm source
	const SkeletonData dstSkel = makeHumanoidSkeleton( 1.35f ); // 232 cm tall enemy/character target!

	std::vector<BoneChainMapping> chains = {
		{ SemanticChainKind::Pelvis, { 0u }, { 0u }, false, false },
		{ SemanticChainKind::Spine, { 1u, 2u, 3u }, { 1u, 2u, 3u }, false, false },
		{ SemanticChainKind::NeckHead, { 4u, 5u }, { 4u, 5u }, false, false },
		{ SemanticChainKind::LeftLeg, { 6u, 7u, 8u }, { 6u, 7u, 8u }, true, true },
		{ SemanticChainKind::RightLeg, { 9u, 10u, 11u }, { 9u, 10u, 11u }, true, true },
		{ SemanticChainKind::LeftArm, { 13u, 14u, 16u }, { 13u, 14u, 16u }, true, false },
		{ SemanticChainKind::RightArm, { 18u, 19u, 20u }, { 18u, 19u, 20u }, true, false },
	};

	RetargetWorkspace ws{};
	AnimationRetargeter retargeter{};
	require( bool( retargeter.initialize( srcSkel, dstSkel, 0u, 0u, chains, ws ) ), "Retargeter init failed" );
	configureHumanoidJoints( ws.ikWorkspace );
	require( std::fabs( retargeter.heightScale() - 1.35f ) < 1e-3f, "Retargeter heightScale mismatch" );

	// Create a crouching + planted-foot source pose with right hand raised.
	PoseBuffer srcPose{}, dstPose{};
	srcPose.resize( srcSkel.boneCount() );
	dstPose.resize( dstSkel.boneCount() );
	srcPose.setBindPose( srcSkel );
	srcPose.setLocal( 0u, V3{ 10.f, 0.f, 92.f }, Quat::identity() );
	srcPose.setLocal( 6u, srcSkel.bindPos[6], quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, -0.3f ) );
	srcPose.setLocal( 7u, srcSkel.bindPos[7], quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 0.6f ) );
	computeModelSpaceFK( srcSkel, srcPose );

	RetargetFrameHints hints{};
	hints.overrideFloorZ = true;
	hints.floorZCm = 0.f;
	hints.rightHandPin.active = true;
	hints.rightHandPin.useWorldTarget = true;
	hints.rightHandPin.worldTargetPos = V3{ 48.f, -20.f, 168.f };

	// Verify ZERO heap allocations in retargetFrame()!
	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	auto rRes = retargeter.retargetFrame( srcPose, dstPose, ws, hints );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "Retargeter::retargetFrame performed heap allocation!" );
	require( bool( rRes ), "Retargeter::retargetFrame failed" );
	require( rRes.value().leftFootPinned || rRes.value().rightFootPinned, "Expected floor foot pinning!" );
	require( rRes.value().rightHandPinned, "Expected right hand contact pinning!" );
	require( std::fabs( dstPose.modelPos( 11u ).z ) < 1.5f, "Target planted foot drifted off floor!" );
	require( simd_length( dstPose.modelPos( 20u ) - hints.rightHandPin.worldTargetPos ) < 2.0f,
			 "Target pinned hand drifted from grip!" );

	std::printf( "[PASS] Retargeter (scale=%.2fx, footZ=%.2f cm, handErr=%.2f cm, 0 allocs)\n",
				 retargeter.heightScale(), dstPose.modelPos( 11u ).z,
				 simd_length( dstPose.modelPos( 20u ) - hints.rightHandPin.worldTargetPos ) );
}

void testMeshProcessorAndColliderFitter() {
	// 1. Meshlets <= 64v / <= 124t on a 20x20 skinned grid (800 triangles, 2 material slots!)
	const EditableMesh grid = makeSkinnedGridPatch( 20u, 20u, 100.f );
	auto mlRes = buildMeshlets( grid );
	require( bool( mlRes ), "buildMeshlets failed" );
	uint32_t totalMlTris = 0u;
	for ( const auto& ml : mlRes.value().meshlets ) {
		require( ml.vertexCount > 0u && ml.vertexCount <= 64u, "Meshlet vertex cap exceeded" );
		require( ml.triangleCount > 0u && ml.triangleCount <= 124u, "Meshlet triangle cap exceeded" );
		totalMlTris += ml.triangleCount;
		const V3 c{ ml.boundCenter[0], ml.boundCenter[1], ml.boundCenter[2] };
		for ( uint32_t k = 0u; k < ml.vertexCount; ++k ) {
			const uint32_t vi = mlRes.value().vertexIndices[ml.vertexOffset + k];
			require( simd_length( grid.vertices[vi].pos - c ) <= ml.boundRadius + 1e-3f,
					 "Meshlet bounding sphere failed strict containment!" );
		}
	}
	require( totalMlTris == grid.triangleCount(), "Meshlet triangle count lost triangles!" );

	// 2. QEM Auto-LOD Simplifier preserving seams & skin weight normalization!
	auto lodRes = simplifyQem( grid, 200u );
	require( bool( lodRes ), "simplifyQem failed" );
	require( lodRes.value().stats.outputTriangles <= 220u && lodRes.value().stats.outputTriangles >= 150u,
			 "QEM LOD output triangle count out of expected target band" );
	for ( const auto& v : lodRes.value().mesh.vertices ) {
		const float wSum = v.boneWeights[0] + v.boneWeights[1] + v.boneWeights[2] + v.boneWeights[3];
		require( std::fabs( wSum - 1.f ) < 1e-4f, "QEM LOD broke skin weight normalization!" );
	}

	// 3. Stress-Aligned Voronoi Pre-Fracture Cutter: watertight closed chunks + exact mass conservation!
	const EditableMesh stoneBlock = makeClosedBoxMesh( V3{ 0.f, 0.f, 50.f }, V3{ 50.f, 50.f, 50.f }, 0u );
	const std::vector<V3> seeds = {
		V3{ -25.f, -20.f, 25.f }, V3{ 25.f, -25.f, 25.f }, V3{ -20.f, 25.f, 25.f }, V3{ 25.f, 20.f, 25.f },
		V3{ -25.f, -25.f, 75.f }, V3{ 25.f, -20.f, 75.f }, V3{ -20.f, 25.f, 75.f }, V3{ 25.f, 25.f, 75.f },
	};
	auto fracRes = preFractureVoronoi( stoneBlock, seeds, 1u, V3{ 1.5f, 1.f, 1.f }, 2400.f );
	require( bool( fracRes ), "preFractureVoronoi failed" );
	require( fracRes.value().chunks.size() == 8u, "Expected 8 Voronoi fracture chunks" );
	float sumVolM3 = 0.f;
	for ( const auto& ch : fracRes.value().chunks ) {
		require( ch.openBoundaryEdges == 0u, "Voronoi fracture chunk is NOT watertight!" );
		require( ch.volumeM3 > 0.01f && ch.massKg > 1.f, "Voronoi chunk mass/volume invalid" );
		require( ch.inertiaTensorKgM2[0][0] > 0.f && ch.inertiaTensorKgM2[1][1] > 0.f &&
					 ch.inertiaTensorKgM2[2][2] > 0.f,
				 "Voronoi chunk inertia tensor diagonal must be positive" );
		sumVolM3 += ch.volumeM3;
	}
	// Total block volume = 1.0 m^3 (100cm x 100cm x 100cm)!
	require( std::fabs( sumVolM3 - 1.0f ) < 0.02f, "Voronoi fracture did not conserve total solid volume!" );
	require( !fracRes.value().adjacency.empty(), "Voronoi fracture produced empty adjacency graph" );

	// Export directly into DestructionSystem StructuralCell & StructuralBond!
	std::vector<engine::world::destruction::StructuralCell> dCells;
	std::vector<engine::world::destruction::StructuralBond> dBonds;
	fracRes.value().buildDestructionTopology( dCells, dBonds );
	require( dCells.size() == 8u && dBonds.size() == fracRes.value().adjacency.size(),
			 "DestructionSystem topology bridge mismatch!" );

	// 4. ColliderFitter: PCA Capsule, PCA OBB & 3D Quickhull strict containment!
	std::vector<V3> cloud;
	for ( int i = 0; i < 64; ++i ) {
		const float a = float( i ) * 0.37f;
		const float z = -22.f + 44.f * ( float( i ) / 63.f );
		cloud.push_back( V3{ 6.5f * std::cos( a ), 5.0f * std::sin( a ), z } );
	}
	auto cap = fitCapsulePca( cloud, 0.1f );
	auto obb = fitObbPca( cloud, 0.1f );
	auto hull = computeQuickhull3D( cloud );
	require( bool( cap ) && bool( obb ) && bool( hull ), "ColliderFitter failed" );
	for ( const V3& p : cloud ) {
		require( cap.value().signedDistance( p ) <= 1e-3f, "Point escaped fitted PCA capsule!" );
		require( obb.value().contains( p, 1e-3f ), "Point escaped fitted PCA OBB!" );
	}
	require( hull.value().maxPointExcess( cloud ) <= 1e-2f, "Point escaped fitted 3D Quickhull!" );
	require( hull.value().vertices.size() <= 32u, "Quickhull exceeded max vertex budget!" );

	// Seven sites reduced from a fitted belt seam. If the approximation
	// tolerance cuts the visible cap in two, joining both boundary cycles
	// to one apex creates a pinched surface. Conservative planes alone pass.
	std::array<V3, 7> seam{ {
		{ -1.62305474f, -11.8080168f, 105.282936f },
		{ -1.60807049f, -11.6485147f, 105.282829f },
		{ -1.27455461f, -11.852313f, 105.289986f },
		{ -0.750111818f, -11.8899832f, 105.300095f },
		{ -0.706527889f, 11.8551645f, 104.888084f },
		{ -0.702605307f, -11.731595f, 105.30088f },
		{ 10.1452732f, 0.000886267109f, 102.564011f },
	} };
	const auto verifyHull = [&]( const ColliderFitterConfig& cfg ) {
		const auto fitted = computeQuickhull3D( seam, cfg );
		require( bool( fitted ), "Could not fit nearly coplanar sites" );
		const auto& mesh = fitted.value();
		const auto n = mesh.vertices.size();
		require( n >= 4 && n <= seam.size() && n <= cfg.maxHullVertices && mesh.volumeCm3 > 0.f &&
				 mesh.indices.size() == 6 * n - 12, "Convex surface is not a triangulated sphere" );
		require( mesh.maxPointExcess( seam ) <= 1e-4f, "Seam escaped fitted planes" );
		unsigned edges[7][7]{};
		for ( size_t j = 0; j < mesh.indices.size(); j += 3 ) {
			for ( size_t i = 0; i < 3; ++i ) {
				const auto u = mesh.indices[j + i], v = mesh.indices[j + ( i + 1 ) % 3];
				require( u < n && v < n && u != v && ++edges[u][v] == 1, "Invalid oriented edge" );
			}
		}
		for ( size_t u = 0; u < n; ++u )
			for ( size_t v = 0; v < n; ++v )
				require( edges[u][v] == edges[v][u], "Open convex edge" );
	};
	ColliderFitterConfig seamConfig;
	verifyHull( seamConfig );
	for ( float tolerance : { 1e-7f, 1e-3f } ) {
		seamConfig.quickhullEpsilonCm = tolerance;
		for ( uint32_t budget = 4; budget <= 7; ++budget ) {
			seamConfig.maxHullVertices = budget;
			for ( unsigned start = 0; start < seam.size(); ++start ) {
				verifyHull( seamConfig );
				std::rotate( seam.begin(), seam.begin() + 1, seam.end() );
			}
		}
	}
	seamConfig.quickhullEpsilonCm = std::numeric_limits<float>::quiet_NaN();
	require( !computeQuickhull3D( seam, seamConfig ), "Accepted non-finite tolerance" );
	seam[0].y = std::numeric_limits<float>::infinity();
	require( !computeQuickhull3D( seam ), "Accepted non-finite point" );

	// Fit skinned hitboxes on humanoid mesh
	const SkeletonData skel = makeHumanoidSkeleton( 1.f );
	EditableMesh torso = makeClosedBoxMesh( V3{ 0.f, 0.f, 100.f }, V3{ 16.f, 14.f, 24.f }, 0u, 0u );
	const std::vector<std::string> boneNames{ "pelvis" };
	auto fitSet = fitSkinnedHitboxes( torso, skel, boneNames );
	require( bool( fitSet ) && !fitSet.value().colliders.empty(), "fitSkinnedHitboxes failed" );
	auto parsedColJson = parseConfigJson( fitSet.value().exportToJson() );
	require( bool( parsedColJson ), "ColliderFitter JSON export failed strict RFC 8259 parse!" );

	const auto qVerts = grid.packQuantizedVertices();
	require( qVerts.size() == grid.vertices.size(), "packQuantizedVertices count mismatch" );
	std::printf( "[PASS] MeshProcessor & ColliderFitter (meshlets=%zu @ %zu B/ml, qVert=%zu B/v, QEM %u->%u "
				 "tris, Voronoi 8 chunks vol=%.4f m3 watertight, Quickhull=%zu v / %zu planes)\n",
				 mlRes.value().meshlets.size(), sizeof( CookMeshletDesc ), sizeof( QuantizedSkinnedVertex ),
				 grid.triangleCount(), lodRes.value().stats.outputTriangles, sumVolM3,
				 hull.value().vertices.size(), hull.value().planes.size() );
}

void testAssetValidatorAndCanaries() {
	AssetPackage pkg{};
	pkg.packageName = "hero_character_pkg";
	pkg.materials.push_back( MaterialAuditRecord{
		"skin_pbr",
		{ ShaderNodeAuditRecord{ "Principled", "ShaderNodeBsdfPrincipled", "" },
		  ShaderNodeAuditRecord{ "MicroOil", "ShaderNodeMix", "SkinGroup" } },
	} );

	EditableMesh body = makeClosedBoxMesh( V3{ 0.f, 0.f, 100.f }, V3{ 18.f, 14.f, 30.f }, 0u, 0u );
	auto mlRes = buildMeshlets( body );
	require( bool( mlRes ), "Canary meshlets failed" );

	MeshAuditRecord meshRec{};
	meshRec.name = "body_torso";
	meshRec.mesh = body;
	meshRec.expectClosedManifold = true;
	meshRec.skinned = true;
	meshRec.meshlets = mlRes.value().meshlets;
	meshRec.meshletVertexIndices = mlRes.value().vertexIndices;
	meshRec.meshletPrimitiveIndices = mlRes.value().primitiveIndices;
	pkg.meshes.push_back( meshRec );

	pkg.hasSkeleton = true;
	pkg.skeleton = makeHumanoidSkeleton( 1.f );
	JointConstraint kneeJc{};
	kneeJc.boneIndex = 7u;
	kneeJc.kind = JointKind::Hinge;
	kneeJc.hingeMinRad = 0.f;
	kneeJc.hingeMaxRad = 2.4f;
	pkg.jointConstraints.push_back( kneeJc );

	pkg.requiredCorrectiveTargets = { "shoulder_l_up_90" };
	pkg.correctiveTargets.push_back(
		CorrectiveTargetRecord{ "shoulder_l_up_90", 0u, uint32_t( body.vertices.size() ), 4u } );

	pkg.expectedGroomStrandCount = 4u;
	for ( uint32_t s = 0u; s < 4u; ++s )
		pkg.groomStrands.push_back(
			GroomStrandRecord{ { V3{ 0.f, 0.f, 160.f }, V3{ -5.f, float( s ), 145.f } } } );

	// Build a valid cooked ORCK bundle with Mesh -> Material dependency edge!
	const Uuid bundleId = makeTestUuid( 1u );
	const Uuid matId = makeTestUuid( 2u );
	const Uuid meshId = makeTestUuid( 3u );
	CookBundleBuilder cbb( bundleId );
	cbb.addMaterial( "skin_pbr", matId, Uuid{}, Uuid{}, { 0.8f, 0.65f, 0.55f, 1.f }, 0.45f, 0.f );
	const auto cookVerts = body.toCookVertices();
	cbb.addMesh( "body_torso", meshId, cookVerts, mlRes.value().meshlets, mlRes.value().vertexIndices,
				 mlRes.value().primitiveIndices, 0u );
	cbb.addDependency( meshId, matId, CookDependencyKind::Material );
	pkg.cookedBundleBytes = cbb.build();
	pkg.rootBundleAssetUuids = { meshId };

	AssetValidator validator{};
	const auto baseRep = validator.validatePackage( pkg );
	require( baseRep.passed && baseRep.errorCount == 0u, "Valid baseline package failed AssetValidator!" );

	// Run built-in deliberate omission canary suite and require 100% catch rate!
	const auto canaryRep = validator.runOmissionCanarySuite( pkg );
	require( canaryRep.allCaught(), "AssetValidator omission canary suite missed a defect!" );
	require( canaryRep.totalCanaries >= 10u, "Expected at least 10 active omission canaries" );

	// Also verify ORCK dependency cycle + orphan asset rejection explicitly!
	{
		CookBundleBuilder cycBuilder( makeTestUuid( 4u ) );
		const Uuid orphanId = makeTestUuid( 5u );
		cycBuilder.addMaterial( "skin_pbr", matId, Uuid{}, Uuid{}, { 1.f, 1.f, 1.f, 1.f }, 0.5f, 0.f );
		cycBuilder.addMaterial( "orphan_mat", orphanId, Uuid{}, Uuid{}, { 1.f, 1.f, 1.f, 1.f }, 0.5f, 0.f );
		cycBuilder.addMesh( "body_torso", meshId, cookVerts, mlRes.value().meshlets,
							mlRes.value().vertexIndices, mlRes.value().primitiveIndices, 0u );
		cycBuilder.addDependency( meshId, matId, CookDependencyKind::Material );
		cycBuilder.addDependency( matId, meshId, CookDependencyKind::Hard ); // Cycle!
		const auto cycBytes = cycBuilder.build();
		ValidationReport cycRep{};
		std::array<Uuid, 1> roots{ meshId };
		validator.validateCookedBundle( cycBytes, roots, "cyc_test", cycRep );
		require( cycRep.hasError( ValidationErrorCode::BundleDependencyCycle ),
				 "AssetValidator failed to catch ORCK dependency cycle!" );
		require( cycRep.hasError( ValidationErrorCode::BundleOrphanAsset ),
				 "AssetValidator failed to catch ORCK orphan asset!" );
	}

	// Verify validateCookedBundle forwards lifted maxMeshletVertices / maxMeshletTriangles to
	// CookBundleView::open!
	{
		constexpr uint32_t kBigVerts = 72u;
		constexpr uint32_t kBigTris = 130u;
		std::vector<CookVertex> bigVerts( kBigVerts );
		std::vector<uint32_t> bigVIdx( kBigVerts );
		for ( uint32_t i = 0u; i < kBigVerts; ++i ) {
			const float a = float( i ) * 0.08726646f;
			bigVerts[i].px = std::cos( a ) * 10.f;
			bigVerts[i].py = std::sin( a ) * 10.f;
			bigVerts[i].pz = float( i ) * 0.25f;
			bigVerts[i].nz = 1.f;
			bigVIdx[i] = i;
		}
		std::vector<uint8_t> bigPIdx;
		bigPIdx.reserve( kBigTris * 3u );
		for ( uint32_t t = 0u; t < kBigTris; ++t ) {
			bigPIdx.push_back( uint8_t( t % ( kBigVerts - 2u ) ) );
			bigPIdx.push_back( uint8_t( ( t % ( kBigVerts - 2u ) ) + 1u ) );
			bigPIdx.push_back( uint8_t( ( t % ( kBigVerts - 2u ) ) + 2u ) );
		}
		CookMeshletDesc bigMl{};
		bigMl.vertexCount = kBigVerts;
		bigMl.triangleCount = kBigTris;
		bigMl.boundRadius = 30.f;
		bigMl.coneAxis[2] = 1.f;
		bigMl.coneCutoff = 1.f;

		AssetCookerConfig bigCookCfg{};
		bigCookCfg.maxMeshletVertices = 128u;
		bigCookCfg.maxMeshletTriangles = 256u;
		CookBundleBuilder bigBuilder( makeTestUuid( 6u ), bigCookCfg );
		bigBuilder.addMaterial( "skin_pbr", matId, Uuid{}, Uuid{}, { 1.f, 1.f, 1.f, 1.f }, 0.5f, 0.f );
		bigBuilder.addMesh( "lifted_meshlet", meshId, bigVerts, std::span<const CookMeshletDesc>( &bigMl, 1u ),
							bigVIdx, bigPIdx, 0u );
		bigBuilder.addDependency( meshId, matId, CookDependencyKind::Material );
		const auto bigBytes = bigBuilder.build();
		std::array<Uuid, 1> roots{ meshId };

		// Default 64v/124t validator MUST reject the 72v/130t meshlet bundle
		ValidationReport defaultRep{};
		validator.validateCookedBundle( bigBytes, roots, "big_meshlet_default", defaultRep );
		require( !defaultRep.passed && defaultRep.hasError( ValidationErrorCode::BundleHeaderCorrupt ),
				 "Default AssetValidator (64v/124t) should reject 72v/130t cooked bundle" );

		// Lifted 128v/256t validator MUST forward caps to CookBundleView::open and PASS!
		AssetValidatorConfig liftedCfg{};
		liftedCfg.maxMeshletVertices = 128u;
		liftedCfg.maxMeshletTriangles = 256u;
		AssetValidator liftedValidator( liftedCfg );
		ValidationReport liftedRep{};
		liftedValidator.validateCookedBundle( bigBytes, roots, "big_meshlet_lifted", liftedRep );
		require( liftedRep.passed && liftedRep.errorCount == 0u,
				 "Lifted AssetValidator (128v/256t) rejected valid 72v/130t cooked bundle!" );
	}

	std::printf(
		"[PASS] AssetValidator & Omission Canaries (%u/%u canaries caught + cycle/orphan checks, ORCK=%zu B)\n",
		canaryRep.caughtCanaries, canaryRep.totalCanaries, pkg.cookedBundleBytes.size() );
}

void testCharacterWorkbench() {
	const SkeletonData skel = makeHumanoidSkeleton( 1.f );
	PoseBuffer pose{};
	pose.resize( skel.boneCount() );
	pose.setBindPose( skel );
	computeModelSpaceFK( skel, pose );

	CharacterWorkbench wb{};
	// 1. Verify True Side View (orthographic sagittal -Y looking +Y; +X forward goes right, +Z up)
	//    and OppositeSideView (+Y looking -Y; +X forward goes left), plus Multi-Angle 2x2 Quad View!
	const auto sideCam = wb.makeCameraPreset( WorkbenchViewPreset::TrueSideView, V3{ 0.f, 0.f, 90.f } );
	require( sideCam.isOrthographic && sideCam.eyeCm.y < -100.f && std::fabs( sideCam.eyeCm.x ) < 1e-4f,
			 "TrueSideView camera preset misaligned!" );
	const V3 sideRight{ sideCam.viewMatrix.columns[0].x, sideCam.viewMatrix.columns[1].x,
						sideCam.viewMatrix.columns[2].x };
	const V3 sideUp{ sideCam.viewMatrix.columns[0].y, sideCam.viewMatrix.columns[1].y,
					 sideCam.viewMatrix.columns[2].y };
	const simd_float4 fwdClip =
		simd_mul( sideCam.projMatrix, simd_mul( sideCam.viewMatrix, simd_make_float4( 10.f, 0.f, 90.f, 1.f ) ) );
	require( std::fabs( sideRight.x - 1.f ) < 1e-5f && std::fabs( sideRight.y ) < 1e-5f &&
				 std::fabs( sideRight.z ) < 1e-5f && std::fabs( sideUp.z - 1.f ) < 1e-5f && fwdClip.x > 0.f,
			 "TrueSideView must map +X forward to screen right and +Z to screen up!" );
	const auto oppCam = wb.makeCameraPreset( WorkbenchViewPreset::OppositeSideView, V3{ 0.f, 0.f, 90.f } );
	const V3 oppRight{ oppCam.viewMatrix.columns[0].x, oppCam.viewMatrix.columns[1].x,
					   oppCam.viewMatrix.columns[2].x };
	const simd_float4 oppFwdClip =
		simd_mul( oppCam.projMatrix, simd_mul( oppCam.viewMatrix, simd_make_float4( 10.f, 0.f, 90.f, 1.f ) ) );
	require( oppCam.isOrthographic && oppCam.eyeCm.y > 100.f && std::fabs( oppRight.x + 1.f ) < 1e-5f &&
				 oppFwdClip.x < 0.f,
			 "OppositeSideView must look from +Y toward -Y (+X forward to screen left)!" );
	const auto quad = wb.makeMultiAngleQuadView( V3{ 0.f, 0.f, 90.f }, 12u );
	require( quad.sampleFrameIndex == 12u && quad.panels[0].preset == WorkbenchViewPreset::TrueSideView &&
				 quad.panels[3].preset == WorkbenchViewPreset::TopDownView,
			 "MultiAngleQuadView preset mismatch!" );

	// 2. Verify heatmap color ramp (green -> amber -> red) and ZERO-alloc DebugDraw emission!
	const uint32_t colSafe = wb.jointViolationHeatmapColor( 0.2f );
	const uint32_t colViol = wb.jointViolationHeatmapColor( 1.05f );
	require( colSafe != colViol && colViol == engine::telemetry::kColorRed,
			 "Joint heatmap color ramp mismatch!" );

	DebugDraw dd{};
	std::vector<BoneSideTag> sides( skel.boneCount(), BoneSideTag::Center );
	sides[6] = sides[7] = sides[8] = sides[13] = sides[14] = sides[16] = BoneSideTag::Left;
	sides[9] = sides[10] = sides[11] = sides[18] = sides[19] = sides[20] = BoneSideTag::Right;
	std::vector<float> viols( skel.boneCount(), 0.25f );
	viols[7] = 1.02f;

	EditableMesh torso = makeClosedBoxMesh( V3{ 0.f, 0.f, 100.f }, V3{ 16.f, 14.f, 24.f }, 0u, 0u );
	auto fitSet = fitSkinnedHitboxes( torso, skel );
	const std::vector<SocketGizmo> sockets = { { "weapon_r", 20u, V3{ 0.f, -2.f, 0.f }, Quat::identity() } };
	const V3 com{ 2.f, 0.f, 95.f };
	SupportPolygon sup{};
	sup.addVertex( V2{ -10.f, -15.f } );
	sup.addVertex( V2{ 10.f, -15.f } );
	sup.addVertex( V2{ 10.f, 15.f } );
	sup.addVertex( V2{ -10.f, 15.f } );
	sup.buildConvexHull();

	WorkbenchOverlayOptions opts{};
	opts.drawSkinWeightHeatmap = true;
	opts.skinHeatmapBoneIndex = 0;

	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	wb.emitOverlays( dd, skel, pose, opts, sides, viols, &torso, &fitSet.value(), sockets, &com, &sup );
	dd.buildDrawLists();
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "CharacterWorkbench::emitOverlays allocated!" );
	require( dd.lineVertices().size() > 100u, "CharacterWorkbench emitted too few wireframe vertices!" );
	require( dd.textAnchors().size() == 1u, "Expected 1 socket text anchor!" );

	// 3. Verify strict PoseBook separation: approved pose remains immutable when proposals are added/cleared!
	PoseBook book{};
	const auto idleSnap =
		PoseBook::captureSnapshot( 0u, "idle_rest", BlockingPhase::ApprovedKey, pose, com, 0.1f, 8, 11 );
	auto idleId = book.approvePose( "idle_rest", idleSnap );
	require( bool( idleId ), "Failed to approve idle pose" );
	// Duplicate approval name must fail cleanly!
	require( !book.approvePose( "idle_rest", idleSnap ), "Duplicate approval name should fail!" );

	std::vector<PoseSnapshotRecord> transFrames = {
		PoseBook::captureSnapshot( 1u, "step_anticipation", BlockingPhase::Anticipation, pose, com, 0.2f, 8,
								   11 ),
		PoseBook::captureSnapshot( 2u, "step_contact", BlockingPhase::Contact, pose, com, 0.35f, 8, 11 ),
	};
	auto transId = book.addProposedTransition( "idle_to_walk", idleId.value(), idleId.value(), transFrames );
	require( bool( transId ), "Failed to add proposed transition" );

	const std::string stripJson = book.exportComparisonStripJson( transId.value() );
	require( bool( parseConfigJson( stripJson ) ), "Workbench comparison strip JSON invalid!" );
	const std::string stripCsv = book.exportComparisonStripCsv( transId.value() );
	require( stripCsv.find( "step_anticipation" ) != std::string::npos, "Workbench CSV missing frame label!" );

	book.clearProposals();
	require( book.proposedTransitions().empty() && book.approvedPoses().size() == 1u,
			 "Clearing proposals mutated approved poses!" );

	std::printf(
		"[PASS] CharacterWorkbench (Side+QuadView, %zu debug line verts, 0 allocs, PoseBook isolated)\n",
		dd.lineVertices().size() );
}

SkeletonData makeLargeRigSkeleton( uint32_t boneCount ) {
	SkeletonData s{};
	s.parentIndex.resize( boneCount, -1 );
	s.bindPos.resize( boneCount, V3{ 0.f, 0.f, 0.f } );
	s.bindRot.assign( boneCount, Quat::identity() );
	s.bindScale.assign( boneCount, V3{ 1.f, 1.f, 1.f } );
	s.parentIndex[0] = -1;
	s.bindPos[0] = V3{ 0.f, 0.f, 96.f };
	// Build 16 distinct 24-bone chains branching off root/spine so chains exceed old kIkMaxChainLen=16
	// and total bone count hits 400 (> 255)!
	for ( uint32_t b = 1u; b < boneCount; ++b ) {
		const uint32_t chainIdx = ( b - 1u ) / 24u;
		const uint32_t stepInChain = ( b - 1u ) % 24u;
		if ( stepInChain == 0u ) {
			s.parentIndex[b] = 0;
			const float ang = float( chainIdx ) * 0.38f;
			s.bindPos[b] = V3{ 12.f * std::cos( ang ), 12.f * std::sin( ang ), 6.f };
		} else {
			s.parentIndex[b] = int16_t( b - 1u );
			const float ang = float( chainIdx ) * 0.38f;
			s.bindPos[b] = V3{ 2.5f * std::cos( ang ), 2.5f * std::sin( ang ), 1.2f };
		}
	}
	s.computeInverseBindPose();
	return s;
}

void testArbitrarySkinWeightsAnd400Bones() {
	constexpr uint32_t kBones = 400u;
	const SkeletonData skel400 = makeLargeRigSkeleton( kBones );
	require( bool( skel400.validate() ) && skel400.boneCount() == kBones, "400-bone skeleton invalid!" );

	// 1. Build an 8-weight 400-bone skinned grid patch (high bone indices 300..399, > 255!).
	EditableMesh grid8 = makeSkinnedGridPatch( 12u, 12u, 100.f );
	for ( size_t vi = 0u; vi < grid8.vertices.size(); ++vi ) {
		auto& v = grid8.vertices[vi];
		std::array<SkinInfluence, 8> infs{};
		for ( uint32_t k = 0u; k < 8u; ++k ) {
			const uint16_t b = uint16_t( 300u + ( ( vi * 3u + k * 13u ) % 99u ) );
			infs[k] = SkinInfluence{ ( k == 7u ) ? uint16_t( 399u ) : b, float( 8u - k ) };
		}
		v.setInfluences( infs, 8u );
		require( v.activeInfluenceCount() == 8u, "Expected 8 active influences per vertex" );
		require( std::fabs( v.totalWeight() - 1.f ) < 1e-5f, "8-weight vertex sum != 1.0" );
		require( v.boneWeight( 399u ) > 0.f, "Bone 399 missing from 8-weight vertex!" );
	}

	// Verify QuantizedSkinnedMesh preserves uint16_t bone indices > 255 AND all 8 weights (sum == 65535)!
	const QuantizedSkinnedMesh qMesh8 = grid8.packQuantizedMesh( 8u );
	require( qMesh8.vertices.size() == grid8.vertices.size(), "QuantizedSkinnedMesh vertex count mismatch" );
	require( qMesh8.maxInfluencesPerVertex == 8u, "QuantizedSkinnedMesh maxInfluencesPerVertex != 8" );
	require( qMesh8.extraInfluences.size() == grid8.vertices.size() * 4u,
			 "QuantizedSkinnedMesh 8-weight overflow count mismatch" );
	bool sawHighBoneInline = false;
	bool sawBone399Overflow = false;
	for ( const auto& qv : qMesh8.vertices ) {
		require( qv.extraInfluenceCount == 4u, "Expected 4 overflow influences for 8-weight vertex" );
		require( qv.totalQuantizedWeight( qMesh8.extraInfluences ) == 65535u,
				 "Quantized 8-weight sum != 65535!" );
		for ( int i = 0; i < 4; ++i ) {
			if ( qv.boneIndices[i] >= 300u )
				sawHighBoneInline = true;
		}
		for ( uint32_t e = 0u; e < qv.extraInfluenceCount; ++e ) {
			if ( qMesh8.extraInfluences[qv.extraInfluenceOffset + e].boneIndex == 399u )
				sawBone399Overflow = true;
		}
	}
	require( sawHighBoneInline && sawBone399Overflow,
			 "QuantizedSkinnedVertex failed to preserve bone indices > 255!" );

	// Verify QEM Auto-LOD preserves all 8 weights normalized to 1.000 (not truncated to 4!).
	MeshProcessorConfig mpCfg8{};
	mpCfg8.maxBoneInfluences = 8u;
	auto lod8 = simplifyQem( grid8, 120u, std::numeric_limits<float>::infinity(), mpCfg8 );
	require( bool( lod8 ), "8-weight QEM Auto-LOD failed" );
	uint32_t maxObservedInf8 = 0u;
	bool lodPreservedBone399 = false;
	for ( const auto& v : lod8.value().mesh.vertices ) {
		const uint32_t cnt = v.activeInfluenceCount();
		maxObservedInf8 = std::max( maxObservedInf8, cnt );
		require( cnt >= 1u && cnt <= 8u, "8-weight QEM output exceeded 8 influences" );
		require( std::fabs( v.totalWeight() - 1.f ) < 1e-4f, "8-weight QEM broke normalization!" );
		if ( v.boneWeight( 399u ) > 0.f )
			lodPreservedBone399 = true;
	}
	require( maxObservedInf8 == 8u && lodPreservedBone399,
			 "8-weight QEM Auto-LOD failed to preserve 8 influences / bone 399!" );

	// Verify lifted Meshlet config (> 64v / > 124t) works cleanly via MeshProcessorConfig!
	MeshProcessorConfig mpCfgLargeMl{};
	mpCfgLargeMl.maxMeshletVertices = 128u;
	mpCfgLargeMl.maxMeshletTriangles = 200u;
	auto largeMl = buildMeshlets( grid8, mpCfgLargeMl );
	require( bool( largeMl ) && !largeMl.value().meshlets.empty(), "Lifted meshlet config failed" );
	bool sawOver64Verts = false;
	for ( const auto& ml : largeMl.value().meshlets ) {
		require( ml.vertexCount <= 128u && ml.triangleCount <= 200u, "Lifted meshlet cap violated" );
		if ( ml.vertexCount > 64u )
			sawOver64Verts = true;
	}
	require( sawOver64Verts, "Expected lifted meshlet config to pack > 64 vertices per meshlet!" );

	// 2. Build a 12-weight 400-bone closed box & grid and test QEM + Quantized + AssetValidator +
	// ColliderFitter + CharacterWorkbench!
	EditableMesh box12 = makeClosedBoxMesh( V3{ 0.f, 0.f, 100.f }, V3{ 18.f, 14.f, 30.f }, 0u, 0u );
	for ( size_t vi = 0u; vi < box12.vertices.size(); ++vi ) {
		std::array<SkinInfluence, 12> infs{};
		for ( uint32_t k = 0u; k < 12u; ++k ) {
			const uint16_t b = ( k == 11u ) ? uint16_t( 399u ) : uint16_t( 350u + k * 4u );
			infs[k] = SkinInfluence{ b, float( 12u - k ) };
		}
		box12.vertices[vi].setInfluences( infs, 12u );
		require( box12.vertices[vi].activeInfluenceCount() == 12u, "Expected 12 active influences!" );
		require( std::fabs( box12.vertices[vi].totalWeight() - 1.f ) < 1e-5f, "12-weight sum != 1.0!" );
	}
	const QuantizedSkinnedMesh qBox12 = box12.packQuantizedMesh( 12u );
	require( qBox12.maxInfluencesPerVertex == 12u &&
				 qBox12.extraInfluences.size() == box12.vertices.size() * 8u,
			 "12-weight QuantizedSkinnedMesh mismatch!" );
	for ( const auto& qv : qBox12.vertices ) {
		require( qv.totalQuantizedWeight( qBox12.extraInfluences ) == 65535u,
				 "12-weight quantized sum != 65535!" );
	}

	EditableMesh grid12 = makeSkinnedGridPatch( 10u, 10u, 80.f );
	for ( size_t vi = 0u; vi < grid12.vertices.size(); ++vi ) {
		std::array<SkinInfluence, 12> infs{};
		for ( uint32_t k = 0u; k < 12u; ++k )
			infs[k] = SkinInfluence{ uint16_t( 280u + k * 10u ), float( 12u - k ) };
		grid12.vertices[vi].setInfluences( infs, 12u );
	}
	MeshProcessorConfig mpCfg12{};
	mpCfg12.maxBoneInfluences = 12u;
	auto lod12 = simplifyQem( grid12, 90u, std::numeric_limits<float>::infinity(), mpCfg12 );
	require( bool( lod12 ), "12-weight QEM Auto-LOD failed" );
	uint32_t maxObservedInf12 = 0u;
	for ( const auto& v : lod12.value().mesh.vertices ) {
		maxObservedInf12 = std::max( maxObservedInf12, v.activeInfluenceCount() );
		require( std::fabs( v.totalWeight() - 1.f ) < 1e-4f, "12-weight QEM broke normalization!" );
	}
	require( maxObservedInf12 == 12u, "12-weight QEM failed to preserve all 12 weights!" );

	// 3. Verify ColliderFitter discovers dominant bone sitting inside overflow extraInfluences (bone 395)!
	EditableMesh overflowColMesh = makeClosedBoxMesh( V3{ 0.f, 0.f, 100.f }, V3{ 10.f, 10.f, 16.f }, 0u, 0u );
	for ( auto& v : overflowColMesh.vertices ) {
		v.clearInfluences();
		// Put 4 weaker inline influences + dominant weight 0.55 on bone 395 in overflow slot 6!
		for ( uint32_t k = 0u; k < 6u; ++k )
			v.addRawInfluence( uint16_t( 10u + k ), 0.075f );
		v.addRawInfluence( 395u, 0.55f );
	}
	ColliderFitterConfig cfCfg{};
	cfCfg.minDominantWeight = 0.25f;
	auto fit400 = fitSkinnedHitboxes( overflowColMesh, skel400, {}, FittedShapeKind::Capsule, cfCfg );
	require( bool( fit400 ) && fit400.value().colliders.size() == 1u &&
				 fit400.value().colliders[0].boneIndex == 395u,
			 "ColliderFitter failed to read dominant bone 395 from overflow influences!" );

	// 4. Verify CharacterWorkbench skin-weight heatmap reads bone 399 from overflow slot 11 with 0 allocs!
	PoseBuffer pose400{};
	pose400.resize( kBones );
	pose400.setBindPose( skel400 );
	computeModelSpaceFK( skel400, pose400 );

	CharacterWorkbench wb{};
	DebugDraw dd{};
	WorkbenchOverlayOptions opts{};
	opts.drawAnatomicalGrid = false;
	opts.drawSkeleton = false;
	opts.drawHitboxes = false;
	opts.drawSockets = false;
	opts.drawComAndSupport = false;
	opts.drawSkinWeightHeatmap = true;
	opts.skinHeatmapBoneIndex = 399;

	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	wb.emitOverlays( dd, skel400, pose400, opts, {}, {}, &box12 );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "CharacterWorkbench 12-weight 400-bone heatmap allocated!" );
	dd.buildDrawLists();
	require( !dd.lineVertices().empty(), "CharacterWorkbench emitted no lines for 12-weight heatmap!" );
	const uint32_t zeroColor = CharacterWorkbench::skinWeightHeatmapColor( 0.f );
	bool sawNonZeroHeat = false;
	for ( const auto& lv : dd.lineVertices() ) {
		if ( lv.colorRgba8 != zeroColor ) {
			sawNonZeroHeat = true;
			break;
		}
	}
	require( sawNonZeroHeat, "CharacterWorkbench skin heatmap missed bone 399 in overflow slot 11!" );

	// 5. AssetValidator: 8-weight PASS under default (8) / FAIL under 4; 9-weight FAIL under 8; 12-weight PASS
	// under 12 (including strict JSON config override)!
	AssetPackage pkg8{};
	pkg8.packageName = "rig_400_8w";
	pkg8.materials.push_back( MaterialAuditRecord{
		"pbr", { ShaderNodeAuditRecord{ "Principled", "ShaderNodeBsdfPrincipled", "" } } } );
	EditableMesh box8 = makeClosedBoxMesh( V3{ 0.f, 0.f, 100.f }, V3{ 18.f, 14.f, 30.f }, 0u, 0u );
	for ( auto& v : box8.vertices ) {
		std::array<SkinInfluence, 8> infs{};
		for ( uint32_t k = 0u; k < 8u; ++k )
			infs[k] = SkinInfluence{ uint16_t( 392u + k ), float( 8u - k ) };
		v.setInfluences( infs, 8u );
	}
	auto mlBox8 = buildMeshlets( box8 );
	require( bool( mlBox8 ), "box8 meshlets failed" );
	pkg8.meshes.push_back( MeshAuditRecord{ "body_8w",
											box8,
											true,
											true,
											{},
											mlBox8.value().meshlets,
											mlBox8.value().vertexIndices,
											mlBox8.value().primitiveIndices } );
	pkg8.hasSkeleton = true;
	pkg8.skeleton = skel400;

	AssetValidator val8{}; // Default maxBoneInfluences == 8
	require( val8.validatePackage( pkg8 ).passed,
			 "8-weight 400-bone mesh should PASS default validator (max=8)!" );

	AssetValidatorConfig cfg4{};
	cfg4.maxBoneInfluences = 4u;
	require(
		AssetValidator( cfg4 ).validatePackage( pkg8 ).hasError( ValidationErrorCode::SkinInfluenceOverflow ),
		"8-weight mesh must FAIL with SkinInfluenceOverflow when maxBoneInfluences=4!" );

	// 9-weight vertex must FAIL with SkinInfluenceOverflow under max=8!
	AssetPackage pkg9 = pkg8;
	pkg9.meshes[0].mesh.vertices[0].clearInfluences();
	for ( uint32_t k = 0u; k < 9u; ++k )
		pkg9.meshes[0].mesh.vertices[0].addRawInfluence( uint16_t( 390u + k ), 1.f / 9.f );
	require( val8.validatePackage( pkg9 ).hasError( ValidationErrorCode::SkinInfluenceOverflow ),
			 "9-weight vertex must FAIL with SkinInfluenceOverflow under max=8!" );

	// Out-of-range bone 400 in overflow slot must FAIL with SkinBoneIndexOutOfRange!
	AssetPackage pkgOob = pkg8;
	pkgOob.meshes[0].mesh.vertices[0].extraInfluences[3].boneIndex = 400u;
	require( val8.validatePackage( pkgOob ).hasError( ValidationErrorCode::SkinBoneIndexOutOfRange ),
			 "Out-of-range bone 400 in overflow slot was not caught!" );

	// Parse a custom JSON override with max_bone_influences = 12 and validate 12-weight 400-bone mesh!
	const char* cfg12Json = R"({
		"schema_version": 1,
		"max_meshlet_vertices": 64,
		"max_meshlet_triangles": 124,
		"max_bone_influences": 12,
		"skin_weight_sum_tolerance": 0.005,
		"normal_length_tolerance": 0.02,
		"min_triangle_area_cm2": 1e-6,
		"min_bone_length_cm": 0.05,
		"meshlet_bounds_tolerance_cm": 0.01,
		"reject_open_edges_on_closed_meshes": true,
		"reject_non_manifold_edges": true,
		"reject_orphan_bundle_assets": true,
		"reject_osl_shader_nodes": true
	})";
	auto parsed12 = parseConfigJson( cfg12Json, "<override_12.json>" );
	require( bool( parsed12 ), "Failed to parse 12-weight validator config JSON" );
	auto avCfg12 = AssetValidatorConfig::fromConfig( parsed12.value().asObject(), "<override_12.json>" );
	require( bool( avCfg12 ) && avCfg12.value().maxBoneInfluences == 12u,
			 "AssetValidatorConfig::fromConfig failed for max_bone_influences=12" );

	AssetPackage pkg12 = pkg8;
	pkg12.meshes[0].mesh = box12;
	auto mlBox12 = buildMeshlets( box12 );
	pkg12.meshes[0].meshlets = mlBox12.value().meshlets;
	pkg12.meshes[0].meshletVertexIndices = mlBox12.value().vertexIndices;
	pkg12.meshes[0].meshletPrimitiveIndices = mlBox12.value().primitiveIndices;
	const AssetValidator val12( avCfg12.value() );
	require( val12.validatePackage( pkg12 ).passed, "12-weight 400-bone mesh should PASS validator (max=12)!" );
	require( val8.validatePackage( pkg12 ).hasError( ValidationErrorCode::SkinInfluenceOverflow ),
			 "12-weight mesh must FAIL validator (max=8)!" );

	std::printf(
		"[PASS] Arbitrary 8/12-Weight & 400-Bone Pipeline (Quantized 16-bit+overflow, QEM 8w/12w, "
		"ColliderFitter overflow bone 395, Workbench heatmap bone 399 0 allocs, AssetValidator 4/8/12w)\n" );
}

void testLiftedRiggingCaps() {
	constexpr uint32_t kBones = 400u;
	const SkeletonData skel400 = makeLargeRigSkeleton( kBones );

	// 1. FullBodyIK: 16 effectors (> old 12), 24-bone chains (> old 16), 16-vert support polygon (> old 8),
	// 400-bone active DOF capacity (> old 96) with ZERO heap allocations in solve()!
	FullBodyIKConfig ikCfg{};
	ikCfg.maxIterations = 12u;
	ikCfg.maxEffectors = 24u;
	ikCfg.maxTaskRows = 96u;
	ikCfg.maxActiveDofs = 400u;
	ikCfg.maxChainLength = 48u;
	ikCfg.maxSupportVertices = 24u;

	FullBodyIKWorkspace ikWs{};
	ikWs.prepare( skel400, ikCfg );
	PoseBuffer pose{};
	pose.resize( kBones );
	pose.setBindPose( skel400 );
	computeModelSpaceFK( skel400, pose );

	FullBodyIKRequest req{};
	req.configure( ikCfg );
	req.pelvisBoneIndex = 0u;
	req.enableComBalance = true;
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		const float ang = float( i ) * ( 2.f * kRigPi / 16.f );
		req.supportPolygon.addVertex( V2{ 40.f * std::cos( ang ), 40.f * std::sin( ang ) } );
	}
	req.supportPolygon.buildConvexHull();
	require( req.supportPolygon.count == 16u, "SupportPolygon failed to retain 16 convex vertices!" );

	// Add 17 reachable position effectors (> old kIkMaxEffectors=12, 51 task rows > old kIkMaxTaskRows=48!):
	// 16x 24-bone chains (> old kIkMaxChainLen=16) + 17th chain ending at bone 399 (> 255)!
	for ( uint32_t c = 0u; c < 17u; ++c ) {
		const uint32_t chainRoot = 1u + c * 24u;
		const uint32_t chainTip = std::min<uint32_t>( chainRoot + 23u, kBones - 1u );
		const V3 rootPos = pose.modelPos( chainRoot );
		const V3 tipPos = pose.modelPos( chainTip );
		const float ang = float( c ) * 0.38f;
		const V3 lateral{ -std::sin( ang ), std::cos( ang ), 0.f };
		IkEffector eff{};
		eff.kind = EffectorKind::Position;
		eff.boneIndex = chainTip;
		eff.chainRootBone = int32_t( chainRoot );
		// Strictly inside chain reach sphere (88% radial + gentle lateral arc) so rigid bone lengths can
		// converge!
		eff.targetPos = rootPos + ( tipPos - rootPos ) * 0.88f + lateral * 5.f;
		eff.posWeight = 1.f;
		require( req.addEffector( eff ), "FullBodyIKRequest rejected effector within lifted cap!" );
	}
	require( req.effectorCount == 17u, "Expected 17 active effectors!" );

	FullBodyIKSolver ikSolver( ikCfg );
	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	auto ikRes = ikSolver.solve( skel400, req, pose, ikWs );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "Lifted FullBodyIK::solve performed heap allocation!" );
	require( bool( ikRes ) && ikRes.value().maxPositionErrorCm < 1.0f,
			 "Lifted 17-effector 400-bone FullBodyIK failed to converge!" );

	// 2. ControlRig: 80 scalar registers (> old 64) + 80 spring bones (> old 64) on 400-bone skeleton, 0
	// allocs!
	ControlRigConfig crCfg{};
	crCfg.maxInstructions = 512u;
	crCfg.maxScalarRegisters = 128u;
	crCfg.maxSpringSlots = 128u;
	ControlRigBuilder crb( crCfg );
	uint16_t lastReg = 0u;
	for ( uint32_t s = 0u; s < 80u; ++s )
		lastReg = crb.addScalarInput( "scalar_" + std::to_string( s ), 0.1f * float( s ) );
	require( lastReg == 79u, "ControlRig failed to allocate scalar register 79 (> 64)!" );
	crb.addTorsionBone( 390u, lastReg, V3{ 0.f, 0.f, 1.f }, 0.05f, 0.5f );
	for ( uint32_t sp = 0u; sp < 80u; ++sp )
		crb.addSpringBone( uint16_t( 300u + sp ), 14.f, 0.72f, 0.15f, 0.75f, V3{ 0.f, 0.f, -8.f } );

	auto compiledCr = crb.compile( skel400 );
	require( bool( compiledCr ) && compiledCr.value().springSlotCount == 80u &&
				 compiledCr.value().scalarRegisterCount == 80u,
			 "ControlRig failed to compile 80 scalars + 80 springs!" );
	ControlRigInstance crInst( crCfg );
	crInst.bind( &compiledCr.value() );
	crInst.setScalar( lastReg, 4.0f );
	require( std::fabs( crInst.getScalar( lastReg ) - 4.0f ) < 1e-5f,
			 "ControlRigInstance failed to store scalar register 79!" );

	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	crInst.evaluate( skel400, pose, 1.f / 60.f );
	crInst.evaluate( skel400, pose, 1.f / 60.f );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "Lifted ControlRigInstance::evaluate allocated!" );

	// 3. RbfCorrectives: 24 driver bones (> old hardcoded 16-driver stack cap!) evaluated directly from
	// PoseBuffer with 0 allocs!
	std::vector<RbfDriverBone> drivers24;
	for ( uint32_t d = 0u; d < 24u; ++d )
		drivers24.push_back( RbfDriverBone{ 300u + d, 1.f, V3{ 0.f, 1.f, 0.f } } );
	const std::vector<std::string> targets24 = { "corr_a", "corr_b" };
	std::vector<Quat> restRots( 24u, Quat::identity() );
	std::vector<Quat> poseARots( 24u, Quat::identity() );
	poseARots[23] = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, 1.2f );
	std::vector<Quat> poseBRots( 24u, Quat::identity() );
	poseBRots[20] = quatFromAxisAngle( V3{ 1.f, 0.f, 0.f }, 1.1f );
	const std::vector<RbfPoseSample> poses24 = {
		{ "rest", restRots, { 0.f, 0.f } },
		{ "pose_a", poseARots, { 1.f, 0.f } },
		{ "pose_b", poseBRots, { 0.f, 1.f } },
	};
	auto rbf24 = RbfCorrectiveSolver::build( drivers24, targets24, poses24, RbfCorrectivesConfig{}, 2.0f,
											 RbfKernel::Gaussian, true );
	require( bool( rbf24 ), "24-driver RbfCorrectiveSolver build failed!" );
	pose.setBindPose( skel400 );
	pose.setLocal( 323u, skel400.bindPos[323], poseARots[23] );
	std::array<float, 4> outRbf{};
	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	rbf24.value().evaluate( pose, outRbf, false );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "24-driver RbfCorrectiveSolver::evaluate allocated!" );
	require( std::fabs( outRbf[0] - 1.f ) < 1e-3f && std::fabs( outRbf[1] ) < 1e-3f,
			 "24-driver RbfCorrectiveSolver::evaluate failed exact interpolation!" );

	// 4. Retargeter: 16 custom chains (> old 12 effector cap) on 400-bone skeleton with 0 allocs in
	// retargetFrame!
	std::vector<BoneChainMapping> chains16;
	chains16.push_back( { SemanticChainKind::Pelvis, { 0u }, { 0u }, false, false } );
	for ( uint32_t c = 0u; c < 15u; ++c ) {
		std::vector<uint32_t> chBones;
		for ( uint32_t k = 0u; k < 24u; ++k )
			chBones.push_back( 1u + c * 24u + k );
		chains16.push_back( { SemanticChainKind::Custom, chBones, chBones, false, false } );
	}
	RetargeterConfig retCfg{};
	retCfg.maxChains = 32u;
	RetargetWorkspace retWs{};
	AnimationRetargeter ret400( retCfg, ikCfg );
	require( bool( ret400.initialize( skel400, skel400, 0u, 0u, chains16, retWs ) ),
			 "400-bone 16-chain Retargeter initialize failed!" );
	PoseBuffer srcP400{}, dstP400{};
	srcP400.resize( kBones );
	dstP400.resize( kBones );
	srcP400.setBindPose( skel400 );
	gAllocCount.store( 0u );
	gTrackAllocs.store( true );
	auto retRes = ret400.retargetFrame( srcP400, dstP400, retWs );
	gTrackAllocs.store( false );
	require( gAllocCount.load() == 0u, "400-bone Retargeter::retargetFrame allocated!" );
	require( bool( retRes ), "400-bone Retargeter::retargetFrame failed!" );

	std::printf(
		"[PASS] Lifted Core Rigging Caps (400 bones: 17-eff/51-row/24-chain/16-vert FullBodyIK err=%.3f cm, "
		"80-scalar/80-spring ControlRig, 24-driver RBF, 16-chain Retargeter — ALL 0 allocs)\n",
		ikRes.value().maxPositionErrorCm );
}

void testValidatorAndCookerSecurityRegressions() {
	using namespace engine::cooker;
	using namespace engine::animation;
	using namespace engine::geometry;

	// Build a minimal valid closed tetrahedron package as baseline.
	auto makeValidPkg = []() {
		AssetPackage pkg{};
		pkg.packageName = "regression_pkg";
		pkg.hasSkeleton = true;
		pkg.skeleton.parentIndex = { -1, 0 };
		pkg.skeleton.bindPos = { V3{ 0.f, 0.f, 0.f }, V3{ 0.f, 0.f, 10.f } };
		pkg.skeleton.bindRot = { Quat::identity(), Quat::identity() };
		pkg.skeleton.bindScale = { V3{ 1.f, 1.f, 1.f }, V3{ 1.f, 1.f, 1.f } };
		JointConstraint jc{};
		jc.boneIndex = 1u;
		jc.kind = JointKind::Hinge;
		jc.hingeMinRad = -1.f;
		jc.hingeMaxRad = 1.f;
		pkg.jointConstraints = { jc };
		pkg.materials.push_back( MaterialAuditRecord{ "mat0", {} } );

		MeshAuditRecord mr{};
		mr.name = "tet";
		mr.skinned = true;
		mr.expectClosedManifold = true;
		auto mkV = []( V3 p ) {
			SkinnedVertex v{};
			v.pos = p;
			v.normal = simd_normalize( p - V3{ 2.5f, 2.5f, 2.5f } );
			v.uv = V2{ 0.5f, 0.5f };
			v.materialSlot = 0u;
			v.clearInfluences();
			v.addRawInfluence( 0u, 1.f );
			return v;
		};
		mr.mesh.vertices = {
			mkV( V3{ 0.f, 0.f, 0.f } ),
			mkV( V3{ 10.f, 0.f, 0.f } ),
			mkV( V3{ 0.f, 10.f, 0.f } ),
			mkV( V3{ 0.f, 0.f, 10.f } ),
		};
		mr.mesh.indices = { 0u, 2u, 1u, 0u, 1u, 3u, 1u, 2u, 3u, 2u, 0u, 3u };
		CookMeshletDesc ml{};
		ml.vertexOffset = 0u;
		ml.vertexCount = 4u;
		ml.primitiveOffset = 0u;
		ml.triangleCount = 4u;
		ml.boundCenter[0] = 2.5f;
		ml.boundCenter[1] = 2.5f;
		ml.boundCenter[2] = 2.5f;
		ml.boundRadius = 20.f;
		ml.materialIndex = 0u;
		mr.meshlets = { ml };
		mr.meshletVertexIndices = { 0u, 1u, 2u, 3u };
		pkg.meshes = { mr };
		return pkg;
	};

	AssetValidator validator{};
	const AssetPackage base = makeValidPkg();
	require( validator.validatePackage( base ).passed, "Regression baseline package must pass" );

	// 1. Omitted meshletVertexIndices must NOT silently pass!
	{
		AssetPackage p = base;
		p.meshes[0].meshletVertexIndices.clear();
		p.meshes[0].meshlets[0].boundRadius = 0.0001f;
		const auto rep = validator.validatePackage( p );
		require( !rep.passed && rep.hasError( ValidationErrorCode::IndexOutOfRange ),
				 "Omitted meshletVertexIndices must be rejected" );
	}
	// 2. Out-of-range corrective targetMeshIndex must NOT silently pass!
	{
		AssetPackage p = base;
		p.correctiveTargets.push_back( CorrectiveTargetRecord{ "bad_ct", 999u, 4u } );
		const auto rep = validator.validatePackage( p );
		require( !rep.passed && rep.hasError( ValidationErrorCode::IndexOutOfRange ),
				 "Out-of-range corrective targetMeshIndex must be rejected" );
	}
	// 3. Skinned mesh without skeleton must NOT silently pass!
	{
		AssetPackage p = base;
		p.hasSkeleton = false;
		p.skeleton = SkeletonData{};
		p.meshes[0].mesh.vertices[0].clearInfluences();
		const auto rep = validator.validatePackage( p );
		require( !rep.passed && rep.hasError( ValidationErrorCode::EmptySkeleton ) &&
					 rep.hasError( ValidationErrorCode::SkinWeightUnnormalized ),
				 "Skinned mesh without skeleton must be rejected" );
	}
	// 4. Empty materials table with meshes must NOT silently pass!
	{
		AssetPackage p = base;
		p.materials.clear();
		const auto rep = validator.validatePackage( p );
		require( !rep.passed && rep.hasError( ValidationErrorCode::UnboundMaterialSlot ),
				 "Empty materials with meshes must emit UnboundMaterialSlot" );
	}
	// 5. NaN bindPos / bindRot / JointConstraint limits must NOT silently pass!
	{
		AssetPackage p = base;
		p.skeleton.bindPos[1].x = std::numeric_limits<float>::quiet_NaN();
		p.jointConstraints[0].hingeMinRad = std::numeric_limits<float>::quiet_NaN();
		const auto rep = validator.validatePackage( p );
		require( !rep.passed && rep.hasError( ValidationErrorCode::NonFinitePosition ) &&
					 rep.hasError( ValidationErrorCode::JointLimitInverted ),
				 "NaN skeleton bindPos and NaN JointConstraint must be rejected" );
	}
	// 6. ValidationReport::toJson() must JSON-escape quotes, backslashes, and control characters!
	{
		ValidationReport rep{};
		rep.addIssue( ValidationErrorCode::ForbiddenOslShaderNode, ValidationSeverity::Error, "Mat\"Quote\\1",
					  "Line1\n\"Line2\"\t\x01", 0u );
		const std::string j = rep.toJson();
		require( j.find( "Mat\\\"Quote\\\\1" ) != std::string::npos &&
					 j.find( "Line1\\n\\\"Line2\\\"\\t\\u0001" ) != std::string::npos,
				 "ValidationReport::toJson() must escape special JSON characters" );
	}
	// 7. AssetValidatorConfig::max_meshlet_triangles aligns with AssetCookerConfig (allows > 512).
	{
		auto obj = engine::core::parseConfigJson( R"({
			"schema_version": 1,
			"max_meshlet_vertices": 256,
			"max_meshlet_triangles": 1024,
			"max_bone_influences": 8,
			"skin_weight_sum_tolerance": 0.005,
			"normal_length_tolerance": 0.02,
			"min_triangle_area_cm2": 1e-6,
			"min_bone_length_cm": 0.05,
			"meshlet_bounds_tolerance_cm": 0.01,
			"reject_open_edges_on_closed_meshes": true,
			"reject_non_manifold_edges": true,
			"reject_orphan_bundle_assets": true,
			"reject_osl_shader_nodes": true
		})",
												  "inline_validator_cfg" );
		require( bool( obj ) && obj.value().isObject(), "Inline validator config JSON must parse" );
		auto parsed = AssetValidatorConfig::fromConfig( obj.value().asObject(), "inline_validator_cfg" );
		require( bool( parsed ) && parsed.value().maxMeshletTriangles == 1024u,
				 "AssetValidatorConfig must allow max_meshlet_triangles up to 65535" );
	}
	// 8. CookBundleView::open() rejects bad schemaVersion, OOB payloadIndex, OOB materialIndex, and bad mip
	// pitch.
	{
		const Uuid bid = makeTestUuid( 91u );
		const Uuid mid = makeTestUuid( 92u );
		const Uuid tid = makeTestUuid( 93u );
		const Uuid matId = makeTestUuid( 94u );
		CookBundleBuilder cbb( bid );
		cbb.addMaterial( "m0", matId, Uuid{}, Uuid{}, { 1.f, 1.f, 1.f, 1.f }, 0.5f, 0.f );
		std::array<CookVertex, 3> vs{};
		vs[1].px = 1.f;
		vs[2].py = 1.f;
		std::array<uint32_t, 3> vi = { 0u, 1u, 2u };
		std::array<uint8_t, 3> pi = { 0u, 1u, 2u };
		CookMeshletDesc ml{};
		ml.vertexCount = 3u;
		ml.triangleCount = 1u;
		ml.boundRadius = 2.f;
		ml.materialIndex = 0u;
		cbb.addMesh( "tri", mid, vs, std::span<const CookMeshletDesc>( &ml, 1u ), vi, pi, 0u );
		std::vector<uint8_t> px( 4u * 4u * 4u, 0xFFu );
		const std::array<std::pair<std::pair<uint32_t, uint32_t>, std::span<const uint8_t>>, 1u> mips = {
			{ { { 4u, 4u }, std::span<const uint8_t>( px ) } } };
		cbb.addTexture( "tex0", tid, 4u, 4u, CookTextureFormat::Rgba8Unorm, CookMipFilter::Box, mips );
		const std::vector<uint8_t> goodBlob = cbb.build();
		require( bool( CookBundleView::open( goodBlob ) ), "Good cooked bundle must open" );

		auto recrc = []( std::vector<uint8_t>& blob ) {
			const uint32_t crc = CookBundleView::computeBundleCrc32( blob );
			std::memcpy( blob.data() + offsetof( CookBundleHeader, crc32 ), &crc, sizeof( crc ) );
		};

		// Bad schemaVersion
		{
			auto bad = goodBlob;
			uint32_t badSchema = 999u;
			std::memcpy( bad.data() + offsetof( CookBundleHeader, schemaVersion ), &badSchema,
						 sizeof( badSchema ) );
			recrc( bad );
			auto r = CookBundleView::open( bad );
			require( !r && r.error() == CookError::UnsupportedVersion, "Bad schemaVersion must be rejected" );
		}
		// OOB payloadIndex in CookAssetRecord
		{
			auto bad = goodBlob;
			CookBundleHeader hdr{};
			std::memcpy( &hdr, bad.data(), sizeof( hdr ) );
			CookAssetRecord rec{};
			std::memcpy( &rec, bad.data() + hdr.assetsOffset, sizeof( rec ) );
			rec.payloadIndex = 999u;
			std::memcpy( bad.data() + hdr.assetsOffset, &rec, sizeof( rec ) );
			recrc( bad );
			require( !CookBundleView::open( bad ), "OOB asset payloadIndex must be rejected" );
		}
		// OOB mesh materialIndex
		{
			auto bad = goodBlob;
			CookBundleHeader hdr{};
			std::memcpy( &hdr, bad.data(), sizeof( hdr ) );
			CookMeshDesc md{};
			std::memcpy( &md, bad.data() + hdr.meshesOffset, sizeof( md ) );
			md.materialIndex = 99u;
			std::memcpy( bad.data() + hdr.meshesOffset, &md, sizeof( md ) );
			recrc( bad );
			require( !CookBundleView::open( bad ), "OOB mesh materialIndex must be rejected" );
		}
		// Invalid mip rowPitchBytes < width * 4
		{
			auto bad = goodBlob;
			CookBundleHeader hdr{};
			std::memcpy( &hdr, bad.data(), sizeof( hdr ) );
			CookMipDesc bm{};
			std::memcpy( &bm, bad.data() + hdr.mipLevelsOffset, sizeof( bm ) );
			bm.rowPitchBytes = 4u; // 4px RGBA8 needs >= 16 bytes/row!
			std::memcpy( bad.data() + hdr.mipLevelsOffset, &bm, sizeof( bm ) );
			recrc( bad );
			auto r = CookBundleView::open( bad );
			require( !r && r.error() == CookError::InvalidTextureMip,
					 "Undersized mip rowPitch must be rejected" );
		}
	}

	std::printf( "[PASS] AssetValidator & CookBundleView Security Regressions\n" );
}

int validateOrckFileCli( const char* path ) {
	std::ifstream ifs( path, std::ios::binary );
	if ( !ifs ) {
		std::fprintf( stderr, "Failed to open ORCK file: %s\n", path );
		return 2;
	}
	std::vector<uint8_t> bytes( ( std::istreambuf_iterator<char>( ifs ) ), std::istreambuf_iterator<char>() );
	auto opened = CookBundleView::open( bytes );
	if ( !opened ) {
		std::fprintf( stderr, "CookBundleView::open failed on %s (error=%u)\n", path,
					  uint32_t( opened.error() ) );
		return 3;
	}
	AssetValidator validator{};
	ValidationReport rep{};
	std::vector<Uuid> meshRoots;
	for ( const auto& rec : opened.value().assets() ) {
		if ( rec.kind == uint32_t( CookAssetKind::Mesh ) )
			meshRoots.push_back( rec.assetUuid );
	}
	validator.validateCookedBundle( bytes, meshRoots, path, rep );
	if ( !rep.passed ) {
		std::fprintf( stderr, "AssetValidator rejected ORCK %s:\n%s\n", path, rep.toJson().c_str() );
		return 4;
	}
	std::printf( "ORCK_VALID_CPP assets=%u meshes=%u meshlets=%u verts=%u bytes=%zu\n",
				 opened.value().header().assetCount, opened.value().header().meshCount,
				 opened.value().header().meshletCount, opened.value().header().vertexCount, bytes.size() );
	return 0;
}

} // namespace

int main( int argc, char** argv ) {
	if ( argc >= 3 && std::strcmp( argv[1], "--validate-orck" ) == 0 )
		return validateOrckFileCli( argv[2] );
	if ( argc >= 3 && std::strcmp( argv[1], "--export-control-rig-graph" ) == 0 ) {
		testControlRig( argv[2] );
		return 0;
	}

	testAllMirroredConfigs();
	testFullBodyIK();
	testControlRig();
	testRbfCorrectives();
	testRetargeter();
	testMeshProcessorAndColliderFitter();
	testAssetValidatorAndCanaries();
	testCharacterWorkbench();
	testArbitrarySkinWeightsAnd400Bones();
	testLiftedRiggingCaps();
	testValidatorAndCookerSecurityRegressions();
	std::printf( "ALL RiggingGeometryPipelineTest CHECKS PASSED!\n" );
	return 0;
}
