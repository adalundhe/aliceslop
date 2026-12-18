// Live Apple Silicon Metal 3.1 & C++20 Verification Suite for Physics Wave A2:
//   - OrraMetal/Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.h
//   - OrraMetal/Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp
//   - OrraMetal/Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.h
//   - OrraMetal/Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp
//   - OrraMetal/Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.metal
//   - OrraMetal/Engine/Config/Physics/FrontierNext/exact_island_and_symplectic_solver_config.json
//   - OrraMetal/Engine/Config/Physics/FrontierNext/deterministic_large_world_gpu_physics_config.json
//
// Suites:
//   0. ABI static_asserts, mirrored Engine JSON configs, overrides & negative controls.
//   1. Implicit Midpoint SO(3) Gyroscopic Integrator: exact Dzhanibekov intermediate-axis
//      flips + rotational energy T and angular momentum ||L|| conserved < 1e-4 over
//      1,200 steps (vs explicit Euler energy drift negative control) + 0 heap allocs.
//   2. Direct Pivoted Block-LDL^T / Active-Set Projected-Newton LCP Sub-Solver:
//      1,000:1 mass-ratio stack (1,000 kg anvil on 1 kg cube on ground) with < 1e-3 m
//      drift over 300 steps, Baumgarte-free split-impulse position projection with 0 m/s
//      velocity injection, exact circular Coulomb friction cone isotropy across 16 angles,
//      full 64-constraint coupled bilateral+contact island, and 0 steady-state allocs.
//   3. FP64 World Origin + int64 Sector Grid (sectorMeters = 1024.0): sub-micrometer
//      (< 1e-6 m) manifold & trajectory repeatability at (50000.0, 12500.0, -37000.0)
//      and at an irrational sector-straddling 50 km origin vs (0, 0, 0), plus naive
//      float3 quantization failure negative control.
//   4. Live Metal 3.1 Zero-CPU-Roundtrip Full GPU-Resident Rigid Pipeline:
//      4,096-body CPU/GPU bit-exact hash parity + full 100,000 dynamic debris bodies
//      across two independent GPU runs proving bit-identical 64-bit state hash
//      (hashA == hashB, 0 ULP diff across 1,600,000 floats), zero steady-state C++
//      allocations, and single-body micro-perturbation hash sensitivity negative control.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/DeterministicLargeWorldGpuPhysics.hpp"
#include "Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <numbers>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

thread_local bool gTrackThreadLocalAllocs = false;
thread_local uint64_t gThreadLocalAllocCount = 0ull;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackThreadLocalAllocs ) {
		++gThreadLocalAllocCount;
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
		throw std::bad_alloc();
	}
	return p;
}

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using namespace engine::physics::frontier;

void requireCheck( bool cond, std::string_view message, std::string_view file, int line ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] %.*s:%d: %.*s\n", static_cast<int>( file.size() ), file.data(), line,
					  static_cast<int>( message.size() ), message.data() );
		std::abort();
	}
}

void requireNear( double actual, double expected, double tol, std::string_view label, std::string_view file, int line ) {
	const double err = std::abs( actual - expected );
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || err > tol ) {
		std::fprintf( stderr, "[FAIL] %.*s:%d: %.*s: actual=%.12g expected=%.12g err=%.12g tol=%.12g\n",
					  static_cast<int>( file.size() ), file.data(), line, static_cast<int>( label.size() ),
					  label.data(), actual, expected, err, tol );
		std::abort();
	}
}

#define A2_CHECK( cond, msg ) requireCheck( ( cond ), std::string_view( msg ), std::string_view( __FILE__ ), __LINE__ )
#define A2_NEAR( act, exp, tol, msg )                                                                          \
	requireNear( ( act ), ( exp ), ( tol ), std::string_view( msg ), std::string_view( __FILE__ ), __LINE__ )

std::string readConfigText( std::string_view relPath ) {
	std::string text;
	A2_CHECK( lw_metal_detail::readTextFileWithFallbacks( relPath, text ), "Failed reading mirrored config JSON" );
	return text;
}

// ============================================================================
// Suite 0: ABI static_asserts & Strict Mirrored Engine JSON Configs
// ============================================================================
void runSuite0ConfigsAndAbi( ExactIslandAndSymplecticSolverConfig& outExactCfg,
							 DeterministicLargeWorldGpuPhysicsConfig& outLwCfg ) {
	static_assert( sizeof( ExactSymplecticBodySnapshot ) == 80u );
	static_assert( alignof( ExactSymplecticBodySnapshot ) == 16u );
	static_assert( sizeof( ExactIslandSolveMetrics ) == 48u );
	static_assert( alignof( ExactIslandSolveMetrics ) == 8u );
	static_assert( sizeof( GpuRigidBodyState ) == 64u );
	static_assert( sizeof( GpuRigidBodyShape ) == 32u );
	static_assert( sizeof( GpuLbvhNode ) == 32u );
	static_assert( sizeof( GpuDeterministicContact ) == 64u );
	static_assert( sizeof( GpuLargeWorldSimParams ) == 96u );
	static_assert( sizeof( GpuRadixRuntimeState ) == 32u );
	static_assert( sizeof( GpuIndirectDispatchArgs ) == 16u );
	static_assert( sizeof( GpuLargeWorldCounters ) == 32u );
	static_assert( sizeof( GpuStateHashResult ) == 16u );

	ConfigRegistry registry;
	auto exactRes = ExactIslandAndSymplecticSolverConfig::loadDefaultConfig( registry );
	A2_CHECK( bool( exactRes ), "Failed loading exact_island_and_symplectic_solver_config.json" );
	outExactCfg = *exactRes.value();
	A2_CHECK( outExactCfg.maxIslandConstraints == 64u, "max_island_constraints must be 64" );
	A2_CHECK( outExactCfg.enableCircularFrictionCone, "circular friction cone must default true" );
	A2_CHECK( outExactCfg.enableSplitImpulseProjection, "split impulse projection must default true" );
	A2_CHECK( outExactCfg.enableImplicitMidpointGyro, "implicit midpoint gyro must default true" );

	auto lwRes = DeterministicLargeWorldGpuPhysicsConfig::loadDefaultConfig( registry );
	A2_CHECK( bool( lwRes ), "Failed loading deterministic_large_world_gpu_physics_config.json" );
	outLwCfg = *lwRes.value();
	A2_CHECK( outLwCfg.maxBodies >= 100000u, "max_bodies must support 100,000+ bodies" );
	A2_NEAR( outLwCfg.sectorMeters, 1024.0, 1.0e-9, "sector_meters must default to 1024.0" );
	A2_CHECK( outLwCfg.enableCanonicalContactSort, "canonical contact sort must default true" );
	A2_CHECK( outLwCfg.enableGraphColoring, "graph coloring must default true" );

	// Positive override controls + strict negative controls (unknown key, range violation, bad schema version).
	const std::string exactJson = readConfigText( "Engine/Config/Physics/FrontierNext/exact_island_and_symplectic_solver_config.json" );
	const std::string lwJson = readConfigText( "Engine/Config/Physics/FrontierNext/deterministic_large_world_gpu_physics_config.json" );

	{
		std::string ov = exactJson;
		const std::string_view needle = "\"active_set_max_iterations\": 64";
		const size_t pos = ov.find( needle );
		A2_CHECK( pos != std::string::npos, "expected active_set_max_iterations in exact config" );
		ov.replace( pos, needle.size(), "\"active_set_max_iterations\": 96" );
		auto res = registry.loadFromMemory<ExactIslandAndSymplecticSolverConfig>( "exact_override", ov );
		A2_CHECK( bool( res ) && res.value()->activeSetMaxIterations == 96u, "exact config override failed" );

		auto badMissing = registry.loadFromMemory<ExactIslandAndSymplecticSolverConfig>(
			"exact_bad_missing", R"({"schema_version": 1})" );
		A2_CHECK( !badMissing && badMissing.error().code == ConfigErrorCode::MissingRequiredKey,
				  "exact config must reject missing required keys" );

		std::string badUnknownJson = exactJson;
		const std::string_view nVer = "\"schema_version\": 1,";
		const size_t pVer = badUnknownJson.find( nVer );
		A2_CHECK( pVer != std::string::npos, "expected schema_version line in exact config" );
		badUnknownJson.replace( pVer, nVer.size(), "\"schema_version\": 1, \"typo_key\": 123," );
		auto badUnknown =
			registry.loadFromMemory<ExactIslandAndSymplecticSolverConfig>( "exact_bad_unknown", badUnknownJson );
		A2_CHECK( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
				  "exact config must reject unknown keys via finishStrict()" );

		std::string badRange = exactJson;
		const std::string_view n2 = "\"max_island_constraints\": 64";
		const size_t p2 = badRange.find( n2 );
		A2_CHECK( p2 != std::string::npos, "expected max_island_constraints in exact config" );
		badRange.replace( p2, n2.size(), "\"max_island_constraints\": 128" );
		auto resRange = registry.loadFromMemory<ExactIslandAndSymplecticSolverConfig>( "exact_bad_range", badRange );
		A2_CHECK( !resRange && resRange.error().code == ConfigErrorCode::RangeViolation,
				  "exact config must reject max_island_constraints > 64" );
	}

	{
		std::string badSchema = lwJson;
		const std::string_view nSchema = "\"schema_version\": 1";
		const size_t pS = badSchema.find( nSchema );
		A2_CHECK( pS != std::string::npos, "expected schema_version in large-world config" );
		badSchema.replace( pS, nSchema.size(), "\"schema_version\": 99" );
		auto resSchema =
			registry.loadFromMemory<DeterministicLargeWorldGpuPhysicsConfig>( "lw_bad_schema", badSchema );
		A2_CHECK( !resSchema && resSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
				  "large-world config must reject bad schema_version" );

		std::string badTg = lwJson;
		const std::string_view nTg = "\"threadgroup_size\": 256";
		const size_t pT = badTg.find( nTg );
		A2_CHECK( pT != std::string::npos, "expected threadgroup_size in large-world config" );
		badTg.replace( pT, nTg.size(), "\"threadgroup_size\": 192" );
		auto resTg = registry.loadFromMemory<DeterministicLargeWorldGpuPhysicsConfig>( "lw_bad_tg", badTg );
		A2_CHECK( !resTg && resTg.error().code == ConfigErrorCode::RangeViolation,
				  "large-world config must reject non-256 threadgroup_size" );
	}

	std::printf( "[PASS] Suite 0: ABI static_asserts, strict Engine JSON configs, overrides & negative controls\n" );
}

