// Comprehensive Live Apple Silicon Metal 3.1 GPU + C++20 CPU Verification Suite for OrraMetal
// Cutting-Edge Pillar 2: Interactive GPU Foliage & Vegetation Engine
// (`FoliageAndVegetationEngine.{h,hpp,metal}` + mirrored JSON configs):
//   Suite 0: ABI static_asserts, Bit-Packing, Strict Mirrored JSON Config, Upward Overrides,
//            6 Negative Controls, Zero-Cost Disabled Path & VRAM Audit (< 10 MiB, >= 10x leaner than UE 5.9)
//   Suite 1: 4-Level Hierarchical Pivot-Painter Wind, Snow-Load Gravity Droop & Tornado Vortex Pull
//   Suite 2: Trample & Elastic Damped Spring-Back vs Permanent Crush + Blast Shockwave Flattening
//   Suite 3: Octahedral Impostor Round-Trip (maxAngleErr < 1e-4), Smooth Crossfade LOD &
//            Botanical Backlit Beer-Lambert Chlorophyll Subsurface Translucency
//   Suite 4: Wind-Advected Rothermel Dry-vs-Wet Fire Propagation & Rain Quenching
//   Suite 5: Strict -Werror Metal 3.1 Compilation, Live GPU Execution & CPU <-> GPU Parity
//            (maxErr < 1e-4), 0 Steady-State Heap Allocations & 0 NaN/Inf

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.h"
#include "Engine/World/Foliage/FoliageAndVegetationEngine.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

