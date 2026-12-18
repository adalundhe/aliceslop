// ============================================================================
// Live Apple Silicon Metal 3.1 Verification Suite for Physics Wave A1:
//   - IpcBarrierContactSolver (C^2 Log-Barrier, Tight-Inclusion CCD, Smooth
//     Lagged Coulomb Friction Mollifier, Metal 3.1 Spatial-Hash PT/EE Solver)
//   - UnifiedMultiphysicsCouplerAndTribology (Monolithic Substepped Schur-
//     Complement 7-Domain Coupler + 6-DOF Hertz/Stribeck/Capillary/Thermal
//     Tribology + Metal 3.1 Batch Kernels)
//
// Suites:
//   0. ABI static_asserts + Live Metal 3.1 sizeof() ABI + Strict Mirrored
//      Engine JSON Configs + Overrides + Negative Controls + Zero-Cost Disabled
//   1. Smooth C^2 IPC Log-Barrier Value/Grad/Hess vs Central Finite Differences
//      + C^2 Zero at dHat + SPD Projection + Exact PT/EE Closest Points
//   2. Tight-Inclusion CCD Stops High-Speed Thin-Blade & Multi-Layer Cloth
//      Stack Strictly With d > 0 (0 Interpenetrations vs Naive Tunneling)
//   3. Smooth Lagged IPC Coulomb Friction Mollifier C^1/C^2 Stick-to-Slip
//   4. Monolithic Schur-Complement Coupler: 200:1 Mass-Ratio Linear & Angular
//      Momentum Conservation (< 1e-4) Across Rigid<->Rope<->Cloth<->Fluid +
//      All 7 Domains (incl. 6x6 Featherstone Articulated Spatial Block)
//   5. 6-DOF Tribology: Stribeck Aquaplaning Drop on Deep Wet/Biofilm +
//      Young-Laplace Capillary Suction + Hertz Rolling/Spin + Thermal Heating
//      P = mu * Fn * |v_slip| + Sparks + Squeal + PhysicalFieldBus Synergy
//   6. Live M5 Max Metal 3.1 100%-Element CPU <-> GPU Parity (< 1e-4) on BOTH
//      IPC Barrier & 6-DOF Tribology/Schur Kernels + 0 Steady-State Allocs
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/FrontierNext/IpcBarrierContactSolver.hpp"
#include "Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// ============================================================================
// Global C++ Heap Allocation Tracker (Proves 0 Steady-State Allocations!)
// ============================================================================

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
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

struct ScopedZeroAllocProbe {
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
};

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

// ============================================================================
// Test Assertion Helpers (`std::string_view`) & Metal Shader Compilation Helper
// ============================================================================

namespace {

using namespace engine::physics::frontier;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::core::ReloadStatus;

int gFailures = 0;

void checkTrue( bool cond, std::string_view expr, const char* file, int line ) noexcept {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] %s:%d -> %.*s\n", file, line, static_cast<int>( expr.size() ),
					  expr.data() );
		++gFailures;
	}
}

void checkNear( double actual, double expected, double tol, std::string_view label, const char* file,
				int line ) noexcept {
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || std::fabs( actual - expected ) > tol ) {
		std::fprintf( stderr, "[FAIL] %s:%d -> %.*s: |%.8g - %.8g| = %.8g > %.8g\n", file, line,
					  static_cast<int>( label.size() ), label.data(), actual, expected,
					  std::fabs( actual - expected ), tol );
		++gFailures;
	}
}

void checkRelNear( double actual, double expected, double tol, std::string_view label, const char* file,
				   int line ) noexcept {
	const double scale = std::max( 1.0, std::fabs( expected ) );
	const double effTol = tol * scale;
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || std::fabs( actual - expected ) > effTol ) {
		std::fprintf( stderr, "[FAIL] %s:%d -> %.*s: |%.8g - %.8g| = %.8g > %.8g (scale=%.4g)\n", file, line,
					  static_cast<int>( label.size() ), label.data(), actual, expected,
					  std::fabs( actual - expected ), effTol, scale );
		++gFailures;
	}
}

#define CHECK( cond ) checkTrue( static_cast<bool>( cond ), std::string_view( #cond ), __FILE__, __LINE__ )
#define CHECK_NEAR( a, b, eps )                                                                                \
	checkNear( static_cast<double>( a ), static_cast<double>( b ), static_cast<double>( eps ),                 \
			   std::string_view( #a " vs " #b ), __FILE__, __LINE__ )
#define CHECK_REL_NEAR( a, b, eps )                                                                            \
	checkRelNear( static_cast<double>( a ), static_cast<double>( b ), static_cast<double>( eps ),              \
				  std::string_view( #a " vs " #b ), __FILE__, __LINE__ )

[[nodiscard]] id<MTLLibrary> compileMetal31Source( id<MTLDevice> dev, const std::string& src,
												   std::string_view tag ) {
	MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	NSString* nsSrc = [[NSString alloc] initWithBytes:src.data()
											   length:src.size()
											 encoding:NSUTF8StringEncoding];
	id<MTLLibrary> lib = [dev newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		std::fprintf( stderr, "[FAIL] Metal 3.1 compile failed for %.*s: %s\n",
					  static_cast<int>( tag.size() ), tag.data(),
					  err != nil ? err.localizedDescription.UTF8String : "unknown error" );
		++gFailures;
	}
	return lib;
}

[[nodiscard]] TribologyContactInputGpu makeBaseContactInput() noexcept {
	TribologyContactInputGpu in{};
	in.normalX = 0.0f;
	in.normalY = 0.0f;
	in.normalZ = 1.0f;
	in.normalForceN = 450.0f;
	in.relVelX = 2.0f;
	in.relVelY = 0.0f;
	in.relVelZ = 0.0f;
	in.dtOverrideS = 1.0f / 60.0f;
	in.relAngVelX = 0.0f;
	in.relAngVelY = 0.0f;
	in.relAngVelZ = 0.0f;
	in.effectiveModulusPa = 2.0e8f;
	in.radius1M = 0.08f;
	in.radius2M = 0.04f;
	in.explicitSemiMajorA = 0.0f;
	in.explicitSemiMinorB = 0.0f;
	in.muStatic = 0.80f;
	in.muKinetic = 0.62f;
	in.muRolling = 0.035f;
	in.rmsRoughnessM = 5.0e-5f;
	in.filmDepthM = 0.0f;
	in.liquidViscosityPaS = 0.001002f;
	in.liquidDensityKgM3 = 998.2f;
	in.surfaceTensionNpm = 0.0728f;
	in.contactAngleRad = 0.436332f; // 25 deg hydrophilic
	in.biofilm01 = 0.0f;
	in.stiction01 = 0.0f;
	in.ambientTempK = 293.15f;
	in.prevTempK = 293.15f;
	in.thermalEffusivitySum = 12000.0f;
	in.sparkSusceptibility01 = 0.0f;
	in.baseModalFreqHz = 1800.0f;
	in.modalForceRefN = 100.0f;
	in.tangentHintX = 1.0f;
	in.tangentHintY = 0.0f;
	in.tangentHintZ = 0.0f;
	in.domainA = kCouplingDomainRigid;
	in.domainB = kCouplingDomainRigid;
	in.contactFlags = 0u;
	in.pad0 = 0u;
	return in;
}

// Helper: builds a rectangular deformable cloth patch with triangles, unique edges, and stretch springs.
void appendClothSheet( IpcBarrierContactSolver& solver, uint32_t nx, uint32_t ny, float widthM, float heightM,
					   float zM, simd_float3 velMps, float totalMassKg, uint32_t bodyId,
					   float springStiffnessNpm ) {
	const float dx = widthM / static_cast<float>( nx - 1u );
	const float dy = heightM / static_cast<float>( ny - 1u );
	const float vertMass = totalMassKg / static_cast<float>( nx * ny );
	const float invMass = 1.0f / vertMass;
	const uint32_t baseV = static_cast<uint32_t>( solver.vertices().size() );

	for ( uint32_t j = 0u; j < ny; ++j ) {
		for ( uint32_t i = 0u; i < nx; ++i ) {
			const float x = -0.5f * widthM + static_cast<float>( i ) * dx;
			const float y = -0.5f * heightM + static_cast<float>( j ) * dy;
			const uint32_t id = solver.addVertex( simd_make_float3( x, y, zM ), velMps, invMass, bodyId,
												  kIpcVertDynamic | kIpcVertDeformable );
			CHECK( id != kIpcInvalidIndex );
		}
	}

	auto vIdx = [&]( uint32_t i, uint32_t j ) -> uint32_t { return baseV + j * nx + i; };

	for ( uint32_t j = 0u; j < ny - 1u; ++j ) {
		for ( uint32_t i = 0u; i < nx - 1u; ++i ) {
			const uint32_t v00 = vIdx( i, j );
			const uint32_t v10 = vIdx( i + 1u, j );
			const uint32_t v01 = vIdx( i, j + 1u );
			const uint32_t v11 = vIdx( i + 1u, j + 1u );
			CHECK( solver.addTriangle( v00, v10, v11, bodyId ) != kIpcInvalidIndex );
			CHECK( solver.addTriangle( v00, v11, v01, bodyId ) != kIpcInvalidIndex );
			// Diagonal edge + structural spring
			CHECK( solver.addEdge( v00, v11, bodyId ) != kIpcInvalidIndex );
			CHECK( solver.addElasticSpring( v00, v11, std::hypot( dx, dy ), springStiffnessNpm ) );
			CHECK( solver.addElasticSpring( v10, v01, std::hypot( dx, dy ), springStiffnessNpm * 0.5f ) );
		}
	}
	// Horizontal & vertical edges + springs
	for ( uint32_t j = 0u; j < ny; ++j ) {
		for ( uint32_t i = 0u; i < nx - 1u; ++i ) {
			CHECK( solver.addEdge( vIdx( i, j ), vIdx( i + 1u, j ), bodyId ) != kIpcInvalidIndex );
			CHECK( solver.addElasticSpring( vIdx( i, j ), vIdx( i + 1u, j ), dx, springStiffnessNpm ) );
		}
	}
	for ( uint32_t j = 0u; j < ny - 1u; ++j ) {
		for ( uint32_t i = 0u; i < nx; ++i ) {
			CHECK( solver.addEdge( vIdx( i, j ), vIdx( i, j + 1u ), bodyId ) != kIpcInvalidIndex );
			CHECK( solver.addElasticSpring( vIdx( i, j ), vIdx( i, j + 1u ), dy, springStiffnessNpm ) );
		}
	}
}

// ============================================================================
// Suite 0: ABI static_asserts + Live Metal 3.1 ABI + Strict Mirrored Configs
//          + Overrides + Negative Controls + Zero-Cost Disabled Path
// ============================================================================

struct Suite0Result {
	IpcBarrierContactSolverConfig ipcCfg{};
	UnifiedMultiphysicsCouplerAndTribologyConfig tribCfg{};
	id<MTLLibrary> ipcLib = nil;
	id<MTLLibrary> tribLib = nil;
};

Suite0Result runSuite0( id<MTLDevice> dev, id<MTLCommandQueue> queue ) {
	Suite0Result out{};

	// C++20 compile-time ABI assertions.
	static_assert( sizeof( IpcVertexGpu ) == 48u );
	static_assert( sizeof( IpcTriangleGpu ) == 16u );
	static_assert( sizeof( IpcEdgeGpu ) == 16u );
	static_assert( sizeof( IpcContactPairGpu ) == 64u );
	static_assert( sizeof( IpcVertexForceHessGpu ) == 32u );
	static_assert( sizeof( IpcPairEvalOutputGpu ) == 32u );
	static_assert( sizeof( IpcPairCountersGpu ) == 16u );
	static_assert( sizeof( IpcUniformsGpu ) == 96u );

	static_assert( sizeof( TribologyParamsGpu ) == 112u );
	static_assert( sizeof( TribologyContactInputGpu ) == 160u );
	static_assert( sizeof( TribologyContactOutputGpu ) == 112u );
	static_assert( sizeof( SchurPairInputGpu ) == 112u );
	static_assert( sizeof( SchurPairOutputGpu ) == 48u );

	// Load strict default configs from Engine/Config/Physics/*.json.
	ConfigRegistry reg{};
	auto ipcRes = IpcBarrierContactSolverConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( ipcRes ) );
	if ( ipcRes ) {
		out.ipcCfg = *ipcRes.value();
		CHECK( out.ipcCfg.isValid() );
		CHECK( out.ipcCfg.enabled );
		CHECK_NEAR( out.ipcCfg.dHatM, 0.005f, 1.0e-7 );
		CHECK( out.ipcCfg.hashBucketCount == 4096u );
	}

	auto tribRes = UnifiedMultiphysicsCouplerAndTribologyConfig::loadDefaultConfig( reg );
	CHECK( static_cast<bool>( tribRes ) );
	if ( tribRes ) {
		out.tribCfg = *tribRes.value();
		CHECK( out.tribCfg.isValid() );
		CHECK( out.tribCfg.enabled );
		CHECK( out.tribCfg.substepsPerFrame == 4u );
		CHECK( out.tribCfg.solverIterations == 16u );
	}

	// Positive overrides + negative controls on BOTH configs.
	reg.setEngineOverrideJson( "Physics/FrontierNext/IpcBarrierContactSolver", R"({
		"d_hat_m": 0.01,
		"newton_iterations": 12,
		"max_vertices": 16384
	})" );
	auto ipcOv = reg.reloadIfModified( "Engine/Physics/FrontierNext/IpcBarrierContactSolver" );
	CHECK( static_cast<bool>( ipcOv ) && ipcOv.value() == ReloadStatus::Reloaded );
	CHECK_NEAR( reg.get<IpcBarrierContactSolverConfig>().dHatM, 0.01f, 1.0e-7 );
	CHECK( reg.get<IpcBarrierContactSolverConfig>().maxVertices == 16384u );

	const std::pair<const char*, ConfigErrorCode> ipcBadPatches[] = {
		{ R"({"d_hat_m": 0.0})", ConfigErrorCode::RangeViolation },
		{ R"({"hash_bucket_count": 300})", ConfigErrorCode::RangeViolation },
		{ R"({"schema_version": 2})", ConfigErrorCode::SchemaVersionMismatch },
		{ R"({"unknown_ipc_key": 1})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expected] : ipcBadPatches ) {
		reg.setEngineOverrideJson( "Physics/FrontierNext/IpcBarrierContactSolver", patch );
		auto bad = reg.reloadIfModified( "Engine/Physics/FrontierNext/IpcBarrierContactSolver" );
		CHECK( !bad && bad.error().code == expected );
	}

	reg.setEngineOverrideJson( "Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology", R"({
		"substeps_per_frame": 8,
		"solver_iterations": 32,
		"biofilm_friction_reduction": 0.85
	})" );
	auto tribOv = reg.reloadIfModified( "Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology" );
	CHECK( static_cast<bool>( tribOv ) && tribOv.value() == ReloadStatus::Reloaded );
	CHECK( reg.get<UnifiedMultiphysicsCouplerAndTribologyConfig>().substepsPerFrame == 8u );

	const std::pair<const char*, ConfigErrorCode> tribBadPatches[] = {
		{ R"({"substeps_per_frame": 0})", ConfigErrorCode::RangeViolation },
		{ R"({"biofilm_friction_reduction": 1.2})", ConfigErrorCode::RangeViolation },
		{ R"({"enforce_passivity": "true"})", ConfigErrorCode::TypeMismatch },
		{ R"({"unknown_trib_knob": 42})", ConfigErrorCode::UnknownKey },
	};
	for ( const auto& [patch, expected] : tribBadPatches ) {
		reg.setEngineOverrideJson( "Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology", patch );
		auto bad = reg.reloadIfModified( "Engine/Physics/FrontierNext/UnifiedMultiphysicsCouplerAndTribology" );
		CHECK( !bad && bad.error().code == expected );
	}

	// Zero-cost disabled path proof (including enabled -> disabled release).
	{
		IpcBarrierContactSolver ipcSolver( out.ipcCfg );
		CHECK( ipcSolver.allocatedBytes() > 0u );
		IpcBarrierContactSolverConfig disIpc = out.ipcCfg;
		disIpc.enabled = false;
		ipcSolver.configure( disIpc );
		CHECK( !ipcSolver.isEnabled() && ipcSolver.allocatedBytes() == 0u );

		UnifiedMultiphysicsCouplerAndTribology coupler( out.tribCfg );
		CHECK( coupler.allocatedBytes() > 0u );
		UnifiedMultiphysicsCouplerAndTribologyConfig disTrib = out.tribCfg;
		disTrib.enabled = false;
		coupler.configure( disTrib );
		CHECK( !coupler.isEnabled() && coupler.allocatedBytes() == 0u );
	}

	// Live Metal 3.1 compilation + GPU sizeof() ABI verification for both shaders.
	const auto orraRoot = engine::core::detail::discoverConfigRoot( {} );
	std::string ipcSrc = loadMergedIpcBarrierMetalSource( orraRoot );
	ipcSrc += R"METAL(
kernel void verifyIpcAbiSizes( device uint32_t* outSizes [[buffer( 0 )]], uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) { return; }
	outSizes[0] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcVertexGpu ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcTriangleGpu ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcEdgeGpu ) );
	outSizes[3] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcContactPairGpu ) );
	outSizes[4] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcVertexForceHessGpu ) );
	outSizes[5] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcVertexForceHessAtomicGpu ) );
	outSizes[6] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcPairEvalOutputGpu ) );
	outSizes[7] = static_cast<uint32_t>( sizeof( engine::physics::frontier::IpcUniformsGpu ) );
}
)METAL";
	out.ipcLib = compileMetal31Source( dev, ipcSrc, "IpcBarrierContactSolver.metal" );
	CHECK( out.ipcLib != nil );

	std::string tribSrc = loadMergedTribologyMetalSource( orraRoot );
	tribSrc += R"METAL(