// ============================================================================
// Suite 1: Implicit Midpoint SO(3) Gyroscopic Integrator — Dzhanibekov Flip
//          + Rotational Energy & Angular Momentum Conservation (< 1e-4)
// ============================================================================
void runSuite1DzhanibekovAndConservation( const ExactIslandAndSymplecticSolverConfig& cfg ) {
	ExactIslandAndSymplecticSolver solver( cfg );

	// Asymmetric rigid body with distinct principal inertias I1 < I2 < I3 (tennis racket / T-handle).
	// Spun near the unstable intermediate axis Y with tiny perturbation along X.
	const Vec3d principalI{ 1.0, 2.0, 3.0 };
	const Vec3d initOmegaBody{ 0.05, 10.0, 0.0 };
	ExactRigidBody body = ExactRigidBody::makeAsymmetricGyroBody( 1u, 1.0, principalI, initOmegaBody );
	ExactRigidBody explicitRef = body;

	const double dt = 1.0 / 120.0;
	constexpr uint32_t kSteps = 1200u; // 10 seconds -> multiple complete Dzhanibekov flips!

	const double T0 = body.rotationalKineticEnergyJ();
	const double L0 = length( body.angularMomentumBody() );

	double maxRelEnergyErr = 0.0;
	double maxRelAngMomErr = 0.0;
	double maxQuatNormErr = 0.0;
	double minWy = initOmegaBody.y;
	double maxWy = initOmegaBody.y;
	double minWorldAxisYDot = 1.0;
	uint32_t wyFlips = 0u;
	int lastStrongSign = 1;
	uint32_t nonConvergedSteps = 0u;

	gThreadLocalAllocCount = 0ull;
	gTrackThreadLocalAllocs = true;
	for ( uint32_t step = 0u; step < kSteps; ++step ) {
		const GyroStepReport rep = solver.integrateGyroscopicMidpoint( body, dt );
		if ( !rep.converged ) {
			++nonConvergedSteps;
		}
		const double T = body.rotationalKineticEnergyJ();
		const double L = length( body.angularMomentumBody() );
		maxRelEnergyErr = std::max( maxRelEnergyErr, std::abs( T - T0 ) / T0 );
		maxRelAngMomErr = std::max( maxRelAngMomErr, std::abs( L - L0 ) / L0 );

		const double qNorm =
			std::sqrt( body.orientation.x * body.orientation.x + body.orientation.y * body.orientation.y +
					   body.orientation.z * body.orientation.z + body.orientation.w * body.orientation.w );
		maxQuatNormErr = std::max( maxQuatNormErr, std::abs( qNorm - 1.0 ) );

		const Vec3d wb = body.bodyAngularVelocity();
		minWy = std::min( minWy, wb.y );
		maxWy = std::max( maxWy, wb.y );
		if ( wb.y < -5.0 && lastStrongSign > 0 ) {
			++wyFlips;
			lastStrongSign = -1;
		} else if ( wb.y > 5.0 && lastStrongSign < 0 ) {
			++wyFlips;
			lastStrongSign = 1;
		}

		const Vec3d worldAxisY = quatRotate( body.orientation, Vec3d{ 0.0, 1.0, 0.0 } );
		minWorldAxisYDot = std::min( minWorldAxisYDot, worldAxisY.y );
	}
	gTrackThreadLocalAllocs = false;
	const uint64_t steadyAllocs = gThreadLocalAllocCount;

	// Negative Control: Explicit Euler on the exact same initial state drifts monotonically in energy!
	for ( uint32_t step = 0u; step < kSteps; ++step ) {
		ExactIslandAndSymplecticSolver::integrateGyroscopicExplicitEulerReference( explicitRef, dt );
	}
	const double explicitRelEnergyErr = std::abs( explicitRef.rotationalKineticEnergyJ() - T0 ) / T0;

	A2_CHECK( steadyAllocs == 0ull, "Implicit midpoint gyroscopic integration must do 0 heap allocs" );
	A2_CHECK( nonConvergedSteps == 0u, "Newton-Raphson gyroscopic solver must converge every step" );
	A2_CHECK( wyFlips >= 4u, "Dzhanibekov intermediate-axis flip must occur repeatedly (>= 4 flips)" );
	A2_CHECK( minWy < -9.5 && maxWy > 9.5, "Body intermediate-axis omega_y must invert fully between +10 and -10" );
	A2_CHECK( minWorldAxisYDot < -0.9, "Body local +Y axis must physically invert 180 deg in SO(3)" );
	A2_CHECK( maxRelEnergyErr < 1.0e-4, "Rotational kinetic energy T drift must be < 1e-4 over 1,200 steps" );
	A2_CHECK( maxRelAngMomErr < 1.0e-4, "Angular momentum magnitude ||L|| drift must be < 1e-4 over 1,200 steps" );
	A2_CHECK( maxQuatNormErr < 1.0e-10, "Quaternion unit norm error must remain < 1e-10" );
	A2_CHECK( explicitRelEnergyErr > 1.0e-2, "Explicit Euler negative control must show > 1% energy drift" );

	std::printf( "[PASS] Suite 1: Dzhanibekov SO(3) Implicit Midpoint (%u flips, minWy=%.2f, maxRelT=%.2e, "
				 "maxRelL=%.2e, explicitDrift=%.2e, allocs=%llu)\n",
				 wyFlips, minWy, maxRelEnergyErr, maxRelAngMomErr, explicitRelEnergyErr,
				 static_cast<unsigned long long>( steadyAllocs ) );
}

