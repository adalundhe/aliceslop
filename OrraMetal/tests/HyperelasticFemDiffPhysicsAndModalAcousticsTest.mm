// ============================================================================
// Live Apple Silicon Metal 3.1 Verification Suite for Physics Wave B:
//   1. HyperelasticFemAndDynamicSlicing (Stable Neo-Hookean + HGO Anisotropic
//      Fiber + Multiplicative von Mises / Drucker-Prager Plasticity +
//      Real-Time Swept-Blade Topological Slicing)
//   2. DifferentiablePhysicsEngine (Pre-Allocated Reverse-Mode AdjointTape,
//      Exact VJPs Across 4 Solver Domains, Adam & L-BFGS Inverse Design)
//   3. ModalVibroAcoustics (6 Presets + Generalized FEM Eigenmodes,
//      Node-vs-Antinode Strike Sensitivity, Sympathetic Resonance & Shatter)
//
// Suites:
//   - Suite 0: ABI static_asserts + Strict Engine JSON Configs + Upward
//              Overrides + Negative Controls + Zero-Cost Disabled Paths
//   - Suite 1: Inversion-Safe Stable Neo-Hookean (det(F) = -0.5 Recovery) +
//              HGO Anisotropic Fiber Directionality + Exact dPsi/dF Check
//   - Suite 2: Multiplicative Elastoplasticity (von Mises Permanent Residual
//              Dent + Isochoric J_p == 1 + Drucker-Prager Pressure Sensitivity)
//   - Suite 3: Real-Time Swept-Blade Topological Slicing (Cloth 1->3 Tris &
//              Solid 1->4/6 Positive-Volume Tets, 2 Halves, Volume Conservation)
//   - Suite 4: Differentiable Physics Exact Gradients (< 1e-4 vs Central FD
//              Across All 4 Domains) + Adam Ballistic Intercept (< 1 cm) +
//              L-BFGS Limb Reach + Adam Cloth Inverse Design + 0 Heap Allocs
//   - Suite 5: Modal Vibro-Acoustics (All 6 Presets + FEM Eigenmodes +
//              Node vs Antinode Spectrum + On- vs Off-Resonance Glass Shatter)
//   - Suite 6: Live Metal 3.1 GPU Execution + CPU <-> GPU Parity (< 1e-4) +
//              Zero Steady-State Allocations & Stable VRAM
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/DifferentiablePhysicsEngine.hpp"
#include "Engine/Physics/FrontierNext/HyperelasticFemAndDynamicSlicing.hpp"
#include "Engine/Physics/FrontierNext/ModalVibroAcoustics.hpp"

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
#include <initializer_list>
#include <limits>
#include <new>
#include <simd/simd.h>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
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

namespace {

using namespace engine::core;
using namespace engine::physics::frontier;

int gFailures = 0;

void checkTrue( bool cond, std::string_view expr, int line ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] line %d: assertion failed: %.*s\n", line,
					  static_cast<int>( expr.size() ), expr.data() );
		++gFailures;
	}
}

void checkNearAbs( double actual, double expected, double absTol, std::string_view label, int line ) {
	const bool ok = std::isfinite( actual ) && std::isfinite( expected ) &&
					std::fabs( actual - expected ) <= absTol;
	if ( !ok ) {
		std::fprintf( stderr, "[FAIL] line %d: %.*s: actual=%.9g expected=%.9g |diff|=%.3e > tol=%.3e\n", line,
					  static_cast<int>( label.size() ), label.data(), actual, expected,
					  std::fabs( actual - expected ), absTol );
		++gFailures;
	}
}

void checkGradRelNear( double analytic, double numericFd, double relTol, double absFloor, std::string_view label,
					   int line ) {
	const double scale = std::max( { absFloor, std::fabs( analytic ), std::fabs( numericFd ) } );
	const double err = std::fabs( analytic - numericFd );
	const double rel = err / scale;
	const bool ok = std::isfinite( analytic ) && std::isfinite( numericFd ) && rel <= relTol;
	if ( !ok ) {
		std::fprintf( stderr,
					  "[FAIL] line %d: grad %.*s: analytic=%.9g fd=%.9g relErr=%.3e > tol=%.3e\n",
					  line, static_cast<int>( label.size() ), label.data(), analytic, numericFd, rel, relTol );
		++gFailures;
	}
}

#define TEST_CHECK( expr ) checkTrue( ( expr ), std::string_view( #expr ), __LINE__ )
#define TEST_NEAR( a, b, tol, lbl )                                                                            \
	checkNearAbs( static_cast<double>( a ), static_cast<double>( b ), static_cast<double>( tol ),              \
				  std::string_view( lbl ), __LINE__ )
#define TEST_GRAD( an, fd, rtol, lbl )                                                                         \
	checkGradRelNear( static_cast<double>( an ), static_cast<double>( fd ), static_cast<double>( rtol ),       \
					  1.0e-6, std::string_view( lbl ), __LINE__ )

[[nodiscard]] std::string readFileString( const std::filesystem::path& p ) {
	std::ifstream ifs( p, std::ios::binary );
	if ( !ifs.good() ) {
		return {};
	}
	std::ostringstream oss;
	oss << ifs.rdbuf();
	return oss.str();
}

[[nodiscard]] id<MTLLibrary> compileMetal31Source( id<MTLDevice> dev, const std::string& src,
												   std::string_view tag ) {
	MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [dev newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil ) {
		std::fprintf( stderr, "[FAIL] Metal 3.1 compile failed for %.*s: %s\n", static_cast<int>( tag.size() ),
					  tag.data(), err ? err.localizedDescription.UTF8String : "unknown" );
		++gFailures;
	}
	return lib;
}

// ============================================================================
// Suite 0: ABI static_asserts + Strict Engine JSON Configs + Overrides +
//          Negative Controls + Zero-Cost Disabled Paths
// ============================================================================
struct LoadedWaveBConfigs {
	HyperelasticFemAndDynamicSlicingConfig fem{};
	DifferentiablePhysicsEngineConfig diff{};
	ModalVibroAcousticsConfig modal{};
};