kernel void verifyTribAbiSizes( device uint32_t* outSizes [[buffer( 0 )]], uint tid [[thread_position_in_grid]] ) {
	if ( tid != 0u ) { return; }
	outSizes[0] = static_cast<uint32_t>( sizeof( engine::physics::frontier::TribologyParamsGpu ) );
	outSizes[1] = static_cast<uint32_t>( sizeof( engine::physics::frontier::TribologyContactInputGpu ) );
	outSizes[2] = static_cast<uint32_t>( sizeof( engine::physics::frontier::TribologyContactOutputGpu ) );
	outSizes[3] = static_cast<uint32_t>( sizeof( engine::physics::frontier::SchurPairInputGpu ) );
	outSizes[4] = static_cast<uint32_t>( sizeof( engine::physics::frontier::SchurPairOutputGpu ) );
}
)METAL";
	out.tribLib = compileMetal31Source( dev, tribSrc, "UnifiedMultiphysicsCouplerAndTribology.metal" );
	CHECK( out.tribLib != nil );

	if ( out.ipcLib != nil && out.tribLib != nil ) {
		auto runAbiProbe = [&]( id<MTLLibrary> lib, NSString* fnName,
								std::span<const uint32_t> expectedSizes ) {
			id<MTLFunction> fn = [lib newFunctionWithName:fnName];
			CHECK( fn != nil );
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
			CHECK( pso != nil );
			if ( pso == nil ) {
				return;
			}
			id<MTLBuffer> buf = [dev newBufferWithLength:expectedSizes.size() * sizeof( uint32_t )
												 options:MTLResourceStorageModeShared];
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			[enc setComputePipelineState:pso];
			[enc setBuffer:buf offset:0u atIndex:0u];
			[enc dispatchThreads:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 1u, 1u, 1u )];
			[enc endEncoding];
			[cmd commit];
			[cmd waitUntilCompleted];
			CHECK( cmd.status == MTLCommandBufferStatusCompleted );
			const auto* got = static_cast<const uint32_t*>( buf.contents );
			for ( size_t i = 0u; i < expectedSizes.size(); ++i ) {
				CHECK( got[i] == expectedSizes[i] );
			}
		};
		const std::array<uint32_t, 8> ipcExpected = { 48u, 16u, 16u, 64u, 32u, 32u, 32u, 96u };
		const std::array<uint32_t, 5> tribExpected = { 112u, 160u, 112u, 112u, 48u };
		runAbiProbe( out.ipcLib, @"verifyIpcAbiSizes", ipcExpected );
		runAbiProbe( out.tribLib, @"verifyTribAbiSizes", tribExpected );
	}

	std::printf( "[PASS] Suite 0: ABI static_asserts + Live Metal 3.1 sizeof() + Strict Mirrored Configs + "
				 "Overrides + Negative Controls + Zero-Cost Disabled Path\n" );
	return out;
}

// ============================================================================
// Suite 1: C^2 IPC Barrier Value/Grad/Hess vs Central Finite Differences +
//          C^2 Continuity at dHat + SPD Projection + PT/EE Exact Distances
// ============================================================================