// ============================================================================
// Suite 2: Direct Pivoted Block-LDL^T / Active-Set Projected-Newton LCP
//          (1000:1 Stack, Baumgarte-Free Split-Impulse, Circular Cone Isotropy)
// ============================================================================
void runSuite2DirectLdlAndCoulombCone( const ExactIslandAndSymplecticSolverConfig& cfg ) {
	ExactIslandAndSymplecticSolver solver( cfg );
	const double dt = 1.0 / 60.0;

	// ------------------------------------------------------------------------
	// 2A. 1,000:1 Mass-Ratio Stack (1,000 kg anvil on 1 kg cube on static floor)
	//     Must hold with < 1e-3 m drift over 300 steps & 0 steady-state allocs!
	// ------------------------------------------------------------------------
	{
		std::array<ExactRigidBody, 2> bodies{
			ExactRigidBody::makeBox( 1u, Vec3d{ 0.0, 0.0, 0.5 }, Vec3d{ 0.5, 0.5, 0.5 }, 1.0, 0.6, 0.0, false ),
			ExactRigidBody::makeBox( 2u, Vec3d{ 0.0, 0.0, 1.5 }, Vec3d{ 0.5, 0.5, 0.5 }, 1000.0, 0.6, 0.0, false ),
		};
		const double initCubeZ = bodies[0].positionM.z;
		const double initAnvilZ = bodies[1].positionM.z;
		double maxCubeDriftM = 0.0;
		double maxAnvilDriftM = 0.0;
		ExactIslandSolveMetrics lastM{};

		gThreadLocalAllocCount = 0ull;
		gTrackThreadLocalAllocs = true;
		for ( uint32_t step = 0u; step < 300u; ++step ) {
			lastM = solver.stepIsland( bodies, dt, true, 0.0, 0.6, 0.0 );
			maxCubeDriftM = std::max( maxCubeDriftM, std::abs( bodies[0].positionM.z - initCubeZ ) );
			maxAnvilDriftM = std::max( maxAnvilDriftM, std::abs( bodies[1].positionM.z - initAnvilZ ) );
		}
		gTrackThreadLocalAllocs = false;
		const uint64_t stackAllocs = gThreadLocalAllocCount;

		// Verify hydrostatic normal impulse balance on final step.
		double sumCubeFloorImp = 0.0;
		double sumAnvilCubeImp = 0.0;
		for ( const ExactIslandConstraint& c : solver.lastGeneratedConstraints() ) {
			if ( c.bodyA == 0u && c.bodyB == kExactStaticBodyIndex ) {
				sumCubeFloorImp += c.normalImpulse;
			} else if ( ( c.bodyA == 1u && c.bodyB == 0u ) || ( c.bodyA == 0u && c.bodyB == 1u ) ) {
				sumAnvilCubeImp += c.normalImpulse;
			}
		}
		const double expectedAnvilImp = 1000.0 * std::abs( cfg.gravityMps2 ) * dt;
		const double expectedCubeFloorImp = 1001.0 * std::abs( cfg.gravityMps2 ) * dt;

		A2_CHECK( stackAllocs == 0ull, "300-step 1000:1 stack must perform 0 heap allocations" );
		A2_CHECK( lastM.converged == 1u, "1000:1 stack direct LDL^T LCP must converge" );
		A2_CHECK( lastM.activeNormalCount == 8u, "1000:1 box stack must resolve all 8 corner contacts" );
		A2_CHECK( maxCubeDriftM < 1.0e-3, "1 kg base cube drift under 1,000 kg anvil must be < 1e-3 m" );
		A2_CHECK( maxAnvilDriftM < 1.0e-3, "1,000 kg anvil drift over 300 steps must be < 1e-3 m" );
		A2_CHECK( std::abs( bodies[0].linearVelocityMps.z ) < 1.0e-3 &&
					  std::abs( bodies[1].linearVelocityMps.z ) < 1.0e-3,
				  "1000:1 stack residual vertical velocities must remain near zero" );
		A2_NEAR( sumAnvilCubeImp, expectedAnvilImp, 1.0e-2, "Anvil-cube hydrostatic impulse mismatch" );
		A2_NEAR( sumCubeFloorImp, expectedCubeFloorImp, 1.0e-2, "Cube-floor hydrostatic impulse mismatch" );

		std::printf( "[PASS] Suite 2A: 1000:1 Mass-Ratio Stack 300 steps (cubeDrift=%.2e m, anvilDrift=%.2e m, "
					 "ldlFactorizations=%u, allocs=%llu)\n",
					 maxCubeDriftM, maxAnvilDriftM, lastM.ldlFactorizations,
					 static_cast<unsigned long long>( stackAllocs ) );
	}

	// ------------------------------------------------------------------------
	// 2B. Baumgarte-Free Split-Impulse Position Projection (0 m/s bounce injection!)
	// ------------------------------------------------------------------------
	{
		ExactIslandAndSymplecticSolverConfig zeroGravCfg = cfg;
		zeroGravCfg.gravityMps2 = 0.0;
		ExactIslandAndSymplecticSolver zeroGravSolver( zeroGravCfg );

		// Deliberate 10 mm initial penetration on BOTH floor and anvil-cube with v = 0, g = 0.
		std::array<ExactRigidBody, 2> bodies{
			ExactRigidBody::makeBox( 10u, Vec3d{ 0.0, 0.0, 0.49 }, Vec3d{ 0.5, 0.5, 0.5 }, 1.0, 0.6, 0.0, false ),
			ExactRigidBody::makeBox( 11u, Vec3d{ 0.0, 0.0, 1.48 }, Vec3d{ 0.5, 0.5, 0.5 }, 1000.0, 0.6, 0.0, false ),
		};
		for ( uint32_t s = 0u; s < 8u; ++s ) {
			(void)zeroGravSolver.stepIsland( bodies, dt, true, 0.0, 0.6, 0.0 );
		}
		A2_NEAR( bodies[0].positionM.z, 0.50, 3.0e-4, "Split-impulse must project base cube out of floor" );
		A2_NEAR( bodies[1].positionM.z, 1.50, 5.0e-4, "Split-impulse must project 1000 kg anvil out of cube" );
		A2_CHECK( length( bodies[0].linearVelocityMps ) < 1.0e-11 && length( bodies[1].linearVelocityMps ) < 1.0e-11,
				  "Baumgarte-free split-impulse MUST inject 0.0 m/s artificial velocity" );
		A2_CHECK( length( bodies[0].angularVelocityWorldRadS ) < 1.0e-11 &&
					  length( bodies[1].angularVelocityWorldRadS ) < 1.0e-11,
				  "Baumgarte-free split-impulse MUST inject 0.0 rad/s artificial angular velocity" );
	}

	// ------------------------------------------------------------------------
	// 2C. True Circular Coulomb Friction Cone Isotropy Across 16 Angles [0, 2pi)
	// ------------------------------------------------------------------------
	{
		constexpr uint32_t kAngles = 16u;
		const double mass = 10.0;
		const double mu = 0.5;
		const double g = 9.80665;
		const double expectedFn = mass * g * dt;
		const double expectedFt = mu * expectedFn;

		double minFt = 1.0e30;
		double maxFt = 0.0;
		double worstAlignment = -1.0;

		for ( uint32_t k = 0u; k < kAngles; ++k ) {
			const double theta = ( 2.0 * std::numbers::pi_v<double> * static_cast<double>( k ) ) /
								 static_cast<double>( kAngles );
			const Vec3d dir{ std::cos( theta ), std::sin( theta ), 0.0 };

			std::array<ExactRigidBody, 1> bodies{
				ExactRigidBody::makeSphere( 100u + k, Vec3d{ 0.0, 0.0, 0.5 }, 0.5, mass, mu, 0.0, false ),
			};
			// Pure sliding at 5 m/s in direction `dir`, with downward gravity impulse.
			bodies[0].linearVelocityMps = Vec3d{ 5.0 * dir.x, 5.0 * dir.y, -g * dt };

			// Single contact directly under COM (r = 0 so pure translational isotropic friction test).
			std::array<ExactIslandConstraint, 1> c{};
			c[0].kind = ExactConstraintContact;
			c[0].bodyA = 0u;
			c[0].bodyB = kExactStaticBodyIndex;
			c[0].pointWorldM = bodies[0].positionM;
			c[0].normal = Vec3d{ 0.0, 0.0, 1.0 };
			c[0].penetrationM = 0.0;
			c[0].friction = mu;
			c[0].restitution = 0.0;

			const ExactIslandSolveMetrics m = solver.solveIsland( bodies, c, dt );
			A2_CHECK( m.converged == 1u, "Circular Coulomb friction LCP must converge" );
			A2_NEAR( c[0].normalImpulse, expectedFn, 1.0e-7, "Normal impulse mismatch in friction test" );

			const Vec3d frictionImpulse = c[0].tangent1 * c[0].tangentImpulse1 + c[0].tangent2 * c[0].tangentImpulse2;
			const double ftMag = length( frictionImpulse );
			minFt = std::min( minFt, ftMag );
			maxFt = std::max( maxFt, ftMag );

			A2_NEAR( ftMag, expectedFt, 1.0e-7, "Circular Coulomb cone magnitude must equal mu * lambda_n at all angles" );
			const double align = dot( safeNormalize( frictionImpulse ), dir );
			worstAlignment = std::max( worstAlignment, align );
		}

		const double anisotropyRel = ( maxFt - minFt ) / expectedFt;
		A2_CHECK( anisotropyRel < 1.0e-7, "Circular Coulomb friction cone must be strictly rotationally isotropic" );
		A2_CHECK( worstAlignment < -0.999999, "Friction impulse must oppose slip direction isotropically" );

		std::printf( "[PASS] Suite 2B/2C: Baumgarte-free split-impulse (0 velocity bounce) + circular Coulomb cone "
					 "isotropy (anisotropy=%.2e, worstAlign=%.7f)\n",
					 anisotropyRel, worstAlignment );
	}

	// ------------------------------------------------------------------------
	// 2D. Full 64-Constraint Capacity Coupled Bilateral + Contact Island (0 allocs)
	// ------------------------------------------------------------------------
	{
		std::array<ExactRigidBody, 16> bodies{};
		for ( uint32_t i = 0u; i < 16u; ++i ) {
			const double x = static_cast<double>( i % 4u ) * 1.5;
			const double y = static_cast<double>( i / 4u ) * 1.5;
			bodies[i] = ExactRigidBody::makeBox( 200u + i, Vec3d{ x, y, 0.5 }, Vec3d{ 0.4, 0.4, 0.5 },
												 ( i % 2u == 0u ) ? 1.0 : 50.0, 0.5, 0.0, false );
			bodies[i].linearVelocityMps = Vec3d{ 0.1, -0.05, -9.80665 * dt };
		}
		std::array<ExactIslandConstraint, 64> constraints{};
		uint32_t cIdx = 0u;
		// 48 contact constraints (3 corners per body * 16 bodies) + 16 bilateral linear anchor constraints = 64!
		for ( uint32_t i = 0u; i < 16u; ++i ) {
			for ( uint32_t corner = 0u; corner < 3u; ++corner ) {
				const double ox = ( corner == 0u ) ? -0.35 : ( ( corner == 1u ) ? 0.35 : 0.0 );
				const double oy = ( corner < 2u ) ? -0.35 : 0.35;
				ExactIslandConstraint& c = constraints[cIdx++];
				c.kind = ExactConstraintContact;
				c.bodyA = i;
				c.bodyB = kExactStaticBodyIndex;
				c.pointWorldM = bodies[i].positionM + Vec3d{ ox, oy, -0.5 };
				c.normal = Vec3d{ 0.0, 0.0, 1.0 };
				c.penetrationM = 0.0;
				c.friction = 0.5;
			}
		}
		for ( uint32_t i = 0u; i < 16u; ++i ) {
			ExactIslandConstraint& c = constraints[cIdx++];
			c.kind = ExactConstraintBilateralLinear;
			c.bodyA = i;
			c.bodyB = ( i + 1u < 16u ) ? ( i + 1u ) : kExactStaticBodyIndex;
			c.pointWorldM = bodies[i].positionM;
			c.normal = Vec3d{ 1.0, 0.0, 0.0 };
			c.penetrationM = 0.0;
			c.compliance = 1.0e-6;
		}
		A2_CHECK( cIdx == 64u, "Expected full 64-constraint island" );

		gThreadLocalAllocCount = 0ull;
		gTrackThreadLocalAllocs = true;
		const ExactIslandSolveMetrics m64 = solver.solveIsland( bodies, constraints, dt );
		gTrackThreadLocalAllocs = false;

		A2_CHECK( gThreadLocalAllocCount == 0ull, "64-constraint island solve must perform 0 heap allocations" );
		A2_CHECK( m64.constraintCount == 64u && m64.scalarRowCount == 160u,
				  "64-constraint island must assemble all 160 scalar rows (48*3 + 16)" );
		for ( uint32_t i = 0u; i < 16u; ++i ) {
			A2_CHECK( std::isfinite( bodies[i].linearVelocityMps.x ) &&
						  std::isfinite( bodies[i].linearVelocityMps.z ) &&
						  std::isfinite( bodies[i].angularVelocityWorldRadS.x ),
					  "64-constraint island output velocities must be finite" );
		}
		std::printf( "[PASS] Suite 2D: Full 64-constraint bilateral+contact island (rows=%u, ldl=%u, allocs=0)\n",
					 m64.scalarRowCount, m64.ldlFactorizations );
	}
}