LoadedWaveBConfigs runSuite0ConfigsAndAbi() {
	static_assert( sizeof( FemMaterialGpu ) == 64u );
	static_assert( sizeof( FemNodeGpu ) == 48u );
	static_assert( sizeof( FemTetTopologyGpu ) == 112u );
	static_assert( sizeof( FemTetPlasticStateGpu ) == 48u );
	static_assert( sizeof( FemTetForceOutputGpu ) == 80u );
	static_assert( sizeof( FemNodeIncidentEntryGpu ) == 8u );
	static_assert( sizeof( FemSimParamsGpu ) == 64u );
	static_assert( sizeof( ModalModeGpu ) == 64u );
	static_assert( sizeof( ModalOscillatorStateGpu ) == 16u );
	static_assert( sizeof( ModalBodyDescGpu ) == 48u );
	static_assert( sizeof( ModalBodyStatusGpu ) == 32u );
	static_assert( sizeof( ModalDispatchParamsGpu ) == 32u );

	LoadedWaveBConfigs out{};
	const auto orraRoot = engine::core::detail::discoverConfigRoot( {} );
	const std::string femJson =
		readFileString( orraRoot / "Engine/Config/Physics/FrontierNext/hyperelastic_fem_and_dynamic_slicing_config.json" );
	const std::string diffJson =
		readFileString( orraRoot / "Engine/Config/Physics/FrontierNext/differentiable_physics_engine_config.json" );
	const std::string modalJson =
		readFileString( orraRoot / "Engine/Config/Physics/FrontierNext/modal_vibro_acoustics_config.json" );
	TEST_CHECK( !femJson.empty() );
	TEST_CHECK( !diffJson.empty() );
	TEST_CHECK( !modalJson.empty() );

	ConfigRegistry reg{};
	auto femRes = HyperelasticFemAndDynamicSlicingConfig::loadDefaultConfig( reg );
	auto diffRes = DifferentiablePhysicsEngineConfig::loadDefaultConfig( reg );
	auto modalRes = ModalVibroAcousticsConfig::loadDefaultConfig( reg );
	TEST_CHECK( static_cast<bool>( femRes ) );
	TEST_CHECK( static_cast<bool>( diffRes ) );
	TEST_CHECK( static_cast<bool>( modalRes ) );
	if ( femRes ) {
		out.fem = *femRes.value();
	}
	if ( diffRes ) {
		out.diff = *diffRes.value();
	}
	if ( modalRes ) {
		out.modal = *modalRes.value();
	}

	TEST_CHECK( out.fem.enabled && out.fem.maxNodes == 16384u && out.fem.maxTets == 32768u );
	TEST_CHECK( out.diff.enabled && out.diff.maxTapeSteps == 512u && out.diff.lbfgsHistory == 8u );
	TEST_CHECK( out.modal.enabled && out.modal.maxModesPerBody == 64u && out.modal.blockSamples == 256u );

	// Upward overrides (verifying no hardcoded ceilings block valid overrides).
	reg.setEngineOverrideJson( "Physics/FrontierNext/HyperelasticFemAndDynamicSlicing", R"({
		"max_nodes": 32768,
		"max_tets": 65536
	})" );
	auto femOv = HyperelasticFemAndDynamicSlicingConfig::loadDefaultConfig( reg );
	TEST_CHECK( femOv && femOv.value()->maxNodes == 32768u && femOv.value()->maxTets == 65536u );

	// Negative controls: bad schema version, unknown key, range violation.
	{
		auto nc1 = reg.loadFromMemory<HyperelasticFemAndDynamicSlicingConfig>(
			"fem_nc1", R"({"schema_version": 99})" );
		TEST_CHECK( !nc1 && nc1.error().code == ConfigErrorCode::SchemaVersionMismatch );

		std::string unkDiff = diffJson;
		const size_t pos = unkDiff.rfind( '}' );
		TEST_CHECK( pos != std::string::npos );
		if ( pos != std::string::npos ) {
			unkDiff.insert( pos, ", \"bogus_param\": 1\n" );
		}
		auto nc2 = reg.loadFromMemory<DifferentiablePhysicsEngineConfig>( "diff_nc2", unkDiff );
		TEST_CHECK( !nc2 && nc2.error().code == ConfigErrorCode::UnknownKey );

		std::string badModal = modalJson;
		const std::string_view kNeedle = "\"min_audible_hz\": 20.0";
		const size_t mp = badModal.find( kNeedle );
		TEST_CHECK( mp != std::string::npos );
		if ( mp != std::string::npos ) {
			badModal.replace( mp, kNeedle.size(), "\"min_audible_hz\": 1.0" );
		}
		auto nc3 = reg.loadFromMemory<ModalVibroAcousticsConfig>( "modal_nc3", badModal );
		TEST_CHECK( !nc3 && nc3.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-cost disabled path check.
	{
		HyperelasticFemAndDynamicSlicingConfig femDis = out.fem;
		femDis.enabled = false;
		HyperelasticFemSolver femSolver;
		femSolver.initialize( femDis );
		TEST_CHECK( !femSolver.isEnabled() );

		DifferentiablePhysicsEngineConfig diffDis = out.diff;
		diffDis.enabled = false;
		DifferentiablePhysicsEngine diffEng;
		diffEng.initialize( diffDis );
		TEST_CHECK( !diffEng.isEnabled() );

		ModalVibroAcousticsConfig modalDis = out.modal;
		modalDis.enabled = false;
		ModalVibroAcousticsEngine modalEng;
		modalEng.initialize( modalDis );
		TEST_CHECK( !modalEng.isEnabled() );
	}

	std::printf( "[PASS] Suite 0: ABI static_asserts + 3 strict Engine JSON configs + overrides + negative "
				 "controls + disabled paths\n" );
	return out;
}

// ============================================================================
// Suite 1: Inversion-Safe Stable Neo-Hookean + HGO Anisotropic Fiber FEM
// ============================================================================
void runSuite1InversionSafeSnhAndHgoFiber( const HyperelasticFemAndDynamicSlicingConfig& cfg ) {
	// 1A. Analytical P(F) vs central finite-difference dPsi/dF on BOTH inverted det(F) = -0.5
	//     and anisotropic HGO stretched fiber deformation!
	{
		const FemMaterialGpu mat = makeStableNeoHookeanMaterial( 1050.0f, 18000.0f, 0.32f, 45000.0f, 3.2f );
		const FemVec3 fiberA = simd_make_float3( 1.0f, 0.0f, 0.0f );
		const FemVec3 fiberB = simd_make_float3( 0.0f, 0.0f, 0.0f );

		// Inverted + stretched along fiber axis: F = [[1.25, 0.08, 0.02], [0.05, 0.95, 0.03], [0.01, 0.02, -0.42]]
		FemMat3 Finv{};
		Finv.c0 = simd_make_float3( 1.25f, 0.05f, 0.01f );
		Finv.c1 = simd_make_float3( 0.08f, 0.95f, 0.02f );
		Finv.c2 = simd_make_float3( 0.02f, 0.03f, -0.421f );
		const float detInv = fem_detail::matDet( Finv );
		TEST_CHECK( detInv < -0.45f && detInv > -0.55f );

		const FemConstitutiveEval ev = fem_detail::evalStableNeoHookeanHgo( Finv, mat, fiberA, fiberB );
		TEST_CHECK( std::isfinite( ev.energyDensity ) && std::isfinite( ev.detFe ) && std::isfinite( ev.fiberI4 ) );
		TEST_CHECK( ev.fiberI4 > 1.5f );

		// Verify all 9 entries of P(F) against central finite differences.
		constexpr float h = 1.0e-3f;
		auto evalPsi = [&]( const FemMat3& F ) -> float {
			return fem_detail::evalStableNeoHookeanHgo( F, mat, fiberA, fiberB ).energyDensity;
		};
		auto getEntry = []( const FemMat3& m, uint32_t r, uint32_t c ) -> float {
			const FemVec3 col = ( c == 0u ) ? m.c0 : ( ( c == 1u ) ? m.c1 : m.c2 );
			return ( r == 0u ) ? col.x : ( ( r == 1u ) ? col.y : col.z );
		};
		auto setEntry = []( FemMat3& m, uint32_t r, uint32_t c, float v ) {
			FemVec3& col = ( c == 0u ) ? m.c0 : ( ( c == 1u ) ? m.c1 : m.c2 );
			if ( r == 0u ) {
				col.x = v;
			} else if ( r == 1u ) {
				col.y = v;
			} else {
				col.z = v;
			}
		};

		for ( uint32_t c = 0u; c < 3u; ++c ) {
			for ( uint32_t r = 0u; r < 3u; ++r ) {
				const float pAn = getEntry( ev.P, r, c );
				TEST_CHECK( std::isfinite( pAn ) );
				FemMat3 Fp = Finv;
				FemMat3 Fm = Finv;
				setEntry( Fp, r, c, getEntry( Finv, r, c ) + h );
				setEntry( Fm, r, c, getEntry( Finv, r, c ) - h );
				const float pFd = ( evalPsi( Fp ) - evalPsi( Fm ) ) / ( 2.0f * h );
				TEST_GRAD( pAn, pFd, 5.0e-3, "SNH+HGO dPsi/dF at det(F)=-0.5" );
			}
		}

		// Verify directional anisotropy: stretching along fiberA (+x) stores strictly more energy than +y,
		// while compressing along fiberA (I_4 < 1) contributes 0 fiber energy!
		FemMat3 FstretchX = fem_detail::matIdentity();
		FstretchX.c0.x = 1.30f;
		FemMat3 FstretchY = fem_detail::matIdentity();
		FstretchY.c1.y = 1.30f;
		FemMat3 FcompX = fem_detail::matIdentity();
		FcompX.c0.x = 0.75f;
		FemMat3 FcompY = fem_detail::matIdentity();
		FcompY.c1.y = 0.75f;

		const FemConstitutiveEval evSX = fem_detail::evalStableNeoHookeanHgo( FstretchX, mat, fiberA, fiberB );
		const FemConstitutiveEval evSY = fem_detail::evalStableNeoHookeanHgo( FstretchY, mat, fiberA, fiberB );
		const FemConstitutiveEval evCX = fem_detail::evalStableNeoHookeanHgo( FcompX, mat, fiberA, fiberB );
		const FemConstitutiveEval evCY = fem_detail::evalStableNeoHookeanHgo( FcompY, mat, fiberA, fiberB );
		TEST_CHECK( evSX.energyDensity > evSY.energyDensity * 5.0f );
		TEST_CHECK( evSX.P.c0.x > evSY.P.c1.y * 5.0f );
		TEST_NEAR( evCX.energyDensity, evCY.energyDensity, 1.0e-3, "HGO compression fiber-inactive symmetry" );
	}

	// 1B. Live dynamic recovery of an inverted tetrahedron starting at EXACT det(F) = -0.5!
	{
		HyperelasticFemAndDynamicSlicingConfig simCfg = cfg;
		simCfg.gravityMps2 = 0.0f;
		simCfg.enableFloor = false;
		simCfg.globalDamping = 0.965f;
		simCfg.substepDtS = 0.0005f;

		HyperelasticFemSolver solver;
		solver.initialize( simCfg );
		const uint32_t matId =
			solver.addMaterial( makeStableNeoHookeanMaterial( 1000.0f, 12000.0f, 0.30f, 8000.0f, 2.0f ) );
		TEST_CHECK( matId == 0u );

		// Base triangle pinned (mass = 0); apex vertex 3 starts inverted at z = -0.10 (det(F) = -0.50!).
		(void)solver.addNode( { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f );
		(void)solver.addNode( { 0.2f, 0.0f, 0.0f }, { 0.2f, 0.0f, 0.0f }, 0.0f );
		(void)solver.addNode( { 0.0f, 0.2f, 0.0f }, { 0.0f, 0.2f, 0.0f }, 0.0f );
		(void)solver.addNode( { 0.0f, 0.0f, 0.2f }, { 0.0f, 0.0f, -0.10f }, 0.02f );
		const uint32_t tetId = solver.addTet( 0u, 1u, 2u, 3u, matId, { 0.0f, 0.0f, 1.0f } );
		TEST_CHECK( tetId == 0u );
		solver.rebuildAdjacency();

		const FemSimParamsGpu initP = solver.makeSimParams();
		solver.evaluateTetsCpu( initP );
		const FemTetForceOutputGpu initOut = solver.tetForces()[0];
		TEST_NEAR( initOut.force0DetF.w, -0.5f, 1.0e-5, "initial inverted det(F) == -0.5" );
		TEST_CHECK( std::isfinite( initOut.force3Alpha.z ) && initOut.force3Alpha.z > 50.0f );

		for ( uint32_t s = 0u; s < 600u; ++s ) {
			solver.stepSubstepCpu();
		}
		solver.evaluateTetsCpu( solver.makeSimParams() );
		const float recoveredDetF = solver.tetForces()[0].force0DetF.w;
		const float recoveredZ = solver.nodes()[3].posInvMass.z;
		TEST_CHECK( std::isfinite( recoveredDetF ) && recoveredDetF > 0.95f );
		TEST_NEAR( recoveredZ, 0.20f, 0.01f, "inverted tet smoothly recovered to rest z=0.20" );
	}

	std::printf( "[PASS] Suite 1: Inversion-safe Stable Neo-Hookean (det(F)=-0.5 -> +1.0 recovery) + HGO "
				 "anisotropic fiber directionality & analytical stress\n" );
}

// ============================================================================
// Suite 2: Multiplicative Elastoplasticity (von Mises Dent & Drucker-Prager)
// ============================================================================
void runSuite2Elastoplasticity( const HyperelasticFemAndDynamicSlicingConfig& cfg ) {
	// 2A. von Mises J2 permanent residual dent after impact beyond yield stress vs elastic recovery.
	HyperelasticFemAndDynamicSlicingConfig simCfg = cfg;
	simCfg.gravityMps2 = 0.0f;
	simCfg.enableFloor = false;
	simCfg.globalDamping = 0.96f;
	simCfg.substepDtS = 0.0005f;

	auto runImpactDentTrial = [&]( bool plastic ) {
		HyperelasticFemSolver solver;
		solver.initialize( simCfg );
		const FemMaterialGpu mat =
			plastic ? makeVonMisesElastoplasticMaterial( 7800.0f, 40000.0f, 0.30f, 2500.0f, 4000.0f )
					: makeStableNeoHookeanMaterial( 7800.0f, 40000.0f, 0.30f );
		const uint32_t matId = solver.addMaterial( mat );
		(void)solver.addNode( { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, 0.0f );
		(void)solver.addNode( { 0.2f, 0.0f, 0.0f }, { 0.2f, 0.0f, 0.0f }, 0.0f );
		(void)solver.addNode( { 0.0f, 0.2f, 0.0f }, { 0.0f, 0.2f, 0.0f }, 0.0f );
		(void)solver.addNode( { 0.0f, 0.0f, 0.2f }, { 0.0f, 0.0f, 0.2f }, 0.03f );
		(void)solver.addTet( 0u, 1u, 2u, 3u, matId );
		solver.rebuildAdjacency();

		// Impact compression beyond yield stress (180 substeps), then unload & relax (700 substeps).
		solver.nodes()[3].extForcePad = simd_make_float4( 0.0f, 0.0f, -135.0f, 0.0f );
		for ( uint32_t s = 0u; s < 180u; ++s ) {
			solver.stepSubstepCpu();
		}
		solver.nodes()[3].extForcePad = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		for ( uint32_t s = 0u; s < 700u; ++s ) {
			solver.stepSubstepCpu();
		}
		return solver;
	};

	const HyperelasticFemSolver elasticRes = runImpactDentTrial( false );
	const HyperelasticFemSolver plasticRes = runImpactDentTrial( true );

	const float elasticFinalZ = elasticRes.nodes()[3].posInvMass.z;
	const float plasticFinalZ = plasticRes.nodes()[3].posInvMass.z;
	const float plasticAlpha = plasticRes.plasticStates()[0].fpInvCol0Alpha.w;
	const float plasticJp = plasticRes.plasticStates()[0].fpInvCol1Jp.w;

	TEST_NEAR( elasticFinalZ, 0.20f, 0.002f, "elastic reference springs back to rest z=0.20" );
	TEST_CHECK( plasticAlpha > 0.03f );
	TEST_CHECK( ( 0.20f - plasticFinalZ ) > 0.015f ); // Permanent residual dent > 1.5 cm!
	TEST_NEAR( plasticJp, 1.0f, 1.0e-3f, "von Mises plastic flow preserves isochoric det(F_p)==1" );

	// 2B. Drucker-Prager pressure-sensitive yield: compression resists yield while tension yields.
	{
		const FemMaterialGpu dpMat =
			makeDruckerPragerMaterial( 2400.0f, 50000.0f, 0.25f, 3500.0f, 32.0f, 1000.0f, 200.0f );

		auto evalDpState = [&]( float meanEps ) {
			FemMat3 F = fem_detail::matZero();
			F.c0.x = std::exp( meanEps + 0.08f );
			F.c1.y = std::exp( meanEps - 0.08f );
			F.c2.z = std::exp( meanEps );
			FemMat3 fpInv = fem_detail::matIdentity();
			float alpha = 0.0f;
			float jp = 1.0f;
			FemMat3 Fe = F;
			float qVm = 0.0f;
			float meanP = 0.0f;
			float yielded = 0.0f;
			fem_detail::applyMultiplicativePlasticity( F, dpMat, fpInv, alpha, jp, Fe, qVm, meanP, yielded );
			return std::array<float, 3>{ alpha, meanP, yielded };
		};

		const auto comp = evalDpState( -0.08f ); // Confined compression: p < 0
		const auto tens = evalDpState( +0.02f ); // Hydrostatic tension: p > 0
		TEST_CHECK( comp[1] < -5000.0f && comp[2] < 0.5f && comp[0] == 0.0f );
		TEST_CHECK( tens[1] > 1000.0f && tens[2] > 0.5f && tens[0] > 0.04f );
	}

	std::printf( "[PASS] Suite 2: Multiplicative elastoplasticity (von Mises dent=%.3fm, alpha=%.3f, Jp=%.5f; "
				 "Drucker-Prager pressure sensitivity verified)\n",
				 static_cast<double>( 0.20f - plasticFinalZ ), static_cast<double>( plasticAlpha ),
				 static_cast<double>( plasticJp ) );
}

// ============================================================================
// Suite 3: Real-Time Swept-Blade Topological Slicing (Cloth & Solid Tets)
// ============================================================================
void runSuite3SweptBladeSlicing( const HyperelasticFemAndDynamicSlicingConfig& cfg ) {
	SweptBladeSlicer slicer;
	slicer.initialize( cfg );

	// 3A. Cloth sheet slice at off-vertex x = 0.07m -> clean 1->3 triangle splits + 2 disconnected halves!
	{
		SliceableClothMesh cloth;
		cloth.reserve( cfg.maxNodes, cfg.maxTriangles );
		cloth.buildGrid( 6u, 6u, 1.2f, 1.2f, { 0.0f, 0.0f, 0.0f } );
		TEST_CHECK( slicer.countClothComponents( cloth ) == 1u );

		// Blade quad lying on plane x = 0.07m, sweeping across y in [-0.5, 0.5] and z in [-0.2, 1.5].
		const SweptBladeQuad blade{
			simd_make_float3( 0.07f, -0.5f, 1.5f ),
			simd_make_float3( 0.07f, -0.5f, -0.2f ),
			simd_make_float3( 0.07f, +0.5f, 1.5f ),
			simd_make_float3( 0.07f, +0.5f, -0.2f ),
		};

		SliceResult res{};
		uint64_t sliceAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			res = slicer.sliceCloth( cloth, blade, 0.65f );
			sliceAllocs = probe.allocations();
		}
		TEST_CHECK( res.succeeded );
		TEST_CHECK( sliceAllocs == 0ull );
		TEST_CHECK( res.splitOneToThreeCount > 0u );
		TEST_CHECK( res.seamVertexPairs > 0u );
		TEST_CHECK( res.connectedComponentsAfter == 2u );
		TEST_CHECK( res.minElementMeasureAfter > 1.0e-6 );
		TEST_NEAR( res.measureAfter, res.measureBefore, res.measureBefore * 1.0e-5,
				   "cloth slice total area conservation" );

		// Verify opposing separation impulses on seam vertices!
		bool foundPosImp = false;
		bool foundNegImp = false;
		for ( const SliceClothVertex& v : cloth.vertices ) {
			if ( v.vel.x > 0.5f ) {
				foundPosImp = true;
			}
			if ( v.vel.x < -0.5f ) {
				foundNegImp = true;
			}
		}
		TEST_CHECK( foundPosImp && foundNegImp );
	}

	// 3B. Tetrahedral bar slice at off-vertex x = 0.07m -> BOTH 1->4 & 1->6 positive-volume tets + 2 halves!
	{
		SliceableTetMesh bar;
		bar.reserve( cfg.maxNodes, cfg.maxTets );
		bar.buildBar( 4u, 2u, 2u, { -0.5f, -0.15f, 0.0f }, { 0.5f, 0.15f, 0.30f }, 0u );
		TEST_CHECK( slicer.countTetComponents( bar ) == 1u );
		const double volBefore = bar.totalSignedVolume();
		TEST_NEAR( volBefore, 1.0 * 0.30 * 0.30, 1.0e-5, "initial tet bar exact volume 0.09 m^3" );

		const SweptBladeQuad blade{
			simd_make_float3( 0.07f, -0.5f, 0.6f ),
			simd_make_float3( 0.07f, -0.5f, -0.2f ),
			simd_make_float3( 0.07f, +0.5f, 0.6f ),
			simd_make_float3( 0.07f, +0.5f, -0.2f ),
		};

		SliceResult res{};
		uint64_t sliceAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			res = slicer.sliceTetMesh( bar, blade, 0.50f );
			sliceAllocs = probe.allocations();
		}
		TEST_CHECK( res.succeeded );
		TEST_CHECK( sliceAllocs == 0ull );
		TEST_CHECK( res.splitOneToFourCount > 0u );
		TEST_CHECK( res.splitOneToSixCount > 0u );
		TEST_CHECK( res.connectedComponentsAfter == 2u );
		TEST_CHECK( res.minElementMeasureAfter > 0.0 );
		TEST_NEAR( res.measureAfter, res.measureBefore, res.measureBefore * 1.0e-5,
				   "tet bar off-vertex slice volume conservation" );
	}

	// 3C. Tetrahedral bar slice directly along existing vertex plane x = 0.0m -> clean seam split into 2 halves!
	{
		SliceableTetMesh bar;
		bar.reserve( cfg.maxNodes, cfg.maxTets );
		bar.buildBar( 4u, 2u, 2u, { -0.5f, -0.15f, 0.0f }, { 0.5f, 0.15f, 0.30f }, 0u );
		const SweptBladeQuad bladeOnPlane{
			simd_make_float3( 0.0f, -0.5f, 0.6f ),
			simd_make_float3( 0.0f, -0.5f, -0.2f ),
			simd_make_float3( 0.0f, +0.5f, 0.6f ),
			simd_make_float3( 0.0f, +0.5f, -0.2f ),
		};
		const SliceResult res = slicer.sliceTetMesh( bar, bladeOnPlane, 0.50f );
		TEST_CHECK( res.succeeded );
		TEST_CHECK( res.connectedComponentsAfter == 2u );
		TEST_CHECK( res.minElementMeasureAfter > 0.0 );
		TEST_NEAR( res.measureAfter, res.measureBefore, res.measureBefore * 1.0e-5,
				   "tet bar on-plane slice volume conservation" );
	}

	std::printf( "[PASS] Suite 3: SweptBladeSlicer (cloth 1->3 tris & tet bar 1->4/6 positive-volume tets, "
				 "2 disconnected halves, exact area/volume conservation, 0 steady allocs)\n" );
}

// ============================================================================
// Suite 4: Differentiable Physics Engine — All 4 Domains Analytical VJP vs
//          Central Finite Differences (< 1e-4) + Adam / L-BFGS Inverse Design
// ============================================================================
void runSuite4DifferentiablePhysics( const DifferentiablePhysicsEngineConfig& cfg ) {
	DifferentiablePhysicsEngine eng;
	eng.initialize( cfg );
	const double h = cfg.finiteDiffEpsilon;
	constexpr double kGradTol = 1.0e-4;

	// 4A. Domain 1: Ballistic Projectile with Quadratic Drag & Wind.
	{
		BallisticParams bp{};
		bp.initialPos = { 0.0, 0.0, 1.5 };
		bp.launchSpeed = 24.0;
		bp.launchAngleRad = 0.58;
		bp.launchAzimuthRad = 0.15;
		bp.dragCoeffCd = 0.47;
		bp.dragAreaOver2Mass = 0.025;
		bp.windVel = { -2.5, 1.2, 0.3 };
		bp.dtS = 0.01;
		bp.steps = 80u;
		bp.targetPos = { 18.0, 2.0, 2.5 };
		bp.targetVel = { 10.0, 0.5, -2.0 };
		bp.terminalVelWeight = 0.1;

		const BallisticAdjointResult an = eng.forwardAndBackwardBallistic( bp );
		TEST_CHECK( an.valid );

		auto fdScalar = [&]( auto setter ) -> double {
			BallisticParams pp = bp;
			BallisticParams pm = bp;
			setter( pp, +h );
			setter( pm, -h );
			return ( eng.forwardAndBackwardBallistic( pp ).loss - eng.forwardAndBackwardBallistic( pm ).loss ) /
				   ( 2.0 * h );
		};

		TEST_GRAD( an.dLoss_dLaunchSpeed, fdScalar( []( BallisticParams& x, double d ) { x.launchSpeed += d; } ),
				   kGradTol, "ballistic dL/dv0" );
		TEST_GRAD( an.dLoss_dLaunchAngle, fdScalar( []( BallisticParams& x, double d ) { x.launchAngleRad += d; } ),
				   kGradTol, "ballistic dL/dAngle" );
		TEST_GRAD( an.dLoss_dLaunchAzimuth,
				   fdScalar( []( BallisticParams& x, double d ) { x.launchAzimuthRad += d; } ), kGradTol,
				   "ballistic dL/dAzimuth" );
		TEST_GRAD( an.dLoss_dDragCoeffCd, fdScalar( []( BallisticParams& x, double d ) { x.dragCoeffCd += d; } ),
				   kGradTol, "ballistic dL/dCd" );
		TEST_GRAD( an.dLoss_dWindVel.x, fdScalar( []( BallisticParams& x, double d ) { x.windVel.x += d; } ),
				   kGradTol, "ballistic dL/dWindX" );
		TEST_GRAD( an.dLoss_dWindVel.y, fdScalar( []( BallisticParams& x, double d ) { x.windVel.y += d; } ),
				   kGradTol, "ballistic dL/dWindY" );
		TEST_GRAD( an.dLoss_dWindVel.z, fdScalar( []( BallisticParams& x, double d ) { x.windVel.z += d; } ),
				   kGradTol, "ballistic dL/dWindZ" );
	}

	// 4B. Domain 2: 3D Rigid Body Impulses & Ground Bounce with Sliding Coulomb Friction.
	{
		RigidBounceParams rp{};
		rp.initialPos = { 0.0, 0.0, 1.25 };
		rp.initialVel = { 8.0, 2.0, -2.5 };
		rp.initialOmega = { -4.0, -6.0, 0.4 };
		rp.massKg = 1.2;
		rp.radiusM = 0.15;
		rp.inertiaKgM2 = 0.0108;
		rp.frictionMu = 0.12; // Strictly sliding during bounce so dL/dmu is large & smooth!
		rp.restitutionE = 0.72;
		rp.dtS = 0.01;
		rp.steps = 80u;
		rp.targetPos = { 4.2, 0.9, 0.8 };
		rp.targetVel = { 5.0, 1.0, -1.0 };
		rp.targetOmega = { 0.0, 8.0, 0.0 };

		const RigidBounceAdjointResult an = eng.forwardAndBackwardRigidBounce( rp );
		TEST_CHECK( an.valid && an.bounceCount >= 1u );

		auto fdRigid = [&]( auto setter ) -> double {
			RigidBounceParams pp = rp;
			RigidBounceParams pm = rp;
			setter( pp, +h );
			setter( pm, -h );
			return ( eng.forwardAndBackwardRigidBounce( pp ).loss -
					 eng.forwardAndBackwardRigidBounce( pm ).loss ) /
				   ( 2.0 * h );
		};

		TEST_GRAD( an.dLoss_dInitialVel.x, fdRigid( []( RigidBounceParams& x, double d ) { x.initialVel.x += d; } ),
				   kGradTol, "rigid dL/dv0x" );
		TEST_GRAD( an.dLoss_dInitialVel.y, fdRigid( []( RigidBounceParams& x, double d ) { x.initialVel.y += d; } ),
				   kGradTol, "rigid dL/dv0y" );
		TEST_GRAD( an.dLoss_dInitialVel.z, fdRigid( []( RigidBounceParams& x, double d ) { x.initialVel.z += d; } ),
				   kGradTol, "rigid dL/dv0z" );
		TEST_GRAD( an.dLoss_dInitialOmega.x,
				   fdRigid( []( RigidBounceParams& x, double d ) { x.initialOmega.x += d; } ), kGradTol,
				   "rigid dL/dw0x" );
		TEST_GRAD( an.dLoss_dInitialOmega.y,
				   fdRigid( []( RigidBounceParams& x, double d ) { x.initialOmega.y += d; } ), kGradTol,
				   "rigid dL/dw0y" );
		TEST_GRAD( an.dLoss_dInitialOmega.z,
				   fdRigid( []( RigidBounceParams& x, double d ) { x.initialOmega.z += d; } ), kGradTol,
				   "rigid dL/dw0z" );
		TEST_GRAD( an.dLoss_dFrictionMu, fdRigid( []( RigidBounceParams& x, double d ) { x.frictionMu += d; } ),
				   kGradTol, "rigid dL/dmu" );
		TEST_GRAD( an.dLoss_dRestitutionE, fdRigid( []( RigidBounceParams& x, double d ) { x.restitutionE += d; } ),
				   kGradTol, "rigid dL/de" );
	}

	// 4C. Domain 3: 3-Link Coupled Lagrangian Articulated Limb Torque + PD Rollout.
	{
		ArticulatedLimbSpec spec{};
		spec.linkCount = 3u;
		spec.initAnglesRad = { -1.1, 0.45, -0.25, 0.0, 0.0, 0.0, 0.0, 0.0 };
		spec.initVelRadS = { 0.3, -0.2, 0.15, 0.0, 0.0, 0.0, 0.0, 0.0 };
		spec.pdTargetAnglesRad = { 0.25, -0.35, 0.20, 0.0, 0.0, 0.0, 0.0, 0.0 };
		spec.kp = 6.5;
		spec.kd = 1.1;
		spec.dtS = 0.01;
		spec.steps = 35u;
		spec.targetEndEffector = { 0.85, 0.55 };

		std::vector<double> torques( static_cast<size_t>( spec.steps ) * spec.linkCount, 0.0 );
		std::vector<double> gradT( torques.size(), 0.0 );
		std::vector<double> scratchG( torques.size(), 0.0 );
		for ( uint32_t t = 0u; t < spec.steps; ++t ) {
			for ( uint32_t j = 0u; j < spec.linkCount; ++j ) {
				torques[static_cast<size_t>( t ) * spec.linkCount + j] =
					3.0 * std::sin( 0.18 * static_cast<double>( t ) + 0.7 * static_cast<double>( j ) );
			}
		}

		const ArticulatedAdjointResult an = eng.forwardAndBackwardArticulated( spec, torques, gradT );
		TEST_CHECK( an.valid );

		// Verify dL/dk_p and dL/dk_d.
		{
			ArticulatedLimbSpec sp = spec;
			ArticulatedLimbSpec sm = spec;
			sp.kp += h;
			sm.kp -= h;
			const double fdKp = ( eng.forwardAndBackwardArticulated( sp, torques, scratchG ).loss -
								  eng.forwardAndBackwardArticulated( sm, torques, scratchG ).loss ) /
								( 2.0 * h );
			TEST_GRAD( an.dLoss_dKp, fdKp, kGradTol, "articulated dL/dkp" );

			sp = spec;
			sm = spec;
			sp.kd += h;
			sm.kd -= h;
			const double fdKd = ( eng.forwardAndBackwardArticulated( sp, torques, scratchG ).loss -
								  eng.forwardAndBackwardArticulated( sm, torques, scratchG ).loss ) /
								( 2.0 * h );
			TEST_GRAD( an.dLoss_dKd, fdKd, kGradTol, "articulated dL/dkd" );
		}

		// Verify dL/dtau_{t,j} across early, mid, and late timesteps for all 3 joints!
		const std::array<uint32_t, 3> probeSteps = { 0u, 15u, 32u };
		for ( uint32_t ts : probeSteps ) {
			for ( uint32_t j = 0u; j < spec.linkCount; ++j ) {
				const size_t idx = static_cast<size_t>( ts ) * spec.linkCount + j;
				std::vector<double> tp = torques;
				std::vector<double> tm = torques;
				tp[idx] += h;
				tm[idx] -= h;
				const double fdTau = ( eng.forwardAndBackwardArticulated( spec, tp, scratchG ).loss -
									   eng.forwardAndBackwardArticulated( spec, tm, scratchG ).loss ) /
									 ( 2.0 * h );
				TEST_GRAD( gradT[idx], fdTau, kGradTol, "articulated dL/dtau_t" );
			}
		}
	}

	// 4D. Domain 4: 3D Mass-Spring Cloth Silhouette Rollout.
	DiffClothScene clothScene;
	clothScene.buildGrid( 3u, 3u, 0.8, 0.8, 0.12 );
	for ( DiffVec3& tp : clothScene.targetPos ) {
		tp += DiffVec3{ 0.14, 0.08, -0.06 };
	}
	{
		DiffClothParams cp{};
		cp.kStretch = 85.0;
		cp.cDamp = 1.4;
		cp.windForce = { 3.0, 1.2, 0.4 };
		cp.dtS = 0.004;
		cp.steps = 35u;

		const DiffClothAdjointResult an = eng.forwardAndBackwardCloth( clothScene, cp );
		TEST_CHECK( an.valid );

		auto fdCloth = [&]( auto setter ) -> double {
			DiffClothParams pp = cp;
			DiffClothParams pm = cp;
			setter( pp, +h );
			setter( pm, -h );
			return ( eng.forwardAndBackwardCloth( clothScene, pp ).loss -
					 eng.forwardAndBackwardCloth( clothScene, pm ).loss ) /
				   ( 2.0 * h );
		};

		TEST_GRAD( an.dLoss_dKStretch, fdCloth( []( DiffClothParams& x, double d ) { x.kStretch += d; } ), kGradTol,
				   "cloth dL/dkStretch" );
		TEST_GRAD( an.dLoss_dCDamp, fdCloth( []( DiffClothParams& x, double d ) { x.cDamp += d; } ), kGradTol,
				   "cloth dL/dcDamp" );
		TEST_GRAD( an.dLoss_dWindForce.x, fdCloth( []( DiffClothParams& x, double d ) { x.windForce.x += d; } ),
				   kGradTol, "cloth dL/dWindX" );
		TEST_GRAD( an.dLoss_dWindForce.y, fdCloth( []( DiffClothParams& x, double d ) { x.windForce.y += d; } ),
				   kGradTol, "cloth dL/dWindY" );
		TEST_GRAD( an.dLoss_dWindForce.z, fdCloth( []( DiffClothParams& x, double d ) { x.windForce.z += d; } ),
				   kGradTol, "cloth dL/dWindZ" );
	}

	// 4E. Inverse Design Solvers + Zero Steady-State Allocations Proof!
	//   (1) Adam Ballistic Intercept -> converges to < 1 cm (< 0.01 m)!
	BallisticParams intercept{};
	intercept.initialPos = { 0.0, 0.0, 1.5 };
	intercept.launchSpeed = 16.0;
	intercept.launchAngleRad = 0.35;
	intercept.launchAzimuthRad = -0.20;
	intercept.dragCoeffCd = 0.47;
	intercept.dragAreaOver2Mass = 0.02;
	intercept.windVel = { -3.0, 1.5, 0.0 };
	intercept.dtS = 0.01;
	intercept.steps = 110u;
	intercept.targetPos = { 18.0, 2.5, 2.0 };
	intercept.terminalVelWeight = 0.0;

	const double initialMissM =
		diffNorm( eng.forwardAndBackwardBallistic( intercept ).finalPos - intercept.targetPos );
	TEST_CHECK( initialMissM > 4.0 );

	DiffOptSummary interceptSum{};
	uint64_t optAllocs = 0ull;
	{
		ScopedZeroAllocProbe probe;
		interceptSum = eng.solveBallisticInterceptAdam( intercept, 350u, 0.06, 0.002 );
		optAllocs += probe.allocations();
	}
	const double finalMissM =
		diffNorm( eng.forwardAndBackwardBallistic( intercept ).finalPos - intercept.targetPos );
	TEST_CHECK( optAllocs == 0ull );
	TEST_CHECK( interceptSum.iterationsRun > 0u && interceptSum.finalLoss < interceptSum.initialLoss );
	TEST_CHECK( finalMissM < 0.01 ); // < 1 cm intercept accuracy!

	//   (2) L-BFGS 2-Link Articulated Torque Reach.
	ArticulatedLimbSpec reachSpec{};
	reachSpec.linkCount = 2u;
	reachSpec.steps = 45u;
	reachSpec.dtS = 0.015;
	reachSpec.kp = 0.0;
	reachSpec.kd = 0.4;
	reachSpec.terminalVelWeight = 0.005;
	reachSpec.torqueRegWeight = 1.0e-5;
	reachSpec.targetEndEffector = { 0.72, 0.38 };
	std::vector<double> reachTorques( static_cast<size_t>( reachSpec.steps ) * reachSpec.linkCount, 0.0 );
	std::vector<double> reachGradScratch( reachTorques.size(), 0.0 );
	const double initReachDist =
		std::sqrt( diffDot( eng.forwardAndBackwardArticulated( reachSpec, reachTorques, reachGradScratch )
									.finalEndEffector -
								reachSpec.targetEndEffector,
							eng.forwardAndBackwardArticulated( reachSpec, reachTorques, reachGradScratch )
									.finalEndEffector -
								reachSpec.targetEndEffector ) );
	DiffOptSummary reachSum{};
	{
		ScopedZeroAllocProbe probe;
		reachSum = eng.solveArticulatedReachLbfgs( reachSpec, reachTorques, 80u, 0.005 );
		optAllocs += probe.allocations();
	}
	const DiffVec2 eeErrFinal =
		eng.forwardAndBackwardArticulated( reachSpec, reachTorques, reachGradScratch ).finalEndEffector -
		reachSpec.targetEndEffector;
	const double finalReachDist = std::sqrt( diffDot( eeErrFinal, eeErrFinal ) );
	TEST_CHECK( optAllocs == 0ull );
	TEST_CHECK( reachSum.iterationsRun > 0u && reachSum.finalLoss < reachSum.initialLoss );
	TEST_CHECK( initReachDist > 0.30 );
	TEST_CHECK( finalReachDist < 0.03 );

	//   (3) Adam Cloth Target-Pose Inverse Design.
	DiffClothScene targetCloth;
	targetCloth.buildGrid( 3u, 3u, 0.8, 0.8, 0.12 );
	DiffClothParams gtCloth{};
	gtCloth.kStretch = 110.0;
	gtCloth.cDamp = 1.6;
	gtCloth.windForce = { 4.0, 1.5, 0.2 };
	gtCloth.dtS = 0.004;
	gtCloth.steps = 35u;
	(void)eng.forwardAndBackwardCloth( targetCloth, gtCloth );
	const auto gtFinal = eng.lastClothFinalPositions();
	for ( size_t i = 0u; i < targetCloth.targetPos.size(); ++i ) {
		targetCloth.targetPos[i] = gtFinal[i];
	}

	DiffClothParams guessCloth = gtCloth;
	guessCloth.kStretch = 60.0;
	guessCloth.cDamp = 0.8;
	guessCloth.windForce = { 0.5, -0.5, 0.0 };
	DiffOptSummary clothSum{};
	{
		ScopedZeroAllocProbe probe;
		clothSum = eng.solveClothTargetPoseAdam( targetCloth, guessCloth, 220u, 0.08, 1.0e-6 );
		optAllocs += probe.allocations();
	}
	TEST_CHECK( optAllocs == 0ull );
	TEST_CHECK( clothSum.initialLoss > 1.0e-3 );
	TEST_CHECK( clothSum.finalLoss < clothSum.initialLoss * 0.01 );

	std::printf( "[PASS] Suite 4: DifferentiablePhysicsEngine (4/4 domains < 1e-4 vs central FD; "
				 "ballistic intercept %.2f m -> %.4f m (<1cm); limb reach %.3f m -> %.4f m; "
				 "cloth inverse loss %.2e -> %.2e; 0 allocs)\n",
				 initialMissM, finalMissM, initReachDist, finalReachDist, clothSum.initialLoss,
				 clothSum.finalLoss );
}

// ============================================================================
// Suite 5: Modal Vibro-Acoustics — Presets, Generalized FEM Eigenmodes,
//          Strike-Position Sensitivity & Sympathetic Acoustic Glass Shatter
// ============================================================================
void runSuite5ModalVibroAcoustics( const ModalVibroAcousticsConfig& cfg ) {
	// 5A. Verify all 6 physically grounded material presets build valid modal banks.
	const std::array<ModalMaterialPreset, 6> allPresets = {
		ModalPresetTemperedSteelBlade, ModalPresetCastBronzeBell, ModalPresetPlateArmor,
		ModalPresetTemperedGlassPane,  ModalPresetTimberPlank,    ModalPresetTautAcousticString,
	};
	for ( ModalMaterialPreset preset : allPresets ) {
		const ModalBodyBank bank = makePresetModalBank( preset, cfg.sampleRateHz, 16u );
		TEST_CHECK( bank.modeCount >= 4u && bank.modeCount <= kModalMaxModesPerBody );
		TEST_CHECK( bank.modeFrequencyHz( 0u ) >= 20.0f );
		for ( uint32_t k = 0u; k < bank.modeCount; ++k ) {
			TEST_CHECK( std::isfinite( bank.modes[k].poleCos ) && std::isfinite( bank.modes[k].poleSin ) );
			const float poleR =
				std::sqrt( bank.modes[k].poleCos * bank.modes[k].poleCos +
						   bank.modes[k].poleSin * bank.modes[k].poleSin );
			TEST_CHECK( poleR > 0.0f && poleR < 1.0f ); // Strictly passive stable IIR poles!
		}
	}

	// 5B. Generalized FEM Eigenmode Solver verification on 3-DOF fixed-free mass-spring chain!
	//     M = diag(1, 1, 1), K = k0 * [[2, -1, 0], [-1, 2, -1], [0, -1, 1]] with k0 = 4e6 N/m.
	//     Exact eigenvalues: lambda_j = 4*k0 * sin^2((2j - 1)*pi / 14), j = 1, 2, 3.
	{
		constexpr double k0 = 4.0e6;
		const std::array<double, 3> masses = { 1.0, 1.0, 1.0 };
		const std::array<double, 9> stiff = {
			2.0 * k0, -1.0 * k0, 0.0, -1.0 * k0, 2.0 * k0, -1.0 * k0, 0.0, -1.0 * k0, 1.0 * k0,
		};
		const ModalBodyBank femBank =
			makeFemGeneralizedEigenmodeBank( masses, stiff, 3u, cfg.sampleRateHz, 1.0f, 1.0e-7f, 10.0f, 0.1f );
		TEST_CHECK( femBank.modeCount == 3u );
		for ( uint32_t j = 0u; j < 3u; ++j ) {
			const double s = std::sin( ( 2.0 * static_cast<double>( j + 1u ) - 1.0 ) * 3.14159265358979323846 / 14.0 );
			const double exactHz = std::sqrt( 4.0 * k0 * s * s ) / ( 2.0 * 3.14159265358979323846 );
			TEST_NEAR( femBank.modeFrequencyHz( j ), exactHz, 0.25, "FEM generalized eigenfrequency match" );
		}
	}

	// 5C. Strike-Position Sensitivity: Node vs Antinode produces dramatically distinct harmonic spectra!
	double nodeHarm2Amp = 0.0;
	double antinodeHarm2Amp = 0.0;
	{
		ModalVibroAcousticsEngine eng;
		eng.initialize( cfg );
		const ModalBodyBank stringBank = makePresetModalBank( ModalPresetTautAcousticString, cfg.sampleRateHz, 12u );
		const uint32_t bodyId = eng.registerBody( stringBank );
		TEST_CHECK( bodyId == 0u );

		const float f1 = stringBank.modeFrequencyHz( 0u ); // 220 Hz
		const float f2 = stringBank.modeFrequencyHz( 1u ); // 440 Hz (node at u = 0.5, antinode at u = 0.25!)
		constexpr uint32_t kBlocks = 16u;
		const uint32_t totalSamps = kBlocks * cfg.blockSamples;
		std::vector<float> audioNode( totalSamps, 0.0f );
		std::vector<float> audioAntinode( totalSamps, 0.0f );

		// Strike 1: Midpoint u = 0.50 (node of 2nd harmonic, antinode of 1st harmonic).
		eng.resetBodyState( bodyId );
		eng.clearPressureWave( cfg.blockSamples );
		eng.applyStrikeImpulse( bodyId, 0.02f, 0.50f, 0.5f, 0.5f );
		for ( uint32_t b = 0u; b < kBlocks; ++b ) {
			eng.processBlockCpu( cfg.blockSamples );
			const auto span = eng.bodyAudioSpan( bodyId, cfg.blockSamples );
			std::copy( span.begin(), span.end(), audioNode.begin() + static_cast<std::ptrdiff_t>( b * cfg.blockSamples ) );
		}

		// Strike 2: Quarter-point u = 0.25 (antinode of 2nd harmonic!).
		eng.resetBodyState( bodyId );
		eng.clearPressureWave( cfg.blockSamples );
		eng.applyStrikeImpulse( bodyId, 0.02f, 0.25f, 0.5f, 0.5f );
		for ( uint32_t b = 0u; b < kBlocks; ++b ) {
			eng.processBlockCpu( cfg.blockSamples );
			const auto span = eng.bodyAudioSpan( bodyId, cfg.blockSamples );
			std::copy( span.begin(), span.end(),
					   audioAntinode.begin() + static_cast<std::ptrdiff_t>( b * cfg.blockSamples ) );
		}

		const double nodeHarm1 = measureSpectralAmplitudeAtHz( audioNode, cfg.sampleRateHz, f1 );
		nodeHarm2Amp = measureSpectralAmplitudeAtHz( audioNode, cfg.sampleRateHz, f2 );
		antinodeHarm2Amp = measureSpectralAmplitudeAtHz( audioAntinode, cfg.sampleRateHz, f2 );
		TEST_CHECK( nodeHarm1 > 0.05 );
		TEST_CHECK( antinodeHarm2Amp > 0.05 );
		TEST_CHECK( antinodeHarm2Amp > nodeHarm2Amp * 100.0 );
	}

	// 5D. Forced Sympathetic Resonance & Acoustic Shatter:
	//     TemperedGlassPane (f0 = 520 Hz) shatters ONLY when excited at its resonant frequency!
	float peakEnergyOnRes = 0.0f;
	float peakEnergyOffRes = 0.0f;
	{
		ModalVibroAcousticsEngine eng;
		eng.initialize( cfg );
		const ModalBodyBank glassBank = makePresetModalBank( ModalPresetTemperedGlassPane, cfg.sampleRateHz, 16u );
		const uint32_t glassId = eng.registerBody( glassBank );
		TEST_CHECK( glassId == 0u );

		const float glassFundHz = glassBank.modeFrequencyHz( 0u );
		const float highSplPeakPa = splDbToPeakPressurePa( 130.0f ); // ~89.4 Pa
		const float lowSplPeakPa = splDbToPeakPressurePa( 95.0f );   // ~1.59 Pa
		constexpr uint32_t kRunBlocks = 48u;                         // 12,288 samples (~0.256 s at 48 kHz)

		// Trial 1: On-resonance 520 Hz @ 130 dB SPL -> MUST shatter!
		eng.resetAllStates();
		for ( uint32_t b = 0u; b < kRunBlocks; ++b ) {
			eng.fillSinePressureWave( highSplPeakPa, glassFundHz, eng.sampleCursor(), cfg.blockSamples );
			eng.processBlockCpu( cfg.blockSamples );
		}
		const ModalBodyStatusGpu onResStatus = eng.bodyStatus( glassId );
		peakEnergyOnRes = onResStatus.peakStrainEnergyJ;
		TEST_CHECK( onResStatus.shatterTriggered == 1u );
		TEST_CHECK( onResStatus.shatterSampleIndex > 0u &&
					onResStatus.shatterSampleIndex < kRunBlocks * cfg.blockSamples );
		TEST_CHECK( peakEnergyOnRes >= glassBank.desc.fractureStrainEnergyJ );

		// Trial 2: Off-resonance 700 Hz @ exact same 130 dB SPL -> MUST stay intact!
		eng.resetAllStates();
		for ( uint32_t b = 0u; b < kRunBlocks; ++b ) {
			eng.fillSinePressureWave( highSplPeakPa, 700.0f, eng.sampleCursor(), cfg.blockSamples );
			eng.processBlockCpu( cfg.blockSamples );
		}
		const ModalBodyStatusGpu offResStatus = eng.bodyStatus( glassId );
		peakEnergyOffRes = offResStatus.peakStrainEnergyJ;
		TEST_CHECK( offResStatus.shatterTriggered == 0u );
		TEST_CHECK( peakEnergyOffRes < glassBank.desc.fractureStrainEnergyJ * 0.01f );
		TEST_CHECK( peakEnergyOnRes > peakEnergyOffRes * 1000.0f );

		// Trial 3: Low-SPL on-resonance 520 Hz @ 95 dB SPL -> MUST stay intact!
		eng.resetAllStates();
		for ( uint32_t b = 0u; b < kRunBlocks; ++b ) {
			eng.fillSinePressureWave( lowSplPeakPa, glassFundHz, eng.sampleCursor(), cfg.blockSamples );
			eng.processBlockCpu( cfg.blockSamples );
		}
		TEST_CHECK( eng.bodyStatus( glassId ).shatterTriggered == 0u );
	}

	std::printf( "[PASS] Suite 5: ModalVibroAcoustics (6 presets + FEM eigenmodes; node/antinode 2nd-harm "
				 "%.4f vs %.4f; glass resonance shatter onRes=%.4fJ [SHATTERED] vs offRes=%.2eJ [INTACT])\n",
				 nodeHarm2Amp, antinodeHarm2Amp, static_cast<double>( peakEnergyOnRes ),
				 static_cast<double>( peakEnergyOffRes ) );
}

// ============================================================================
// Suite 6: Live M5 Max Metal 3.1 GPU Compilation, Execution,
//          CPU <-> GPU Exact Parity (< 1e-4), and 0 Steady-State Allocations
// ============================================================================
void runSuite6LiveMetalParityAndZeroAllocs( const LoadedWaveBConfigs& cfgs ) {
	@autoreleasepool {
		id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
		TEST_CHECK( dev != nil );
		if ( dev == nil ) {
			return;
		}
		id<MTLCommandQueue> queue = [dev newCommandQueue];
		TEST_CHECK( queue != nil );

		const auto orraRoot = engine::core::detail::discoverConfigRoot( {} );
		id<MTLLibrary> femLib =
			compileMetal31Source( dev, loadMergedHyperelasticFemMetalSource( orraRoot ), "HyperelasticFem" );
		id<MTLLibrary> modalLib =
			compileMetal31Source( dev, loadMergedModalAcousticsMetalSource( orraRoot ), "ModalVibroAcoustics" );
		if ( femLib == nil || modalLib == nil ) {
			return;
		}

		// --------------------------------------------------------------------
		// 6A. Live Metal 3.1 Hyperelastic FEM Parity (SNH + HGO + von Mises +
		//     Drucker-Prager + Inverted Tet + Multi-Step Integration)
		// --------------------------------------------------------------------
		float maxFemForceErr = 0.0f;
		float maxFemPosErr = 0.0f;
		float maxFemAlphaErr = 0.0f;
		uint64_t femSteadyAllocs = 0ull;
		{
			HyperelasticFemAndDynamicSlicingConfig femCfg = cfgs.fem;
			femCfg.maxNodes = 512u;
			femCfg.maxTets = 1024u;
			femCfg.substepDtS = 0.0005f;
			femCfg.globalDamping = 0.985f;

			auto setupMixedFem = [&]( HyperelasticFemSolver& s ) {
				s.initialize( femCfg );
				const uint32_t mSnhHgo =
					s.addMaterial( makeStableNeoHookeanMaterial( 1100.0f, 18000.0f, 0.30f, 22000.0f, 2.5f ) );
				const uint32_t mVonMises =
					s.addMaterial( makeVonMisesElastoplasticMaterial( 7800.0f, 35000.0f, 0.30f, 2200.0f, 3000.0f ) );
				const uint32_t mDp =
					s.addMaterial( makeDruckerPragerMaterial( 2400.0f, 30000.0f, 0.25f, 2000.0f, 30.0f, 800.0f ) );
				TEST_CHECK( mSnhHgo == 0u && mVonMises == 1u && mDp == 2u );

				// Build 3x1x1 tet bar with mixed material IDs & an inverted corner node!
				TEST_CHECK( s.buildTetrahedralBar( 3u, 1u, 1u, { 0.0f, 0.0f, 0.2f }, { 0.6f, 0.2f, 0.4f }, 0u ) );
				for ( size_t t = 0u; t < s.tets().size(); ++t ) {
					s.tets()[t].materialId = static_cast<uint32_t>( t % 3u );
				}
				// Pin x == 0 face, push x == 0.6 face to trigger plasticity + fiber stretch!
				for ( size_t i = 0u; i < s.nodes().size(); ++i ) {
					if ( s.restPositions()[i].x < 0.01f ) {
						s.nodes()[i].posInvMass.w = 0.0f;
					} else if ( s.restPositions()[i].x > 0.59f ) {
						s.nodes()[i].posInvMass.x += 0.04f;
						s.nodes()[i].posInvMass.z -= 0.05f;
						s.nodes()[i].velDamp.x = 0.35f;
						s.nodes()[i].velDamp.z = -0.80f;
					}
				}
				// Append an explicit inverted tetrahedron (det(F) = -0.5) to prove live GPU inversion parity!
				const uint32_t iv0 = s.addNode( { 1.0f, 0.0f, 0.2f }, { 1.0f, 0.0f, 0.2f }, 0.0f );
				const uint32_t iv1 = s.addNode( { 1.2f, 0.0f, 0.2f }, { 1.2f, 0.0f, 0.2f }, 0.0f );
				const uint32_t iv2 = s.addNode( { 1.0f, 0.2f, 0.2f }, { 1.0f, 0.2f, 0.2f }, 0.0f );
				const uint32_t iv3 = s.addNode( { 1.0f, 0.0f, 0.4f }, { 1.0f, 0.0f, 0.1f }, 0.02f );
				TEST_CHECK( s.addTet( iv0, iv1, iv2, iv3, mSnhHgo, { 0.0f, 0.0f, 1.0f } ) != UINT32_MAX );
				s.rebuildAdjacency();
			};

			HyperelasticFemSolver cpuFem;
			HyperelasticFemSolver gpuFemOut;
			setupMixedFem( cpuFem );
			setupMixedFem( gpuFemOut );

			HyperelasticFemGpuRunner femGpu;
			TEST_CHECK( femGpu.initialize( dev, queue, femLib, femCfg ) );
			femGpu.uploadFromSolver( cpuFem );

			for ( uint32_t step = 0u; step < 12u; ++step ) {
				const FemSimParamsGpu p = cpuFem.makeSimParams();
				cpuFem.stepSubstepCpu();
				TEST_CHECK( femGpu.dispatchStep( p, true ) );
			}
			femGpu.downloadToSolver( gpuFemOut );

			for ( size_t t = 0u; t < cpuFem.tetForces().size(); ++t ) {
				const auto& a = cpuFem.tetForces()[t];
				const auto& b = gpuFemOut.tetForces()[t];
				TEST_CHECK( std::isfinite( a.force0DetF.x ) && std::isfinite( b.force0DetF.x ) );
				const float fErr = std::max(
					{ std::fabs( a.force0DetF.x - b.force0DetF.x ), std::fabs( a.force0DetF.y - b.force0DetF.y ),
					  std::fabs( a.force0DetF.z - b.force0DetF.z ), std::fabs( a.force1Energy.x - b.force1Energy.x ),
					  std::fabs( a.force2VmStress.x - b.force2VmStress.x ),
					  std::fabs( a.force3Alpha.x - b.force3Alpha.x ) } );
				const float scale = std::max( 1.0f, std::fabs( a.force0DetF.x ) + std::fabs( a.force1Energy.x ) +
														std::fabs( a.force2VmStress.x ) );
				maxFemForceErr = std::max( maxFemForceErr, fErr / scale );
				maxFemAlphaErr = std::max( maxFemAlphaErr, std::fabs( a.force3Alpha.w - b.force3Alpha.w ) );
			}
			for ( size_t i = 0u; i < cpuFem.nodes().size(); ++i ) {
				const auto& a = cpuFem.nodes()[i].posInvMass;
				const auto& b = gpuFemOut.nodes()[i].posInvMass;
				maxFemPosErr = std::max(
					{ maxFemPosErr, std::fabs( a.x - b.x ), std::fabs( a.y - b.y ), std::fabs( a.z - b.z ) } );
			}
			TEST_CHECK( maxFemForceErr < 1.0e-4f );
			TEST_CHECK( maxFemPosErr < 1.0e-4f );
			TEST_CHECK( maxFemAlphaErr < 1.0e-4f );

			// Zero steady-state C++ heap allocs for FEM CPU+GPU host cycle!
			const NSUInteger vramBefore = [dev currentAllocatedSize];
			for ( uint32_t f = 0u; f < 8u; ++f ) {
				@autoreleasepool {
					FemSimParamsGpu p{};
					{
						ScopedZeroAllocProbe probe;
						p = cpuFem.makeSimParams();
						cpuFem.stepSubstepCpu();
						femGpu.uploadFromSolver( cpuFem );
						femSteadyAllocs += probe.allocations();
					}
					TEST_CHECK( femGpu.dispatchStep( p, true ) );
					{
						ScopedZeroAllocProbe probe;
						femGpu.downloadToSolver( gpuFemOut );
						femSteadyAllocs += probe.allocations();
					}
				}
			}
			TEST_CHECK( femSteadyAllocs == 0ull );
			TEST_CHECK( [dev currentAllocatedSize] <= vramBefore );
		}

		// --------------------------------------------------------------------
		// 6B. Live Metal 3.1 Modal Vibro-Acoustics Parity (Audio + Resonance +
		//     Glass Shatter Parity < 1e-4 + Zero Steady-State Allocations)
		// --------------------------------------------------------------------
		float maxModalAudioErr = 0.0f;
		float maxModalEnergyErr = 0.0f;
		uint64_t modalSteadyAllocs = 0ull;
		{
			ModalVibroAcousticsConfig mCfg = cfgs.modal;
			mCfg.maxBodies = 8u;
			mCfg.maxModesPerBody = 32u;
			mCfg.blockSamples = 256u;

			auto setupModal = [&]( ModalVibroAcousticsEngine& e ) {
				e.initialize( mCfg );
				const uint32_t bBlade =
					e.registerBody( makePresetModalBank( ModalPresetTemperedSteelBlade, mCfg.sampleRateHz, 12u ) );
				const uint32_t bBell =
					e.registerBody( makePresetModalBank( ModalPresetCastBronzeBell, mCfg.sampleRateHz, 12u ) );
				const uint32_t bGlass =
					e.registerBody( makePresetModalBank( ModalPresetTemperedGlassPane, mCfg.sampleRateHz, 16u ) );
				TEST_CHECK( bBlade == 0u && bBell == 1u && bGlass == 2u );
				e.applyStrikeImpulse( bBlade, 0.35f, 0.85f, 0.5f, 0.5f );
				e.applyStrikeImpulse( bBell, 1.20f, 0.25f, 0.70f, 0.5f );
			};

			ModalVibroAcousticsEngine cpuModal;
			ModalVibroAcousticsEngine gpuModalOut;
			setupModal( cpuModal );
			setupModal( gpuModalOut );

			ModalVibroAcousticsGpuRunner modalGpu;
			TEST_CHECK( modalGpu.initialize( dev, queue, modalLib, mCfg ) );
			modalGpu.uploadFromEngine( cpuModal );

			// Drive 48 blocks (~0.256s) with 130 dB SPL 520 Hz wave so glass shatters identically on CPU & GPU!
			const float peakPa = splDbToPeakPressurePa( 130.0f );
			const float glassFundHz = makePresetModalBank( ModalPresetTemperedGlassPane, mCfg.sampleRateHz, 16u )
										  .modeFrequencyHz( 0u );

			for ( uint32_t blk = 0u; blk < 48u; ++blk ) {
				cpuModal.fillSinePressureWave( peakPa, glassFundHz, cpuModal.sampleCursor(), mCfg.blockSamples );
				const ModalDispatchParamsGpu dp = cpuModal.makeDispatchParams( mCfg.blockSamples, false );
				modalGpu.uploadPressureOnly( cpuModal, mCfg.blockSamples );
				cpuModal.processBlockCpu( mCfg.blockSamples, false );
				TEST_CHECK( modalGpu.dispatchBlock( dp ) );
				modalGpu.downloadToEngine( gpuModalOut, mCfg.blockSamples );

				const size_t nOut = cpuModal.bodies().size() * mCfg.blockSamples;
				for ( size_t i = 0u; i < nOut; ++i ) {
					const float ca = cpuModal.bodyAudioOut()[i];
					const float ga = gpuModalOut.bodyAudioOut()[i];
					const float ce = cpuModal.bodyEnergyOut()[i];
					const float ge = gpuModalOut.bodyEnergyOut()[i];
					TEST_CHECK( std::isfinite( ca ) && std::isfinite( ga ) );
					TEST_CHECK( std::isfinite( ce ) && std::isfinite( ge ) );
					maxModalAudioErr = std::max( maxModalAudioErr, std::fabs( ca - ga ) );
					maxModalEnergyErr = std::max( maxModalEnergyErr, std::fabs( ce - ge ) );
				}
			}

			TEST_CHECK( maxModalAudioErr < 1.0e-4f );
			TEST_CHECK( maxModalEnergyErr < 1.0e-4f );
			// Exact CPU <-> GPU shatter agreement on glass pane (body 2)!
			TEST_CHECK( cpuModal.bodyStatus( 2u ).shatterTriggered == 1u );
			TEST_CHECK( gpuModalOut.bodyStatus( 2u ).shatterTriggered == 1u );
			TEST_CHECK( cpuModal.bodyStatus( 2u ).shatterSampleIndex ==
						gpuModalOut.bodyStatus( 2u ).shatterSampleIndex );

			// Zero steady-state C++ heap allocs for Modal CPU+GPU host cycle!
			const NSUInteger vramBefore = [dev currentAllocatedSize];
			for ( uint32_t blk = 0u; blk < 8u; ++blk ) {
				@autoreleasepool {
					ModalDispatchParamsGpu dp{};
					{
						ScopedZeroAllocProbe probe;
						cpuModal.fillSinePressureWave( peakPa, glassFundHz, cpuModal.sampleCursor(),
													   mCfg.blockSamples );
						dp = cpuModal.makeDispatchParams( mCfg.blockSamples, false );
						modalGpu.uploadPressureOnly( cpuModal, mCfg.blockSamples );
						cpuModal.processBlockCpu( mCfg.blockSamples, false );
						modalSteadyAllocs += probe.allocations();
					}
					TEST_CHECK( modalGpu.dispatchBlock( dp ) );
					{
						ScopedZeroAllocProbe probe;
						modalGpu.downloadToEngine( gpuModalOut, mCfg.blockSamples );
						modalSteadyAllocs += probe.allocations();
					}
				}
			}
			TEST_CHECK( modalSteadyAllocs == 0ull );
			TEST_CHECK( [dev currentAllocatedSize] <= vramBefore );
		}

		std::printf( "[PASS] Suite 6: Live Metal 3.1 GPU on %s (FEM parity: force=%.2e pos=%.2e alpha=%.2e; "
					 "Modal parity: audio=%.2e energy=%.2e shatterExact=YES; steadyAllocs=0)\n",
					 dev.name.UTF8String, static_cast<double>( maxFemForceErr ),
					 static_cast<double>( maxFemPosErr ), static_cast<double>( maxFemAlphaErr ),
					 static_cast<double>( maxModalAudioErr ), static_cast<double>( maxModalEnergyErr ) );
	}
}

} // namespace

int main() {
	try {
		const LoadedWaveBConfigs cfgs = runSuite0ConfigsAndAbi();
		runSuite1InversionSafeSnhAndHgoFiber( cfgs.fem );
		runSuite2Elastoplasticity( cfgs.fem );
		runSuite3SweptBladeSlicing( cfgs.fem );
		runSuite4DifferentiablePhysics( cfgs.diff );
		runSuite5ModalVibroAcoustics( cfgs.modal );
		runSuite6LiveMetalParityAndZeroAllocs( cfgs );
	} catch ( const std::exception& ex ) {
		std::fprintf( stderr, "[FAIL] Unhandled exception: %s\n", ex.what() );
		return 1;
	}

	if ( gFailures != 0 ) {
		std::fprintf( stderr, "HyperelasticFemDiffPhysicsAndModalAcousticsTest FAILED with %d failure(s).\n",
					  gFailures );
		return 1;
	}
	std::printf( "\n[ALL PASS] HyperelasticFemDiffPhysicsAndModalAcousticsTest PASSED (all 7 suites green)!\n" );
	return 0;
}