std::atomic<bool> gTrackHeapAllocs{ false };
std::atomic<uint64_t> gHeapAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackHeapAllocs.load( std::memory_order_relaxed ) ) {
		gHeapAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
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
		gHeapAllocCount.store( 0ull, std::memory_order_release );
		gTrackHeapAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackHeapAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gHeapAllocCount.load( std::memory_order_acquire );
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
using namespace engine::world::foliage;

void need( bool ok, std::string_view msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full( msg );
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readFileBytes( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	need( f.good(), "Unable to open file: " + path.string() );
	return std::string( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
}

std::string replaceOnce( std::string s, std::string_view from, std::string_view to ) {
	const size_t pos = s.find( from );
	need( pos != std::string::npos, "Test fixture missing expected substring: " + std::string( from ) );
	s.replace( pos, from.size(), to );
	return s;
}

std::filesystem::path resolveOrraRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists( cur / "OrraMetal/Engine/World/Foliage/FoliageAndVegetationEngine.h", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::exists( cur / "Engine/World/Foliage/FoliageAndVegetationEngine.h", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

id<MTLLibrary> compileFoliageMetalStrict( id<MTLDevice> gpu, const std::filesystem::path& orraRoot ) {
	const std::string src = loadMergedFoliageMetalSource( orraRoot );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "FoliageAndVegetationEngine.metal compile failed", err );
	need( err == nil, "FoliageAndVegetationEngine.metal emitted compiler warning (-Werror)", err );
	return lib;
}

float relOrAbsErr( float a, float b ) noexcept {
	return std::fabs( a - b ) / std::max( 1.0f, std::fabs( b ) );
}

FoliageAndVegetationConfig makeCompactTestConfig( uint32_t gridDim, float gridSpanM ) {
	FoliageAndVegetationConfig cfg{};
	cfg.enabled = true;
	cfg.budgets.maxFoliageInstances = 256u;
	cfg.budgets.maxPivotNodes = 256u;
	cfg.budgets.maxEvaluatedVertices = 512u;
	cfg.budgets.trampleGridDim = gridDim;
	cfg.budgets.maxTrampleStampers = 64u;
	cfg.budgets.maxColliderBudget = 64u;
	cfg.budgets.windHarmonicOctaves = 4u;
	cfg.budgets.maxVramBudgetBytes = 10485760u;
	cfg.trampleAndBlast.gridSpanM = gridSpanM;
	return cfg;
}

void buildFourLevelTree( FoliageAndVegetationSystem& sys, uint32_t instanceIdx, uint32_t baseNodeIdx ) {
	// Level 0: Trunk (vertical, very stiff)
	PivotHierarchyNodeGpu trunk{};
	trunk.pivotX = 0.0f;
	trunk.pivotY = 0.0f;
	trunk.pivotZ = 0.0f;
	trunk.extentM = 4.5f;
	trunk.axisX = 0.0f;
	trunk.axisY = 0.0f;
	trunk.axisZ = 1.0f;
	trunk.bendStiffnessEI = 250000.0f;
	trunk.hierarchyLevel = kPivotLevelTrunk;
	trunk.parentIndex = kFoliageInvalidParentIndex;
	trunk.massKg = 180.0f;
	trunk.phaseSeed = 0.25f;
	need( sys.addPivotNode( trunk ), "addPivotNode trunk failed" );

	// Level 1: Primary bough extending along +X, slightly upward
	PivotHierarchyNodeGpu bough{};
	bough.pivotX = 0.0f;
	bough.pivotY = 0.0f;
	bough.pivotZ = 3.2f;
	bough.extentM = 2.4f;
	bough.axisX = 0.9766f;
	bough.axisY = 0.0f;
	bough.axisZ = 0.2149f;
	bough.bendStiffnessEI = 4200.0f;
	bough.hierarchyLevel = kPivotLevelPrimaryBough;
	bough.parentIndex = baseNodeIdx + 0u;
	bough.massKg = 22.0f;
	bough.phaseSeed = 0.70f;
	need( sys.addPivotNode( bough ), "addPivotNode bough failed" );

	// Level 2: Twig attached at bough tip
	PivotHierarchyNodeGpu twig{};
	twig.pivotX = 2.34f;
	twig.pivotY = 0.0f;
	twig.pivotZ = 3.72f;
	twig.extentM = 0.90f;
	twig.axisX = 0.9750f;
	twig.axisY = 0.1000f;
	twig.axisZ = 0.1984f;
	twig.bendStiffnessEI = 65.0f;
	twig.hierarchyLevel = kPivotLevelTwig;
	twig.parentIndex = baseNodeIdx + 1u;
	twig.massKg = 1.6f;
	twig.phaseSeed = 1.40f;
	need( sys.addPivotNode( twig ), "addPivotNode twig failed" );

	// Level 3: Leaf card attached at twig tip
	PivotHierarchyNodeGpu leaf{};
	leaf.pivotX = 3.22f;
	leaf.pivotY = 0.09f;
	leaf.pivotZ = 3.90f;
	leaf.extentM = 0.28f;
	leaf.axisX = 0.9600f;
	leaf.axisY = 0.1500f;
	leaf.axisZ = 0.2364f;
	leaf.bendStiffnessEI = 0.80f;
	leaf.hierarchyLevel = kPivotLevelLeafCard;
	leaf.parentIndex = baseNodeIdx + 2u;
	leaf.massKg = 0.06f;
	leaf.phaseSeed = 2.35f;
	need( sys.addPivotNode( leaf ), "addPivotNode leaf failed" );

	// Representative tip vertices for each hierarchy level (0=trunk, 1=bough, 2=twig, 3=leaf)
	PivotVertexInputGpu vTrunk{};
	vTrunk.restX = 0.0f;
	vTrunk.restY = 0.0f;
	vTrunk.restZ = 4.2f;
	vTrunk.bendWeight01 = 1.0f;
	vTrunk.normalX = 1.0f;
	vTrunk.normalY = 0.0f;
	vTrunk.normalZ = 0.0f;
	vTrunk.flutterPhase = 0.0f;
	vTrunk.nodeIndex = baseNodeIdx + 0u;
	vTrunk.instanceIndex = instanceIdx;
	need( sys.addVertex( vTrunk ), "addVertex trunk failed" );

	PivotVertexInputGpu vBough{};
	vBough.restX = 2.34f;
	vBough.restY = 0.0f;
	vBough.restZ = 3.72f;
	vBough.bendWeight01 = 1.0f;
	vBough.normalX = 0.0f;
	vBough.normalY = 0.0f;
	vBough.normalZ = 1.0f;
	vBough.flutterPhase = 0.1f;
	vBough.nodeIndex = baseNodeIdx + 1u;
	vBough.instanceIndex = instanceIdx;
	need( sys.addVertex( vBough ), "addVertex bough failed" );

	PivotVertexInputGpu vTwig{};
	vTwig.restX = 3.22f;
	vTwig.restY = 0.09f;
	vTwig.restZ = 3.90f;
	vTwig.bendWeight01 = 1.0f;
	vTwig.normalX = 0.0f;
	vTwig.normalY = 0.0f;
	vTwig.normalZ = 1.0f;
	vTwig.flutterPhase = 0.35f;
	vTwig.nodeIndex = baseNodeIdx + 2u;
	vTwig.instanceIndex = instanceIdx;
	need( sys.addVertex( vTwig ), "addVertex twig failed" );

	PivotVertexInputGpu vLeaf{};
	vLeaf.restX = 3.49f;
	vLeaf.restY = 0.13f;
	vLeaf.restZ = 3.97f;
	vLeaf.bendWeight01 = 1.0f;
	vLeaf.normalX = 0.0f;
	vLeaf.normalY = 0.0f;
	vLeaf.normalZ = 1.0f;
	vLeaf.flutterPhase = 0.85f;
	vLeaf.nodeIndex = baseNodeIdx + 3u;
	vLeaf.instanceIndex = instanceIdx;
	need( sys.addVertex( vLeaf ), "addVertex leaf failed" );
}

// ============================================================================
// Suite 0: ABI static_asserts, Mirrored Config, Upward Overrides, 6 Negative
//          Controls, Zero-Cost Disabled Path & VRAM Audit
// ============================================================================
void testSuite0AbiConfigOverridesZeroCostAndVram( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
												  id<MTLLibrary> lib,
												  const std::filesystem::path& orraRoot ) {
	// Exact GPU POD ABI assertions.
	static_assert( sizeof( PivotHierarchyNodeGpu ) == 48u );
	static_assert( sizeof( FoliageInstanceGpu ) == 64u );
	static_assert( sizeof( TrampleCellGpu ) == 32u );
	static_assert( sizeof( TrampleStamperGpu ) == 32u );
	static_assert( sizeof( BotanicalShadingSample ) == 32u );
	static_assert( sizeof( FoliageUniforms ) == 160u );
	static_assert( sizeof( FoliagePhysicsParams ) == 96u );
	static_assert( sizeof( FoliageFireEnvCellGpu ) == 16u );
	static_assert( sizeof( PivotVertexInputGpu ) == 48u );
	static_assert( sizeof( PivotVertexOutputGpu ) == 32u );
	static_assert( sizeof( OctahedralImpostorSampleGpu ) == 16u );

	// TrampleStamperGpu bit-packing round-trip proof.
	const TrampleStamperGpu st =
		makeTrampleStamper( 1.5f, -2.25f, 0.1f, 1.25f, -3.5f, 4.25f, 0.78f, 2.5f, 890.0f,
							kStamperFlagFootstep | kStamperFlagPermanentCrush | kStamperFlagHeatSource );
	need( std::fabs( stamperVelX( st ) - ( -3.5f ) ) < 1.0e-3f &&
			  std::fabs( stamperVelY( st ) - 4.25f ) < 1.0e-3f,
		  "TrampleStamperGpu FP16 velocity round-trip mismatch" );
	need( std::fabs( stamperCrushStrength( st ) - 0.78f ) < 1.0e-4f,
		  "TrampleStamperGpu unorm16 crushStrength round-trip mismatch" );
	need( ( stamperFlags( st ) & ( kStamperFlagActive | kStamperFlagFootstep | kStamperFlagPermanentCrush |
								   kStamperFlagHeatSource ) ) ==
			  ( kStamperFlagActive | kStamperFlagFootstep | kStamperFlagPermanentCrush |
				kStamperFlagHeatSource ),
		  "TrampleStamperGpu flags round-trip mismatch" );

	// Engine config file verification.
	const std::filesystem::path engineCfgPath =
		orraRoot / "Engine/Config/World/Foliage/foliage_and_vegetation_engine_config.json";
	const std::string engineCfgRaw = readFileBytes( engineCfgPath );
	need( !engineCfgRaw.empty(),
		  "Engine foliage_and_vegetation_engine_config.json must be non-empty" );

	// Load default config via ConfigRegistry.
	ConfigRegistry reg( orraRoot );
	auto cfgRes = FoliageAndVegetationConfig::loadDefaultConfig( reg );
	need( bool( cfgRes ), "Failed loading default foliage_and_vegetation_engine_config.json: " +
							  ( cfgRes ? std::string{} : cfgRes.error().format() ) );
	const FoliageAndVegetationConfig& defaultCfg = *cfgRes.value();
	need( defaultCfg.enabled && defaultCfg.isValid(), "Default config must be enabled and valid" );
	need( defaultCfg.budgets.maxFoliageInstances == 16384u && defaultCfg.budgets.trampleGridDim == 128u &&
			  defaultCfg.budgets.windHarmonicOctaves == 4u && defaultCfg.budgets.maxColliderBudget == 1024u,
		  "Unexpected default config budget values" );

	// Upward overrides verification via programmatic JSON override layer.
	ConfigRegistry ovReg( orraRoot );
	ovReg.setEngineOverrideJson(
		"World/Foliage/FoliageAndVegetationEngine",
		R"({
			"budgets": {
				"max_foliage_instances": 65536,
				"max_pivot_nodes": 16384,
				"max_evaluated_vertices": 131072,
				"trample_grid_dim": 256,
				"max_trample_stampers": 1024,
				"max_collider_budget": 4096,
				"wind_harmonic_octaves": 8,
				"max_vram_budget_bytes": 67108864
			},
			"lod_and_impostor": {
				"cull_distance_m": 450.0
			}
		})" );
	auto ovRes = FoliageAndVegetationConfig::loadDefaultConfig( ovReg );
	need( bool( ovRes ),
		  "Upward override config failed: " + ( ovRes ? std::string{} : ovRes.error().format() ) );
	const FoliageAndVegetationConfig& ovCfg = *ovRes.value();
	need( ovCfg.budgets.maxFoliageInstances == 65536u && ovCfg.budgets.trampleGridDim == 256u &&
			  ovCfg.budgets.maxColliderBudget == 4096u && ovCfg.budgets.windHarmonicOctaves == 8u &&
			  ovCfg.budgets.maxVramBudgetBytes == 67108864u &&
			  std::fabs( ovCfg.lodAndImpostor.cullDistanceM - 450.0f ) < 1.0e-3f,
		  "Upward overrides did not take effect" );

	// Negative control 1: unknown key rejected.
	const std::string badUnknownJson =
		replaceOnce( engineCfgRaw, "\"enabled\": true,", "\"enabled\": true, \"rogue_policy_cap\": 999," );
	auto nc1 = reg.loadFromMemory<FoliageAndVegetationConfig>( "Test/FoliageUnknownKey", badUnknownJson );
	need( !nc1 && nc1.error().code == ConfigErrorCode::UnknownKey,
		  "Negative control 1 failed: unknown key was not rejected" );

	// Negative control 2: schema_version mismatch rejected.
	const std::string badSchemaJson =
		replaceOnce( engineCfgRaw, "\"schema_version\": 1,", "\"schema_version\": 2," );
	auto nc2 = reg.loadFromMemory<FoliageAndVegetationConfig>( "Test/FoliageSchemaVer", badSchemaJson );
	need( !nc2 && nc2.error().code == ConfigErrorCode::SchemaVersionMismatch,
		  "Negative control 2 failed: wrong schema_version was not rejected" );

	// Negative control 3: missing required key rejected.
	const std::string badMissingJson =
		replaceOnce( engineCfgRaw, "    \"max_collider_budget\": 1024,\n", "" );
	auto nc3 = reg.loadFromMemory<FoliageAndVegetationConfig>( "Test/FoliageMissingKey", badMissingJson );
	need( !nc3 && nc3.error().code == ConfigErrorCode::MissingRequiredKey,
		  "Negative control 3 failed: missing required key was not rejected" );

	// Negative control 4: invalid LOD ordering (impostor_full <= impostor_start) rejected.
	const std::string badLodJson =
		replaceOnce( engineCfgRaw, "\"impostor_full_distance_m\": 75.0,", "\"impostor_full_distance_m\": 40.0," );
	auto nc4 = reg.loadFromMemory<FoliageAndVegetationConfig>( "Test/FoliageBadLod", badLodJson );
	need( !nc4 && nc4.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 4 failed: invalid LOD distance ordering was not rejected" );

	// Negative control 5: invalid fire ignition temp (<= ambient temp) rejected.
	const std::string badFireJson =
		replaceOnce( engineCfgRaw, "\"ignition_temp_k\": 570.0,", "\"ignition_temp_k\": 280.0," );
	auto nc5 = reg.loadFromMemory<FoliageAndVegetationConfig>( "Test/FoliageBadFireTemp", badFireJson );
	need( !nc5 && nc5.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 5 failed: ignition_temp_k <= ambient_temp_k was not rejected" );

	// Negative control 6: invalid wind_harmonic_octaves == 0 rejected.
	const std::string badOctaveJson =
		replaceOnce( engineCfgRaw, "\"wind_harmonic_octaves\": 4,", "\"wind_harmonic_octaves\": 0," );
	auto nc6 = reg.loadFromMemory<FoliageAndVegetationConfig>( "Test/FoliageZeroOctaves", badOctaveJson );
	need( !nc6 && nc6.error().code == ConfigErrorCode::RangeViolation,
		  "Negative control 6 failed: wind_harmonic_octaves == 0 was not rejected" );

	// Zero-cost disabled path verification (CPU + GPU).
	FoliageAndVegetationConfig disabledCfg = defaultCfg;
	disabledCfg.enabled = false;
	need( disabledCfg.estimateGpuVramBytes() == 0ull, "Disabled config VRAM estimate must be 0" );

	FoliageAndVegetationSystem disabledSys;
	disabledSys.init( disabledCfg );
	need( !disabledSys.isEnabled() && disabledSys.cpuAllocatedBytes() == 0u,
		  "Disabled CPU system must allocate 0 bytes" );
	disabledSys.stepTrampleAndFireCpu( 1.0f / 60.0f );
	disabledSys.evaluatePivotVerticesCpu();
	disabledSys.evaluateImpostorAndSssCpu();

	FoliageAndVegetationGpuEngine disabledGpu;
	disabledGpu.init( gpu, queue, lib, disabledCfg );
	need( !disabledGpu.isEnabled() && disabledGpu.vramBytesAllocated() == 0ull,
		  "Disabled GPU engine must allocate 0 VRAM bytes" );
	need( disabledGpu.dispatchStepTrampleAndFire( disabledSys.buildUniforms( 0.016f ),
												  disabledSys.buildPhysicsParams() ) == 0.0,
		  "Disabled GPU dispatch must be zero-cost no-op" );

	// Live GPU VRAM audit on full default config (< 10 MiB and >= 10x leaner than UE 5.9 128 MiB).
	const FoliageMemoryFootprint fp = defaultCfg.computeMemoryFootprint();
	FoliageAndVegetationGpuEngine defaultGpu;
	defaultGpu.init( gpu, queue, lib, defaultCfg );
	const uint64_t liveVram = defaultGpu.vramBytesAllocated();
	need( liveVram == fp.totalGpuBytes, "GPU VRAM estimate mismatch vs live MTLBuffer lengths" );
	need( liveVram < ( 10ull * 1024ull * 1024ull ), "Default foliage GPU VRAM must be strictly < 10 MiB" );
	need( fp.savingsRatioVsUe >= 10.0, "Default foliage VRAM must be >= 10x leaner than UE 5.9 baseline" );

	std::printf( "[Suite 0 PASS] ABI exact, engine config valid, upward overrides + 6 negative controls OK, "
				 "disabled=0 B, live VRAM=%.2f MiB (%.1fx leaner than UE 5.9)\n",
				 static_cast<double>( liveVram ) / ( 1024.0 * 1024.0 ), fp.savingsRatioVsUe );
}

// ============================================================================
// Suite 1: 4-Level Hierarchical Pivot-Painter Wind, Snow Droop & Vortex Pull
// ============================================================================
void testSuite1HierarchicalPivotWindSnowAndVortex() {
	FoliageAndVegetationSystem sys;
	sys.init( makeCompactTestConfig( 16u, 16.0f ) );

	FoliageInstanceGpu tree{};
	tree.worldX = 0.0f;
	tree.worldY = 0.0f;
	tree.worldZ = 0.0f;
	tree.scale = 1.0f;
	tree.yawRad = 0.0f;
	tree.speciesId = 1u;
	tree.snowLoadKgM2 = 0.0f;
	tree.moisture01 = 0.25f;
	tree.flags = kFoliageInstanceFlagActive | kFoliageInstanceFlagColliderEnabled;
	need( sys.addInstance( tree ), "addInstance failed" );
	buildFourLevelTree( sys, 0u, 0u );

	// 1A: 4-Level hierarchical cascade under crosswind (+Y): leaf > twig > bough > trunk > 0.
	sys.setTimeSec( 1.25f );
	sys.setWind( 0.0f, 14.0f, 0.0f );
	sys.setVortex( 0.0f, 0.0f, 0.0f, 0.0f, 12.0f );
	sys.evaluatePivotVerticesCpu();

	const auto outWind = sys.vertexOutputs();
	need( outWind.size() == 4u, "Expected 4 evaluated hierarchy vertices" );
	const float dTrunk = outWind[0].totalDeflectionM;
	const float dBough = outWind[1].totalDeflectionM;
	const float dTwig = outWind[2].totalDeflectionM;
	const float dLeaf = outWind[3].totalDeflectionM;
	need( dTrunk > 0.02f && dBough > dTrunk && dTwig > dBough && dLeaf > dTwig,
		  "Hierarchy bending cascade failed: expected leaf > twig > bough > trunk > 0" );

	// 1B: Gale wind monotonic deflection sweep (0 -> 5 -> 12 -> 24 -> 40 m/s).
	const std::array<float, 5> windSpeeds{ 0.0f, 5.0f, 12.0f, 24.0f, 40.0f };
	std::array<float, 4> prevDefl{ -1.0f, -1.0f, -1.0f, -1.0f };
	for ( float ws : windSpeeds ) {
		sys.setWind( 0.0f, ws, 0.0f );
		sys.evaluatePivotVerticesCpu();
		const auto vo = sys.vertexOutputs();
		for ( size_t lv = 0u; lv < 4u; ++lv ) {
			if ( ws == 0.0f ) {
				need( vo[lv].totalDeflectionM < 1.0e-5f, "Zero wind must produce zero deflection" );
			} else {
				need( vo[lv].totalDeflectionM > prevDefl[lv],
					  "Wind deflection must increase strictly monotonically with wind speed" );
			}
			prevDefl[lv] = vo[lv].totalDeflectionM;
		}
	}

	// 1C: Static snow-load gravity droop proof (calm wind, snow = 0 -> 20 -> 55 kg/m^2).
	sys.setWind( 0.0f, 0.0f, 0.0f );
	const std::array<float, 3> snowLoads{ 0.0f, 20.0f, 55.0f };
	std::array<float, 3> leafZ{};
	std::array<float, 3> leafDroop{};
	std::array<float, 3> boughZ{};
	for ( size_t i = 0u; i < snowLoads.size(); ++i ) {
		sys.mutableInstance( 0u )->snowLoadKgM2 = snowLoads[i];
		sys.evaluatePivotVerticesCpu();
		const auto vo = sys.vertexOutputs();
		boughZ[i] = vo[1].worldZ;
		leafZ[i] = vo[3].worldZ;
		leafDroop[i] = vo[3].droopAngleRad;
		need( vo[0].droopAngleRad < 1.0e-5f, "Vertical trunk should not droop sideways under symmetric snow" );
	}
	need( boughZ[2] < boughZ[1] && boughZ[1] < boughZ[0] - 0.05f,
		  "Snow load must droop primary bough strictly downward (-Z)" );
	need( leafZ[2] < leafZ[1] && leafZ[1] < leafZ[0] - 0.10f,
		  "Snow load must droop leaf canopy strictly downward (-Z)" );
	need( leafDroop[0] < 1.0e-5f && leafDroop[1] > 0.05f && leafDroop[2] > leafDroop[1],
		  "Snow droop angle must increase strictly with snow load" );

	// 1D: Tornado vortex radial/tangential pull proof.
	sys.mutableInstance( 0u )->snowLoadKgM2 = 0.0f;
	sys.setWind( 0.0f, 0.0f, 0.0f );
	sys.setVortex( 8.0f, 6.0f, 0.0f, 22.0f, 12.0f );
	sys.evaluatePivotVerticesCpu();
	const auto voVortex = sys.vertexOutputs();
	need( voVortex[3].totalDeflectionM > 0.15f && voVortex[3].totalDeflectionM > voVortex[0].totalDeflectionM,
		  "Tornado vortex must pull foliage hierarchy strongly relative to calm air" );
	need( !sys.hasAnyNonFinite(), "Suite 1 produced NaN/Inf" );

	std::printf( "[Suite 1 PASS] 4-level bend (trunk=%.3fm < bough=%.3fm < twig=%.3fm < leaf=%.3fm), "
				 "snow droop dZ=%.3fm (%.2f rad), gale monotonic & vortex=%.3fm OK\n",
				 dTrunk, dBough, dTwig, dLeaf, leafZ[0] - leafZ[2], leafDroop[2],
				 voVortex[3].totalDeflectionM );
}

// ============================================================================
// Suite 2: Trample, Elastic Spring-Back vs Permanent Crush & Blast Flattening
// ============================================================================
void testSuite2TrampleSpringBackAndBlast() {
	FoliageAndVegetationSystem sys;
	sys.init( makeCompactTestConfig( 32u, 16.0f ) ); // 0.5 m per cell, origin (-8, -8)
	sys.setWind( 0.0f, 0.0f, 0.0f );
	sys.resetGrid( 0.35f, 0.20f );

	// 2A: Footstep stamp at world origin (0, 0, 0), radius 2.0 m.
	const TrampleStamperGpu foot =
		makeTrampleStamper( 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.92f, 0.0f, kFoliageAmbientTempKelvin,
							kStamperFlagFootstep | kStamperFlagPermanentCrush );
	need( sys.pushStamper( foot ), "pushStamper foot failed" );

	for ( int i = 0; i < 4; ++i ) {
		sys.stepTrampleAndFireCpu( 1.0f / 60.0f );
	}

	uint32_t footFlattenedCells = 0u;
	uint32_t radialChecked = 0u;
	float minRadialDot = 1.0f;
	for ( uint32_t cy = 0u; cy < 32u; ++cy ) {
		for ( uint32_t cx = 0u; cx < 32u; ++cx ) {
			const auto [wx, wy] = sys.cellWorldCenterXY( cx, cy );
			const float r = std::sqrt( wx * wx + wy * wy );
			const TrampleCellGpu& c = sys.cellAt( cx, cy );
			if ( c.bendMagnitude01 > 0.35f ) {
				++footFlattenedCells;
			}
			if ( r > 0.25f && r < 1.65f ) {
				need( c.bendMagnitude01 > 0.05f, "Footstep inner cell must bend" );
				const float outX = wx / r;
				const float outY = wy / r;
				const float d = c.bendDirX * outX + c.bendDirY * outY;
				minRadialDot = std::min( minRadialDot, d );
				++radialChecked;
			} else if ( r > 2.6f ) {
				need( c.bendMagnitude01 < 1.0e-4f, "Cells well outside footstep radius must remain upright" );
			}
		}
	}
	need( radialChecked >= 12u && minRadialDot > 0.99f,
		  "Footstep grass bend direction must point radially outward from stamp center" );

	// Inspect inner cell (16, 16) at (+0.25, +0.25) -> r = 0.353 m.
	const TrampleCellGpu peakCell = sys.cellAt( 16u, 16u );
	need( peakCell.bendMagnitude01 > 0.70f && peakCell.crushPermanent01 > 0.15f &&
			  peakCell.bendMagnitude01 > peakCell.crushPermanent01 + 0.30f,
		  "Footstep peak cell must exhibit both elastic bend and permanent crush floor" );
	need( peakCell.snowDepthM < 0.18f, "Footstep must compact snow depth" );

	// 2B: Remove footstep stamper and let elastic spring-back settle over 3.0 s (180 frames @ 60 Hz).
	sys.clearStampers();
	for ( int i = 0; i < 180; ++i ) {
		sys.stepTrampleAndFireCpu( 1.0f / 60.0f );
	}
	const TrampleCellGpu settledCell = sys.cellAt( 16u, 16u );
	need( settledCell.bendMagnitude01 < peakCell.bendMagnitude01 - 0.25f,
		  "Elastic grass bend must spring back after footstep leaves" );
	need( settledCell.bendMagnitude01 >= peakCell.crushPermanent01 - 1.0e-4f &&
			  settledCell.bendMagnitude01 <= peakCell.crushPermanent01 + 0.05f,
		  "Permanent crush fraction must remain intact after elastic rebound" );

	// 2C: Blast shockwave flattening wide radius via PhysicalFieldBus PressureImpulseEventGpu bridge.
	sys.resetGrid( 0.35f, 0.0f );
	engine::core::fields::PressureImpulseEventGpu blastEv{};
	blastEv.worldX = 0.0f;
	blastEv.worldY = 0.0f;
	blastEv.worldZ = 0.5f;
	blastEv.overpressurePa = 45000.0f;
	blastEv.impulseDirX = 0.0f;
	blastEv.impulseDirY = 0.0f;
	blastEv.impulseDirZ = 0.0f;
	const TrampleStamperGpu blast = stamperFromPressureImpulse( blastEv, 6.0f );
	need( sys.pushStamper( blast ), "pushStamper blast failed" );
	sys.stepTrampleAndFireCpu( 1.0f / 60.0f );
	sys.stepTrampleAndFireCpu( 1.0f / 60.0f );

	uint32_t blastFlattenedCells = 0u;
	for ( uint32_t cy = 0u; cy < 32u; ++cy ) {
		for ( uint32_t cx = 0u; cx < 32u; ++cx ) {
			if ( sys.cellAt( cx, cy ).bendMagnitude01 > 0.35f ) {
				++blastFlattenedCells;
			}
		}
	}
	need( blastFlattenedCells >= 4u * std::max<uint32_t>( footFlattenedCells, 1u ),
		  "Blast shockwave must flatten a strictly wider radius than a footstep" );

	// 2D: Substepping anti-time-dilation regression proof: 1.0 s at 10 Hz (dt = 0.10 s > 0.05 s)
	// must match 1.0 s at 60 Hz without time dilation (and with 0 steady-state allocations).
	{
		FoliageAndVegetationSystem sys60;
		FoliageAndVegetationSystem sys10;
		const FoliageAndVegetationConfig subCfg = makeCompactTestConfig( 32u, 16.0f );
		sys60.init( subCfg );
		sys10.init( subCfg );
		sys60.setWind( 0.0f, 0.0f, 0.0f );
		sys10.setWind( 0.0f, 0.0f, 0.0f );
		sys60.resetGrid( 0.35f, 0.0f );
		sys10.resetGrid( 0.35f, 0.0f );
		need( sys60.pushStamper( foot ) && sys10.pushStamper( foot ), "pushStamper substep test failed" );
		for ( int i = 0; i < 4; ++i ) {
			sys60.stepTrampleAndFireCpu( 1.0f / 60.0f );
			sys10.stepTrampleAndFireCpu( 1.0f / 60.0f );
		}
		sys60.clearStampers();
		sys10.clearStampers();
		sys60.setTimeSec( 0.0f );
		sys10.setTimeSec( 0.0f );

		uint64_t subAllocs = 0ull;
		{
			ScopedZeroAllocProbe probe;
			for ( int i = 0; i < 60; ++i ) {
				sys60.stepTrampleAndFireCpu( 1.0f / 60.0f );
			}
			for ( int i = 0; i < 10; ++i ) {
				sys10.stepTrampleAndFireCpu( 0.10f );
			}
			subAllocs = probe.allocations();
		}
		need( subAllocs == 0ull, "Substepped 10 Hz trample update performed heap allocations" );
		need( std::fabs( sys60.timeSec() - 1.0f ) < 1.0e-4f && std::fabs( sys10.timeSec() - 1.0f ) < 1.0e-4f,
			  "Substepped timeSec_ failed to advance exact 1.0 s" );
		const float bend60 = sys60.cellAt( 16u, 16u ).bendMagnitude01;
		const float bend10 = sys10.cellAt( 16u, 16u ).bendMagnitude01;
		need( std::fabs( bend10 - bend60 ) < 0.025f,
			  "10 Hz substepped spring-back diverged from 60 Hz (time dilation detected)" );
	}
	need( !sys.hasAnyNonFinite(), "Suite 2 produced NaN/Inf" );

	std::printf( "[Suite 2 PASS] Footstep radial dot>=%.4f, spring-back %.3f->%.3f (perm=%.3f), "
				 "blast flattened %u cells vs foot %u cells OK\n",
				 minRadialDot, peakCell.bendMagnitude01, settledCell.bendMagnitude01,
				 peakCell.crushPermanent01, blastFlattenedCells, footFlattenedCells );
}

// ============================================================================
// Suite 3: Octahedral Impostor Round-Trip, Smooth Crossfade LOD & Backlit SSS
// ============================================================================
void testSuite3OctahedralImpostorLodAndBacklitSss() {
	// 3A: Exhaustive upper-hemisphere octahedral round-trip proof (maxAngleErr < 1e-4 rad).
	float maxAngleErrRad = 0.0f;
	uint32_t testedDirs = 0u;
	for ( int elIdx = 0; elIdx <= 18; ++elIdx ) {
		const float elRad = ( static_cast<float>( elIdx ) / 18.0f ) * ( 0.5f * kFoliagePi );
		const float cosEl = std::cos( elRad );
		const float sinEl = std::sin( elRad );
		for ( int azIdx = 0; azIdx < 36; ++azIdx ) {
			const float azRad = ( static_cast<float>( azIdx ) / 36.0f ) * kFoliageTwoPi;
			const float dx = cosEl * std::cos( azRad );
			const float dy = cosEl * std::sin( azRad );
			const float dz = sinEl;

			float u = 0.0f;
			float v = 0.0f;
			encodeOctahedralHemisphere( dx, dy, dz, u, v );
			need( u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f,
				  "Octahedral UV out of [0, 1]^2 bounds" );

			float rx = 0.0f;
			float ry = 0.0f;
			float rz = 0.0f;
			decodeOctahedralHemisphere( u, v, rx, ry, rz );
			need( rz >= 0.0f, "Decoded octahedral hemisphere direction must have z >= 0" );
			const float rLen = std::sqrt( rx * rx + ry * ry + rz * rz );
			need( std::fabs( rLen - 1.0f ) < 1.0e-5f, "Decoded octahedral direction must be unit length" );
			// Exact numerically stable angle atan2(|d x r|, d . r) in double precision
			// (avoids float32 acos(1 - eps) ~= sqrt(2*ulp) ~= 4.9e-4 rad cancellation).
			const double cx = static_cast<double>( dy ) * static_cast<double>( rz ) -
							  static_cast<double>( dz ) * static_cast<double>( ry );
			const double cy = static_cast<double>( dz ) * static_cast<double>( rx ) -
							  static_cast<double>( dx ) * static_cast<double>( rz );
			const double cz = static_cast<double>( dx ) * static_cast<double>( ry ) -
							  static_cast<double>( dy ) * static_cast<double>( rx );
			const double crossNorm = std::sqrt( cx * cx + cy * cy + cz * cz );
			const double dotVal = static_cast<double>( dx ) * static_cast<double>( rx ) +
								  static_cast<double>( dy ) * static_cast<double>( ry ) +
								  static_cast<double>( dz ) * static_cast<double>( rz );
			const float angleErr = static_cast<float>( std::atan2( crossNorm, dotVal ) );
			maxAngleErrRad = std::max( maxAngleErrRad, angleErr );
			++testedDirs;
		}
	}
	need( maxAngleErrRad < 1.0e-4f, "Octahedral hemisphere round-trip angular error exceeded 1e-4 rad" );

	// 3B: Smooth Crossfade LOD progression (Mesh -> Crossfade -> Impostor -> Culled) & collider cap.
	FoliageAndVegetationConfig lodCfg = makeCompactTestConfig( 16u, 16.0f );
	lodCfg.budgets.maxColliderBudget = 2u;
	FoliageAndVegetationSystem sys;
	sys.init( lodCfg );
	sys.setCamera( 0.0f, 0.0f, 2.0f );
	sys.setSun( 0.0f, 1.0f, 0.25f, 1.0f );

	const std::array<float, 6> dists{ 10.0f, 15.0f, 20.0f, 60.0f, 120.0f, 250.0f };
	// Prepend an INACTIVE mesh-range instance with collider flag set: it must NOT consume a collider slot!
	{
		FoliageInstanceGpu inactiveInst{};
		inactiveInst.worldX = 0.0f;
		inactiveInst.worldY = 8.0f;
		inactiveInst.worldZ = 2.0f;
		inactiveInst.scale = 1.0f;
		inactiveInst.flags = kFoliageInstanceFlagColliderEnabled; // intentionally NOT Active!
		need( sys.addInstance( inactiveInst ), "addInstance inactive LOD failed" );
	}
	for ( float d : dists ) {
		FoliageInstanceGpu inst{};
		inst.worldX = 0.0f;
		inst.worldY = d;
		inst.worldZ = 2.0f;
		inst.scale = 1.0f;
		inst.yawRad = 0.0f;
		inst.moisture01 = 0.20f;
		inst.burnState01 = 0.0f;
		inst.leafThicknessMm = 0.35f;
		inst.flags = kFoliageInstanceFlagActive | kFoliageInstanceFlagColliderEnabled;
		need( sys.addInstance( inst ), "addInstance LOD failed" );
	}
	sys.evaluateImpostorAndSssCpu();
	const auto sh = sys.shadingSamples();
	const auto imp = sys.impostorSamples();
	need( imp[1].lodStage == kFoliageLodMesh && sh[1].impostorBlendWeight < 1.0e-4f && sh[1].visibility01 > 0.999f,
		  "Near foliage must be full 3D mesh" );
	need( imp[4].lodStage == kFoliageLodCrossfade && sh[4].impostorBlendWeight > 0.1f &&
			  sh[4].impostorBlendWeight < 0.9f && sh[4].visibility01 > 0.999f,
		  "Mid-range foliage must smoothly crossfade between mesh and impostor" );
	need( imp[5].lodStage == kFoliageLodImpostor && sh[5].impostorBlendWeight > 0.999f &&
			  sh[5].visibility01 > 0.999f,
		  "Far foliage must use full octahedral impostor" );
	need( imp[6].lodStage == kFoliageLodCulled && sh[6].visibility01 < 1.0e-4f,
		  "Beyond-cull foliage must be culled cleanly" );
	need( sys.activeColliderIndices().size() == 2u && sys.activeColliderIndices()[0] == 1u &&
			  sys.activeColliderIndices()[1] == 2u,
		  "Active collider list must skip inactive instances and respect max_collider_budget" );

	// 3C: Backlit Botanical Beer-Lambert Chlorophyll SSS proof (sun behind leaf peaks transmission).
	FoliageAndVegetationSystem sssSys;
	sssSys.init( makeCompactTestConfig( 16u, 16.0f ) );
	sssSys.setCamera( 0.0f, -10.0f, 2.0f );

	FoliageInstanceGpu healthyLeaf{};
	healthyLeaf.worldX = 0.0f;
	healthyLeaf.worldY = 0.0f;
	healthyLeaf.worldZ = 2.0f;
	healthyLeaf.moisture01 = 0.10f;
	healthyLeaf.burnState01 = 0.0f;
	healthyLeaf.leafThicknessMm = 0.35f;
	healthyLeaf.flags = kFoliageInstanceFlagActive;

	FoliageInstanceGpu wetLeaf = healthyLeaf;
	wetLeaf.moisture01 = 0.92f;

	FoliageInstanceGpu charredLeaf = healthyLeaf;
	charredLeaf.burnState01 = 0.90f;

	need( sssSys.addInstance( healthyLeaf ) && sssSys.addInstance( wetLeaf ) &&
			  sssSys.addInstance( charredLeaf ),
		  "addInstance SSS failed" );

	// Sun directly behind leaf (+Y), viewer at -Y looking toward +Y -> V = (0, -1, 0), L = (0, +1, 0).
	sssSys.setSun( 0.0f, 1.0f, 0.05f, 1.2f );
	sssSys.evaluateImpostorAndSssCpu();
	const BotanicalShadingSample backlitHealthy = sssSys.shadingSamples()[0];
	const BotanicalShadingSample backlitWet = sssSys.shadingSamples()[1];
	const BotanicalShadingSample backlitCharred = sssSys.shadingSamples()[2];

	// Sun perpendicular (+X).
	sssSys.setSun( 1.0f, 0.0f, 0.05f, 1.2f );
	sssSys.evaluateImpostorAndSssCpu();
	const BotanicalShadingSample sidelitHealthy = sssSys.shadingSamples()[0];

	// Sun in front of leaf (same side as camera, -Y).
	sssSys.setSun( 0.0f, -1.0f, 0.05f, 1.2f );
	sssSys.evaluateImpostorAndSssCpu();
	const BotanicalShadingSample frontlitHealthy = sssSys.shadingSamples()[0];

	need( backlitHealthy.backlitSssG > 5.0f * frontlitHealthy.backlitSssG &&
			  backlitHealthy.backlitSssG > 3.0f * sidelitHealthy.backlitSssG,
		  "Botanical SSS transmission must peak strongly when sun is behind leaf" );
	need( backlitHealthy.backlitSssG > backlitHealthy.backlitSssR &&
			  backlitHealthy.backlitSssR > backlitHealthy.backlitSssB && backlitHealthy.backlitSssB > 0.01f,
		  "Beer-Lambert chlorophyll transmission must favor green > red > blue" );
	need( backlitWet.wetnessSpecularBoost > 5.0f * backlitHealthy.wetnessSpecularBoost,
		  "Wet foliage must boost cuticle specular reflection" );
	need( backlitCharred.charDarkening > 0.70f &&
			  backlitCharred.backlitSssG < 0.30f * backlitHealthy.backlitSssG,
		  "Charred foliage must darken albedo and suppress translucent SSS" );
	need( !sssSys.hasAnyNonFinite(), "Suite 3 produced NaN/Inf" );

	std::printf( "[Suite 3 PASS] Octahedral %u dirs maxAngleErr=%.2e rad, LOD stages OK, "
				 "SSS backlit G=%.3f vs side=%.3f vs front=%.3f (R=%.3f G=%.3f B=%.3f) OK\n",
				 testedDirs, maxAngleErrRad, backlitHealthy.backlitSssG, sidelitHealthy.backlitSssG,
				 frontlitHealthy.backlitSssG, backlitHealthy.backlitSssR, backlitHealthy.backlitSssG,
				 backlitHealthy.backlitSssB );
}

// ============================================================================
// Suite 4: Dry-vs-Wet Rothermel Wind-Advected Fire Propagation Proof
// ============================================================================
void testSuite4DryVsWetFirePropagation() {
	const uint32_t kDim = 32u;
	const uint32_t kIgniteX = 10u;
	const uint32_t kIgniteY = 16u;

	// 4A: Dry grass (moisture = 0.06) under strong +X wind (12 m/s).
	FoliageAndVegetationSystem drySys;
	drySys.init( makeCompactTestConfig( kDim, 16.0f ) );
	drySys.setWeather( kFoliageAmbientTempKelvin, 0.06f, 0.0f );
	drySys.setWind( 12.0f, 0.0f, 0.0f );
	drySys.resetGrid( 0.06f, 0.0f );

	const auto [igX, igY] = drySys.cellWorldCenterXY( kIgniteX, kIgniteY );
	const TrampleStamperGpu igniter =
		makeTrampleStamper( igX, igY, 0.0f, 0.85f, 0.0f, 0.0f, 0.0f, 0.0f, 1080.0f, kStamperFlagHeatSource );
	need( drySys.pushStamper( igniter ), "pushStamper dry igniter failed" );
	for ( int i = 0; i < 15; ++i ) {
		drySys.stepTrampleAndFireCpu( 1.0f / 30.0f );
	}
	drySys.clearStampers();
	for ( int i = 0; i < 150; ++i ) {
		drySys.stepTrampleAndFireCpu( 1.0f / 30.0f );
	}

	uint32_t dryDownwindScorched = 0u;
	uint32_t maxDownwindReach = 0u;
	uint32_t maxUpwindReach = 0u;
	for ( uint32_t cx = 0u; cx < kDim; ++cx ) {
		const TrampleCellGpu& c = drySys.cellAt( cx, kIgniteY );
		if ( c.scorchChar01 > 0.05f ) {
			if ( cx > kIgniteX ) {
				++dryDownwindScorched;
				maxDownwindReach = std::max( maxDownwindReach, cx - kIgniteX );
			} else if ( cx < kIgniteX ) {
				maxUpwindReach = std::max( maxUpwindReach, kIgniteX - cx );
			}
		}
	}
	need( dryDownwindScorched >= 5u && maxDownwindReach > maxUpwindReach + 2u,
		  "Dry grass fire must propagate rapidly downwind (+X) strictly farther than upwind" );

	// 4B: Rain-soaked grass (moisture = 0.90, rain = 12 mm/hr), identical igniter & wind.
	FoliageAndVegetationSystem wetSys;
	wetSys.init( makeCompactTestConfig( kDim, 16.0f ) );
	wetSys.setWeather( kFoliageAmbientTempKelvin, 0.90f, 12.0f );
	wetSys.setWind( 12.0f, 0.0f, 0.0f );
	wetSys.resetGrid( 0.90f, 0.0f );

	need( wetSys.pushStamper( igniter ), "pushStamper wet igniter failed" );
	for ( int i = 0; i < 15; ++i ) {
		wetSys.stepTrampleAndFireCpu( 1.0f / 30.0f );
	}
	wetSys.clearStampers();
	for ( int i = 0; i < 150; ++i ) {
		wetSys.stepTrampleAndFireCpu( 1.0f / 30.0f );
	}

	uint32_t wetIgnitedCells = 0u;
	float maxWetScorch = 0.0f;
	float minWetFuel = 1.0f;
	for ( uint32_t cy = 0u; cy < kDim; ++cy ) {
		for ( uint32_t cx = 0u; cx < kDim; ++cx ) {
			const TrampleCellGpu& c = wetSys.cellAt( cx, cy );
			const FoliageFireEnvCellGpu& fe = wetSys.fireEnvAt( cx, cy );
			if ( ( fe.cellFlags & kFireCellFlagIgnited ) != 0u ) {
				++wetIgnitedCells;
			}
			maxWetScorch = std::max( maxWetScorch, c.scorchChar01 );
			minWetFuel = std::min( minWetFuel, fe.fuelRemaining01 );
		}
	}
	need( wetIgnitedCells == 0u && maxWetScorch < 1.0e-4f && minWetFuel > 0.999f,
		  "Rain-soaked grass (moisture=0.90) must completely resist ignition and fire spread" );

	// 4C: Disabling trample deformation (kFoliageUniformFlagEnableTrample == 0) must NOT suppress thermal fire ignition!
	{
		FoliageAndVegetationSystem fireOnlySys;
		fireOnlySys.init( makeCompactTestConfig( kDim, 16.0f ) );
		fireOnlySys.setFeatureFlags( kFoliageUniformFlagEnableFire | kFoliageUniformFlagEnableWind );
		fireOnlySys.setWeather( kFoliageAmbientTempKelvin, 0.06f, 0.0f );
		fireOnlySys.setWind( 12.0f, 0.0f, 0.0f );
		fireOnlySys.resetGrid( 0.06f, 0.0f );
		const TrampleStamperGpu suppressedFoot = makeTrampleStamper(
			igX, igY, 0.0f, 1.5f, 0.0f, 0.0f, 0.90f, 0.0f, kFoliageAmbientTempKelvin,
			kStamperFlagFootstep | kStamperFlagPermanentCrush );
		need( fireOnlySys.pushStamper( igniter ) && fireOnlySys.pushStamper( suppressedFoot ),
			  "pushStamper fireOnly stampers failed" );
		for ( int i = 0; i < 15; ++i ) {
			fireOnlySys.stepTrampleAndFireCpu( 1.0f / 30.0f );
		}
		fireOnlySys.clearStampers();
		for ( int i = 0; i < 150; ++i ) {
			fireOnlySys.stepTrampleAndFireCpu( 1.0f / 30.0f );
		}
		need( fireOnlySys.cellAt( kIgniteX, kIgniteY ).scorchChar01 > 0.10f &&
				  fireOnlySys.cellAt( kIgniteX + 2u, kIgniteY ).scorchChar01 > 0.05f,
			  "Thermal fire ignition must remain active even when trample deformation flag is disabled" );
		need( fireOnlySys.cellAt( kIgniteX, kIgniteY ).bendMagnitude01 < 1.0e-5f,
			  "Disabled trample flag must suppress mechanical grass bending" );
	}
	need( !drySys.hasAnyNonFinite() && !wetSys.hasAnyNonFinite(), "Suite 4 produced NaN/Inf" );

	std::printf( "[Suite 4 PASS] Dry fire downwind reach=%u cells vs upwind=%u cells (scorched=%u), "
				 "wet(0.90) ignited=%u maxScorch=%.4f minFuel=%.4f OK\n",
				 maxDownwindReach, maxUpwindReach, dryDownwindScorched, wetIgnitedCells, maxWetScorch,
				 minWetFuel );
}

// ============================================================================
// Suite 5: Live Metal 3.1 GPU Execution, CPU <-> GPU Parity (< 1e-4),
//          0 Steady-State Heap Allocations & 0 NaN/Inf
// ============================================================================
void testSuite5LiveGpuParityZeroAllocsAndFiniteness( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													 id<MTLLibrary> lib ) {
	const FoliageAndVegetationConfig cfg = makeCompactTestConfig( 64u, 32.0f );

	FoliageAndVegetationSystem cpuSys;
	cpuSys.init( cfg );
	cpuSys.setTimeSec( 0.75f );
	cpuSys.setWind( 11.5f, 4.2f, 0.5f );
	cpuSys.setVortex( 6.0f, -5.0f, 0.0f, 16.0f, 10.0f );
	cpuSys.setCamera( -12.0f, -18.0f, 4.5f );
	cpuSys.setSun( 0.35f, 0.85f, 0.38f, 1.35f );
	cpuSys.setWeather( kFoliageAmbientTempKelvin, 0.12f, 0.0f );
	cpuSys.resetGrid( 0.12f, 0.08f );

	// Add wet firebreak stripe in the right half of grid for mixed dry/wet GPU parity coverage.
	for ( uint32_t cy = 0u; cy < 64u; ++cy ) {
		for ( uint32_t cx = 42u; cx < 64u; ++cx ) {
			cpuSys.setCellMoisture( cx, cy, 0.88f );
		}
	}

	// Add diverse stampers: footstep, vehicle wheel, blast shockwave, thermal igniter.
	need( cpuSys.pushStamper( makeTrampleStamper( -4.0f, -2.0f, 0.0f, 1.8f, 1.5f, 0.4f, 0.85f, 0.0f,
												  kFoliageAmbientTempKelvin,
												  kStamperFlagFootstep | kStamperFlagPermanentCrush ) ),
		  "pushStamper 0 failed" );
	need( cpuSys.pushStamper( makeTrampleStamper( 2.0f, 5.0f, 0.0f, 2.4f, 6.0f, -1.5f, 0.95f, 0.0f,
												  kFoliageAmbientTempKelvin,
												  kStamperFlagVehicleWheel | kStamperFlagSnowPlow ) ),
		  "pushStamper 1 failed" );
	need( cpuSys.pushStamper( makeTrampleStamper( -7.5f, 6.0f, 0.0f, 5.2f, 0.0f, 0.0f, 0.0f, 5.5f,
												  kFoliageAmbientTempKelvin, kStamperFlagBlastWave ) ),
		  "pushStamper 2 failed" );
	const auto [igX, igY] = cpuSys.cellWorldCenterXY( 24u, 32u );
	need( cpuSys.pushStamper( makeTrampleStamper( igX, igY, 0.0f, 1.1f, 0.0f, 0.0f, 0.0f, 0.0f, 1050.0f,
												  kStamperFlagHeatSource ) ),
		  "pushStamper 3 failed" );

	// Populate 16 multi-level trees spanning Mesh, Crossfade, Impostor, and Culled distances.
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		FoliageInstanceGpu inst{};
		inst.worldX = -10.0f + static_cast<float>( i ) * 16.0f;
		inst.worldY = -12.0f + static_cast<float>( i ) * 14.0f;
		inst.worldZ = 0.0f;
		inst.scale = 0.85f + 0.04f * static_cast<float>( i );
		inst.yawRad = 0.37f * static_cast<float>( i );
		inst.speciesId = i % 4u;
		inst.snowLoadKgM2 = ( i % 3u == 0u ) ? 38.0f : ( ( i % 3u == 1u ) ? 12.0f : 0.0f );
		inst.moisture01 = 0.05f + 0.06f * static_cast<float>( i );
		inst.burnState01 = ( i % 5u == 0u ) ? 0.65f : 0.0f;
		inst.fuelRemaining01 = 1.0f - inst.burnState01 * 0.7f;
		inst.canopyRadiusM = 2.5f + 0.2f * static_cast<float>( i % 4u );
		inst.leafThicknessMm = 0.25f + 0.05f * static_cast<float>( i % 5u );
		inst.windPhaseSeed = 0.51f * static_cast<float>( i );
		inst.pivotRootIndex = i * 4u;
		inst.flags = kFoliageInstanceFlagActive | kFoliageInstanceFlagColliderEnabled;
		need( cpuSys.addInstance( inst ), "addInstance parity failed" );
		buildFourLevelTree( cpuSys, i, i * 4u );
	}

	// Initialize GPU engine and upload identical initial state.
	FoliageAndVegetationGpuEngine gpuEng;
	gpuEng.init( gpu, queue, lib, cfg );
	need( gpuEng.uploadFromHost( cpuSys ), "uploadFromHost matching forest failed" );

	// Atomic upload rejection proof: uploading a mismatched-grid Forest B (32x32 into 64x64 GPU engine)
	// must fail cleanly and leave Forest A's uploaded GPU instance/vertex state completely intact!
	{
		FoliageAndVegetationSystem mismatchedForest;
		mismatchedForest.init( makeCompactTestConfig( 32u, 16.0f ) );
		FoliageInstanceGpu badTree{};
		badTree.worldX = 999.0f;
		badTree.flags = kFoliageInstanceFlagActive;
		need( mismatchedForest.addInstance( badTree ), "addInstance mismatchedForest failed" );
		need( !gpuEng.uploadFromHost( mismatchedForest ),
			  "uploadFromHost must reject mismatched grid dimensions atomically" );
		need( gpuEng.vertexOutputsSpan().size() == 64u && gpuEng.shadingSamplesSpan().size() == 16u,
			  "Failed mismatched upload must not corrupt previously uploaded Forest A counts" );
	}

	// Step 12 frames identically on CPU and GPU (including a 10 Hz substepped frame to verify GPU/CPU substep parity!).
	const float dt = 1.0f / 30.0f;
	double totalTrampleGpuMs = 0.0;
	for ( int step = 0; step < 12; ++step ) {
		const float stepDt = ( step == 11 ) ? 0.10f : dt;
		const FoliageUniforms uStep = cpuSys.buildUniforms( stepDt );
		const FoliagePhysicsParams pStep = cpuSys.buildPhysicsParams();
		totalTrampleGpuMs += gpuEng.dispatchStepTrampleAndFire( uStep, pStep );
		cpuSys.stepTrampleAndFireCpu( stepDt );
	}

	// Evaluate Pass 1 (Pivot-Painter vertices) and Pass 2 (Impostor + SSS) identically on CPU and GPU.
	const FoliageUniforms uEval = cpuSys.buildUniforms( 0.0f );
	const FoliagePhysicsParams pEval = cpuSys.buildPhysicsParams();
	const double pivotGpuMs = gpuEng.dispatchEvalPivotPainterVertices( uEval, pEval );
	const double sssGpuMs = gpuEng.dispatchEvalImpostorAndSssBatch( uEval, pEval );

	// Strict zero steady-state heap allocation check across CPU evaluation hot paths!
	uint64_t evalAllocs = 0ull;
	{
		ScopedZeroAllocProbe allocProbe;
		cpuSys.evaluatePivotVerticesCpu();
		cpuSys.evaluateImpostorAndSssCpu();
		evalAllocs = allocProbe.allocations();
	}
	need( evalAllocs == 0ull,
		  "CPU steady-state foliage evaluation performed heap allocations: " + std::to_string( evalAllocs ) );

	// Compare CPU vs GPU Trample + Fire grids (all 4,096 cells).
	const auto cpuCells = cpuSys.trampleCells();
	const auto gpuCells = gpuEng.trampleCellsSpan();
	const auto cpuEnv = cpuSys.fireEnvCells();
	const auto gpuEnv = gpuEng.fireEnvCellsSpan();
	need( cpuCells.size() == gpuCells.size() && cpuEnv.size() == gpuEnv.size() && cpuCells.size() == 4096u,
		  "Trample/Fire grid size mismatch between CPU and GPU" );

	float maxGridErr = 0.0f;
	for ( size_t i = 0u; i < cpuCells.size(); ++i ) {
		const TrampleCellGpu& a = cpuCells[i];
		const TrampleCellGpu& b = gpuCells[i];
		need( std::isfinite( b.bendDirX ) && std::isfinite( b.bendDirY ) &&
				  std::isfinite( b.bendMagnitude01 ) && std::isfinite( b.crushPermanent01 ) &&
				  std::isfinite( b.springVelocity ) && std::isfinite( b.scorchChar01 ) &&
				  std::isfinite( b.temperatureK ) && std::isfinite( b.snowDepthM ),
			  "GPU TrampleCellGpu produced NaN/Inf" );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.bendDirX, b.bendDirX ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.bendDirY, b.bendDirY ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.bendMagnitude01, b.bendMagnitude01 ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.crushPermanent01, b.crushPermanent01 ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.springVelocity, b.springVelocity ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.scorchChar01, b.scorchChar01 ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.temperatureK, b.temperatureK ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( a.snowDepthM, b.snowDepthM ) );

		const FoliageFireEnvCellGpu& ea = cpuEnv[i];
		const FoliageFireEnvCellGpu& eb = gpuEnv[i];
		need( std::isfinite( eb.moisture01 ) && std::isfinite( eb.fuelRemaining01 ) &&
				  std::isfinite( eb.burnIntensity01 ),
			  "GPU FoliageFireEnvCellGpu produced NaN/Inf" );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( ea.moisture01, eb.moisture01 ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( ea.fuelRemaining01, eb.fuelRemaining01 ) );
		maxGridErr = std::max( maxGridErr, relOrAbsErr( ea.burnIntensity01, eb.burnIntensity01 ) );
	}
	need( maxGridErr < 1.0e-4f, "Trample/Fire CPU <-> GPU parity exceeded 1e-4" );

	// Compare CPU vs GPU Pivot-Painter vertices (all 64 vertices across 16 4-level trees).
	const auto cpuVerts = cpuSys.vertexOutputs();
	const auto gpuVerts = gpuEng.vertexOutputsSpan();
	need( cpuVerts.size() == gpuVerts.size() && cpuVerts.size() == 64u,
		  "Pivot-Painter vertex output size mismatch" );

	float maxPivotErr = 0.0f;
	for ( size_t i = 0u; i < cpuVerts.size(); ++i ) {
		const PivotVertexOutputGpu& a = cpuVerts[i];
		const PivotVertexOutputGpu& b = gpuVerts[i];
		need( std::isfinite( b.worldX ) && std::isfinite( b.worldY ) && std::isfinite( b.worldZ ) &&
				  std::isfinite( b.totalDeflectionM ) && std::isfinite( b.worldNormalX ) &&
				  std::isfinite( b.worldNormalY ) && std::isfinite( b.worldNormalZ ) &&
				  std::isfinite( b.droopAngleRad ),
			  "GPU PivotVertexOutputGpu produced NaN/Inf" );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.worldX, b.worldX ) );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.worldY, b.worldY ) );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.worldZ, b.worldZ ) );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.totalDeflectionM, b.totalDeflectionM ) );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.worldNormalX, b.worldNormalX ) );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.worldNormalY, b.worldNormalY ) );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.worldNormalZ, b.worldNormalZ ) );
		maxPivotErr = std::max( maxPivotErr, relOrAbsErr( a.droopAngleRad, b.droopAngleRad ) );
	}
	need( maxPivotErr < 1.0e-4f, "Pivot-Painter CPU <-> GPU parity exceeded 1e-4" );

	// Compare CPU vs GPU Impostor & Botanical SSS batch (all 16 instances).
	const auto cpuSh = cpuSys.shadingSamples();
	const auto gpuSh = gpuEng.shadingSamplesSpan();
	const auto cpuImp = cpuSys.impostorSamples();
	const auto gpuImp = gpuEng.impostorSamplesSpan();
	need( cpuSh.size() == gpuSh.size() && cpuImp.size() == gpuImp.size() && cpuSh.size() == 16u,
		  "Impostor/SSS batch output size mismatch" );

	float maxSssErr = 0.0f;
	for ( size_t i = 0u; i < cpuSh.size(); ++i ) {
		const BotanicalShadingSample& a = cpuSh[i];
		const BotanicalShadingSample& b = gpuSh[i];
		need( std::isfinite( b.directIrradiance ) && std::isfinite( b.backlitSssR ) &&
				  std::isfinite( b.backlitSssG ) && std::isfinite( b.backlitSssB ) &&
				  std::isfinite( b.wetnessSpecularBoost ) && std::isfinite( b.charDarkening ) &&
				  std::isfinite( b.impostorBlendWeight ) && std::isfinite( b.visibility01 ),
			  "GPU BotanicalShadingSample produced NaN/Inf" );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.directIrradiance, b.directIrradiance ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.backlitSssR, b.backlitSssR ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.backlitSssG, b.backlitSssG ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.backlitSssB, b.backlitSssB ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.wetnessSpecularBoost, b.wetnessSpecularBoost ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.charDarkening, b.charDarkening ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.impostorBlendWeight, b.impostorBlendWeight ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( a.visibility01, b.visibility01 ) );

		const OctahedralImpostorSampleGpu& ia = cpuImp[i];
		const OctahedralImpostorSampleGpu& ib = gpuImp[i];
		need( std::isfinite( ib.octU ) && std::isfinite( ib.octV ) && std::isfinite( ib.distanceM ),
			  "GPU OctahedralImpostorSampleGpu produced NaN/Inf" );
		need( ia.lodStage == ib.lodStage, "CPU vs GPU LOD stage mismatch" );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( ia.octU, ib.octU ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( ia.octV, ib.octV ) );
		maxSssErr = std::max( maxSssErr, relOrAbsErr( ia.distanceM, ib.distanceM ) );
	}
	need( maxSssErr < 1.0e-4f, "Impostor/SSS CPU <-> GPU parity exceeded 1e-4" );
	need( !cpuSys.hasAnyNonFinite(), "Suite 5 CPU produced NaN/Inf" );

	// Also verify 0 steady-state allocs during a CPU trample/fire step & stamper cycle!
	uint64_t stepAllocs = 0ull;
	{
		ScopedZeroAllocProbe stepAllocProbe;
		cpuSys.clearStampers();
		(void)cpuSys.pushStamper( makeTrampleStamper( 0.0f, 0.0f, 0.0f, 1.5f, 0.5f, 0.0f, 0.5f, 0.0f,
													  kFoliageAmbientTempKelvin, kStamperFlagFootstep ) );
		for ( int s = 0; s < 5; ++s ) {
			cpuSys.stepTrampleAndFireCpu( dt );
		}
		stepAllocs = stepAllocProbe.allocations();
	}
	need( stepAllocs == 0ull,
		  "CPU steady-state stepTrampleAndFireCpu performed heap allocations: " +
			  std::to_string( stepAllocs ) );

	std::printf( "[Suite 5 PASS] Live Metal 3.1 GPU parity: trample/fire=%.2e (%.3fms/12steps), "
				 "pivot=%.2e (%.3fms), impostor/SSS=%.2e (%.3fms), 0 allocs, 0 NaN/Inf OK\n",
				 maxGridErr, totalTrampleGpuMs, maxPivotErr, pivotGpuMs, maxSssErr, sssGpuMs );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path orraRoot = resolveOrraRoot();
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Apple Silicon Metal GPU available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed creating MTLCommandQueue" );
			id<MTLLibrary> lib = compileFoliageMetalStrict( gpu, orraRoot );

			std::printf( "=== FoliageAndVegetationEngineTest on %s ===\n", gpu.name.UTF8String );
			testSuite0AbiConfigOverridesZeroCostAndVram( gpu, queue, lib, orraRoot );
			testSuite1HierarchicalPivotWindSnowAndVortex();
			testSuite2TrampleSpringBackAndBlast();
			testSuite3OctahedralImpostorLodAndBacklitSss();
			testSuite4DryVsWetFirePropagation();
			testSuite5LiveGpuParityZeroAllocsAndFiniteness( gpu, queue, lib );
			std::printf( "ALL 6 FOLIAGE & VEGETATION ENGINE SUITES PASSED!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "FoliageAndVegetationEngineTest FAILED: %s\n", ex.what() );
			return 1;
		}
	}
}