// ============================================================================
// Suite 3: FP64 World Origin + int64 Sector Grid (sectorMeters = 1024.0)
//          Sub-Micrometer (< 1e-6 m) Repeatability at (50000, 12500, -37000)
// ============================================================================
void runSuite3LargeWorldFp64Repeatability( const DeterministicLargeWorldGpuPhysicsConfig& cfg ) {
	const LargeWorldDouble3 originZero{ 0.0, 0.0, 0.0 };
	const LargeWorldDouble3 origin50Km{ 50000.0, 12500.0, -37000.0 };
	const LargeWorldDouble3 originSectorStraddle{ 50175.912345, 12287.987654, -36864.023456 };

	auto buildCluster = [&]( LargeWorldIslandController& ctrl, const LargeWorldDouble3& origin ) {
		ctrl.setIslandOriginMeters( origin );
		ctrl.clearBodies();

		const simd_float4 qTilt1 = lw_detail::lwQuatNormalize( simd_make_float4( 0.12f, -0.08f, 0.25f, 0.95f ) );
		const simd_float4 qTilt2 = lw_detail::lwQuatNormalize( simd_make_float4( -0.15f, 0.10f, -0.18f, 0.96f ) );

		// 8-body mixed Sphere + OBB colliding cluster with relative velocities & spin.
		(void)ctrl.addBody( origin + LargeWorldDouble3{ -0.45, 0.0, 0.35 },
							makeGpuSphereState( simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.30f, 2.0f,
												simd_make_float3( 1.2f, 0.1f, 0.0f ),
												simd_make_float3( 0.0f, 0.5f, 0.2f ), 0.55f ),
							makeGpuSphereShape( 0.30f, 2.0f, 0.2f ) );

		(void)ctrl.addBody( origin + LargeWorldDouble3{ +0.10, 0.04, 0.36 },
							makeGpuBoxState( simd_make_float3( 0.0f, 0.0f, 0.0f ), qTilt1,
											 simd_make_float3( 0.28f, 0.28f, 0.28f ), 3.5f,
											 simd_make_float3( -0.9f, -0.1f, 0.0f ),
											 simd_make_float3( 0.3f, -0.2f, 0.4f ), 0.60f ),
							makeGpuBoxShape( simd_make_float3( 0.28f, 0.28f, 0.28f ), 3.5f, 0.15f ) );

		(void)ctrl.addBody( origin + LargeWorldDouble3{ +0.12, 0.02, 0.96 },
							makeGpuBoxState( simd_make_float3( 0.0f, 0.0f, 0.0f ), qTilt2,
											 simd_make_float3( 0.26f, 0.26f, 0.26f ), 2.5f,
											 simd_make_float3( 0.2f, 0.15f, -0.4f ),
											 simd_make_float3( -0.4f, 0.3f, 0.1f ), 0.65f ),
							makeGpuBoxShape( simd_make_float3( 0.26f, 0.26f, 0.26f ), 2.5f, 0.1f ) );

		(void)ctrl.addBody( origin + LargeWorldDouble3{ 0.65, -0.15, 0.32 },
							makeGpuSphereState( simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.25f, 1.5f,
												simd_make_float3( -1.1f, 0.25f, 0.0f ),
												simd_make_float3( 0.2f, 0.0f, -0.3f ), 0.50f ),
							makeGpuSphereShape( 0.25f, 1.5f, 0.25f ) );

		for ( uint32_t k = 0u; k < 4u; ++k ) {
			const double ox = -0.30 + 0.22 * static_cast<double>( k );
			const double oy = 0.55 - 0.10 * static_cast<double>( k );
			const double oz = 0.30 + 0.48 * static_cast<double>( k % 2u );
			(void)ctrl.addBody( origin + LargeWorldDouble3{ ox, oy, oz },
								makeGpuSphereState( simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.20f, 1.0f,
													simd_make_float3( 0.3f, -0.7f, -0.2f ),
													simd_make_float3( 0.1f, 0.2f, 0.3f ), 0.55f ),
								makeGpuSphereShape( 0.20f, 1.0f, 0.15f ) );
		}
	};

	LargeWorldIslandController ctrlZero( cfg, 16u, 128u );
	LargeWorldIslandController ctrl50Km( cfg, 16u, 128u );
	LargeWorldIslandController ctrlStraddle( cfg, 16u, 128u );
	buildCluster( ctrlZero, originZero );
	buildCluster( ctrl50Km, origin50Km );
	buildCluster( ctrlStraddle, originSectorStraddle );

	// Confirm sector coordinates actually differ at 50 km & straddle sector 48 <-> 49.
	A2_CHECK( ctrl50Km.islandOrigin().sectorX == 48 && ctrl50Km.islandOrigin().sectorY == 12 &&
				  ctrl50Km.islandOrigin().sectorZ == -37,
			  "50 km origin must map to expected int64 1024 m sectors" );
	bool sawDistinctSectorsInStraddleIsland = false;
	for ( uint32_t i = 0u; i < ctrlStraddle.bodyCount(); ++i ) {
		if ( ctrlStraddle.worldCoord( i ).sectorX != ctrlStraddle.islandOrigin().sectorX ) {
			sawDistinctSectorsInStraddleIsland = true;
		}
	}
	A2_CHECK( sawDistinctSectorsInStraddleIsland, "Straddle island must span adjacent int64 1024 m sectors" );

	const float dt = 1.0f / 60.0f;
	double maxManifoldPosDiff50Km = 0.0;
	double maxManifoldPenDiff50Km = 0.0;
	double maxManifoldNormDiff50Km = 0.0;
	double maxTrajDiff50Km = 0.0;
	double maxTrajDiffStraddle = 0.0;
	uint32_t totalContactsObserved = 0u;

	gThreadLocalAllocCount = 0ull;
	gTrackThreadLocalAllocs = true;
	for ( uint32_t step = 0u; step < 60u; ++step ) {
		ctrlZero.stepIslandLocal( dt );
		ctrl50Km.stepIslandLocal( dt );
		ctrlStraddle.stepIslandLocal( dt );

		const auto cZero = ctrlZero.activeContacts();
		const auto c50Km = ctrl50Km.activeContacts();
		totalContactsObserved += static_cast<uint32_t>( cZero.size() );
		if ( cZero.size() != c50Km.size() ) {
			gTrackThreadLocalAllocs = false;
			A2_CHECK( false, "Contact count mismatch between (0,0,0) and (50000,12500,-37000)" );
		}
		for ( size_t k = 0u; k < cZero.size(); ++k ) {
			const auto& a = cZero[k];
			const auto& b = c50Km[k];
			if ( a.bodyA != b.bodyA || a.bodyB != b.bodyB || a.featureKey != b.featureKey ) {
				gTrackThreadLocalAllocs = false;
				A2_CHECK( false, "Canonical contact identity mismatch at 50 km" );
			}
			const double dp = std::sqrt(
				static_cast<double>( ( a.pointAndPenetration.x - b.pointAndPenetration.x ) *
									 ( a.pointAndPenetration.x - b.pointAndPenetration.x ) +
									 ( a.pointAndPenetration.y - b.pointAndPenetration.y ) *
									 ( a.pointAndPenetration.y - b.pointAndPenetration.y ) +
									 ( a.pointAndPenetration.z - b.pointAndPenetration.z ) *
									 ( a.pointAndPenetration.z - b.pointAndPenetration.z ) ) );
			const double dPen = std::abs( static_cast<double>( a.pointAndPenetration.w - b.pointAndPenetration.w ) );
			const double dNorm = std::sqrt(
				static_cast<double>( ( a.normalAndFriction.x - b.normalAndFriction.x ) *
									 ( a.normalAndFriction.x - b.normalAndFriction.x ) +
									 ( a.normalAndFriction.y - b.normalAndFriction.y ) *
									 ( a.normalAndFriction.y - b.normalAndFriction.y ) +
									 ( a.normalAndFriction.z - b.normalAndFriction.z ) *
									 ( a.normalAndFriction.z - b.normalAndFriction.z ) ) );
			maxManifoldPosDiff50Km = std::max( maxManifoldPosDiff50Km, dp );
			maxManifoldPenDiff50Km = std::max( maxManifoldPenDiff50Km, dPen );
			maxManifoldNormDiff50Km = std::max( maxManifoldNormDiff50Km, dNorm );
		}

		for ( uint32_t i = 0u; i < ctrlZero.bodyCount(); ++i ) {
			const LargeWorldDouble3 r0 = ctrlZero.relativeToOriginMeters( i );
			const LargeWorldDouble3 r50 = ctrl50Km.relativeToOriginMeters( i );
			const LargeWorldDouble3 rStr = ctrlStraddle.relativeToOriginMeters( i );
			maxTrajDiff50Km = std::max( maxTrajDiff50Km, ( r50 - r0 ).length() );
			maxTrajDiffStraddle = std::max( maxTrajDiffStraddle, ( rStr - r0 ).length() );
		}
	}
	gTrackThreadLocalAllocs = false;
	const uint64_t lwAllocs = gThreadLocalAllocCount;

	// Negative Control: demonstrate naive float3 precision catastrophe at 50,000 m!
	const float naiveOrigin = 50000.0f;
	const float naiveSmallStep = 0.0015f; // 1.5 mm step
	const float naiveMoved = naiveOrigin + naiveSmallStep;
	const double naiveErrM = std::abs( static_cast<double>( naiveMoved - naiveOrigin ) - 0.0015 );

	A2_CHECK( lwAllocs == 0ull, "LargeWorldIslandController::stepIslandLocal must do 0 heap allocations" );
	A2_CHECK( totalContactsObserved > 50u, "Large-world cluster must generate real colliding manifolds" );
	A2_CHECK( maxManifoldPosDiff50Km < 1.0e-6, "Manifold position repeatability at 50 km must be < 1e-6 m" );
	A2_CHECK( maxManifoldPenDiff50Km < 1.0e-6, "Manifold penetration repeatability at 50 km must be < 1e-6 m" );
	A2_CHECK( maxManifoldNormDiff50Km < 1.0e-6, "Manifold normal repeatability at 50 km must be < 1e-6" );
	A2_CHECK( maxTrajDiff50Km < 1.0e-6, "60-step relative trajectory at 50 km must match (0,0,0) < 1e-6 m" );
	A2_CHECK( maxTrajDiffStraddle < 1.0e-6, "Sector-straddling irrational 50 km trajectory must match < 1e-6 m" );
	A2_CHECK( ctrlZero.lastStateHash().stateHash64 == ctrl50Km.lastStateHash().stateHash64,
			  "Island-local 64-bit state hash at (50000,12500,-37000) must be bit-identical to (0,0,0)" );
	A2_CHECK( naiveErrM > 1.0e-3, "Naive float3 at 50 km negative control must exhibit > 1 mm error" );

	std::printf( "[PASS] Suite 3: FP64+int64 Large-World 50 km Repeatability (manifoldDiff=%.2e m, traj50km=%.2e m, "
				 "trajStraddle=%.2e m, contacts=%u, naiveFloat3Err=%.4f m, allocs=%llu)\n",
				 maxManifoldPosDiff50Km, maxTrajDiff50Km, maxTrajDiffStraddle, totalContactsObserved, naiveErrM,
				 static_cast<unsigned long long>( lwAllocs ) );
}