void runSuite1IpcBarrierAndDistances() {
	const float dHat = 0.02f;

	// Exact zero & C^2 continuity at and beyond d = dHat.
	CHECK_NEAR( ipcBarrierValue( dHat, dHat ), 0.0f, 1.0e-12 );
	CHECK_NEAR( ipcBarrierGrad( dHat, dHat ), 0.0f, 1.0e-12 );
	CHECK_NEAR( ipcBarrierHess( dHat, dHat ), 0.0f, 1.0e-12 );
	CHECK_NEAR( ipcBarrierValue( dHat * 1.5f, dHat ), 0.0f, 1.0e-12 );
	CHECK_NEAR( ipcBarrierGrad( dHat * 1.5f, dHat ), 0.0f, 1.0e-12 );
	CHECK_NEAR( ipcBarrierHess( dHat * 1.5f, dHat ), 0.0f, 1.0e-12 );

	// Approach dHat^- -> value, grad, hess all converge smoothly to 0.
	const float dNearEdge = dHat * ( 1.0f - 1.0e-4f );
	CHECK( ipcBarrierValue( dNearEdge, dHat ) > 0.0f && ipcBarrierValue( dNearEdge, dHat ) < 1.0e-12f );
	CHECK( ipcBarrierGrad( dNearEdge, dHat ) < 0.0f && std::fabs( ipcBarrierGrad( dNearEdge, dHat ) ) < 1.0e-9f );
	CHECK( ipcBarrierHess( dNearEdge, dHat ) > 0.0f && ipcBarrierHess( dNearEdge, dHat ) < 1.0e-3f );

	// High-precision double central finite-difference verification across (0, dHat).
	auto evalBarrierD = [&]( double d ) -> double {
		const double diff = d - static_cast<double>( dHat );
		return -( diff * diff ) * std::log( d / static_cast<double>( dHat ) );
	};

	double maxGradRelErr = 0.0;
	double maxHessRelErr = 0.0;
	for ( int k = 0; k < 20; ++k ) {
		const double frac = 0.03 + 0.94 * ( static_cast<double>( k ) / 19.0 );
		const double d = frac * static_cast<double>( dHat );
		const double h = d * 1.0e-5;

		const double bVal = static_cast<double>( ipcBarrierValue( static_cast<float>( d ), dHat ) );
		const double bGrad = static_cast<double>( ipcBarrierGrad( static_cast<float>( d ), dHat ) );
		const double bHess = static_cast<double>( ipcBarrierHess( static_cast<float>( d ), dHat ) );

		const double fdGrad = ( evalBarrierD( d + h ) - evalBarrierD( d - h ) ) / ( 2.0 * h );
		const double fdHess =
			( evalBarrierD( d + h ) - 2.0 * evalBarrierD( d ) + evalBarrierD( d - h ) ) / ( h * h );

		CHECK( bVal > 0.0 );
		CHECK( bGrad < 0.0 );
		CHECK( bHess > 0.0 );

		const double gErr = std::fabs( bGrad - fdGrad ) / std::max( 1.0e-8, std::fabs( fdGrad ) );
		const double hErr = std::fabs( bHess - fdHess ) / std::max( 1.0e-6, std::fabs( fdHess ) );
		maxGradRelErr = std::max( maxGradRelErr, gErr );
		maxHessRelErr = std::max( maxHessRelErr, hErr );
		CHECK( gErr < 1.0e-4 );
		CHECK( hErr < 1.0e-4 );
	}

	// Verify SPD projection eliminates negative tangential curvature b'(d)/d < 0.
	{
		const float d = 0.005f;
		const float kappa = 1000.0f;
		const simd_float3 n = simd_normalize( simd_make_float3( 0.3f, -0.5f, 0.8f ) );
		const float bPrimeOverD = kappa * ipcBarrierGrad( d, dHat ) / d;
		const float bSecond = kappa * ipcBarrierHess( d, dHat );
		CHECK( bPrimeOverD < 0.0f && bSecond > 0.0f );

		// Raw indefinite Hessian = b'' * n*n^T + (b'/d) * (I - n*n^T)
		float rawH[9];
		const float nn[3] = { n.x, n.y, n.z };
		for ( int r = 0; r < 3; ++r ) {
			for ( int c = 0; c < 3; ++c ) {
				const float delta = ( r == c ) ? 1.0f : 0.0f;
				rawH[r * 3 + c] = bSecond * nn[r] * nn[c] + bPrimeOverD * ( delta - nn[r] * nn[c] );
			}
		}

		float spdAnalytic[9];
		float spdJacobi[9];
		ipcBarrierSpatialHessian3x3Spd( d, dHat, kappa, n, 0.0f, spdAnalytic );
		ipcProjectSymMat3Spd( rawH, 0.0f, spdJacobi );

		for ( int k = 0; k < 9; ++k ) {
			CHECK_REL_NEAR( spdJacobi[k], spdAnalytic[k], 1.0e-4 );
		}
		// Quadratic form x^T * H_spd * x >= 0 along normal and arbitrary tangent vectors.
		const simd_float3 probes[4] = {
			n,
			simd_normalize( simd_cross( n, simd_make_float3( 1.0f, 0.0f, 0.0f ) ) ),
			simd_normalize( simd_cross( n, simd_make_float3( 0.0f, 1.0f, 0.0f ) ) ),
			simd_normalize( simd_make_float3( -0.7f, 0.2f, 0.6f ) ),
		};
		for ( const simd_float3& x : probes ) {
			const float qf =
				x.x * ( spdAnalytic[0] * x.x + spdAnalytic[1] * x.y + spdAnalytic[2] * x.z ) +
				x.y * ( spdAnalytic[3] * x.x + spdAnalytic[4] * x.y + spdAnalytic[5] * x.z ) +
				x.z * ( spdAnalytic[6] * x.x + spdAnalytic[7] * x.y + spdAnalytic[8] * x.z );
			CHECK( qf >= -1.0e-5f );
		}
	}

	// Verify exact PT closest point (interior, edge, vertex) & EE closest point (skew, parallel).
	{
		const simd_float3 a = simd_make_float3( 0.0f, 0.0f, 0.0f );
		const simd_float3 b = simd_make_float3( 1.0f, 0.0f, 0.0f );
		const simd_float3 c = simd_make_float3( 0.0f, 1.0f, 0.0f );

		const auto ptFace = ipcClosestPointTriangle( simd_make_float3( 0.25f, 0.25f, 0.3f ), a, b, c );
		CHECK_NEAR( ptFace.distanceM, 0.3f, 1.0e-6 );
		CHECK_NEAR( ptFace.bary0, 0.5f, 1.0e-6 );
		CHECK_NEAR( ptFace.bary1, 0.25f, 1.0e-6 );
		CHECK_NEAR( ptFace.bary2, 0.25f, 1.0e-6 );
		CHECK( ptFace.voronoiRegion == 6u );

		const auto ptEdgeBc = ipcClosestPointTriangle( simd_make_float3( 0.7f, 0.7f, 0.0f ), a, b, c );
		CHECK_NEAR( ptEdgeBc.distanceM, std::hypot( 0.2f, 0.2f ), 1.0e-5 );
		CHECK_NEAR( ptEdgeBc.bary0, 0.0f, 1.0e-6 );
		CHECK_NEAR( ptEdgeBc.bary1, 0.5f, 1.0e-5 );
		CHECK_NEAR( ptEdgeBc.bary2, 0.5f, 1.0e-5 );
		CHECK( ptEdgeBc.voronoiRegion == 5u );

		const auto ptVertA = ipcClosestPointTriangle( simd_make_float3( -0.3f, -0.4f, 0.0f ), a, b, c );
		CHECK_NEAR( ptVertA.distanceM, 0.5f, 1.0e-6 );
		CHECK( ptVertA.voronoiRegion == 0u );

		const auto eeSkew = ipcClosestEdgeEdge( simd_make_float3( -1.0f, 0.0f, 0.12f ),
												simd_make_float3( 1.0f, 0.0f, 0.12f ),
												simd_make_float3( 0.0f, -1.0f, 0.0f ),
												simd_make_float3( 0.0f, 1.0f, 0.0f ) );
		CHECK_NEAR( eeSkew.distanceM, 0.12f, 1.0e-6 );
		CHECK_NEAR( eeSkew.s, 0.5f, 1.0e-6 );
		CHECK_NEAR( eeSkew.t, 0.5f, 1.0e-6 );
		CHECK( eeSkew.parallelFlag == 0u );

		const auto eePar = ipcClosestEdgeEdge( simd_make_float3( 0.0f, 0.0f, 0.05f ),
											   simd_make_float3( 1.0f, 0.0f, 0.05f ),
											   simd_make_float3( 0.2f, 0.0f, 0.0f ),
											   simd_make_float3( 0.8f, 0.0f, 0.0f ) );
		CHECK_NEAR( eePar.distanceM, 0.05f, 1.0e-6 );
		CHECK( eePar.parallelFlag == 1u );
	}

	std::printf( "[PASS] Suite 1: C^2 IPC Barrier vs Central FD (maxGradRel=%.2e, maxHessRel=%.2e < 1e-4) + "
				 "Exact C^2 Zero at dHat + SPD Projection + PT/EE Exact Distances\n",
				 maxGradRelErr, maxHessRelErr );
}

// ============================================================================
// Suite 2: Tight-Inclusion CCD + High-Speed Multi-Layer Cloth Stack Against
//          Zero-Thickness Thin Blade & Curved Shell (0 Interpenetrations!)
// ============================================================================