// ============================================================================
// Suite 4: Live Apple M5 Max Metal 3.1 Zero-CPU-Roundtrip Rigid Pipeline
//          (4,096 CPU/GPU Hash Parity + 100,000 Bodies Bit-Exact Determinism)
// ============================================================================
void buildDebrisScene( uint32_t bodyCount,
					   std::vector<GpuRigidBodyState>& outBodies,
					   std::vector<GpuRigidBodyShape>& outShapes ) {
	outBodies.resize( bodyCount );
	outShapes.resize( bodyCount );

	const simd_float4 qA = lw_detail::lwQuatNormalize( simd_make_float4( 0.14f, -0.09f, 0.21f, 0.96f ) );
	const simd_float4 qB = lw_detail::lwQuatNormalize( simd_make_float4( -0.11f, 0.17f, -0.15f, 0.96f ) );

	// Reserve up to 250 8-body high-degree cluster hubs (2,000 bodies) to stress multi-color graph coloring,
	// and fill the rest with colliding Sphere-Sphere, Sphere-OBB, and OBB-OBB pairs on a 250x200 grid.
	const uint32_t clusterCount = ( bodyCount >= 4096u ) ? std::min<uint32_t>( 250u, bodyCount / 16u ) : 0u;
	const uint32_t clusterBodies = clusterCount * 8u;
	uint32_t idx = 0u;

	// 1. High-degree 8-body hubs (1 central sphere + 7 tightly touching satellites -> exercises colors 0..6!).
	for ( uint32_t c = 0u; c < clusterCount; ++c ) {
		const float cx = -210.0f + static_cast<float>( c % 25u ) * 17.0f;
		const float cy = 175.0f + static_cast<float>( c / 25u ) * 6.0f;
		const float cz = 0.65f;
		outBodies[idx] = makeGpuSphereState( simd_make_float3( cx, cy, cz ), 0.26f, 2.5f,
											 simd_make_float3( 0.0f, 0.0f, -0.3f ),
											 simd_make_float3( 0.2f, -0.1f, 0.3f ), 0.55f );
		outShapes[idx] = makeGpuSphereShape( 0.26f, 2.5f, 0.15f );
		++idx;

		for ( uint32_t s = 0u; s < 7u; ++s ) {
			const float ang = ( 2.0f * std::numbers::pi_v<float> * static_cast<float>( s ) ) / 7.0f;
			const float dist = 0.44f; // < 0.26 + 0.22 = 0.48 m -> guaranteed active contact with hub!
			const float sx = cx + dist * std::cos( ang );
			const float sy = cy + dist * std::sin( ang );
			const float sz = cz + ( ( s & 1u ) ? 0.04f : -0.04f );
			const simd_float3 vel = simd_make_float3( -0.6f * std::cos( ang ), -0.6f * std::sin( ang ), -0.2f );
			if ( ( s & 1u ) == 0u ) {
				outBodies[idx] = makeGpuSphereState( simd_make_float3( sx, sy, sz ), 0.22f, 1.2f, vel,
													 simd_make_float3( 0.1f, 0.2f, -0.1f ), 0.55f );
				outShapes[idx] = makeGpuSphereShape( 0.22f, 1.2f, 0.15f );
			} else {
				outBodies[idx] = makeGpuBoxState( simd_make_float3( sx, sy, sz ), qA,
												  simd_make_float3( 0.19f, 0.19f, 0.19f ), 1.4f, vel,
												  simd_make_float3( -0.2f, 0.3f, 0.1f ), 0.60f );
				outShapes[idx] = makeGpuBoxShape( simd_make_float3( 0.19f, 0.19f, 0.19f ), 1.4f, 0.15f );
			}
			++idx;
		}
	}

	// 2. Remaining bodies as dense colliding pairs across [-200, +200] x [-160, +160] m.
	const uint32_t remBodies = bodyCount - clusterBodies;
	const uint32_t pairCount = remBodies / 2u;
	constexpr uint32_t kCols = 250u;

	for ( uint32_t p = 0u; p < pairCount; ++p ) {
		const uint32_t gx = p % kCols;
		const uint32_t gy = p / kCols;
		const float cx = -200.0f + static_cast<float>( gx ) * 1.60f;
		const float cy = -160.0f + static_cast<float>( gy ) * 1.60f;
		const float layerZ = 0.20f + 0.55f * static_cast<float>( p % 4u );
		const uint32_t pairKind = p % 3u;

		if ( pairKind == 0u ) {
			outBodies[idx] = makeGpuSphereState( simd_make_float3( cx, cy, layerZ ), 0.22f, 1.0f,
												 simd_make_float3( 0.85f, 0.05f, -0.2f ),
												 simd_make_float3( 0.1f, 0.0f, 0.2f ), 0.55f );
			outShapes[idx] = makeGpuSphereShape( 0.22f, 1.0f, 0.15f );
			++idx;
			outBodies[idx] = makeGpuSphereState( simd_make_float3( cx + 0.40f, cy, layerZ + 0.02f ), 0.22f, 1.2f,
												 simd_make_float3( -0.85f, -0.05f, -0.2f ),
												 simd_make_float3( -0.1f, 0.2f, 0.0f ), 0.55f );
			outShapes[idx] = makeGpuSphereShape( 0.22f, 1.2f, 0.15f );
			++idx;
		} else if ( pairKind == 1u ) {
			outBodies[idx] = makeGpuSphereState( simd_make_float3( cx, cy, layerZ ), 0.22f, 1.1f,
												 simd_make_float3( 0.75f, -0.04f, -0.15f ),
												 simd_make_float3( 0.0f, 0.3f, -0.1f ), 0.60f );
			outShapes[idx] = makeGpuSphereShape( 0.22f, 1.1f, 0.10f );
			++idx;
			outBodies[idx] = makeGpuBoxState( simd_make_float3( cx + 0.39f, cy, layerZ + 0.01f ), qA,
											  simd_make_float3( 0.20f, 0.20f, 0.20f ), 1.6f,
											  simd_make_float3( -0.75f, 0.04f, -0.15f ),
											  simd_make_float3( 0.2f, -0.2f, 0.3f ), 0.60f );
			outShapes[idx] = makeGpuBoxShape( simd_make_float3( 0.20f, 0.20f, 0.20f ), 1.6f, 0.10f );
			++idx;
		} else {
			outBodies[idx] = makeGpuBoxState( simd_make_float3( cx, cy, layerZ ), qA,
											  simd_make_float3( 0.21f, 0.21f, 0.21f ), 1.5f,
											  simd_make_float3( 0.80f, 0.02f, -0.10f ),
											  simd_make_float3( 0.3f, 0.1f, -0.2f ), 0.65f );
			outShapes[idx] = makeGpuBoxShape( simd_make_float3( 0.21f, 0.21f, 0.21f ), 1.5f, 0.12f );
			++idx;
			outBodies[idx] = makeGpuBoxState( simd_make_float3( cx + 0.38f, cy, layerZ + 0.01f ), qB,
											  simd_make_float3( 0.21f, 0.21f, 0.21f ), 1.8f,
											  simd_make_float3( -0.80f, -0.02f, -0.10f ),
											  simd_make_float3( -0.2f, 0.3f, 0.1f ), 0.65f );
			outShapes[idx] = makeGpuBoxShape( simd_make_float3( 0.21f, 0.21f, 0.21f ), 1.8f, 0.12f );
			++idx;
		}
	}

	while ( idx < bodyCount ) {
		outBodies[idx] = makeGpuSphereState( simd_make_float3( 0.0f, 220.0f, 0.5f ), 0.22f, 1.0f );
		outShapes[idx] = makeGpuSphereShape( 0.22f, 1.0f, 0.1f );
		++idx;
	}
}