void runSuite2TightInclusionCcdAndThinSheetStack( const IpcBarrierContactSolverConfig& baseCfg ) {
	// 2a. Direct Tight-Inclusion PT & EE CCD verification.
	{
		const simd_float3 triA = simd_make_float3( -1.0f, -1.0f, 0.0f );
		const simd_float3 triB = simd_make_float3( 1.0f, -1.0f, 0.0f );
		const simd_float3 triC = simd_make_float3( 0.0f, 1.0f, 0.0f );
		// Point starts 0.01 m above thin triangle and moves -1.0 m (100x clearance -> true TOI = 0.01).
		const simd_float3 p0 = simd_make_float3( 0.0f, 0.0f, 0.01f );
		const simd_float3 p1 = simd_make_float3( 0.0f, 0.0f, -0.99f );
		const IpcCcdQueryResult rPt =
			ipcTightInclusionCcdPT( p0, p1, triA, triA, triB, triB, triC, triC, 0.0f, 1.0e-6f, 256u );
		CHECK( rPt.hit );
		CHECK( rPt.toi > 0.0099f && rPt.toi <= 0.010001f );
		const float safeAlpha = 0.8f * rPt.toi;
		const simd_float3 pSafe = p0 + ( p1 - p0 ) * safeAlpha;
		const auto postDist = ipcClosestPointTriangle( pSafe, triA, triB, triC );
		CHECK( postDist.distanceM > 0.0015f ); // Strictly d > 0!

		// Receding trajectory -> must report no hit.
		const IpcCcdQueryResult rRecede = ipcTightInclusionCcdPT(
			p0, simd_make_float3( 0.0f, 0.0f, 1.01f ), triA, triA, triB, triB, triC, triC );
		CHECK( !rRecede.hit && rRecede.toi == 1.0f );

		// Crossing thin-blade Edge-Edge CCD (true TOI = 0.02).
		const simd_float3 ea0 = simd_make_float3( -0.5f, 0.0f, 0.02f );
		const simd_float3 ea1 = simd_make_float3( 0.5f, 0.0f, 0.02f );
		const simd_float3 ea0End = simd_make_float3( -0.5f, 0.0f, -0.98f );
		const simd_float3 ea1End = simd_make_float3( 0.5f, 0.0f, -0.98f );
		const simd_float3 eb0 = simd_make_float3( 0.0f, -0.5f, 0.0f );
		const simd_float3 eb1 = simd_make_float3( 0.0f, 0.5f, 0.0f );
		const IpcCcdQueryResult rEe =
			ipcTightInclusionCcdEE( ea0, ea0End, ea1, ea1End, eb0, eb0, eb1, eb1, 0.0f, 1.0e-6f, 256u );
		CHECK( rEe.hit );
		CHECK( rEe.toi > 0.0199f && rEe.toi <= 0.020001f );
		const float safeEe = 0.8f * rEe.toi;
		const auto eePost = ipcClosestEdgeEdge( ea0 + ( ea0End - ea0 ) * safeEe,
												ea1 + ( ea1End - ea1 ) * safeEe, eb0, eb1 );
		CHECK( eePost.distanceM > 0.0035f );
	}

	// 2b. Full dynamic high-speed 3-layer cloth stack hitting a zero-thickness thin blade + curved shell!
	// Naive unconstrained step: z0 = 0.008 m, vz = -20 m/s, dt = 1/60 s -> z_naive = -0.325 m (tunnels completely!).
	// IPC Tight-Inclusion CCD + C^2 barrier guarantees STRICT d > 0 and 0 interpenetrations across all layers!
	IpcBarrierContactSolverConfig cfg = baseCfg;
	cfg.dHatM = 0.0035f;
	cfg.barrierStiffness = 2.5e5f;
	cfg.substepsPerFrame = 4u;
	cfg.newtonIterations = 8u;
	cfg.spatialHashCellSizeM = 0.12f;
	cfg.bucketCapacity = 64u;

	IpcBarrierContactSolver solver( cfg );

	// Kinematic curved thin blade / roof shell (apex at z = 0.0 m along y-axis, sloping sides).
	const uint32_t kBladeBody = 100u;
	const uint32_t bApex0 =
		solver.addVertex( simd_make_float3( 0.0f, -0.25f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f,
						  kBladeBody, kIpcVertKinematic | kIpcVertThinShell );
	const uint32_t bApex1 =
		solver.addVertex( simd_make_float3( 0.0f, 0.25f, 0.0f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f,
						  kBladeBody, kIpcVertKinematic | kIpcVertThinShell );
	const uint32_t bLeft0 =
		solver.addVertex( simd_make_float3( -0.35f, -0.25f, -0.06f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f,
						  kBladeBody, kIpcVertKinematic | kIpcVertThinShell );
	const uint32_t bLeft1 =
		solver.addVertex( simd_make_float3( -0.35f, 0.25f, -0.06f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f,
						  kBladeBody, kIpcVertKinematic | kIpcVertThinShell );
	const uint32_t bRight0 =
		solver.addVertex( simd_make_float3( 0.35f, -0.25f, -0.06f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f,
						  kBladeBody, kIpcVertKinematic | kIpcVertThinShell );
	const uint32_t bRight1 =
		solver.addVertex( simd_make_float3( 0.35f, 0.25f, -0.06f ), simd_make_float3( 0.0f, 0.0f, 0.0f ), 0.0f,
						  kBladeBody, kIpcVertKinematic | kIpcVertThinShell );

	CHECK( solver.addTriangle( bLeft0, bApex0, bApex1, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addTriangle( bLeft0, bApex1, bLeft1, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addTriangle( bApex0, bRight0, bRight1, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addTriangle( bApex0, bRight1, bApex1, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addEdge( bApex0, bApex1, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addEdge( bLeft0, bApex0, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addEdge( bApex0, bRight0, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addEdge( bLeft1, bApex1, kBladeBody ) != kIpcInvalidIndex );
	CHECK( solver.addEdge( bApex1, bRight1, kBladeBody ) != kIpcInvalidIndex );

	// 3 stacked cloth layers hurtling downward at -20 m/s!
	const float zLayerInit[3] = { 0.008f, 0.014f, 0.020f };
	const uint32_t layerStartIdx[3] = {
		static_cast<uint32_t>( solver.vertices().size() ),
		static_cast<uint32_t>( solver.vertices().size() ) + 9u,
		static_cast<uint32_t>( solver.vertices().size() ) + 18u,
	};
	for ( uint32_t layer = 0u; layer < 3u; ++layer ) {
		appendClothSheet( solver, 3u, 3u, 0.24f, 0.24f, zLayerInit[layer],
						  simd_make_float3( 0.0f, 0.0f, -20.0f ), 0.18f, 1u + layer, 240.0f );
	}

	// Naive penalty step comparison: single frame moves -0.333 m -> completely tunnels below z = 0!
	const float naiveNextZ = zLayerInit[0] + ( -20.0f ) * ( 1.0f / 60.0f );
	CHECK( naiveNextZ < -0.30f );

	float globalMinClearance = std::numeric_limits<float>::infinity();
	float minCcdToiSeen = 1.0f;
	uint32_t totalInterpenetrations = 0u;

	for ( int frame = 0; frame < 15; ++frame ) {
		const IpcStepTelemetry tel = solver.step( 1.0f / 60.0f );
		globalMinClearance = std::min( globalMinClearance, tel.minObservedDistanceM );
		minCcdToiSeen = std::min( minCcdToiSeen, tel.minCcdToi );
		totalInterpenetrations += tel.interpenetrationCount;

		CHECK( tel.interpenetrationCount == 0u );
		CHECK( tel.minObservedDistanceM > 0.0f );

		// Confirm strict non-crossing vertical layer ordering above the thin blade apex!
		const auto verts = solver.vertices();
		for ( uint32_t k = 0u; k < 9u; ++k ) {
			const auto& v0 = verts[layerStartIdx[0] + k];
			const auto& v1 = verts[layerStartIdx[1] + k];
			const auto& v2 = verts[layerStartIdx[2] + k];
			const float bladeSurfaceZ = -0.06f * ( std::fabs( v0.posX ) / 0.35f );
			CHECK( v0.posZ > bladeSurfaceZ );
			CHECK( v1.posZ > v0.posZ );
			CHECK( v2.posZ > v1.posZ );
		}
	}

	CHECK( totalInterpenetrations == 0u );
	CHECK( globalMinClearance > 1.0e-5f );
	CHECK( minCcdToiSeen < 0.5f ); // Proves Tight-Inclusion CCD actively intercepted high-speed impact!

	std::printf( "[PASS] Suite 2: Tight-Inclusion CCD + 3-Layer High-Speed Cloth (-20 m/s) vs Thin Blade "
				 "(minClearance=%.4e m > 0, minToi=%.4f, interpenetrations=0 vs naive tunnel z=%.3f m)\n",
				 static_cast<double>( globalMinClearance ), static_cast<double>( minCcdToiSeen ),
				 static_cast<double>( naiveNextZ ) );
}

// ============================================================================
// Suite 3: Smooth Lagged IPC Coulomb Friction Mollifier Stick-to-Slip
// ============================================================================

void runSuite3FrictionMollifier() {
	const float epsV = 0.02f;

	// Exact C^0, C^1, C^2 continuity at u = epsV and non-singular f1/u at u = 0.
	CHECK_NEAR( ipcFrictionMollifierF0( 0.0f, epsV ), epsV / 3.0f, 1.0e-7 );
	CHECK_NEAR( ipcFrictionMollifierF0( epsV, epsV ), epsV, 1.0e-7 );
	CHECK_NEAR( ipcFrictionMollifierF1( 0.0f, epsV ), 0.0f, 1.0e-7 );
	CHECK_NEAR( ipcFrictionMollifierF1( epsV, epsV ), 1.0f, 1.0e-7 );
	CHECK_NEAR( ipcFrictionMollifierF1OverU( 0.0f, epsV ), 2.0f / epsV, 1.0e-5 );
	CHECK_NEAR( ipcFrictionMollifierF1OverU( epsV, epsV ), 1.0f / epsV, 1.0e-5 );
	CHECK_NEAR( ipcFrictionMollifierF2( epsV, epsV ), 0.0f, 1.0e-7 );

	// Central finite-difference check across stick (< epsV) and slip (> epsV) regimes.
	for ( int i = 1; i <= 24; ++i ) {
		const float u = static_cast<float>( i ) * ( 0.125f * epsV );
		const float h = 1.0e-4f * epsV;
		const double f1 = static_cast<double>( ipcFrictionMollifierF1( u, epsV ) );
		const double fd1 = ( static_cast<double>( ipcFrictionMollifierF0( u + h, epsV ) ) -
							 static_cast<double>( ipcFrictionMollifierF0( std::max( 0.0f, u - h ), epsV ) ) ) /
						   ( 2.0 * static_cast<double>( h ) );
		CHECK_NEAR( f1, fd1, 1.0e-3 );
		CHECK_NEAR( ipcFrictionMollifierF1OverU( u, epsV ) * u, f1, 1.0e-5 );
		if ( u > epsV * 1.05f ) {
			CHECK_NEAR( f1, 1.0, 1.0e-6 );
			CHECK_NEAR( ipcFrictionMollifierF2( u, epsV ), 0.0, 1.0e-6 );
		}
	}

	// Stick-to-slip contact force progression using ipcEvaluatePairForceAndHessDiag.
	IpcUniformsGpu u{};
	u.dHatM = 0.01f;
	u.barrierStiffness = 1000.0f;
	u.frictionCoeff = 0.5f;
	u.frictionEpsVMps = epsV;
	u.dtS = 1.0f / 60.0f;
	u.spdFloor = 1.0e-6f;
	u.minDistanceFloorM = 1.0e-7f;
	u.flags = kIpcFlagEnableFriction;

	IpcContactPairGpu pair{};
	pair.kind = kIpcPairPointTriangle;
	pair.laggedNormalForceN = 100.0f;
	pair.frictionCoeff = 0.5f; // Expected Coulomb plateau = mu * lambdaN = 50 N!

	const simd_float3 p0 = simd_make_float3( 0.25f, 0.25f, 0.002f );
	const simd_float3 t0 = simd_make_float3( 0.0f, 0.0f, 0.0f );
	const simd_float3 t1 = simd_make_float3( 1.0f, 0.0f, 0.0f );
	const simd_float3 t2 = simd_make_float3( 0.0f, 1.0f, 0.0f );
	const simd_float3 vZero = simd_make_float3( 0.0f, 0.0f, 0.0f );

	float prevFricMag = -1.0f;
	for ( int k = 0; k <= 10; ++k ) {
		const float slipV = static_cast<float>( k ) * 0.005f; // 0.000 -> 0.050 m/s across epsV = 0.02
		simd_float3 forces[4];
		simd_float3 hessDiag[4];
		IpcPairEvalOutputGpu diag{};
		ipcEvaluatePairForceAndHessDiag( pair, p0, t0, t1, t2, simd_make_float3( slipV, 0.0f, 0.0f ), vZero,
										 vZero, vZero, u, forces, hessDiag, diag );
		CHECK( diag.frictionForceMagN >= prevFricMag - 1.0e-5f ); // Monotone non-decreasing!
		if ( slipV > 0.0f ) {
			CHECK( forces[0].x < 0.0f ); // Strictly opposes tangential motion!
		}
		if ( slipV >= epsV ) {
			CHECK_NEAR( diag.frictionForceMagN, 50.0f, 1.0e-3 ); // Exact Coulomb sliding plateau!
		}
		prevFricMag = diag.frictionForceMagN;
	}

	// Dynamic jitter-free stick relaxation test: sliding vertex settles monotonically without sign flip.
	float vx = 0.015f; // Inside stick-slip transition zone (< epsV)
	const float dt = 1.0f / 240.0f;
	const float mass = 2.0f;
	bool everFlippedSign = false;
	for ( int step = 0; step < 60; ++step ) {
		const float f1OverU = ipcFrictionMollifierF1OverU( std::fabs( vx ), epsV );
		const float kImplicit = 0.5f * 100.0f * f1OverU;
		// Implicit backward-Euler update (using exact SPD friction Hessian) -> guaranteed sign-preserving!
		vx = vx / ( 1.0f + ( dt / mass ) * kImplicit );
		if ( vx < -1.0e-7f ) {
			everFlippedSign = true;
		}
	}
	CHECK( !everFlippedSign );
	CHECK( vx < 1.0e-5f );

	std::printf( "[PASS] Suite 3: Smooth Lagged IPC Coulomb Friction Mollifier (C^1/C^2 stick-to-slip, "
				 "exact 50 N Coulomb plateau, 0 jitter sign-flips)\n" );
}

// ============================================================================
// Suite 4: Monolithic Schur-Complement Coupler — 200:1 Mass-Ratio Conservation
//          Across Rigid <-> CosseratRope <-> Cloth <-> ApicFlip + All 7 Domains
// ============================================================================

void runSuite4SchurCouplerMomentumConservation( const UnifiedMultiphysicsCouplerAndTribologyConfig& cfg ) {
	UnifiedMultiphysicsCouplerAndTribology coupler( cfg );

	// 4a. 200:1 mass-ratio 4-domain chain with nonzero 3D velocities, spins, and off-center lever arms.
	const uint32_t idRigid = coupler.addBody( CoupledBodyState::makeRigidSphere(
		kCouplingDomainRigid, 200.0f, 0.5f, simd_make_float3( 0.0f, 0.0f, 0.0f ),
		simd_make_float3( 3.2f, -1.4f, 0.6f ), simd_make_float3( 0.4f, -0.8f, 1.2f ) ) );
	const uint32_t idRope = coupler.addBody( CoupledBodyState::makeRigidBox(
		kCouplingDomainCosseratRope, 5.0f, simd_make_float3( 0.2f, 0.04f, 0.04f ),
		simd_make_float3( 0.6f, 0.15f, 0.05f ), simd_make_float3( -2.0f, 2.5f, -0.4f ),
		simd_make_float3( -1.5f, 0.9f, -2.0f ) ) );
	const uint32_t idCloth = coupler.addBody( CoupledBodyState::makePointMass(
		kCouplingDomainCloth, 1.0f, simd_make_float3( 0.95f, 0.25f, 0.05f ),
		simd_make_float3( -4.5f, -3.0f, 1.8f ) ) );
	const uint32_t idFluid = coupler.addBody( CoupledBodyState::makePointMass(
		kCouplingDomainApicFlip, 1.0f, simd_make_float3( 0.95f, 0.25f, 0.05f ),
		simd_make_float3( 5.0f, 4.0f, -2.5f ) ) );

	CHECK( idRigid != kCouplerInvalidBody && idRope != kCouplerInvalidBody && idCloth != kCouplerInvalidBody &&
		   idFluid != kCouplerInvalidBody );

	// Link 0: Rigid <-> CosseratRope at off-center anchor (0.48, 0.08, 0.02)
	{
		CouplingLinkDesc lk{};
		lk.kind = CouplingLinkKind::BilateralPin3Dof;
		lk.bodyA = idRigid;
		lk.bodyB = idRope;
		lk.anchorWorldM = simd_make_float3( 0.48f, 0.08f, 0.02f );
		CHECK( coupler.addLink( lk ) != kCouplerInvalidBody );
	}
	// Link 1: CosseratRope <-> Cloth at cloth vertex (0.95, 0.25, 0.05) (nonzero rope lever arm!)
	{
		CouplingLinkDesc lk{};
		lk.kind = CouplingLinkKind::BilateralPin3Dof;
		lk.bodyA = idRope;
		lk.bodyB = idCloth;
		lk.anchorWorldM = simd_make_float3( 0.95f, 0.25f, 0.05f );
		CHECK( coupler.addLink( lk ) != kCouplerInvalidBody );
	}
	// Link 2: Cloth <-> ApicFlip fluid parcel colocated drag coupling
	{
		CouplingLinkDesc lk{};
		lk.kind = CouplingLinkKind::FluidDrag3Dof;
		lk.bodyA = idCloth;
		lk.bodyB = idFluid;
		lk.anchorWorldM = simd_make_float3( 0.95f, 0.25f, 0.05f );
		CHECK( coupler.addLink( lk ) != kCouplerInvalidBody );
	}

	const CouplerMomentumSnapshot pBefore = coupler.computeTotalMomentum();
	const CouplerStepTelemetry tel = coupler.stepCoupler( 1.0f / 60.0f, true );
	const CouplerMomentumSnapshot pAfter = coupler.computeTotalMomentum();

	CHECK( tel.relativeLinearMomentumError < 1.0e-4 );
	CHECK( tel.relativeAngularMomentumError < 1.0e-4 );
	CHECK( tel.maxBilateralRelVelMps < 1.0e-4 );
	CHECK( tel.deltaKineticEnergyJ <= 1.0e-4 ); // Strict passivity!
	CHECK( pAfter.totalKineticEnergyJ <= pBefore.totalKineticEnergyJ + 1.0e-4 );

	// 4b. Verify remaining 3 domains (Featherstone 6x6 articulated block, Mpm, Blast) + 6-DOF unilateral contact.
	coupler.clearScene();
	CoupledBodyState featherLink = CoupledBodyState::makeRigidBox(
		kCouplingDomainFeatherstone, 40.0f, simd_make_float3( 0.3f, 0.12f, 0.12f ),
		simd_make_float3( 0.0f, 0.0f, 1.0f ), simd_make_float3( 1.5f, 0.5f, -0.8f ),
		simd_make_float3( 0.2f, 1.1f, -0.6f ) );
	// Supply explicit 6x6 SPD articulated spatial inverse inertia block (including linear-angular coupling).
	{
		std::array<double, 36> kInv{};
		kInv.fill( 0.0 );
		const double im = 1.0 / 40.0;
		kInv[0 * 6 + 0] = im;
		kInv[1 * 6 + 1] = im;
		kInv[2 * 6 + 2] = im;
		kInv[3 * 6 + 3] = static_cast<double>( featherLink.invInertiaWorldSym6[0] );
		kInv[4 * 6 + 4] = static_cast<double>( featherLink.invInertiaWorldSym6[3] );
		kInv[5 * 6 + 5] = static_cast<double>( featherLink.invInertiaWorldSym6[5] );
		// Small symmetric off-diagonal articulated coupling block W_vw (strictly SPD).
		kInv[0 * 6 + 4] = 0.002;
		kInv[4 * 6 + 0] = 0.002;
		featherLink.setArticulatedSpatialInvInertia6x6( kInv );
	}
	const uint32_t idFeath = coupler.addBody( featherLink );
	const uint32_t idRigidB = coupler.addBody( CoupledBodyState::makeRigidSphere(
		kCouplingDomainRigid, 12.0f, 0.25f, simd_make_float3( 0.45f, 0.0f, 1.0f ),
		simd_make_float3( -1.0f, -0.4f, 0.5f ), simd_make_float3( -0.8f, 0.3f, 1.5f ) ) );
	const uint32_t idMpm = coupler.addBody( CoupledBodyState::makePointMass(
		kCouplingDomainMpm, 0.5f, simd_make_float3( 0.65f, 0.1f, 1.0f ),
		simd_make_float3( -3.0f, 1.0f, 0.2f ) ) );
	const uint32_t idBlast = coupler.addBody( CoupledBodyState::makePointMass(
		kCouplingDomainBlast, 0.2f, simd_make_float3( 0.65f, 0.1f, 1.0f ),
		simd_make_float3( 18.0f, -6.0f, 4.0f ) ) );

	{
		CouplingLinkDesc weld{};
		weld.kind = CouplingLinkKind::BilateralWeld6Dof;
		weld.bodyA = idFeath;
		weld.bodyB = idRigidB;
		weld.anchorWorldM = simd_make_float3( 0.25f, 0.0f, 1.0f );
		CHECK( coupler.addLink( weld ) != kCouplerInvalidBody );
	}
	{
		CouplingLinkDesc contact6{};
		contact6.kind = CouplingLinkKind::UnilateralContact6Dof;
		contact6.bodyA = idMpm;
		contact6.bodyB = idBlast;
		contact6.anchorWorldM = simd_make_float3( 0.65f, 0.1f, 1.0f );
		contact6.normal = simd_make_float3( 1.0f, 0.0f, 0.0f );
		contact6.frictionCoeff = 0.4f;
		contact6.rollingArmM = 0.005f;
		contact6.spinArmM = 0.004f;
		CHECK( coupler.addLink( contact6 ) != kCouplerInvalidBody );
	}

	const CouplerStepTelemetry tel7 = coupler.stepCoupler( 1.0f / 60.0f, false );
	CHECK( tel7.maxBilateralRelVelMps < 1.0e-4 );
	CHECK( ( tel7.activeDomainMask & ( 1u << kCouplingDomainFeatherstone ) ) != 0u );
	CHECK( ( tel7.activeDomainMask & ( 1u << kCouplingDomainMpm ) ) != 0u );
	CHECK( ( tel7.activeDomainMask & ( 1u << kCouplingDomainBlast ) ) != 0u );

	// 4c. Standalone 6-DOF rigid-rigid unilateral contact with rolling & spin friction conserves P and L < 1e-4!
	coupler.clearScene();
	const uint32_t idBallA = coupler.addBody( CoupledBodyState::makeRigidSphere(
		kCouplingDomainRigid, 100.0f, 0.3f, simd_make_float3( 0.0f, 0.0f, 0.3f ),
		simd_make_float3( 2.0f, 0.0f, -1.5f ), simd_make_float3( 0.0f, 8.0f, 12.0f ) ) );
	const uint32_t idBallB = coupler.addBody( CoupledBodyState::makeRigidSphere(
		kCouplingDomainRigid, 0.5f, 0.2f, simd_make_float3( 0.0f, 0.0f, -0.2f ),
		simd_make_float3( -1.0f, 0.5f, 2.0f ), simd_make_float3( 1.0f, -3.0f, -4.0f ) ) );
	{
		CouplingLinkDesc uContact{};
		uContact.kind = CouplingLinkKind::UnilateralContact6Dof;
		uContact.bodyA = idBallA;
		uContact.bodyB = idBallB;
		uContact.anchorWorldM = simd_make_float3( 0.0f, 0.0f, 0.0f );
		uContact.normal = simd_make_float3( 0.0f, 0.0f, 1.0f );
		uContact.restitution = 0.2f;
		uContact.frictionCoeff = 0.6f;
		uContact.rollingArmM = 0.015f;
		uContact.spinArmM = 0.012f;
		CHECK( coupler.addLink( uContact ) != kCouplerInvalidBody );
	}
	const CouplerStepTelemetry telUni = coupler.stepCoupler( 1.0f / 60.0f, false );
	CHECK( telUni.relativeLinearMomentumError < 1.0e-4 );
	CHECK( telUni.relativeAngularMomentumError < 1.0e-4 );

	std::printf( "[PASS] Suite 4: Schur-Complement Coupler 200:1 Chain (relLinErr=%.2e, relAngErr=%.2e < 1e-4, "
				 "maxRelVel=%.2e m/s, dKE=%.2f J <= 0) + 6-DOF Unilateral & 7 Domains\n",
				 tel.relativeLinearMomentumError, tel.relativeAngularMomentumError, tel.maxBilateralRelVelMps,
				 tel.deltaKineticEnergyJ );
}

// ============================================================================
// Suite 5: 6-DOF Contact Tribology — Stribeck Aquaplaning, Biofilm, Capillary
//          Meniscus Adhesion, Hertz Rolling/Spin, Thermal Heating & FieldBus
// ============================================================================

void runSuite5SixDofTribology( const UnifiedMultiphysicsCouplerAndTribologyConfig& cfg ) {
	UnifiedMultiphysicsCouplerAndTribology sys( cfg );
	const TribologyParamsGpu params = sys.makeTribologyParams( 1.0f / 60.0f, 1u );

	// 5a. Elliptical Hertzian patch + rolling & torsional spin friction torques.
	{
		TribologyContactInputGpu in = makeBaseContactInput();
		in.relAngVelX = 0.0f;
		in.relAngVelY = 4.0f; // Rolling along +X
		in.relAngVelZ = 6.0f; // Spinning about +Z normal
		const TribologyContactOutputGpu out = tribologyEvaluateContact( in, params );

		CHECK( out.semiMajorA > out.semiMinorB && out.semiMinorB > 0.0f );
		CHECK_REL_NEAR( out.contactAreaM2, kTribPi * out.semiMajorA * out.semiMinorB, 1.0e-5 );
		CHECK( out.rollingTorqueMagNm > 0.0f && out.rollingTorqueY < 0.0f );
		CHECK( out.spinTorqueMagNm > 0.0f && out.spinTorqueZ < 0.0f );

		// Exact circular Hertz spin moment check: M_spin = (3*pi/16) * mu * Fn * a0 for large |wN|.
		TribologyContactInputGpu circ = in;
		circ.radius1M = 0.05f;
		circ.radius2M = 0.05f;
		circ.relAngVelZ = 50.0f;
		const TribologyContactOutputGpu circOut = tribologyEvaluateContact( circ, params );
		CHECK_REL_NEAR( circOut.semiMajorA, circOut.semiMinorB, 1.0e-5 );
		const float expectedSpin = ( 3.0f * kTribPi / 16.0f ) * circOut.effectiveMu * circ.normalForceN *
								   circOut.semiMajorA;
		CHECK_REL_NEAR( circOut.spinTorqueMagNm, expectedSpin, 1.0e-3 );
	}

	// 5b. Stribeck Aquaplaning Curve (Dry vs Standing Puddle vs Fast Deep Wet vs Biofilm).
	TribologyContactInputGpu dryFast = makeBaseContactInput();
	dryFast.relVelX = 12.0f;
	dryFast.filmDepthM = 0.0f;
	dryFast.biofilm01 = 0.0f;
	const TribologyContactOutputGpu outDryFast = tribologyEvaluateContact( dryFast, params );

	TribologyContactInputGpu puddleRest = makeBaseContactInput();
	puddleRest.relVelX = 0.0f;
	puddleRest.filmDepthM = 0.004f; // 4 mm puddle at v = 0 -> MUST stay Boundary (no zero-speed aquaplaning!)
	const TribologyContactOutputGpu outPuddleRest = tribologyEvaluateContact( puddleRest, params );

	TribologyContactInputGpu wetFast = dryFast;
	wetFast.normalForceN = 25.0f; // Moderate pressure -> classic hydroplaning onset at 12 m/s!
	wetFast.explicitSemiMajorA = 0.015f;
	wetFast.explicitSemiMinorB = 0.015f;
	wetFast.filmDepthM = 0.004f; // 4 mm standing water
	const TribologyContactOutputGpu outWetFast = tribologyEvaluateContact( wetFast, params );

	TribologyContactInputGpu biofilmWet = makeBaseContactInput();
	biofilmWet.relVelX = 2.0f;
	biofilmWet.filmDepthM = 0.001f;
	biofilmWet.biofilm01 = 0.85f;
	const TribologyContactOutputGpu outBiofilm = tribologyEvaluateContact( biofilmWet, params );

	TribologyContactInputGpu cleanWetSlow = biofilmWet;
	cleanWetSlow.biofilm01 = 0.0f;
	const TribologyContactOutputGpu outCleanWetSlow = tribologyEvaluateContact( cleanWetSlow, params );

	CHECK( outDryFast.regime == kTribRegimeBoundary );
	CHECK( outPuddleRest.regime == kTribRegimeBoundary );
	CHECK( outWetFast.regime == kTribRegimeHydrodynamicAquaplaning );
	CHECK( outWetFast.effectiveMu < 0.30f * outDryFast.effectiveMu ); // Dramatic aquaplaning friction drop!
	CHECK( outWetFast.solidLoadFrac < 0.15f );
	CHECK( outBiofilm.effectiveMu < 0.55f * outCleanWetSlow.effectiveMu ); // Algae biofilm slipperiness!

	// 5c. Young-Laplace Capillary Meniscus Adhesion / Suction.
	TribologyContactInputGpu capDry = makeBaseContactInput();
	capDry.filmDepthM = 0.0f;
	const TribologyContactOutputGpu outCapDry = tribologyEvaluateContact( capDry, params );
	CHECK_NEAR( outCapDry.capillaryAdhesionN, 0.0f, 1.0e-7 );

	TribologyContactInputGpu capHydrophobic = capDry;
	capHydrophobic.filmDepthM = 0.0002f;
	capHydrophobic.contactAngleRad = 2.1f; // ~120 deg hydrophobic -> cos(theta) < 0 -> 0 capillary suction
	const TribologyContactOutputGpu outCapPhobic = tribologyEvaluateContact( capHydrophobic, params );
	CHECK_NEAR( outCapPhobic.capillaryAdhesionN, 0.0f, 1.0e-7 );

	TribologyContactInputGpu capDamp = capDry;
	capDamp.filmDepthM = 0.0002f; // 0.2 mm hydrophilic water meniscus
	const TribologyContactOutputGpu outCapDamp = tribologyEvaluateContact( capDamp, params );
	CHECK( outCapDamp.capillaryAdhesionN > 0.01f );

	TribologyContactInputGpu capMud = capDamp;
	capMud.stiction01 = 0.9f;
	const TribologyContactOutputGpu outCapMud = tribologyEvaluateContact( capMud, params );
	CHECK( outCapMud.capillaryAdhesionN > outCapDamp.capillaryAdhesionN * 2.0f );

	// 5d. Live Frictional Heating P = mu * Fn * |v_slip|, Flash Temp, Sparks & Squeal.
	TribologyContactInputGpu steelGrind = makeBaseContactInput();
	steelGrind.normalForceN = 1200.0f;
	steelGrind.relVelX = 14.0f;
	steelGrind.effectiveModulusPa = 1.0e11f;
	steelGrind.sparkSusceptibility01 = 0.95f;
	steelGrind.thermalEffusivitySum = 14000.0f;
	const TribologyContactOutputGpu outGrindDry = tribologyEvaluateContact( steelGrind, params );

	const float expectedPowerW = outGrindDry.effectiveMu * steelGrind.normalForceN * 14.0f;
	CHECK_REL_NEAR( outGrindDry.frictionalPowerW, expectedPowerW, 1.0e-5 );
	CHECK( outGrindDry.flashTempRiseK > 100.0f );
	CHECK( outGrindDry.interfaceTempK > steelGrind.ambientTempK );
	CHECK( outGrindDry.sparkProb01 > 0.5f );

	// Wet quenching suppresses flash heating and sparks!
	TribologyContactInputGpu steelGrindWet = steelGrind;
	steelGrindWet.filmDepthM = 0.002f;
	const TribologyContactOutputGpu outGrindWet = tribologyEvaluateContact( steelGrindWet, params );
	CHECK( outGrindWet.flashTempRiseK < outGrindDry.flashTempRiseK );
	CHECK( outGrindWet.sparkProb01 < outGrindDry.sparkProb01 * 0.25f );

	// Negative Stribeck slope stick-slip squeal peak in intermediate slip velocity range.
	TribologyContactInputGpu squealIn = makeBaseContactInput();
	squealIn.relVelX = cfg.stribeckVelScaleMps * 0.707f; // Theoretical peak of -d(mu)/dv!
	squealIn.normalForceN = 200.0f;
	const TribologyContactOutputGpu outSqueal = tribologyEvaluateContact( squealIn, params );
	CHECK( outSqueal.squealAmp01 > 0.1f );
	CHECK( outSqueal.squealFreqHz > squealIn.baseModalFreqHz ); // Hertz (Fn/Fref)^(1/6) shift!

	// 5e. PhysicalFieldBus live liquid + thermal synergy verification.
	{
		engine::core::fields::PhysicalFieldBus bus;
		engine::core::fields::PhysicalFieldBusConfig busCfg{};
		bus.initialize( busCfg );

		auto mudProducer = []( void*, simd_float3, engine::core::fields::SurfaceLiquidSample& s ) noexcept -> bool {
			s = engine::core::fields::SurfaceLiquidSample{};
			s.filmThicknessMm = 0.45f;
			s.primarySpeciesId = engine::core::fields::kLiquidSpeciesMudSlurry;
			s.surfaceFlags = engine::core::fields::kSurfFlagSlurryMud;
			return true;
		};
		auto thermalProducer = []( void*, simd_float3, engine::core::fields::ThermalSample& t ) noexcept -> bool {
			t = engine::core::fields::ThermalSample{};
			t.temperatureK = 285.15f;
			return true;
		};
		(void)bus.surfaceLiquid().registerProducer( mudProducer, nullptr );
		(void)bus.thermalPhase().registerProducer( thermalProducer, nullptr );

		TribologyContactInputGpu fbIn = makeBaseContactInput();
		UnifiedMultiphysicsCouplerAndTribology::populateContactFromFieldBus(
			bus, simd_make_float3( 1.0f, 2.0f, 0.0f ), fbIn );
		CHECK_NEAR( fbIn.filmDepthM, 0.00045f, 1.0e-7 );
		CHECK( fbIn.stiction01 >= 0.80f );
		CHECK_NEAR( fbIn.ambientTempK, 285.15f, 1.0e-4 );
		const TribologyContactOutputGpu fbOut = tribologyEvaluateContact( fbIn, params );
		CHECK( fbOut.capillaryAdhesionN > 0.05f );
	}

	std::printf( "[PASS] Suite 5: 6-DOF Tribology (dryMu=%.3f -> aquaMu=%.3f, biofilmMu=%.3f, capMud=%.3f N, "
				 "grindP=%.1f W, dT=%.1f K, spark=%.2f, squeal=%.0f Hz/%.2f)\n",
				 static_cast<double>( outDryFast.effectiveMu ), static_cast<double>( outWetFast.effectiveMu ),
				 static_cast<double>( outBiofilm.effectiveMu ), static_cast<double>( outCapMud.capillaryAdhesionN ),
				 static_cast<double>( outGrindDry.frictionalPowerW ), static_cast<double>( outGrindDry.flashTempRiseK ),
				 static_cast<double>( outGrindDry.sparkProb01 ), static_cast<double>( outSqueal.squealFreqHz ),
				 static_cast<double>( outSqueal.squealAmp01 ) );
}

// ============================================================================
// Suite 6: Live M5 Max Metal 3.1 100%-Element CPU <-> GPU Parity (< 1e-4) on
//          BOTH IPC Barrier & 6-DOF Tribology/Schur + 0 Steady-State Allocs
// ============================================================================

void runSuite6GpuParityAndZeroAllocs( id<MTLDevice> dev, id<MTLCommandQueue> queue, const Suite0Result& s0 ) {
	CHECK( s0.ipcLib != nil && s0.tribLib != nil );
	if ( s0.ipcLib == nil || s0.tribLib == nil ) {
		return;
	}

	// ------------------------------------------------------------------------
	// 6a. IPC Barrier Spatial-Hash PT/EE Collection + Force/Hessian GPU Parity
	// ------------------------------------------------------------------------
	IpcBarrierContactSolverConfig ipcCfg = s0.ipcCfg;
	ipcCfg.dHatM = 0.018f;
	ipcCfg.barrierStiffness = 250.0f; // Keeps forces/Hessians well-scaled for strict < 1e-4 abs + rel parity!
	ipcCfg.spatialHashCellSizeM = 0.05f;
	ipcCfg.bucketCapacity = 128u;
	ipcCfg.maxVertices = 512u;
	ipcCfg.maxTriangles = 1024u;
	ipcCfg.maxEdges = 1536u;
	ipcCfg.maxContactPairs = 8192u;

	IpcBarrierContactSolver ipcCpu( ipcCfg );

	// Subdivided 3x3 kinematic ground shell + 3 close 4x4 cloth layers (0 span clip, 0 bucket overflow!).
	const uint32_t gBody = 50u;
	{
		constexpr uint32_t gNx = 3u, gNy = 3u;
		const float gw = 0.36f, gh = 0.36f;
		const uint32_t gBase = static_cast<uint32_t>( ipcCpu.vertices().size() );
		for ( uint32_t j = 0u; j < gNy; ++j ) {
			for ( uint32_t i = 0u; i < gNx; ++i ) {
				const float x = -0.5f * gw + static_cast<float>( i ) * ( gw / static_cast<float>( gNx - 1u ) );
				const float y = -0.5f * gh + static_cast<float>( j ) * ( gh / static_cast<float>( gNy - 1u ) );
				CHECK( ipcCpu.addVertex( simd_make_float3( x, y, 0.0f ), simd_make_float3( 0, 0, 0 ), 0.0f,
										 gBody, kIpcVertKinematic ) != kIpcInvalidIndex );
			}
		}
		auto gIdx = [&]( uint32_t i, uint32_t j ) -> uint32_t { return gBase + j * gNx + i; };
		for ( uint32_t j = 0u; j < gNy - 1u; ++j ) {
			for ( uint32_t i = 0u; i < gNx - 1u; ++i ) {
				CHECK( ipcCpu.addTriangle( gIdx( i, j ), gIdx( i + 1u, j ), gIdx( i + 1u, j + 1u ), gBody ) !=
					   kIpcInvalidIndex );
				CHECK( ipcCpu.addTriangle( gIdx( i, j ), gIdx( i + 1u, j + 1u ), gIdx( i, j + 1u ), gBody ) !=
					   kIpcInvalidIndex );
				CHECK( ipcCpu.addEdge( gIdx( i, j ), gIdx( i + 1u, j + 1u ), gBody ) != kIpcInvalidIndex );
			}
		}
		for ( uint32_t j = 0u; j < gNy; ++j ) {
			for ( uint32_t i = 0u; i < gNx - 1u; ++i ) {
				CHECK( ipcCpu.addEdge( gIdx( i, j ), gIdx( i + 1u, j ), gBody ) != kIpcInvalidIndex );
			}
		}
		for ( uint32_t j = 0u; j < gNy - 1u; ++j ) {
			for ( uint32_t i = 0u; i < gNx; ++i ) {
				CHECK( ipcCpu.addEdge( gIdx( i, j ), gIdx( i, j + 1u ), gBody ) != kIpcInvalidIndex );
			}
		}
	}

	appendClothSheet( ipcCpu, 4u, 4u, 0.28f, 0.28f, 0.008f, simd_make_float3( 0.35f, -0.20f, -0.5f ), 0.5f, 1u,
					  200.0f );
	appendClothSheet( ipcCpu, 4u, 4u, 0.28f, 0.28f, 0.016f, simd_make_float3( -0.15f, 0.45f, -0.3f ), 0.5f, 2u,
					  200.0f );
	appendClothSheet( ipcCpu, 4u, 4u, 0.28f, 0.28f, 0.025f, simd_make_float3( 0.08f, 0.06f, -0.2f ), 0.5f, 3u,
					  200.0f );

	const float dt = 1.0f / 60.0f;
	ipcCpu.collectAndEvaluateContactsCpu( dt );
	const IpcPairCountersGpu cpuCnt = ipcCpu.pairCounters();
	CHECK( cpuCnt.ptPairCount > 0u );
	CHECK( cpuCnt.eePairCount > 0u );
	CHECK( cpuCnt.overflowCount == 0u );

	IpcBarrierGpuDispatcher ipcGpu;
	CHECK( ipcGpu.initialize( dev, queue, s0.ipcLib, ipcCfg ) );
	ipcGpu.uploadGeometry( ipcCpu );
	const IpcUniformsGpu ipcU = ipcCpu.makeUniforms( dt, 0u );
	CHECK( ipcGpu.dispatchCollectAndAccumulate( ipcU ) );

	const IpcPairCountersGpu gpuCnt = ipcGpu.readCounters();
	CHECK( gpuCnt.ptPairCount == cpuCnt.ptPairCount );
	CHECK( gpuCnt.eePairCount == cpuCnt.eePairCount );
	CHECK( gpuCnt.totalPairCount == cpuCnt.totalPairCount );
	CHECK( gpuCnt.overflowCount == 0u );

	std::vector<IpcVertexForceHessGpu> gpuAccum( ipcCpu.vertices().size() );
	ipcGpu.readVertexAccumulators( gpuAccum );
	const auto cpuAccum = ipcCpu.vertexAccumulators();

	double maxIpcRelErr = 0.0;
	for ( size_t i = 0u; i < cpuAccum.size(); ++i ) {
		const auto& a = cpuAccum[i];
		const auto& b = gpuAccum[i];
		CHECK( a.contactCount == b.contactCount );
		const float ca[7] = { a.forceX, a.forceY, a.forceZ, a.energyContribJ, a.hessDiagX, a.hessDiagY, a.hessDiagZ };
		const float cb[7] = { b.forceX, b.forceY, b.forceZ, b.energyContribJ, b.hessDiagX, b.hessDiagY, b.hessDiagZ };
		for ( int k = 0; k < 7; ++k ) {
			CHECK( std::isfinite( ca[k] ) && std::isfinite( cb[k] ) );
			const double err = std::fabs( static_cast<double>( ca[k] ) - static_cast<double>( cb[k] ) ) /
							   std::max( 1.0, std::fabs( static_cast<double>( ca[k] ) ) );
			maxIpcRelErr = std::max( maxIpcRelErr, err );
			CHECK( err < 1.0e-4 );
		}
	}

	// ------------------------------------------------------------------------
	// 6b. 6-DOF Tribology & Schur 3x3 Batch Metal 3.1 100%-Element Parity
	// ------------------------------------------------------------------------
	constexpr uint32_t kBatchCount = 1024u;
	UnifiedMultiphysicsCouplerAndTribologyConfig tribCfg = s0.tribCfg;
	tribCfg.maxBatchContacts = kBatchCount;
	tribCfg.maxCouplingLinks = kBatchCount;

	UnifiedMultiphysicsCouplerAndTribology tribCpu( tribCfg );
	UnifiedTribologyGpuDispatcher tribGpu;
	CHECK( tribGpu.initialize( dev, queue, s0.tribLib, tribCfg ) );

	std::vector<TribologyContactInputGpu> tribInputs( kBatchCount );
	std::vector<TribologyContactOutputGpu> tribCpuOut( kBatchCount );
	std::vector<TribologyContactOutputGpu> tribGpuOut( kBatchCount );

	for ( uint32_t i = 0u; i < kBatchCount; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kBatchCount - 1u );
		TribologyContactInputGpu in = makeBaseContactInput();
		const float ang = t * 6.2831853f;
		const simd_float3 n = simd_normalize( simd_make_float3( 0.25f * std::cos( ang ), 0.25f * std::sin( ang ), 1.0f ) );
		in.normalX = n.x;
		in.normalY = n.y;
		in.normalZ = n.z;
		in.normalForceN = 10.0f + 1500.0f * t;
		in.relVelX = 0.05f + 16.0f * std::fabs( std::sin( ang * 3.0f ) );
		in.relVelY = -3.0f + 6.0f * t;
		in.relVelZ = 0.2f * std::cos( ang );
		in.relAngVelX = -5.0f + 10.0f * t;
		in.relAngVelY = 4.0f * std::cos( ang * 2.0f );
		in.relAngVelZ = -12.0f + 24.0f * t;
		in.radius1M = 0.02f + 0.12f * t;
		in.radius2M = 0.015f + 0.05f * ( 1.0f - t );
		in.filmDepthM = ( i % 4u == 0u ) ? 0.0f : ( 0.0001f + 0.005f * t );
		in.liquidViscosityPaS = ( i % 3u == 0u ) ? 0.001002f : ( 0.01f + 0.25f * t );
		in.biofilm01 = ( i % 5u == 0u ) ? ( 0.2f + 0.75f * t ) : 0.0f;
		in.stiction01 = ( i % 3u == 1u ) ? ( 0.1f + 0.85f * t ) : 0.0f;
		in.contactAngleRad = ( i % 7u == 0u ) ? 2.0f : ( 0.2f + 1.0f * t );
		in.sparkSusceptibility01 = ( i % 2u == 0u ) ? 0.9f : 0.1f;
		in.prevTempK = 293.15f + 40.0f * t;
		tribInputs[i] = in;
	}

	tribCpu.evaluateTribologyBatchCpu( tribInputs, dt, tribCpuOut );
	const TribologyParamsGpu tribParams = tribCpu.makeTribologyParams( dt, kBatchCount );
	tribGpu.uploadTribologyInputs( tribInputs );
	CHECK( tribGpu.dispatchTribology( tribParams ) );
	tribGpu.downloadTribologyOutputs( tribGpuOut );

	double maxTribRelErr = 0.0;
	double maxTribMuAbsErr = 0.0;
	for ( uint32_t i = 0u; i < kBatchCount; ++i ) {
		const auto& a = tribCpuOut[i];
		const auto& b = tribGpuOut[i];
		CHECK( a.regime == b.regime );
		maxTribMuAbsErr =
			std::max( maxTribMuAbsErr, std::fabs( static_cast<double>( a.effectiveMu ) -
												  static_cast<double>( b.effectiveMu ) ) );

		const float fa[27] = {
			a.semiMajorA,         a.semiMinorB,        a.contactAreaM2,      a.meanPressurePa,
			a.effectiveMu,        a.tallianLambda,     a.solidLoadFrac,      a.capillaryAdhesionN,
			a.tangentialForceX,   a.tangentialForceY,  a.tangentialForceZ,   a.tangentialForceMagN,
			a.rollingTorqueX,     a.rollingTorqueY,    a.rollingTorqueZ,     a.rollingTorqueMagNm,
			a.spinTorqueX,        a.spinTorqueY,       a.spinTorqueZ,        a.spinTorqueMagNm,
			a.frictionalPowerW,   a.rotationalPowerW,  a.flashTempRiseK,     a.interfaceTempK,
			a.sparkProb01,        a.squealFreqHz,      a.squealAmp01,
		};
		const float fb[27] = {
			b.semiMajorA,         b.semiMinorB,        b.contactAreaM2,      b.meanPressurePa,
			b.effectiveMu,        b.tallianLambda,     b.solidLoadFrac,      b.capillaryAdhesionN,
			b.tangentialForceX,   b.tangentialForceY,  b.tangentialForceZ,   b.tangentialForceMagN,
			b.rollingTorqueX,     b.rollingTorqueY,    b.rollingTorqueZ,     b.rollingTorqueMagNm,
			b.spinTorqueX,        b.spinTorqueY,       b.spinTorqueZ,        b.spinTorqueMagNm,
			b.frictionalPowerW,   b.rotationalPowerW,  b.flashTempRiseK,     b.interfaceTempK,
			b.sparkProb01,        b.squealFreqHz,      b.squealAmp01,
		};
		for ( int k = 0; k < 27; ++k ) {
			CHECK( std::isfinite( fa[k] ) && std::isfinite( fb[k] ) );
			const double err = std::fabs( static_cast<double>( fa[k] ) - static_cast<double>( fb[k] ) ) /
							   std::max( 1.0, std::fabs( static_cast<double>( fa[k] ) ) );
			maxTribRelErr = std::max( maxTribRelErr, err );
			CHECK( err < 1.0e-4 );
		}
	}
	CHECK( maxTribMuAbsErr < 1.0e-4 );

	// Also verify GPU Schur 3x3 compliance & impulse batch parity across 1024 pairs!
	std::vector<SchurPairInputGpu> schurIn( kBatchCount );
	std::vector<SchurPairOutputGpu> schurCpuOut( kBatchCount );
	std::vector<SchurPairOutputGpu> schurGpuOut( kBatchCount );
	for ( uint32_t i = 0u; i < kBatchCount; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kBatchCount - 1u );
		SchurPairInputGpu s{};
		s.invMassA = 0.005f + 0.1f * t; // Up to 200:1 mass ratio!
		s.invMassB = 1.0f;
		s.complianceAlpha = 1.0e-5f * t;
		s.enforcePassivity = 1.0f;
		s.rAX = 0.3f * std::cos( t * 6.0f );
		s.rAY = 0.2f * std::sin( t * 6.0f );
		s.rAZ = 0.1f;
		s.rBX = -0.15f * std::sin( t * 4.0f );
		s.rBY = 0.25f * std::cos( t * 4.0f );
		s.rBZ = -0.05f;
		s.invIA0 = 0.05f;
		s.invIA3 = 0.08f;
		s.invIA5 = 0.06f;
		s.invIB0 = 2.0f;
		s.invIB3 = 2.5f;
		s.invIB5 = 1.8f;
		s.relVelX = -4.0f + 8.0f * t;
		s.relVelY = 3.0f * std::cos( t * 5.0f );
		s.relVelZ = -2.0f * std::sin( t * 3.0f );
		schurIn[i] = s;
	}
	tribCpu.evaluateSchurPairsBatchCpu( schurIn, schurCpuOut );
	tribGpu.uploadSchurInputs( schurIn );
	CHECK( tribGpu.dispatchSchurPairs( kBatchCount ) );
	tribGpu.downloadSchurOutputs( schurGpuOut );

	double maxSchurRelErr = 0.0;
	for ( uint32_t i = 0u; i < kBatchCount; ++i ) {
		const auto& a = schurCpuOut[i];
		const auto& b = schurGpuOut[i];
		const float fa[12] = { a.w00, a.w01, a.w02, a.w11, a.w12, a.w22,
							   a.passivityScale, a.deltaKineticEnergyJ, a.impulseX, a.impulseY, a.impulseZ,
							   a.residualNorm };
		const float fb[12] = { b.w00, b.w01, b.w02, b.w11, b.w12, b.w22,
							   b.passivityScale, b.deltaKineticEnergyJ, b.impulseX, b.impulseY, b.impulseZ,
							   b.residualNorm };
		for ( int k = 0; k < 12; ++k ) {
			CHECK( std::isfinite( fa[k] ) && std::isfinite( fb[k] ) );
			const double err = std::fabs( static_cast<double>( fa[k] ) - static_cast<double>( fb[k] ) ) /
							   std::max( 1.0, std::fabs( static_cast<double>( fa[k] ) ) );
			maxSchurRelErr = std::max( maxSchurRelErr, err );
			CHECK( err < 1.0e-4 );
		}
		CHECK( a.deltaKineticEnergyJ <= 1.0e-4f );
	}

	// ------------------------------------------------------------------------
	// 6c. Zero Steady-State C++ Heap Allocation & Zero GPU VRAM Growth Proof
	// ------------------------------------------------------------------------
	const uint32_t bA = tribCpu.addBody( CoupledBodyState::makeRigidSphere(
		kCouplingDomainRigid, 100.0f, 0.4f, simd_make_float3( 0.0f, 0.0f, 0.0f ),
		simd_make_float3( 2.0f, 0.0f, 0.0f ) ) );
	const uint32_t bB = tribCpu.addBody( CoupledBodyState::makePointMass(
		kCouplingDomainCloth, 1.0f, simd_make_float3( 0.4f, 0.0f, 0.0f ),
		simd_make_float3( -1.0f, 0.5f, 0.0f ) ) );
	CouplingLinkDesc steadyLk{};
	steadyLk.kind = CouplingLinkKind::BilateralPin3Dof;
	steadyLk.bodyA = bA;
	steadyLk.bodyB = bB;
	steadyLk.anchorWorldM = simd_make_float3( 0.4f, 0.0f, 0.0f );
	CHECK( tribCpu.addLink( steadyLk ) != kCouplerInvalidBody );

	const size_t ipcVramBefore = ipcGpu.residentGpuBytes();
	const size_t tribVramBefore = tribGpu.residentGpuBytes();
	uint64_t steadyAllocs = 0ull;

	for ( int f = 0; f < 10; ++f ) {
		@autoreleasepool {
			// Reset velocities gently without reallocating so steady-state solver exercises full work each frame.
			tribCpu.bodiesMutable()[bA].linearVelMps = simd_make_float3( 2.0f, 0.0f, 0.0f );
			tribCpu.bodiesMutable()[bB].linearVelMps = simd_make_float3( -1.0f, 0.5f, 0.0f );

			{
				ScopedZeroAllocProbe probe;
				(void)ipcCpu.step( dt );
				ipcCpu.collectAndEvaluateContactsCpu( dt );
				ipcGpu.uploadGeometry( ipcCpu );
				(void)tribCpu.stepCoupler( dt, false );
				tribCpu.evaluateTribologyBatchCpu( tribInputs, dt, tribCpuOut );
				tribCpu.evaluateSchurPairsBatchCpu( schurIn, schurCpuOut );
				tribGpu.uploadTribologyInputs( tribInputs );
				tribGpu.uploadSchurInputs( schurIn );
				steadyAllocs += probe.allocations();
			}
			// GPU command submissions run outside C++ operator new hook (driver internal Metal allocations).
			CHECK( ipcGpu.dispatchCollectAndAccumulate( ipcCpu.makeUniforms( dt, 0u ) ) );
			CHECK( tribGpu.dispatchTribology( tribParams ) );
			CHECK( tribGpu.dispatchSchurPairs( kBatchCount ) );
			{
				ScopedZeroAllocProbe probe;
				ipcGpu.readVertexAccumulators( gpuAccum );
				tribGpu.downloadTribologyOutputs( tribGpuOut );
				tribGpu.downloadSchurOutputs( schurGpuOut );
				steadyAllocs += probe.allocations();
			}
		}
	}

	CHECK( steadyAllocs == 0ull );
	CHECK( ipcGpu.residentGpuBytes() == ipcVramBefore );
	CHECK( tribGpu.residentGpuBytes() == tribVramBefore );

	// Verify GPU disabled release drops resident VRAM to 0 bytes.
	ipcGpu.release();
	tribGpu.release();
	CHECK( ipcGpu.residentGpuBytes() == 0u );
	CHECK( tribGpu.residentGpuBytes() == 0u );

	std::printf( "[PASS] Suite 6: Live Metal 3.1 100%%-Element GPU Parity (IPC maxErr=%.2e [%u PT, %u EE], "
				 "Tribology maxErr=%.2e [muAbs=%.2e], Schur maxErr=%.2e < 1e-4) + 0 Steady-State Allocs\n",
				 maxIpcRelErr, gpuCnt.ptPairCount, gpuCnt.eePairCount, maxTribRelErr, maxTribMuAbsErr,
				 maxSchurRelErr );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
			CHECK( dev != nil );
			if ( dev == nil ) {
				return 1;
			}
			id<MTLCommandQueue> queue = [dev newCommandQueue];
			CHECK( queue != nil );

			const Suite0Result s0 = runSuite0( dev, queue );
			runSuite1IpcBarrierAndDistances();
			runSuite2TightInclusionCcdAndThinSheetStack( s0.ipcCfg );
			runSuite3FrictionMollifier();
			runSuite4SchurCouplerMomentumConservation( s0.tribCfg );
			runSuite5SixDofTribology( s0.tribCfg );
			runSuite6GpuParityAndZeroAllocs( dev, queue, s0 );

			if ( gFailures != 0 ) {
				std::fprintf( stderr, "IpcBarrierAndMultiphysicsTribologyTest FAILED with %d failure(s).\n",
							  gFailures );
				return 1;
			}
			std::printf( "\n[ALL PASS] IpcBarrierAndMultiphysicsTribologyTest passed all 7 suites on %s!\n",
						 dev.name.UTF8String );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "[FAIL] Unhandled exception: %s\n", ex.what() );
			return 1;
		}
	}
}