void runSuite4LiveMetalGpuDeterminismAnd100kBodies( id<MTLDevice> gpu,
												   id<MTLCommandQueue> queue,
												   const DeterministicLargeWorldGpuPhysicsConfig& baseCfg ) {
	std::string compileErr;
	id<MTLLibrary> sharedLib = lw_metal_detail::compileDeterministicLargeWorldMetalLibrary( gpu, compileErr );
	if ( sharedLib == nil ) {
		std::fprintf( stderr, "[FAIL] Metal 3.1 shader compile failed: %s\n", compileErr.c_str() );
		std::abort();
	}

	// ------------------------------------------------------------------------
	// 4A. Quick 4,096-Body Dense Verification + Exact CPU <-> GPU State Hash Parity
	// ------------------------------------------------------------------------
	{
		DeterministicLargeWorldGpuPhysicsConfig qCfg = baseCfg;
		qCfg.maxBodies = 4096u;
		qCfg.maxContacts = 32768u;

		DeterministicLargeWorldGpuRunner r1;
		DeterministicLargeWorldGpuRunner r2;
		std::string err1;
		std::string err2;
		A2_CHECK( r1.initialize( gpu, qCfg, sharedLib, err1 ), err1 );
		A2_CHECK( r2.initialize( gpu, qCfg, sharedLib, err2 ), err2 );

		std::vector<GpuRigidBodyState> initBodies;
		std::vector<GpuRigidBodyShape> initShapes;
		buildDebrisScene( 4096u, initBodies, initShapes );

		A2_CHECK( r1.uploadInitialState( initBodies, initShapes ), "r1 uploadInitialState failed" );
		A2_CHECK( r2.uploadInitialState( initBodies, initShapes ), "r2 uploadInitialState failed" );

		A2_CHECK( r1.runStepsZeroRoundtrip( queue, 8u, 1.0f / 60.0f ), "r1 GPU dispatch failed" );
		A2_CHECK( r2.runStepsZeroRoundtrip( queue, 8u, 1.0f / 60.0f ), "r2 GPU dispatch failed" );

		const GpuStateHashResult h1 = r1.readStateHash();
		const GpuStateHashResult h2 = r2.readStateHash();
		const GpuLargeWorldCounters c1 = r1.readCounters();
		const GpuStateHashResult cpuHash1 = computeCpuBodyStateHash64( r1.bodyContents() );

		A2_CHECK( h1.hashedBodyCount == 4096u && h2.hashedBodyCount == 4096u, "4k hash body count mismatch" );
		A2_CHECK( h1.nonFiniteCount == 0u && h2.nonFiniteCount == 0u, "4k GPU bodies must have 0 NaN/Inf" );
		A2_CHECK( h1.stateHash64 == h2.stateHash64, "4k repeated GPU runs must produce bit-identical state hashes" );
		A2_CHECK( h1.stateHash64 == cpuHash1.stateHash64, "GPU state hash kernel must match CPU hash bit-for-bit" );
		A2_CHECK( std::memcmp( r1.bodyContents().data(), r2.bodyContents().data(),
							   4096u * sizeof( GpuRigidBodyState ) ) == 0,
				  "4k GPU state arrays must be bit-exact 0 ULP identical across runs" );
		// A counter describes one solver step. Read each prefix of the
		// transient scene separately and keep both full batches above free
		// from readbacks. A dispersed scene need not sustain peak density.
		DeterministicLargeWorldGpuRunner probe;
		A2_CHECK( probe.initialize( gpu, qCfg, sharedLib, err1 ), err1 );
		uint32_t peak = 0u;
		for ( unsigned k = 1; k <= 8; ++k ) {
			A2_CHECK( probe.uploadInitialState( initBodies, initShapes ), "prefix upload failed" );
			A2_CHECK( probe.runStepsZeroRoundtrip( queue, k, 1.0f / 60.0f ), "prefix dispatch failed" );
			const auto c = probe.readCounters();
			const auto hash = probe.readStateHash();
			A2_CHECK( c.contactOverflowCount == 0u && hash.nonFiniteCount == 0u,
					  "4k burst overflowed or produced a nonfinite prefix" );
			A2_CHECK( c.activeContactCount == c.coloredContactCount+c.jacobiFallbackCount,
					  "all contacts need a solver lane" );
			peak = std::max( peak, c.activeContactCount );
			if ( k == 8u ) {
				A2_CHECK( hash.stateHash64 == h1.stateHash64 && c.activeContactCount == c1.activeContactCount,
						  "prefix replay diverged from uninterrupted batch" );
			}
		}
		A2_CHECK( peak > 500u && c1.activeContactCount > 0u && c1.contactOverflowCount == 0u,
				  "4k burst must encounter dense contacts without overflows" );

		// Keep a second, analytic eight-step density check. Exactly 2048
		// distinct pairs share a vertex of contact in free fall. Members
		// have the same velocity, no spin and exactly representable radii
		// and separations. Pairs are at least 1.5 m apart, above ground.
		for ( uint32_t i = 0u; i < qCfg.maxBodies; ++i ) {
			const uint32_t p = i / 2u;
			const float x = -64.f + float( p % 64u ) * 2.f + float( i % 2u ) * .5f;
			const float y = -32.f + float( p / 64u ) * 2.f;
			initBodies[i] = makeGpuSphereState( simd_make_float3( x, y, 5.f ), .25f, 1.f );
			initShapes[i] = makeGpuSphereShape( .25f, 1.f, .1f );
		}
		A2_CHECK( probe.uploadInitialState( initBodies, initShapes ), "pair upload failed" );
		A2_CHECK( probe.runStepsZeroRoundtrip( queue, 8u, 1.0f / 60.0f ), "pair dispatch failed" );
		const auto bearing = probe.readCounters();
		std::printf( "4k burst peak %u, end %u, steady end %u\n", peak, c1.activeContactCount,
					 bearing.activeContactCount );
		A2_CHECK( bearing.activeContactCount == 2048u && bearing.contactOverflowCount == 0u &&
					  bearing.coloredContactCount == bearing.activeContactCount &&
					  probe.readStateHash().nonFiniteCount == 0u,
				  "4k co-moving pairs must retain all 2048 independent contacts at step eight" );

		std::printf( "[PASS] Suite 4A: 4,096-Body GPU-Resident Parity & Determinism (hash=0x%016llx, contacts=%u, "
					 "colored=%u, jacobi=%u, 0 ULP diff)\n",
					 static_cast<unsigned long long>( h1.stateHash64 ), c1.activeContactCount, c1.coloredContactCount,
					 c1.jacobiFallbackCount );
	}

	// ------------------------------------------------------------------------
	// 4B. Full-Scale 100,000 Dynamic Debris Bodies Zero-CPU-Roundtrip +
	//     Bit-Exact Cross-Run Determinism + 0 Steady-State C++ Allocations
	// ------------------------------------------------------------------------
	{
		constexpr uint32_t kBodies100k = 100000u;
		constexpr uint32_t kGpuSteps = 4u;
		DeterministicLargeWorldGpuPhysicsConfig cfg100k = baseCfg;
		cfg100k.maxBodies = std::max<uint32_t>( baseCfg.maxBodies, kBodies100k );
		cfg100k.maxContacts = std::max<uint32_t>( baseCfg.maxContacts, 262144u );

		DeterministicLargeWorldGpuRunner runnerA;
		DeterministicLargeWorldGpuRunner runnerB;
		std::string errA;
		std::string errB;
		A2_CHECK( runnerA.initialize( gpu, cfg100k, sharedLib, errA ), errA );
		A2_CHECK( runnerB.initialize( gpu, cfg100k, sharedLib, errB ), errB );

		std::vector<GpuRigidBodyState> initBodies;
		std::vector<GpuRigidBodyShape> initShapes;
		buildDebrisScene( kBodies100k, initBodies, initShapes );

		A2_CHECK( runnerA.uploadInitialState( initBodies, initShapes ), "runnerA 100k upload failed" );
		A2_CHECK( runnerB.uploadInitialState( initBodies, initShapes ), "runnerB 100k upload failed" );

		const uint64_t gpuBufAllocsBefore = runnerA.gpuBufferAllocCount();
		const auto t0 = std::chrono::steady_clock::now();
		const bool okA = runnerA.runStepsZeroRoundtrip( queue, kGpuSteps, 1.0f / 60.0f );
		const auto t1 = std::chrono::steady_clock::now();
		const double msA = std::chrono::duration<double, std::milli>( t1 - t0 ).count();
		const uint64_t gpuBufAllocsAfter = runnerA.gpuBufferAllocCount();

		const bool okB = runnerB.runStepsZeroRoundtrip( queue, kGpuSteps, 1.0f / 60.0f );

		A2_CHECK( okA && okB, "100,000-body GPU command buffers must complete cleanly" );
		A2_CHECK( gpuBufAllocsBefore > 0ull && gpuBufAllocsAfter == gpuBufAllocsBefore,
				  "100,000-body zero-roundtrip stepping must allocate 0 new GPU buffers" );

		// Measure pure C++ steady-state helper allocations (params, hash readback, CPU hash verification).
		gThreadLocalAllocCount = 0ull;
		gTrackThreadLocalAllocs = true;
		const GpuLargeWorldSimParams stepParamsCheck =
			makeGpuLargeWorldSimParams( cfg100k, kBodies100k, 1.0f / 60.0f, 0u );
		const GpuStateHashResult hashA = runnerA.readStateHash();
		const GpuStateHashResult hashB = runnerB.readStateHash();
		const GpuLargeWorldCounters cntA = runnerA.readCounters();
		const GpuLargeWorldCounters cntB = runnerB.readCounters();
		const auto spanA = runnerA.bodyContents();
		const auto spanB = runnerB.bodyContents();
		const GpuStateHashResult cpuHashA = computeCpuBodyStateHash64( spanA );
		gTrackThreadLocalAllocs = false;
		const uint64_t steadyCppAllocs = gThreadLocalAllocCount;

		A2_CHECK( stepParamsCheck.bodyCount == kBodies100k, "Step params check mismatch" );
		A2_CHECK( steadyCppAllocs == 0ull, "100,000-body steady-state C++ control & hash path must do 0 heap allocs" );

		A2_CHECK( hashA.hashedBodyCount == kBodies100k && hashB.hashedBodyCount == kBodies100k,
				  "100k hash must cover all 100,000 bodies" );
		A2_CHECK( hashA.nonFiniteCount == 0u && hashB.nonFiniteCount == 0u,
				  "100,000 dynamic bodies must remain 100% finite (0 NaN/Inf)" );
		A2_CHECK( hashA.stateHash64 == hashB.stateHash64,
				  "Two independent 100,000-body GPU runs MUST produce bit-identical 64-bit state hashes" );
		A2_CHECK( hashA.stateHash64 == cpuHashA.stateHash64,
				  "100,000-body GPU state hash must match CPU verification hash bit-for-bit" );
		A2_CHECK( std::memcmp( spanA.data(), spanB.data(), kBodies100k * sizeof( GpuRigidBodyState ) ) == 0,
				  "100,000-body GPU runs must have exact 0 ULP diff across all 1,600,000 floats" );
		A2_CHECK( cntA.activeContactCount >= 25000u && cntA.activeContactCount == cntB.activeContactCount,
				  "100k GPU pipeline must detect & deterministically solve tens of thousands of real contacts" );
		A2_CHECK( cntA.contactOverflowCount == 0u && cntB.contactOverflowCount == 0u,
				  "100k GPU pipeline must have 0 contact buffer overflows" );
		A2_CHECK( cntA.coloredContactCount > 0u, "Graph coloring must color independent contact batches" );

		// Negative Control: perturb a single body (#54321) by 0.1 mm and confirm hash changes!
		initBodies[54321u].posAndRadius.x += 1.0e-4f;
		A2_CHECK( runnerB.uploadInitialState( initBodies, initShapes ), "Perturbed 100k upload failed" );
		A2_CHECK( runnerB.runStepsZeroRoundtrip( queue, kGpuSteps, 1.0f / 60.0f ), "Perturbed 100k dispatch failed" );
		const GpuStateHashResult hashPerturbed = runnerB.readStateHash();
		A2_CHECK( hashPerturbed.stateHash64 != hashA.stateHash64,
				  "Single-body 0.1 mm perturbation MUST change the 64-bit state hash" );

		const double vramMiB = static_cast<double>( runnerA.memoryPlan().totalGpuBytes ) / ( 1024.0 * 1024.0 );
		std::printf( "[PASS] Suite 4B: 100,000 Dynamic Debris Bodies Zero-CPU-Roundtrip on %s (%.2f ms for %u steps, "
					 "VRAM=%.2f MiB, contacts=%u, colored=%u, jacobi=%u, hash=0x%016llx, 0 ULP diff, allocs=%llu)\n",
					 gpu.name.UTF8String, msA, kGpuSteps, vramMiB, cntA.activeContactCount, cntA.coloredContactCount,
					 cntA.jacobiFallbackCount, static_cast<unsigned long long>( hashA.stateHash64 ),
					 static_cast<unsigned long long>( steadyCppAllocs ) );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		A2_CHECK( gpu != nil, "No Metal GPU device available" );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		A2_CHECK( queue != nil, "Failed creating Metal command queue" );

		ExactIslandAndSymplecticSolverConfig exactCfg{};
		DeterministicLargeWorldGpuPhysicsConfig lwCfg{};
		runSuite0ConfigsAndAbi( exactCfg, lwCfg );
		runSuite1DzhanibekovAndConservation( exactCfg );
		runSuite2DirectLdlAndCoulombCone( exactCfg );
		runSuite3LargeWorldFp64Repeatability( lwCfg );
		runSuite4LiveMetalGpuDeterminismAnd100kBodies( gpu, queue, lwCfg );

		std::printf( "\n[ALL PASS] ExactSymplecticAndLargeWorldGpuPhysicsTest completed with 0 failures on %s!\n",
					 gpu.name.UTF8String );
		return 0;
	}
}
