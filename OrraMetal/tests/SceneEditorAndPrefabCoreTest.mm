// Live Apple Silicon M5 Max GPU + CPU Verification Suite for Pillar 7:
//   SceneEditorAndPrefabCore:
//     - Suite 0: ABI static_asserts, mirrored config + upward overrides +
//                6 negative controls + zero-cost disabled path
//     - Suite 1: Nested Prefab Inheritance, Override Preservation, Cycle
//                Rejection & Deterministic 3-Way Merge
//     - Suite 2: Transactional Undo/Redo + Multi-Edit Compound Rollback +
//                Drag-Edit Coalescing + Bounded Ring Retention
//     - Suite 3: Multi-User HLC CRDT Convergence (120 concurrent edits across
//                3 peers delivered in forward/reversed/shuffled/duplicated
//                orders -> 100% bit-identical final state)
//     - Suite 4: 3D Gizmo Translate / Rotate / Scale / Spline + Grid/Angle/
//                Surface-Normal Snapping + Constant Screen-Space Sizing +
//                Data-Driven Inspector & Hierarchical World Outliner
//     - Suite 5: Live Metal 3.1 GPU Viewport ID-Buffer Picking + CPU <-> GPU
//                parity (Standard-Z & Reversed-Z, 0 NaN/Inf)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Tools/Editor/SceneEditorAndPrefabCore.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <random>
#include <string>
#include <type_traits>
#include <vector>

namespace {

using namespace engine::core;
using namespace engine::tools::editor;

// Compile-time ABI verification
static_assert( sizeof( PickablePrimitiveGpu ) == 48u );
static_assert( std::is_trivially_copyable_v<PickablePrimitiveGpu> );
static_assert( sizeof( IdPickUniforms ) == 96u );
static_assert( std::is_trivially_copyable_v<IdPickUniforms> );
static_assert( sizeof( IdPickResultGpu ) == 16u );
static_assert( std::is_trivially_copyable_v<IdPickResultGpu> );
static_assert( sizeof( HybridLogicalClock ) == 16u );
static_assert( std::is_trivially_copyable_v<HybridLogicalClock> );
static_assert( kAxisNone == 0u && kAxisX == 1u && kAxisY == 2u && kAxisZ == 3u && kPlaneXY == 4u &&
			   kPlaneXZ == 5u && kPlaneYZ == 6u && kAxisUniform == 7u && kArcballFree == 8u );
static_assert( kGizmoTranslate == 0u && kGizmoRotate == 1u && kGizmoScale == 2u && kGizmoSplineHandle == 3u );
static_assert( ( HybridLogicalClock{ 100ull, 0u, 1u } <=> HybridLogicalClock{ 101ull, 0u, 1u } ) < 0 );
static_assert( ( HybridLogicalClock{ 100ull, 1u, 1u } <=> HybridLogicalClock{ 100ull, 2u, 1u } ) < 0 );
static_assert( ( HybridLogicalClock{ 100ull, 2u, 1u } <=> HybridLogicalClock{ 100ull, 2u, 2u } ) < 0 );
static_assert( ( HybridLogicalClock{ 100ull, 2u, 2u } <=> HybridLogicalClock{ 100ull, 2u, 2u } ) == 0 );

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

std::filesystem::path discoverOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::exists( cur / "Engine/Tools/Editor/SceneEditorAndPrefabCore.metal", ec ) ) {
			return cur;
		}
		if ( std::filesystem::exists( cur / "OrraMetal/Engine/Tools/Editor/SceneEditorAndPrefabCore.metal", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

std::string readTextFile( const std::filesystem::path& path ) {
	std::ifstream f( path, std::ios::binary );
	if ( !f ) {
		throw std::runtime_error( "Unable to open file: " + path.string() );
	}
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

std::string mergeMetalHeaderAndShader( const std::filesystem::path& headerPath,
									   const std::filesystem::path& shaderPath ) {
	const std::string hdr = stripPragmaOnce( readTextFile( headerPath ) );
	std::string body = stripPragmaOnce( readTextFile( shaderPath ) );
	const std::string incToken = "#include \"SceneEditorAndPrefabCore.h\"";
	const size_t pos = body.find( incToken );
	if ( pos != std::string::npos ) {
		body.replace( pos, incToken.size(), hdr );
	} else {
		body = hdr + "\n" + body;
	}
	return body;
}

id<MTLLibrary> compileMetal31Strict( id<MTLDevice> gpu, const std::string& src ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil ) {
		const std::string msg = err ? err.localizedDescription.UTF8String : "unknown Metal compile error";
		throw std::runtime_error( "Metal 3.1 compilation failed: " + msg );
	}
	return lib;
}

// Right-handed Z-up, +X forward look-at + Metal NDC [0, 1] perspective projection.
simd_float4x4 makeLookAtRH( simd_float3 eye, simd_float3 target, simd_float3 up ) noexcept {
	const simd_float3 f = simd_normalize( target - eye );
	const simd_float3 s = simd_normalize( simd_cross( f, up ) );
	const simd_float3 u = simd_cross( s, f );
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( s.x, u.x, -f.x, 0.0f );
	m.columns[1] = simd_make_float4( s.y, u.y, -f.y, 0.0f );
	m.columns[2] = simd_make_float4( s.z, u.z, -f.z, 0.0f );
	m.columns[3] = simd_make_float4( -simd_dot( s, eye ), -simd_dot( u, eye ), simd_dot( f, eye ), 1.0f );
	return m;
}

simd_float4x4 makePerspectiveStandardZ( float fovYRad, float aspect, float zn, float zf ) noexcept {
	const float f = 1.0f / std::tan( 0.5f * fovYRad );
	const float invSpan = -1.0f / ( zf - zn );
	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( f / aspect, 0.0f, 0.0f, 0.0f );
	m.columns[1] = simd_make_float4( 0.0f, f, 0.0f, 0.0f );
	m.columns[2] = simd_make_float4( 0.0f, 0.0f, zf * invSpan, -1.0f );
	m.columns[3] = simd_make_float4( 0.0f, 0.0f, ( zf * zn ) * invSpan, 0.0f );
	return m;
}

simd_float4x4 makePerspectiveReversedZ( float fovYRad, float aspect, float zn, float zf ) noexcept {
	const float f = 1.0f / std::tan( 0.5f * fovYRad );
	const float invSpan = 1.0f / ( zf - zn );
	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( f / aspect, 0.0f, 0.0f, 0.0f );
	m.columns[1] = simd_make_float4( 0.0f, f, 0.0f, 0.0f );
	m.columns[2] = simd_make_float4( 0.0f, 0.0f, zn * invSpan, -1.0f );
	m.columns[3] = simd_make_float4( 0.0f, 0.0f, ( zf * zn ) * invSpan, 0.0f );
	return m;
}

// ============================================================================
// Suite 0: ABI, Mirrored Config, Upward Overrides, 6 Negative Controls & Zero-Cost Disabled Path
// ============================================================================
SceneEditorAndPrefabCoreConfig runSuite0( const std::filesystem::path& orraRoot, id<MTLDevice> gpu,
										  id<MTLCommandQueue> queue, id<MTLLibrary> lib ) {
	std::cout << "[Suite 0] ABI, Mirrored Config, Upward Overrides, Negative Controls & Disabled Path...\n";

	// Entity key bridge round-trip check.
	const engine::ecs::Entity sampleEnt{ 42u, 7u };
	const uint64_t packed = packEntityKey( sampleEnt );
	const engine::ecs::Entity unpacked = unpackEntityKey( packed );
	CHECK( unpacked == sampleEnt );

	// Engine JSON config verification.
	const std::filesystem::path engineJsonPath =
		orraRoot / "Engine/Config/Tools/Editor/scene_editor_and_prefab_core_config.json";
	const std::string engineJsonBytes = readTextFile( engineJsonPath );
	CHECK( !engineJsonBytes.empty() );

	// Default load through engine::core::ConfigRegistry.
	ConfigRegistry reg( orraRoot );
	auto defRes = SceneEditorAndPrefabCoreConfig::loadDefaultConfig( reg );
	CHECK( bool( defRes ) );
	if ( !defRes ) {
		throw std::runtime_error( "Failed to load default config: " + defRes.error().format() );
	}
	const SceneEditorAndPrefabCoreConfig defaultCfg = *defRes.value();
	CHECK( defaultCfg.enabled );
	CHECK( defaultCfg.isValid() );
	CHECK( defaultCfg.undo.maxUndoDepth == 512u );
	CHECK( defaultCfg.undo.dragCoalesceWindowMs == 350u );
	CHECK( defaultCfg.prefabs.maxPrefabNestingDepth == 32u );
	CHECK( defaultCfg.crdt.maxCrdtPeers == 64u );
	CHECK( defaultCfg.crdt.maxCrdtOps == 65536u );
	CHECK_NEAR( defaultCfg.gizmo.screenRadiusPx, 90.0f, 1e-5f );
	CHECK_NEAR( defaultCfg.gizmo.gridSnapIncrementM, 0.25f, 1e-5f );
	CHECK_NEAR( defaultCfg.gizmo.angleSnapIncrementDeg, 15.0f, 1e-5f );
	CHECK( defaultCfg.idPick.defaultViewportWidth == 1920u );
	CHECK( defaultCfg.idPick.defaultViewportHeight == 1080u );

	// Upward overrides (zero artificial hard ceilings).
	ConfigRegistry upReg( orraRoot );
	upReg.setEngineOverrideJson( "Tools/Editor/SceneEditorAndPrefabCore", R"({
		"prefabs": { "max_prefab_nesting_depth": 128, "max_prefabs": 65536, "max_overrides_per_node": 8192 },
		"undo": { "max_undo_depth": 4096, "drag_coalesce_window_ms": 1000, "max_edits_per_transaction": 16384 },
		"crdt": { "max_crdt_peers": 256, "max_crdt_ops": 262144, "max_clock_drift_ms": 120000 },
		"gizmo": { "screen_radius_px": 140.0, "grid_snap_increment_m": 0.5, "angle_snap_increment_deg": 30.0 },
		"id_pick": { "default_viewport_width": 3840, "default_viewport_height": 2160, "max_pick_primitives": 131072, "max_vram_budget_bytes": 33554432 }
	})" );
	auto upRes = SceneEditorAndPrefabCoreConfig::loadDefaultConfig( upReg );
	CHECK( bool( upRes ) );
	if ( upRes ) {
		const auto& u = *upRes.value();
		CHECK( u.prefabs.maxPrefabNestingDepth == 128u );
		CHECK( u.undo.maxUndoDepth == 4096u );
		CHECK( u.undo.dragCoalesceWindowMs == 1000u );
		CHECK( u.crdt.maxCrdtPeers == 256u );
		CHECK( u.crdt.maxCrdtOps == 262144u );
		CHECK_NEAR( u.gizmo.screenRadiusPx, 140.0f, 1e-5f );
		CHECK( u.idPick.defaultViewportWidth == 3840u );
		CHECK( u.idPick.defaultViewportHeight == 2160u );
		CHECK( u.idPick.maxPickPrimitives == 131072u );
	}

	// 6 Strict Negative Controls.
	auto expectNegativeError = [&]( const char* label, const std::string& patch, ConfigErrorCode expectedCode ) {
		ConfigRegistry negReg( orraRoot );
		negReg.setEngineOverrideJson( "Tools/Editor/SceneEditorAndPrefabCore", patch );
		auto res = SceneEditorAndPrefabCoreConfig::loadDefaultConfig( negReg );
		CHECK( !bool( res ) );
		if ( !res ) {
			CHECK( res.error().code == expectedCode );
		} else {
			std::cerr << "[FAIL] Negative control unexpectedly succeeded: " << label << "\n";
		}
	};

	expectNegativeError( "zero_max_undo_depth", R"({ "undo": { "max_undo_depth": 0 } })",
						 ConfigErrorCode::RangeViolation );
	expectNegativeError( "bad_schema_version", R"({ "schema_version": 99 })",
						 ConfigErrorCode::SchemaVersionMismatch );
	expectNegativeError( "unknown_key", R"({ "undo": { "max_undo_deppth": 256 } })", ConfigErrorCode::UnknownKey );
	expectNegativeError( "inverted_scale_bounds",
						 R"({ "gizmo": { "min_scale_factor": 1.0, "max_scale_factor": 0.5 } })",
						 ConfigErrorCode::RangeViolation );
	expectNegativeError( "non_pow2_threadgroup", R"({ "id_pick": { "pick_threadgroup_size": 48 } })",
						 ConfigErrorCode::RangeViolation );
	expectNegativeError( "vram_budget_exceeded", R"({ "id_pick": { "max_vram_budget_bytes": 65536 } })",
						 ConfigErrorCode::RangeViolation );

	// Zero-cost disabled path verification.
	ConfigRegistry disReg( orraRoot );
	disReg.setEngineOverrideJson( "Tools/Editor/SceneEditorAndPrefabCore", R"({ "enabled": false })" );
	auto disRes = SceneEditorAndPrefabCoreConfig::loadDefaultConfig( disReg );
	CHECK( bool( disRes ) );
	if ( disRes ) {
		const auto& disCfg = *disRes.value();
		CHECK( !disCfg.enabled );
		CHECK( disCfg.estimateGpuVramBytes() == 0ull );

		ViewportIdPickGpuEngine disabledGpu;
		disabledGpu.init( gpu, queue, lib, disCfg );
		CHECK( !disabledGpu.isEnabled() );
		CHECK( disabledGpu.vramBytesAllocated() == 0ull );
		double disMs = -1.0;
		const IdPickResultGpu pickRes = disabledGpu.pickRay( IdPickUniforms{}, &disMs );
		CHECK( pickRes.hitValid == 0u );
		CHECK_NEAR( disMs, 0.0, 1e-9 );

		NestedPrefabGraph disGraph( disCfg );
		CHECK( disGraph.createNode( 1u, "Root", PrefabNodeKind::BasePrefab ) == PrefabGraphError::Disabled );

		TransactionalUndoJournal disUndo( disCfg );
		CHECK( !disUndo.beginTransaction( "Disabled", 0ull ) );

		CollaborativeCrdtSync disCrdt( disCfg, 1u, 100ull );
		CHECK( !disCrdt.createSetOp( 1u, "x", PropertyValue{ 1.0 }, 100ull ).has_value() );
	}

	return defaultCfg;
}

// ============================================================================
// Suite 1: Nested Prefab Inheritance, Override Preservation, Cycle Rejection & 3-Way Merge
// ============================================================================
void runSuite1( const SceneEditorAndPrefabCoreConfig& cfg ) {
	std::cout << "[Suite 1] Nested Prefab Graph, Overrides, Cycle Detection & 3-Way Merge...\n";

	NestedPrefabGraph graph( cfg );
	constexpr uint64_t kBaseId = 10u;
	constexpr uint64_t kVariantId = 20u;
	constexpr uint64_t kSubVariantId = 30u;
	constexpr uint64_t kInstAId = 40u;
	constexpr uint64_t kInstBId = 41u;

	CHECK( graph.createNode( kBaseId, "BaseFixture", PrefabNodeKind::BasePrefab ) == PrefabGraphError::None );
	CHECK( graph.createNode( kVariantId, "StreetFixtureVariant", PrefabNodeKind::VariantPrefab, kBaseId ) ==
		   PrefabGraphError::None );
	CHECK( graph.createNode( kSubVariantId, "TallFixtureSubVariant", PrefabNodeKind::VariantPrefab,
							 kVariantId ) == PrefabGraphError::None );
	CHECK( graph.createNode( kInstAId, "FixtureInstA", PrefabNodeKind::SceneInstance, kSubVariantId ) ==
		   PrefabGraphError::None );
	CHECK( graph.createNode( kInstBId, "FixtureInstB", PrefabNodeKind::SceneInstance, kSubVariantId ) ==
		   PrefabGraphError::None );

	CHECK( graph.inheritanceDepth( kBaseId ) == 1u );
	CHECK( graph.inheritanceDepth( kInstAId ) == 4u );

	// Author Base properties across all 6 PropertyValue variant types.
	CHECK( graph.setProperty( kBaseId, "castShadow", PropertyValue{ true } ) == PrefabGraphError::None );
	CHECK( graph.setProperty( kBaseId, "lodLevel", PropertyValue{ int64_t( 2 ) } ) == PrefabGraphError::None );
	CHECK( graph.setProperty( kBaseId, "intensity", PropertyValue{ 100.0 } ) == PrefabGraphError::None );
	CHECK( graph.setProperty( kBaseId, "tint", PropertyValue{ EditorVec3{ 1.0f, 0.9f, 0.7f } } ) ==
		   PrefabGraphError::None );
	CHECK( graph.setProperty( kBaseId, "orient", PropertyValue{ EditorQuat{ 0.0f, 0.0f, 0.0f, 1.0f } } ) ==
		   PrefabGraphError::None );
	CHECK( graph.setProperty( kBaseId, "materialTag", PropertyValue{ std::string( "brass" ) } ) ==
		   PrefabGraphError::None );

	// Sparse overrides on Variant, SubVariant, and InstanceA.
	CHECK( graph.setProperty( kVariantId, "tint", PropertyValue{ EditorVec3{ 0.4f, 0.7f, 1.0f } } ) ==
		   PrefabGraphError::None );
	CHECK( graph.setProperty( kSubVariantId, "lodLevel", PropertyValue{ int64_t( 0 ) } ) ==
		   PrefabGraphError::None );
	CHECK( graph.setProperty( kInstAId, "intensity", PropertyValue{ 42.5 } ) == PrefabGraphError::None );

	// Edit Base prefab -> must propagate automatically to non-overridden descendants while preserving overrides!
	CHECK( graph.setProperty( kBaseId, "intensity", PropertyValue{ 250.0 } ) == PrefabGraphError::None );
	CHECK( graph.setProperty( kBaseId, "castShadow", PropertyValue{ false } ) == PrefabGraphError::None );
	CHECK( graph.setProperty( kBaseId, "materialTag", PropertyValue{ std::string( "iron" ) } ) ==
		   PrefabGraphError::None );

	const auto instAProps = graph.resolveAllProperties( kInstAId );
	const auto instBProps = graph.resolveAllProperties( kInstBId );

	// InstanceA preserves its own intensity override (42.5), receives Base castShadow/materialTag & Variant tint!
	CHECK( std::get<double>( instAProps.at( "intensity" ) ) == 42.5 );
	CHECK( std::get<bool>( instAProps.at( "castShadow" ) ) == false );
	CHECK( std::get<std::string>( instAProps.at( "materialTag" ) ) == "iron" );
	CHECK( std::get<EditorVec3>( instAProps.at( "tint" ) ) == ( EditorVec3{ 0.4f, 0.7f, 1.0f } ) );
	CHECK( std::get<int64_t>( instAProps.at( "lodLevel" ) ) == 0 );

	// InstanceB did not override intensity -> receives Base's propagated 250.0!
	CHECK( std::get<double>( instBProps.at( "intensity" ) ) == 250.0 );
	CHECK( std::get<bool>( instBProps.at( "castShadow" ) ) == false );
	CHECK( std::get<EditorVec3>( instBProps.at( "tint" ) ) == ( EditorVec3{ 0.4f, 0.7f, 1.0f } ) );

	// Verify provenance tracking & revertOverride.
	const auto resAInt = graph.resolveProperty( kInstAId, "intensity" );
	CHECK( resAInt.has_value() && resAInt->sourceNodeId == kInstAId && resAInt->isOverriddenOnLeaf );
	CHECK( graph.revertOverride( kInstAId, "intensity" ) == PrefabGraphError::None );
	const auto resAIntAfter = graph.resolveProperty( kInstAId, "intensity" );
	CHECK( resAIntAfter.has_value() && resAIntAfter->sourceNodeId == kBaseId && !resAIntAfter->isOverriddenOnLeaf );
	CHECK_NEAR( std::get<double>( resAIntAfter->value ), 250.0, 1e-9 );

	// Verify applyOverrideToParent promotes override cleanly to SubVariant.
	CHECK( graph.setProperty( kInstAId, "intensity", PropertyValue{ 315.0 } ) == PrefabGraphError::None );
	CHECK( graph.applyOverrideToParent( kInstAId, "intensity" ) == PrefabGraphError::None );
	CHECK( !graph.isOverridden( kInstAId, "intensity" ) );
	CHECK( graph.isOverridden( kSubVariantId, "intensity" ) );
	const auto resBIntAfter = graph.resolveProperty( kInstBId, "intensity" );
	CHECK( resBIntAfter.has_value() && std::get<double>( resBIntAfter->value ) == 315.0 );

	// Descendant collection.
	const auto desc = graph.collectDescendants( kBaseId );
	CHECK( desc.size() == 4u );

	// Cycle detection (self, direct, transitive).
	CHECK( graph.setParentPrefab( kBaseId, kBaseId ) == PrefabGraphError::CycleDetected );
	CHECK( graph.setParentPrefab( kBaseId, kVariantId ) == PrefabGraphError::CycleDetected );
	CHECK( graph.setParentPrefab( kBaseId, kInstAId ) == PrefabGraphError::CycleDetected );
	CHECK( graph.setParentPrefab( kVariantId, kSubVariantId ) == PrefabGraphError::CycleDetected );
	CHECK( graph.findNode( kBaseId )->parentPrefabId == 0u );

	// Configured nesting depth cap enforcement.
	SceneEditorAndPrefabCoreConfig shallowCfg = cfg;
	shallowCfg.prefabs.maxPrefabNestingDepth = 3u;
	NestedPrefabGraph shallowGraph( shallowCfg );
	CHECK( shallowGraph.createNode( 1u, "L1", PrefabNodeKind::BasePrefab ) == PrefabGraphError::None );
	CHECK( shallowGraph.createNode( 2u, "L2", PrefabNodeKind::VariantPrefab, 1u ) == PrefabGraphError::None );
	CHECK( shallowGraph.createNode( 3u, "L3", PrefabNodeKind::VariantPrefab, 2u ) == PrefabGraphError::None );
	CHECK( shallowGraph.createNode( 4u, "L4", PrefabNodeKind::SceneInstance, 3u ) ==
		   PrefabGraphError::MaxNestingDepthExceeded );

	// Deterministic 3-Way Merge proof.
	const PropertyMap baseMap{
		{ "a", PropertyValue{ int64_t( 1 ) } },
		{ "b", PropertyValue{ int64_t( 2 ) } },
		{ "c", PropertyValue{ double( 3.0 ) } },
		{ "d", PropertyValue{ std::string( "shared_orig" ) } },
		{ "e", PropertyValue{ true } },
	};
	PropertyMap localMap = baseMap;
	localMap["a"] = PropertyValue{ int64_t( 10 ) };				   // disjoint local edit
	localMap["c"] = PropertyValue{ double( 30.0 ) };			   // true conflict
	localMap["d"] = PropertyValue{ std::string( "convergent" ) };  // convergent identical edit
	localMap.erase( "e" );										   // disjoint local deletion
	localMap["localAdded"] = PropertyValue{ EditorVec3{ 1.0f, 2.0f, 3.0f } };

	PropertyMap remoteMap = baseMap;
	remoteMap["b"] = PropertyValue{ int64_t( 20 ) };			   // disjoint remote edit
	remoteMap["c"] = PropertyValue{ double( 99.0 ) };			   // true conflict
	remoteMap["d"] = PropertyValue{ std::string( "convergent" ) }; // convergent identical edit
	remoteMap["remoteAdded"] = PropertyValue{ std::string( "ok" ) };

	const PrefabThreeWayMergeResult mergeLocalPref = mergePrefabBaseLocalRemote( baseMap, localMap, remoteMap, true );
	CHECK( mergeLocalPref.hasConflicts() );
	CHECK( mergeLocalPref.conflicts.size() == 1u );
	CHECK( mergeLocalPref.conflicts[0].field == "c" );
	CHECK_NEAR( std::get<double>( *mergeLocalPref.conflicts[0].baseValue ), 3.0, 1e-9 );
	CHECK_NEAR( std::get<double>( *mergeLocalPref.conflicts[0].localValue ), 30.0, 1e-9 );
	CHECK_NEAR( std::get<double>( *mergeLocalPref.conflicts[0].remoteValue ), 99.0, 1e-9 );
	CHECK( std::get<int64_t>( mergeLocalPref.merged.at( "a" ) ) == 10 );
	CHECK( std::get<int64_t>( mergeLocalPref.merged.at( "b" ) ) == 20 );
	CHECK_NEAR( std::get<double>( mergeLocalPref.merged.at( "c" ) ), 30.0, 1e-9 );
	CHECK( std::get<std::string>( mergeLocalPref.merged.at( "d" ) ) == "convergent" );
	CHECK( mergeLocalPref.merged.find( "e" ) == mergeLocalPref.merged.end() );
	CHECK( std::get<EditorVec3>( mergeLocalPref.merged.at( "localAdded" ) ) == ( EditorVec3{ 1.0f, 2.0f, 3.0f } ) );
	CHECK( std::get<std::string>( mergeLocalPref.merged.at( "remoteAdded" ) ) == "ok" );
	CHECK( mergeLocalPref.convergentFields.size() == 1u && mergeLocalPref.convergentFields[0] == "d" );

	const PrefabThreeWayMergeResult mergeRemotePref =
		mergePrefabBaseLocalRemote( baseMap, localMap, remoteMap, false );
	CHECK( mergeRemotePref.conflicts.size() == 1u );
	CHECK_NEAR( std::get<double>( mergeRemotePref.merged.at( "c" ) ), 99.0, 1e-9 );
}

// ============================================================================
// Suite 2: Transactional Undo/Redo + Multi-Edit Compound Rollback + Drag Coalescing
// ============================================================================
void runSuite2( const SceneEditorAndPrefabCoreConfig& cfg ) {
	std::cout << "[Suite 2] Transactional Undo/Redo, Compound Rollback & Drag Coalescing...\n";

	std::map<std::pair<uint64_t, std::string>, PropertyValue> sceneState;
	auto applyChange = [&]( uint64_t ent, const std::string& field, const std::optional<PropertyValue>& val ) {
		const auto key = std::make_pair( ent, field );
		if ( val.has_value() ) {
			sceneState[key] = *val;
		} else {
			sceneState.erase( key );
		}
	};

	sceneState[{ 100u, "x" }] = PropertyValue{ 0.0 };
	sceneState[{ 200u, "label" }] = PropertyValue{ std::string( "init" ) };
	sceneState[{ 300u, "visible" }] = PropertyValue{ true };

	TransactionalUndoJournal journal( cfg );

	// 1. Multi-edit compound transaction across 3 entities (including non-coalesced sequential edit to same field).
	CHECK( journal.beginTransaction( "CompoundBatch", 1000ull, false ) );
	CHECK( journal.recordPropertyChange( 100u, "x", PropertyValue{ 0.0 }, PropertyValue{ 5.0 }, 1000ull ) );
	sceneState[{ 100u, "x" }] = PropertyValue{ 5.0 };
	CHECK( journal.recordPropertyChange( 100u, "x", PropertyValue{ 5.0 }, PropertyValue{ 12.5 }, 1005ull ) );
	sceneState[{ 100u, "x" }] = PropertyValue{ 12.5 };
	CHECK( journal.recordPropertyChange( 200u, "label", PropertyValue{ std::string( "init" ) },
										 PropertyValue{ std::string( "renamed" ) }, 1010ull ) );
	sceneState[{ 200u, "label" }] = PropertyValue{ std::string( "renamed" ) };
	CHECK( journal.recordPropertyChange( 300u, "visible", PropertyValue{ true }, PropertyValue{ false }, 1015ull ) );
	sceneState[{ 300u, "visible" }] = PropertyValue{ false };
	CHECK( journal.commitTransaction() );
	CHECK( journal.undoDepth() == 1u );

	// Undo restores ALL 3 entities in reverse order (12.5 -> 5.0 -> 0.0).
	CHECK( journal.undo( applyChange ) );
	CHECK_NEAR( std::get<double>( sceneState[{ 100u, "x" }] ), 0.0, 1e-9 );
	CHECK( std::get<std::string>( sceneState[{ 200u, "label" }] ) == "init" );
	CHECK( std::get<bool>( sceneState[{ 300u, "visible" }] ) == true );
	CHECK( journal.redoDepth() == 1u );

	// Redo re-applies ALL edits in forward order.
	CHECK( journal.redo( applyChange ) );
	CHECK_NEAR( std::get<double>( sceneState[{ 100u, "x" }] ), 12.5, 1e-9 );
	CHECK( std::get<std::string>( sceneState[{ 200u, "label" }] ) == "renamed" );
	CHECK( std::get<bool>( sceneState[{ 300u, "visible" }] ) == false );

	// 2. Uncommitted compound rollback leaves scene & undo stack untouched.
	CHECK( journal.beginTransaction( "AbortedBatch", 1100ull, false ) );
	CHECK( journal.recordPropertyChange( 100u, "x", PropertyValue{ 12.5 }, PropertyValue{ 999.0 }, 1100ull ) );
	sceneState[{ 100u, "x" }] = PropertyValue{ 999.0 };
	CHECK( journal.recordPropertyChange( 200u, "label", PropertyValue{ std::string( "renamed" ) },
										 PropertyValue{ std::string( "bad" ) }, 1105ull ) );
	sceneState[{ 200u, "label" }] = PropertyValue{ std::string( "bad" ) };
	CHECK( journal.rollbackActiveTransaction( applyChange ) );
	CHECK( !journal.isTransactionOpen() );
	CHECK_NEAR( std::get<double>( sceneState[{ 100u, "x" }] ), 12.5, 1e-9 );
	CHECK( std::get<std::string>( sceneState[{ 200u, "label" }] ) == "renamed" );
	CHECK( journal.undoDepth() == 1u );

	// 3. Drag-edit coalescing proof (20 frames at 16ms intervals <= 350ms window -> 1 single undo step!).
	journal.clear();
	sceneState[{ 101u, "position" }] = PropertyValue{ EditorVec3{ 0.0f, 0.0f, 0.0f } };
	for ( int step = 1; step <= 20; ++step ) {
		const uint64_t ts = 2000ull + static_cast<uint64_t>( step - 1 ) * 16ull;
		const EditorVec3 prevV{ static_cast<float>( step - 1 ), 0.0f, 0.0f };
		const EditorVec3 nextV{ static_cast<float>( step ), 0.0f, 0.0f };
		CHECK( journal.beginTransaction( "GizmoDrag", ts, true ) );
		CHECK( journal.recordPropertyChange( 101u, "position", PropertyValue{ prevV }, PropertyValue{ nextV }, ts ) );
		sceneState[{ 101u, "position" }] = PropertyValue{ nextV };
		CHECK( journal.commitTransaction() );
	}
	CHECK( journal.undoDepth() == 1u );
	CHECK( journal.coalescedEditCount() == 19u );

	// Single undo snaps straight back to pre-drag origin (0, 0, 0); single redo jumps straight to (20, 0, 0).
	CHECK( journal.undo( applyChange ) );
	CHECK( std::get<EditorVec3>( sceneState[{ 101u, "position" }] ) == ( EditorVec3{ 0.0f, 0.0f, 0.0f } ) );
	CHECK( journal.redo( applyChange ) );
	CHECK( std::get<EditorVec3>( sceneState[{ 101u, "position" }] ) == ( EditorVec3{ 20.0f, 0.0f, 0.0f } ) );

	// Edit after coalesce window (> 350 ms later) creates a distinct undo step.
	const uint64_t afterWindowTs = 2000ull + 19ull * 16ull + cfg.undo.dragCoalesceWindowMs + 50ull;
	CHECK( journal.beginTransaction( "GizmoDrag2", afterWindowTs, true ) );
	CHECK( journal.recordPropertyChange( 101u, "position", PropertyValue{ EditorVec3{ 20.0f, 0.0f, 0.0f } },
										 PropertyValue{ EditorVec3{ 25.0f, 0.0f, 0.0f } }, afterWindowTs ) );
	sceneState[{ 101u, "position" }] = PropertyValue{ EditorVec3{ 25.0f, 0.0f, 0.0f } };
	CHECK( journal.commitTransaction() );
	CHECK( journal.undoDepth() == 2u );

	// Edit to different field within window creates a distinct undo step.
	CHECK( journal.beginTransaction( "ScaleEdit", afterWindowTs + 16ull, true ) );
	CHECK( journal.recordPropertyChange( 101u, "scale", PropertyValue{ EditorVec3{ 1.0f, 1.0f, 1.0f } },
										 PropertyValue{ EditorVec3{ 2.0f, 2.0f, 2.0f } }, afterWindowTs + 16ull ) );
	CHECK( journal.commitTransaction() );
	CHECK( journal.undoDepth() == 3u );

	// 4. Bounded ring retention proof.
	SceneEditorAndPrefabCoreConfig ringCfg = cfg;
	ringCfg.undo.maxUndoDepth = 8u;
	ringCfg.undo.dragCoalesceWindowMs = 0u; // disable coalescing so every commit is distinct
	TransactionalUndoJournal ringJournal( ringCfg );
	double val = 0.0;
	for ( int i = 1; i <= 20; ++i ) {
		CHECK( ringJournal.beginTransaction( "Step", static_cast<uint64_t>( i * 100 ), false ) );
		CHECK( ringJournal.recordPropertyChange( 500u, "v", PropertyValue{ val },
												 PropertyValue{ static_cast<double>( i ) },
												 static_cast<uint64_t>( i * 100 ) ) );
		val = static_cast<double>( i );
		CHECK( ringJournal.commitTransaction() );
	}
	CHECK( ringJournal.undoDepth() == 8u );
	CHECK( ringJournal.evictedTransactionCount() == 12u );
	int undone = 0;
	while ( ringJournal.undo( [&]( uint64_t, const std::string&, const std::optional<PropertyValue>& v ) {
		val = std::get<double>( *v );
	} ) ) {
		++undone;
	}
	CHECK( undone == 8 );
	CHECK_NEAR( val, 12.0, 1e-9 );

	// 5. Drag coalescing must NEVER collapse across a discontinuous remote edit (0->1, remote 40, local 40->41).
	{
		TransactionalUndoJournal coalJournal( cfg );
		std::map<std::pair<uint64_t, std::string>, PropertyValue> st;
		auto applySt = [&]( uint64_t ent, const std::string& field, const std::optional<PropertyValue>& v ) {
			if ( v.has_value() ) {
				st[{ ent, field }] = *v;
			} else {
				st.erase( { ent, field } );
			}
		};
		st[{ 900u, "x" }] = PropertyValue{ 0.0 };
		CHECK( coalJournal.beginTransaction( "LocalDrag1", 3000ull, true ) );
		CHECK( coalJournal.recordPropertyChange( 900u, "x", PropertyValue{ 0.0 }, PropertyValue{ 1.0 }, 3000ull ) );
		st[{ 900u, "x" }] = PropertyValue{ 1.0 };
		CHECK( coalJournal.commitTransaction() );

		// Intervening remote edit sets x = 40.0; local drag then moves 40.0 -> 41.0 within coalesce window.
		st[{ 900u, "x" }] = PropertyValue{ 40.0 };
		CHECK( coalJournal.beginTransaction( "LocalDrag2", 3016ull, true ) );
		CHECK( coalJournal.recordPropertyChange( 900u, "x", PropertyValue{ 40.0 }, PropertyValue{ 41.0 }, 3016ull ) );
		st[{ 900u, "x" }] = PropertyValue{ 41.0 };
		CHECK( coalJournal.commitTransaction() );

		CHECK( coalJournal.undoDepth() == 2u ); // Must NOT have coalesced across remote jump!
		CHECK( coalJournal.undo( applySt ) );
		CHECK_NEAR( std::get<double>( st[{ 900u, "x" }] ), 40.0, 1e-9 ); // Remote edit preserved!
		CHECK( coalJournal.undo( applySt ) );
		CHECK_NEAR( std::get<double>( st[{ 900u, "x" }] ), 0.0, 1e-9 );

		// Also verify within-transaction recordPropertyChange does not coalesce across discontinuous oldValue.
		CHECK( coalJournal.beginTransaction( "InTxDiscontinuous", 3100ull, true ) );
		CHECK( coalJournal.recordPropertyChange( 900u, "x", PropertyValue{ 0.0 }, PropertyValue{ 1.0 }, 3100ull ) );
		CHECK( coalJournal.recordPropertyChange( 900u, "x", PropertyValue{ 40.0 }, PropertyValue{ 41.0 }, 3110ull ) );
		CHECK( coalJournal.commitTransaction() );
		CHECK( coalJournal.peekUndo()->changes.size() == 2u );
	}

	// 6. Throw-safe atomic undo() / redo(): throwing mid-batch preserves stacks AND compensates already-applied edits.
	{
		TransactionalUndoJournal safeJournal( cfg );
		std::map<std::pair<uint64_t, std::string>, PropertyValue> st;
		st[{ 1u, "a" }] = PropertyValue{ 10.0 };
		st[{ 2u, "b" }] = PropertyValue{ 20.0 };
		st[{ 3u, "c" }] = PropertyValue{ 30.0 };

		CHECK( safeJournal.beginTransaction( "ThreeEdits", 4000ull, false ) );
		CHECK( safeJournal.recordPropertyChange( 1u, "a", PropertyValue{ 10.0 }, PropertyValue{ 11.0 }, 4000ull ) );
		CHECK( safeJournal.recordPropertyChange( 2u, "b", PropertyValue{ 20.0 }, PropertyValue{ 22.0 }, 4001ull ) );
		CHECK( safeJournal.recordPropertyChange( 3u, "c", PropertyValue{ 30.0 }, PropertyValue{ 33.0 }, 4002ull ) );
		CHECK( safeJournal.commitTransaction() );
		st[{ 1u, "a" }] = PropertyValue{ 11.0 };
		st[{ 2u, "b" }] = PropertyValue{ 22.0 };
		st[{ 3u, "c" }] = PropertyValue{ 33.0 };

		// Undo throws on entity 2 (after entity 3 was reverted): must compensate entity 3 -> 33.0 and keep undoDepth == 1!
		bool caughtUndo = false;
		try {
			(void)safeJournal.undo( [&]( uint64_t ent, const std::string& field, const std::optional<PropertyValue>& v ) {
				if ( ent == 2u && v.has_value() && std::get<double>( *v ) == 20.0 ) {
					throw std::runtime_error( "simulated undo failure" );
				}
				st[{ ent, field }] = *v;
			} );
		} catch ( const std::runtime_error& ) {
			caughtUndo = true;
		}
		CHECK( caughtUndo );
		CHECK( safeJournal.undoDepth() == 1u );
		CHECK( safeJournal.redoDepth() == 0u );
		CHECK_NEAR( std::get<double>( st[{ 1u, "a" }] ), 11.0, 1e-9 );
		CHECK_NEAR( std::get<double>( st[{ 2u, "b" }] ), 22.0, 1e-9 );
		CHECK_NEAR( std::get<double>( st[{ 3u, "c" }] ), 33.0, 1e-9 );

		// Succeeding undo moves tx cleanly to redo stack.
		CHECK( safeJournal.undo( [&]( uint64_t ent, const std::string& field, const std::optional<PropertyValue>& v ) {
			st[{ ent, field }] = *v;
		} ) );
		CHECK( safeJournal.undoDepth() == 0u && safeJournal.redoDepth() == 1u );
		CHECK_NEAR( std::get<double>( st[{ 1u, "a" }] ), 10.0, 1e-9 );
		CHECK_NEAR( std::get<double>( st[{ 2u, "b" }] ), 20.0, 1e-9 );
		CHECK_NEAR( std::get<double>( st[{ 3u, "c" }] ), 30.0, 1e-9 );

		// Redo throws on entity 2 (after entity 1 was applied): must compensate entity 1 -> 10.0 and keep redoDepth == 1!
		bool caughtRedo = false;
		try {
			(void)safeJournal.redo( [&]( uint64_t ent, const std::string& field, const std::optional<PropertyValue>& v ) {
				if ( ent == 2u && v.has_value() && std::get<double>( *v ) == 22.0 ) {
					throw std::runtime_error( "simulated redo failure" );
				}
				st[{ ent, field }] = *v;
			} );
		} catch ( const std::runtime_error& ) {
			caughtRedo = true;
		}
		CHECK( caughtRedo );
		CHECK( safeJournal.undoDepth() == 0u );
		CHECK( safeJournal.redoDepth() == 1u );
		CHECK_NEAR( std::get<double>( st[{ 1u, "a" }] ), 10.0, 1e-9 );
		CHECK_NEAR( std::get<double>( st[{ 2u, "b" }] ), 20.0, 1e-9 );
		CHECK_NEAR( std::get<double>( st[{ 3u, "c" }] ), 30.0, 1e-9 );
	}
}

// ============================================================================
// Suite 3: Multi-User HLC CRDT Convergence (120 Concurrent Edits x 3 Peers)
// ============================================================================
void runSuite3( const SceneEditorAndPrefabCoreConfig& cfg ) {
	std::cout << "[Suite 3] Multi-User HLC CRDT Convergence Proof (120 Ops across 3 Peers)...\n";

	CollaborativeCrdtSync author1( cfg, 1u, 10000ull );
	CollaborativeCrdtSync author2( cfg, 2u, 10007ull ); // +7 ms skew
	CollaborativeCrdtSync author3( cfg, 3u, 9996ull );  // -4 ms skew

	const std::array<std::string, 5> fields = { "pos", "rot", "intensity", "name", "active" };
	std::vector<CrdtOp> allOps;
	allOps.reserve( 120u );

	std::mt19937 rng( 0xC0FFEE42u );
	HybridLogicalClock prev1{};
	HybridLogicalClock prev2{};
	HybridLogicalClock prev3{};

	for ( uint32_t i = 0u; i < 120u; ++i ) {
		const uint32_t peerSlot = i % 3u;
		CollaborativeCrdtSync& author = ( peerSlot == 0u ) ? author1 : ( ( peerSlot == 1u ) ? author2 : author3 );
		HybridLogicalClock& prevClock = ( peerSlot == 0u ) ? prev1 : ( ( peerSlot == 1u ) ? prev2 : prev3 );

		const uint64_t entityId = 1000ull + static_cast<uint64_t>( rng() % 10u );
		const std::string& field = fields[rng() % fields.size()];
		const uint64_t wallMs = 10000ull + static_cast<uint64_t>( i / 4u ) * 3ull +
								( peerSlot == 1u ? 7ull : ( peerSlot == 2u ? 0ull : 2ull ) );

		std::optional<CrdtOp> op;
		if ( ( i % 11u ) == 10u ) {
			op = author.createDeleteOp( entityId, field, wallMs );
		} else if ( field == "pos" ) {
			op = author.createSetOp(
				entityId, field,
				PropertyValue{ EditorVec3{ static_cast<float>( i ) * 0.25f, -static_cast<float>( peerSlot ), 1.5f } },
				wallMs );
		} else if ( field == "rot" ) {
			const float ang = static_cast<float>( i ) * 0.1f;
			const simd_quatf q = simd_quaternion( ang, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
			op = author.createSetOp( entityId, field, PropertyValue{ EditorQuat::fromSimd( q ) }, wallMs );
		} else if ( field == "intensity" ) {
			op = author.createSetOp( entityId, field, PropertyValue{ static_cast<double>( i ) * 1.75 }, wallMs );
		} else if ( field == "name" ) {
			op = author.createSetOp( entityId, field,
									 PropertyValue{ "Peer" + std::to_string( peerSlot + 1u ) + "_Op" + std::to_string( i ) },
									 wallMs );
		} else {
			op = author.createSetOp( entityId, field, PropertyValue{ ( i & 1u ) == 0u }, wallMs );
		}

		CHECK( op.has_value() );
		if ( op.has_value() ) {
			if ( prevClock.peerId != 0u ) {
				CHECK( ( op->timestamp <=> prevClock ) > 0 );
			}
			prevClock = op->timestamp;
			allOps.push_back( *op );
		}
	}
	CHECK( allOps.size() == 120u );

	// Build 4 replicas receiving the exact same 120 ops in 4 completely different permutations (+ duplicates).
	CollaborativeCrdtSync repForward( cfg, 11u, 10000ull );
	CollaborativeCrdtSync repReverse( cfg, 12u, 10000ull );
	CollaborativeCrdtSync repShuffledDup( cfg, 13u, 10000ull );
	CollaborativeCrdtSync repSplitMergeA( cfg, 14u, 10000ull );
	CollaborativeCrdtSync repSplitMergeB( cfg, 15u, 10000ull );

	for ( const CrdtOp& op : allOps ) {
		const auto st = repForward.applyRemoteOp( op, 10500ull, false );
		CHECK( st == CrdtApplyStatus::Applied || st == CrdtApplyStatus::IgnoredStale );
	}

	for ( auto rit = allOps.rbegin(); rit != allOps.rend(); ++rit ) {
		const auto st = repReverse.applyRemoteOp( *rit, 10500ull, false );
		CHECK( st == CrdtApplyStatus::Applied || st == CrdtApplyStatus::IgnoredStale );
	}

	std::vector<CrdtOp> shuffled = allOps;
	std::shuffle( shuffled.begin(), shuffled.end(), std::mt19937( 0xDEADBEEFu ) );
	for ( const CrdtOp& op : shuffled ) {
		(void)repShuffledDup.applyRemoteOp( op, 10500ull, false );
	}
	// Re-deliver first 40 ops as duplicates -> idempotence proof!
	const uint64_t digestBeforeDup = repShuffledDup.computeStateDigest64();
	for ( size_t i = 0u; i < 40u; ++i ) {
		const auto dupSt = repShuffledDup.applyRemoteOp( shuffled[i], 10600ull, false );
		CHECK( dupSt == CrdtApplyStatus::IgnoredDuplicate || dupSt == CrdtApplyStatus::IgnoredStale );
	}
	CHECK( repShuffledDup.computeStateDigest64() == digestBeforeDup );

	// Split delivery into two partitions and merge states (associativity proof!).
	std::vector<CrdtOp> shuffled2 = allOps;
	std::shuffle( shuffled2.begin(), shuffled2.end(), std::mt19937( 0x12345678u ) );
	for ( size_t i = 0u; i < shuffled2.size(); ++i ) {
		if ( ( i & 1u ) == 0u ) {
			(void)repSplitMergeA.applyRemoteOp( shuffled2[i], 10500ull, false );
		} else {
			(void)repSplitMergeB.applyRemoteOp( shuffled2[i], 10500ull, false );
		}
	}
	(void)repSplitMergeA.mergeState( repSplitMergeB, 10600ull );
	(void)repSplitMergeB.mergeState( repSplitMergeA, 10600ull );

	// Also sync original authors with all ops.
	for ( const CrdtOp& op : shuffled ) {
		(void)author1.applyRemoteOp( op, 10600ull, false );
		(void)author2.applyRemoteOp( op, 10600ull, false );
		(void)author3.applyRemoteOp( op, 10600ull, false );
	}

	// Assert 100% bit-identical convergence across EVERY replica and author!
	const uint64_t expectedDigest = repForward.computeStateDigest64();
	CHECK( expectedDigest != 0ull );
	CHECK( repReverse.computeStateDigest64() == expectedDigest );
	CHECK( repShuffledDup.computeStateDigest64() == expectedDigest );
	CHECK( repSplitMergeA.computeStateDigest64() == expectedDigest );
	CHECK( repSplitMergeB.computeStateDigest64() == expectedDigest );
	CHECK( author1.computeStateDigest64() == expectedDigest );
	CHECK( author2.computeStateDigest64() == expectedDigest );
	CHECK( author3.computeStateDigest64() == expectedDigest );

	CHECK( repForward.registers() == repReverse.registers() );
	CHECK( repForward.registers() == repShuffledDup.registers() );
	CHECK( repForward.registers() == repSplitMergeA.registers() );
	CHECK( repForward.registers() == author1.registers() );
	CHECK( repForward.registers() == author2.registers() );
	CHECK( repForward.registers() == author3.registers() );

	// Adversarial identical-physical-time peerId tie-break commutativity check.
	const CrdtOp tieLow{ CrdtRegisterKey{ 777u, "tag" }, CrdtOpKind::SetProperty, PropertyValue{ std::string( "low" ) },
						 HybridLogicalClock{ 50000ull, 3u, 1u } };
	const CrdtOp tieHigh{ CrdtRegisterKey{ 777u, "tag" }, CrdtOpKind::SetProperty,
						  PropertyValue{ std::string( "high" ) }, HybridLogicalClock{ 50000ull, 3u, 9u } };
	CollaborativeCrdtSync commAB( cfg, 21u, 50000ull );
	CollaborativeCrdtSync commBA( cfg, 22u, 50000ull );
	(void)commAB.applyRemoteOp( tieLow, 50000ull );
	(void)commAB.applyRemoteOp( tieHigh, 50000ull );
	(void)commBA.applyRemoteOp( tieHigh, 50000ull );
	(void)commBA.applyRemoteOp( tieLow, 50000ull );
	CHECK( commAB.registers() == commBA.registers() );
	CHECK( std::get<std::string>( *commAB.getProperty( 777u, "tag" ) ) == "high" );

	// Excessive future clock drift rejection negative control (both applyRemoteOp and mergeState).
	const CrdtOp futureOp{ CrdtRegisterKey{ 888u, "drift" }, CrdtOpKind::SetProperty, PropertyValue{ 1.0 },
						   HybridLogicalClock{ 50000ull + cfg.crdt.maxClockDriftMs + 5000ull, 0u, 3u } };
	CHECK( commAB.applyRemoteOp( futureOp, 50000ull, true ) == CrdtApplyStatus::RejectedClockDrift );

	CollaborativeCrdtSync roguePeer( cfg, 31u, 50000ull + cfg.crdt.maxClockDriftMs + 5000ull );
	CHECK( roguePeer.createSetOp( 889u, "rogueDrift", PropertyValue{ 42.0 },
								  50000ull + cfg.crdt.maxClockDriftMs + 5000ull )
			   .has_value() );
	CHECK( commAB.mergeState( roguePeer, 50000ull, true ) == 0u );
	CHECK( !commAB.getProperty( 889u, "rogueDrift" ).has_value() );
	// Explicit opt-out (enforceDriftCheck = false) merges state when requested.
	CHECK( commAB.mergeState( roguePeer, 50000ull, false ) == 1u );
	CHECK( commAB.getProperty( 889u, "rogueDrift" ).has_value() );

	// Regression proof: CRDT must NEVER lock out LWW overwrites past max_crdt_ops (65,536 + 500 overwrites
	// across 2 peers must all succeed and converge 100% bit-identically!), while still enforcing max_crdt_ops
	// strictly on brand-new register key insertion.
	{
		CollaborativeCrdtSync peerA( cfg, 101u, 100000ull );
		CollaborativeCrdtSync peerB( cfg, 102u, 100000ull );
		const uint64_t totalOverwrites = static_cast<uint64_t>( cfg.crdt.maxCrdtOps ) + 500ull;
		uint64_t lastWallMs = 100000ull;
		for ( uint64_t i = 0ull; i < totalOverwrites; ++i ) {
			const uint64_t entId = 5000ull + ( i & 7ull );
			const std::string field = ( ( i & 8ull ) == 0ull ) ? "posX" : "intensity";
			const uint64_t wallMs = 100000ull + ( i / 16ull );
			lastWallMs = wallMs;
			const bool fromA = ( i & 1ull ) == 0ull;
			auto op = fromA ? peerA.createSetOp( entId, field, PropertyValue{ static_cast<double>( i ) }, wallMs )
							: peerB.createSetOp( entId, field, PropertyValue{ static_cast<double>( i ) }, wallMs );
			CHECK( op.has_value() );
			if ( op.has_value() ) {
				const auto st = fromA ? peerB.applyRemoteOp( *op, wallMs, true )
									  : peerA.applyRemoteOp( *op, wallMs, true );
				CHECK( st == CrdtApplyStatus::Applied || st == CrdtApplyStatus::IgnoredStale );
			}
		}
		(void)peerA.mergeState( peerB, lastWallMs, true );
		(void)peerB.mergeState( peerA, lastWallMs, true );
		CHECK( peerA.registers().size() == 16u );
		CHECK( peerA.totalAppliedOps() >= totalOverwrites );
		CHECK( peerA.computeStateDigest64() == peerB.computeStateDigest64() );
		CHECK( peerA.registers() == peerB.registers() );

		// Small register-cap test: reject brand-new key #5 while allowing existing keys to overwrite freely.
		SceneEditorAndPrefabCoreConfig capCfg = cfg;
		capCfg.crdt.maxCrdtOps = 4u;
		CollaborativeCrdtSync capA( capCfg, 201u, 200000ull );
		CollaborativeCrdtSync capB( capCfg, 202u, 200000ull );
		for ( uint64_t k = 1ull; k <= 4ull; ++k ) {
			auto initOp = capA.createSetOp( k, "v", PropertyValue{ static_cast<double>( k ) }, 200000ull + k );
			CHECK( initOp.has_value() );
			CHECK( capB.applyRemoteOp( *initOp, 200000ull + k, true ) == CrdtApplyStatus::Applied );
		}
		CHECK( !capA.createSetOp( 5ull, "v", PropertyValue{ 5.0 }, 200010ull ).has_value() );
		const CrdtOp extraNewOp{ CrdtRegisterKey{ 5ull, "v" }, CrdtOpKind::SetProperty, PropertyValue{ 5.0 },
								 HybridLogicalClock{ 200010ull, 0u, 203u } };
		CHECK( capA.applyRemoteOp( extraNewOp, 200010ull, true ) == CrdtApplyStatus::RejectedMaxOps );
		for ( uint32_t w = 0u; w < 504u; ++w ) {
			const uint64_t k = 1ull + ( w % 4u );
			auto ov = ( w & 1u ) == 0u
						  ? capA.createSetOp( k, "v", PropertyValue{ static_cast<double>( 100u + w ) }, 200020ull + w )
						  : capB.createSetOp( k, "v", PropertyValue{ static_cast<double>( 100u + w ) }, 200020ull + w );
			CHECK( ov.has_value() );
			if ( ov.has_value() ) {
				const auto st = ( w & 1u ) == 0u ? capB.applyRemoteOp( *ov, 200020ull + w, true )
												 : capA.applyRemoteOp( *ov, 200020ull + w, true );
				CHECK( st == CrdtApplyStatus::Applied || st == CrdtApplyStatus::IgnoredStale );
			}
		}
		CHECK( capA.registers().size() == 4u );
		CHECK( capA.computeStateDigest64() == capB.computeStateDigest64() );
		CHECK( capA.registers() == capB.registers() );

		// HLC UINT32_MAX logical counter overflow guard: receiving UINT32_MAX must carry into physicalTimeMs + 1.
		CollaborativeCrdtSync ovfPeer( cfg, 301u, 300000ull );
		const CrdtOp maxLogicOp{
			CrdtRegisterKey{ 999u, "clk" }, CrdtOpKind::SetProperty, PropertyValue{ 1.0 },
			HybridLogicalClock{ 300000ull, std::numeric_limits<uint32_t>::max(), 302u }
		};
		CHECK( ovfPeer.applyRemoteOp( maxLogicOp, 300000ull, true ) == CrdtApplyStatus::Applied );
		const HybridLogicalClock afterMax = ovfPeer.currentClock();
		CHECK( afterMax.physicalTimeMs == 300001ull && afterMax.logicalCounter == 0u );
		CHECK( ( afterMax <=> maxLogicOp.timestamp ) > 0 );
	}
}

// ============================================================================
// Suite 4: 3D Gizmo Translate / Rotate / Scale / Spline + Snapping + Inspector & Outliner
// ============================================================================
void runSuite4( const SceneEditorAndPrefabCoreConfig& cfg ) {
	std::cout << "[Suite 4] 3D Gizmo Analytical Math, Snapping, Screen Sizing & Data-Driven Inspector...\n";

	ViewportGizmoSolver solver( cfg );
	const simd_float3 camPos{ 0.0f, -10.0f, 5.0f };
	const simd_float3 camFwd = simd_normalize( simd_make_float3( 0.0f, 10.0f, -5.0f ) );
	const float fovYRad = 60.0f * kEditorDegToRad;
	const float vpH = 1080.0f;

	// 1. Constant Screen-Space Gizmo Sizing invariance across 2 m, 18 m, 150 m.
	for ( const float distM : { 2.0f, 18.0f, 150.0f } ) {
		const simd_float3 center = camPos + camFwd * distM;
		const float worldR = solver.computeWorldRadiusForConstantScreenSize( center, camPos, camFwd, fovYRad, vpH );
		const float projectedPx = worldR / ( 2.0f * distM * std::tan( 0.5f * fovYRad ) ) * vpH;
		CHECK_NEAR( projectedPx, cfg.gizmo.screenRadiusPx, 1e-4f );
	}

	// 2. Translate 1D Axis X (exact analytical + grid snapping).
	EditorTransform startXform{};
	startXform.position = simd_make_float3( 1.0f, 2.0f, 0.5f );
	const EditorRay grabXRay{ camPos, simd_normalize( simd_make_float3( 1.5f, 2.0f, 0.5f ) - camPos ) };
	const GizmoDragState dragX =
		solver.beginDrag( kGizmoTranslate, kAxisX, false, startXform, grabXRay, camPos, camFwd, fovYRad, vpH );
	CHECK( dragX.active );

	const EditorRay moveXRay{ camPos, simd_normalize( simd_make_float3( 1.5f + 3.37f, 2.0f, 0.5f ) - camPos ) };
	const GizmoDragResult resXFree = solver.updateDrag( dragX, moveXRay );
	CHECK( resXFree.valid );
	CHECK_NEAR( resXFree.translationDelta.x, 3.37f, 1e-4f );
	CHECK_NEAR( resXFree.translationDelta.y, 0.0f, 1e-5f );
	CHECK_NEAR( resXFree.translationDelta.z, 0.0f, 1e-5f );
	CHECK_NEAR( resXFree.transform.position.x, 4.37f, 1e-4f );

	GizmoSnapSettings gridSnap{};
	gridSnap.enableGridSnap = true;
	const GizmoDragResult resXSnap = solver.updateDrag( dragX, moveXRay, gridSnap );
	CHECK( resXSnap.valid );
	CHECK_NEAR( resXSnap.translationDelta.x, 3.25f, 1e-4f );
	CHECK_NEAR( resXSnap.transform.position.x, 4.25f, 1e-4f );

	const EditorRay moveXRayUp{ camPos, simd_normalize( simd_make_float3( 1.5f + 3.38f, 2.0f, 0.5f ) - camPos ) };
	const GizmoDragResult resXSnapUp = solver.updateDrag( dragX, moveXRayUp, gridSnap );
	CHECK( resXSnapUp.valid );
	CHECK_NEAR( resXSnapUp.translationDelta.x, 3.50f, 1e-4f );

	// 3. Translate 2D Plane XY (free + grid snapped).
	const EditorRay grabXYRay{ camPos, simd_normalize( simd_make_float3( 1.2f, 2.3f, 0.5f ) - camPos ) };
	const GizmoDragState dragXY =
		solver.beginDrag( kGizmoTranslate, kPlaneXY, false, startXform, grabXYRay, camPos, camFwd, fovYRad, vpH );
	CHECK( dragXY.active );
	const EditorRay moveXYRay{ camPos,
							   simd_normalize( simd_make_float3( 1.2f + 2.64f, 2.3f - 1.87f, 0.5f ) - camPos ) };
	const GizmoDragResult resXYFree = solver.updateDrag( dragXY, moveXYRay );
	CHECK( resXYFree.valid );
	CHECK_NEAR( resXYFree.translationDelta.x, 2.64f, 1e-4f );
	CHECK_NEAR( resXYFree.translationDelta.y, -1.87f, 1e-4f );
	CHECK_NEAR( resXYFree.translationDelta.z, 0.0f, 1e-5f );
	const GizmoDragResult resXYSnap = solver.updateDrag( dragXY, moveXYRay, gridSnap );
	CHECK( resXYSnap.valid );
	CHECK_NEAR( resXYSnap.translationDelta.x, 2.75f, 1e-4f );
	CHECK_NEAR( resXYSnap.translationDelta.y, -1.75f, 1e-4f );

	// 4. Rotate 1D Axis Z (exact 37 deg unsnapped + 15 deg angle snap -> 30 deg; 38 deg -> 45 deg).
	const simd_float3 rotCamPos{ 0.0f, 0.0f, 10.0f };
	const simd_float3 rotCamFwd{ 0.0f, 0.0f, -1.0f };
	EditorTransform rotStart{};
	rotStart.position = simd_make_float3( 0.0f, 0.0f, 0.0f );
	const EditorRay rotGrabRay{ rotCamPos, simd_normalize( simd_make_float3( 2.0f, 0.0f, 0.0f ) - rotCamPos ) };
	const GizmoDragState dragRotZ =
		solver.beginDrag( kGizmoRotate, kAxisZ, false, rotStart, rotGrabRay, rotCamPos, rotCamFwd, fovYRad, vpH );
	CHECK( dragRotZ.active );

	const float ang37 = 37.0f * kEditorDegToRad;
	const EditorRay rot37Ray{
		rotCamPos,
		simd_normalize( simd_make_float3( 2.0f * std::cos( ang37 ), 2.0f * std::sin( ang37 ), 0.0f ) - rotCamPos )
	};
	const GizmoDragResult resRotFree = solver.updateDrag( dragRotZ, rot37Ray );
	CHECK( resRotFree.valid );
	CHECK_NEAR( resRotFree.rotationDeltaRad, ang37, 1e-4f );
	const simd_float3 rotatedUnitX = simd_act( resRotFree.transform.rotation, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	CHECK_NEAR( rotatedUnitX.x, std::cos( ang37 ), 1e-4f );
	CHECK_NEAR( rotatedUnitX.y, std::sin( ang37 ), 1e-4f );

	GizmoSnapSettings angleSnap{};
	angleSnap.enableAngleSnap = true;
	const GizmoDragResult resRotSnap30 = solver.updateDrag( dragRotZ, rot37Ray, angleSnap );
	CHECK( resRotSnap30.valid );
	CHECK_NEAR( resRotSnap30.rotationDeltaRad * kEditorRadToDeg, 30.0f, 1e-3f );

	const float ang38 = 38.0f * kEditorDegToRad;
	const EditorRay rot38Ray{
		rotCamPos,
		simd_normalize( simd_make_float3( 2.0f * std::cos( ang38 ), 2.0f * std::sin( ang38 ), 0.0f ) - rotCamPos )
	};
	const GizmoDragResult resRotSnap45 = solver.updateDrag( dragRotZ, rot38Ray, angleSnap );
	CHECK( resRotSnap45.valid );
	CHECK_NEAR( resRotSnap45.rotationDeltaRad * kEditorRadToDeg, 45.0f, 1e-3f );

	// 5. Arcball free rotation.
	const EditorRay arcStartRay{ rotCamPos, simd_normalize( simd_make_float3( 0.2f, 0.0f, 0.0f ) - rotCamPos ) };
	const GizmoDragState dragArc = solver.beginDrag( kGizmoRotate, kArcballFree, false, rotStart, arcStartRay,
													 rotCamPos, rotCamFwd, fovYRad, vpH );
	CHECK( dragArc.active );
	const EditorRay arcMoveRay{ rotCamPos, simd_normalize( simd_make_float3( 0.0f, 0.5f, 0.0f ) - rotCamPos ) };
	const GizmoDragResult resArc = solver.updateDrag( dragArc, arcMoveRay );
	CHECK( resArc.valid );
	CHECK( resArc.rotationDeltaRad > 0.01f );
	CHECK_NEAR( simd_length( resArc.transform.rotation.vector ), 1.0f, 1e-5f );

	// 6. Scale Axis + Uniform + Scale Snap + Min-Clamp.
	const GizmoDragState dragScaleX =
		solver.beginDrag( kGizmoScale, kAxisX, false, startXform, grabXRay, camPos, camFwd, fovYRad, vpH );
	CHECK( dragScaleX.active );
	const float rW = dragScaleX.gizmoWorldRadius;
	const EditorRay scale2xRay{ camPos, simd_normalize( simd_make_float3( 1.5f + rW, 2.0f, 0.5f ) - camPos ) };
	const GizmoDragResult resScale2x = solver.updateDrag( dragScaleX, scale2xRay );
	CHECK( resScale2x.valid );
	CHECK_NEAR( resScale2x.transform.scale.x, 2.0f, 1e-4f );
	CHECK_NEAR( resScale2x.transform.scale.y, 1.0f, 1e-5f );

	GizmoSnapSettings scaleSnap{};
	scaleSnap.enableScaleSnap = true;
	const EditorRay scaleSnapRay{ camPos,
								  simd_normalize( simd_make_float3( 1.5f + 0.34f * rW, 2.0f, 0.5f ) - camPos ) };
	const GizmoDragResult resScaleSnap = solver.updateDrag( dragScaleX, scaleSnapRay, scaleSnap );
	CHECK( resScaleSnap.valid );
	CHECK_NEAR( resScaleSnap.transform.scale.x, 1.3f, 1e-4f );

	// Huge negative drag clamps cleanly to configured minScaleFactor (never negative/zero!).
	const EditorRay scaleNegRay{ camPos,
								 simd_normalize( simd_make_float3( 1.5f - 50.0f * rW, 2.0f, 0.5f ) - camPos ) };
	const GizmoDragResult resScaleClamp = solver.updateDrag( dragScaleX, scaleNegRay );
	CHECK( resScaleClamp.valid );
	CHECK_NEAR( resScaleClamp.transform.scale.x, cfg.gizmo.minScaleFactor, 1e-6f );

	// 7. Surface-Normal Snapping (align +Z up to 30-degree tilted slope).
	GizmoSnapSettings surfSnap{};
	surfSnap.enableSurfaceNormalSnap = true;
	surfSnap.surfaceOffsetM = 0.1f;
	const simd_float3 slopeNormal =
		simd_normalize( simd_make_float3( 0.0f, std::sin( 30.0f * kEditorDegToRad ), std::cos( 30.0f * kEditorDegToRad ) ) );
	const SurfaceSnapHit surfHit{ true, simd_make_float3( 5.0f, 6.0f, 1.0f ), slopeNormal };
	const GizmoDragResult resSurf = solver.updateDrag( dragX, moveXRay, surfSnap, surfHit );
	CHECK( resSurf.valid );
	const simd_float3 expectedPos = surfHit.hitPoint + slopeNormal * 0.1f;
	CHECK_NEAR( resSurf.transform.position.x, expectedPos.x, 1e-4f );
	CHECK_NEAR( resSurf.transform.position.y, expectedPos.y, 1e-4f );
	CHECK_NEAR( resSurf.transform.position.z, expectedPos.z, 1e-4f );
	const simd_float3 alignedUp = simd_act( resSurf.transform.rotation, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
	CHECK_NEAR( simd_dot( alignedUp, slopeNormal ), 1.0f, 1e-5f );

	// 8. Spline Handle Gizmo mode.
	const GizmoDragState dragSpline =
		solver.beginDrag( kGizmoSplineHandle, kAxisX, false, startXform, grabXRay, camPos, camFwd, fovYRad, vpH );
	CHECK( dragSpline.active );
	const GizmoDragResult resSpline = solver.updateDrag( dragSpline, moveXRay, gridSnap );
	CHECK( resSpline.valid );
	CHECK_NEAR( resSpline.splineTangentDelta.x, 3.25f, 1e-4f );

	// 9. Gizmo Axis Hit-Testing.
	const float hitR = solver.computeWorldRadiusForConstantScreenSize( startXform.position, camPos, camFwd, fovYRad, vpH );
	const EditorRay hitAxisZRay{
		camPos, simd_normalize( startXform.position + simd_make_float3( 0.0f, 0.0f, 0.6f * hitR ) - camPos )
	};
	CHECK( solver.hitTestGizmoAxis( hitAxisZRay, startXform, false, camPos, camFwd, fovYRad, vpH ) == kAxisZ );
	const EditorRay missAxisRay{ camPos, simd_normalize( simd_make_float3( 20.0f, 20.0f, 20.0f ) - camPos ) };
	CHECK( solver.hitTestGizmoAxis( missAxisRay, startXform, false, camPos, camFwd, fovYRad, vpH ) == kAxisNone );

	// 10. Data-Driven Property Inspector Registry & Hierarchical World Outliner.
	DataDrivenInspectorRegistry inspector( cfg );
	CHECK( inspector.registerProperty( PropertyDescriptor{
		"Light", "intensity", "Light Intensity", "Lighting", "cd", PropertyValueKind::Double, 0.0, 10000.0, 10.0, true,
		false, PropertyValue{ 500.0 } } ) );
	CHECK( inspector.registerProperty( PropertyDescriptor{
		"Light", "assetGuid", "Asset GUID", "Metadata", "", PropertyValueKind::String, 0.0, 0.0, 0.0, false, true,
		PropertyValue{ std::string( "guid-0" ) } } ) );

	const auto okVal = inspector.validateAndSanitize( "Light", "intensity", PropertyValue{ 1200.0 } );
	CHECK( okVal.accepted && !okVal.wasClamped && std::get<double>( okVal.sanitizedValue ) == 1200.0 );
	const auto clampVal = inspector.validateAndSanitize( "Light", "intensity", PropertyValue{ 99999.0 } );
	CHECK( clampVal.accepted && clampVal.wasClamped && std::get<double>( clampVal.sanitizedValue ) == 10000.0 );
	const auto roVal = inspector.validateAndSanitize( "Light", "assetGuid", PropertyValue{ std::string( "hack" ) } );
	CHECK( !roVal.accepted );
	const auto badTypeVal = inspector.validateAndSanitize( "Light", "intensity", PropertyValue{ true } );
	CHECK( !badTypeVal.accepted );
	const auto nanVal =
		inspector.validateAndSanitize( "Light", "intensity", PropertyValue{ std::numeric_limits<double>::quiet_NaN() } );
	CHECK( !nanVal.accepted );

	// Outliner hierarchy: Root(1) -> Group(2) -> HeroLamp(3), HiddenProp(4); Root(1) -> CameraRig(5).
	CHECK( inspector.addOutlinerNode( OutlinerNode{ 1u, 0u, "WorldRoot", "Group", { "level" }, true, false, 0u } ) );
	CHECK( inspector.addOutlinerNode( OutlinerNode{ 2u, 1u, "StreetCluster", "Group", { "exterior" }, true, false, 0u } ) );
	CHECK( inspector.addOutlinerNode(
		OutlinerNode{ 3u, 2u, "HeroStreetLamp", "Light", { "exterior", "hero" }, true, false, 20u } ) );
	CHECK( inspector.addOutlinerNode(
		OutlinerNode{ 4u, 2u, "HiddenLampDebug", "Light", { "debug" }, false, false, 0u } ) );
	CHECK( inspector.addOutlinerNode( OutlinerNode{ 5u, 1u, "CameraRig", "Camera", { "cine" }, true, false, 0u } ) );

	// Reject circular reparenting cleanly.
	CHECK( !inspector.reparentOutlinerNode( 1u, 3u ) );
	CHECK( !inspector.reparentOutlinerNode( 2u, 3u ) );

	const auto dfs = inspector.traverseDepthFirst();
	CHECK( dfs.size() == 5u );
	CHECK( dfs[0].entityId == 1u && dfs[0].depth == 0u );

	// Case-insensitive search for "lamp" with visibleOnly=true + ancestor preservation -> [1, 2, 3].
	OutlinerFilter lampFilter{};
	lampFilter.nameSubstring = "LAMP";
	lampFilter.visibleOnly = true;
	lampFilter.includeAncestorsOfMatches = true;
	const auto found = inspector.filterOutliner( lampFilter );
	CHECK( found.size() == 3u );
	if ( found.size() == 3u ) {
		CHECK( found[0].entityId == 1u && found[0].depth == 0u );
		CHECK( found[1].entityId == 2u && found[1].depth == 1u );
		CHECK( found[2].entityId == 3u && found[2].depth == 2u );
	}

	// Linear-time O(N) recursive outliner deletion regression check on a 2,048-node hierarchy.
	{
		DataDrivenInspectorRegistry bigOutliner( cfg );
		CHECK( bigOutliner.addOutlinerNode( OutlinerNode{ 1u, 0u, "Root", "Group", {}, true, false, 0u } ) );
		CHECK( bigOutliner.addOutlinerNode( OutlinerNode{ 2u, 1u, "DeleteBranch", "Group", {}, true, false, 0u } ) );
		CHECK( bigOutliner.addOutlinerNode( OutlinerNode{ 3u, 1u, "KeepBranch", "Group", {}, true, false, 0u } ) );
		// Build a 1,023-node binary subtree under DeleteBranch (total 1,024 nodes to delete)
		// and 1,022 nodes under KeepBranch.
		for ( uint64_t i = 4u; i <= 1026u; ++i ) {
			const uint64_t parentId = ( i <= 5u ) ? 2u : ( 4u + ( ( i - 6u ) / 2u ) );
			CHECK( bigOutliner.addOutlinerNode(
				OutlinerNode{ i, parentId, "Del_" + std::to_string( i ), "Mesh", {}, true, false, 0u } ) );
		}
		for ( uint64_t i = 1027u; i <= 2048u; ++i ) {
			const uint64_t parentId = ( i <= 1028u ) ? 3u : ( 1027u + ( ( i - 1029u ) / 2u ) );
			CHECK( bigOutliner.addOutlinerNode(
				OutlinerNode{ i, parentId, "Keep_" + std::to_string( i ), "Mesh", {}, true, false, 0u } ) );
		}
		CHECK( bigOutliner.outlinerNodeCount() == 2048u );
		CHECK( bigOutliner.removeOutlinerNode( 2u, true ) );
		CHECK( bigOutliner.outlinerNodeCount() == 1024u ); // Root(1) + KeepBranch(3) + 1022 Keep nodes
		const auto remaining = bigOutliner.traverseDepthFirst();
		CHECK( remaining.size() == 1024u );
		for ( const auto& entry : remaining ) {
			CHECK( entry.entityId == 1u || entry.entityId == 3u || entry.entityId >= 1027u );
		}
	}
}

// ============================================================================
// Suite 5: Live Metal 3.1 GPU Viewport ID-Buffer Picking + CPU <-> GPU Parity
// ============================================================================
void runSuite5( const SceneEditorAndPrefabCoreConfig& cfg, id<MTLDevice> gpu, id<MTLCommandQueue> queue,
				id<MTLLibrary> lib ) {
	std::cout << "[Suite 5] Live Metal 3.1 GPU Viewport ID-Buffer Picking + CPU <-> GPU Parity...\n";

	ViewportIdPickGpuEngine gpuPicker;
	gpuPicker.init( gpu, queue, lib, cfg );
	CHECK( gpuPicker.isEnabled() );
	CHECK( gpuPicker.vramBytesAllocated() > 0ull );
	CHECK( gpuPicker.vramBytesAllocated() <= cfg.idPick.maxVramBudgetBytes );

	// Construct 256 pickable primitives:
	//   [0] Hidden blocker at x=2.0 m (must be skipped!)
	//   [1] Locked sphere at x=3.0 m (hit normally; skipped when kIdPickFlagIgnoreLocked set!)
	//   [2] Nearest normal sphere at x=5.0 m, r=0.5 m -> exact entry depth = 4.5 m (entity 1001, subPart 11)
	//   [3] Mid normal sphere at x=8.0 m, r=0.5 m (entity 1002)
	//   [4] Far gizmo overlay sphere at x=12.0 m, r=0.5 m -> exact entry depth = 11.5 m (entity 9001, subPart 3)
	//   [5],[6] Exact depth-tie pair off to the right (+Y = -3.0 m, x=7.0 m, r=0.6 m) -> lower index [5] wins!
	//   [7..255] Distributed 3D grid of pickable primitives across the frustum.
	std::vector<PickablePrimitiveGpu> prims;
	prims.reserve( 256u );

	auto makePrim = []( float x, float y, float z, float r, uint32_t ent, uint32_t sub, uint32_t flags ) {
		PickablePrimitiveGpu p{};
		p.worldCenter = simd_make_float3( x, y, z );
		p.radiusM = r;
		p.entityId = ent;
		p.subPartId = sub;
		p.flags = flags;
		return p;
	};

	prims.push_back( makePrim( 2.0f, 0.0f, 0.0f, 0.5f, 999u, 0u, kPickFlagHidden ) );
	prims.push_back( makePrim( 3.0f, 0.0f, 0.0f, 0.4f, 1000u, 7u, kPickFlagLocked ) );
	prims.push_back( makePrim( 5.0f, 0.0f, 0.0f, 0.5f, 1001u, 11u, kPickFlagNone ) );
	prims.push_back( makePrim( 8.0f, 0.0f, 0.0f, 0.5f, 1002u, 12u, kPickFlagNone ) );
	prims.push_back( makePrim( 12.0f, 0.0f, 0.0f, 0.5f, 9001u, 3u, kPickFlagGizmoOverlay ) );
	prims.push_back( makePrim( 7.0f, -2.5f, 0.0f, 0.6f, 2001u, 1u, kPickFlagNone ) );
	prims.push_back( makePrim( 7.0f, -2.5f, 0.0f, 0.6f, 2002u, 2u, kPickFlagNone ) );

	const uint16_t vpW = static_cast<uint16_t>( cfg.idPick.defaultViewportWidth );
	const uint16_t vpH = static_cast<uint16_t>( cfg.idPick.defaultViewportHeight );
	const float aspect = static_cast<float>( vpW ) / static_cast<float>( vpH );
	const simd_float3 eye{ 0.0f, 0.0f, 0.0f };
	const simd_float3 target{ 1.0f, 0.0f, 0.0f };
	const simd_float3 up{ 0.0f, 0.0f, 1.0f };
	const simd_float4x4 view = makeLookAtRH( eye, target, up );
	const simd_float4x4 projStd = makePerspectiveStandardZ( 60.0f * kEditorDegToRad, aspect, 0.1f, 500.0f );
	const simd_float4x4 projRev = makePerspectiveReversedZ( 60.0f * kEditorDegToRad, aspect, 0.1f, 500.0f );
	const simd_float4x4 vpStd = simd_mul( projStd, view );
	const simd_float4x4 invVpStd = simd_inverse( vpStd );
	const simd_float4x4 vpRev = simd_mul( projRev, view );
	const simd_float4x4 invVpRev = simd_inverse( vpRev );

	auto makeUniforms = [&]( const simd_float4x4& invVp, simd_float2 px, uint32_t flags ) {
		IdPickUniforms u{};
		u.invViewProj = invVp;
		u.cameraPos = editorMakePackedFloat3( eye.x, eye.y, eye.z );
		u.primitiveCount = static_cast<uint32_t>( prims.size() );
		u.pickPixelXY = px;
		u.viewportDims = simd_make_ushort2( vpW, vpH );
		u.flags = flags;
		return u;
	};

	// Precompute the 3 analytical test rays (center, depth-tie target, corner sky miss)
	// so distributed background spheres never accidentally occlude deterministic ray tests.
	const simd_float3 centerRayDir = simd_make_float3( 1.0f, 0.0f, 0.0f );
	const simd_float3 tieRayDir = simd_normalize( simd_make_float3( 7.0f, -2.5f, 0.0f ) );
	EditorFloat3 cornerRayOrigin{};
	EditorFloat3 cornerRayDir{};
	CHECK( editorUnprojectPickRay( makeUniforms( invVpStd, simd_make_float2( 1.0f, 1.0f ), kIdPickFlagNone ),
								   cornerRayOrigin, cornerRayDir ) );
	CHECK_NEAR( simd_length( cornerRayOrigin - eye ), 0.0f, 1e-5f );

	auto clearsRay = [&]( simd_float3 pt, float r, simd_float3 rayDir ) noexcept -> bool {
		const float along = simd_dot( pt - eye, rayDir );
		if ( along <= 0.0f ) {
			return true;
		}
		const simd_float3 closest = eye + rayDir * along;
		return simd_length( pt - closest ) > ( r + 0.6f );
	};

	std::mt19937 rng( 0x517CC1B7u );
	std::uniform_real_distribution<float> distX( 4.0f, 35.0f );
	std::uniform_real_distribution<float> distYZ( -12.0f, 12.0f );
	std::uniform_real_distribution<float> distR( 0.25f, 0.9f );
	while ( prims.size() < 256u ) {
		const float px = distX( rng );
		const float py = distYZ( rng );
		const float pz = distYZ( rng );
		const float r = distR( rng );
		const simd_float3 pos = simd_make_float3( px, py, pz );
		if ( !clearsRay( pos, r, centerRayDir ) || !clearsRay( pos, r, tieRayDir ) ||
			 !clearsRay( pos, r, cornerRayDir ) ) {
			continue;
		}
		const uint32_t idx = static_cast<uint32_t>( prims.size() );
		prims.push_back( makePrim( px, py, pz, r, 3000u + idx, idx % 8u, kPickFlagNone ) );
	}
	CHECK( gpuPicker.uploadPrimitives( prims ) == 256u );

	auto projectToPixel = [&]( const simd_float4x4& vpMat, simd_float3 worldPt ) -> simd_float2 {
		const simd_float4 clip = simd_mul( vpMat, simd_make_float4( worldPt.x, worldPt.y, worldPt.z, 1.0f ) );
		const float ndcX = clip.x / clip.w;
		const float ndcY = clip.y / clip.w;
		return simd_make_float2( ( ndcX * 0.5f + 0.5f ) * static_cast<float>( vpW ),
								 ( 0.5f - ndcY * 0.5f ) * static_cast<float>( vpH ) );
	};

	uint32_t nanInfCount = 0u;
	double totalGpuMs = 0.0;
	uint32_t dispatchCount = 0u;
	auto checkParity = [&]( const IdPickUniforms& u ) -> IdPickResultGpu {
		double gpuMs = 0.0;
		const IdPickResultGpu gpuRes = gpuPicker.pickRay( u, &gpuMs );
		const IdPickResultGpu cpuRes = evaluateIdPickRayCpu( u, prims );
		totalGpuMs += gpuMs;
		++dispatchCount;
		if ( !std::isfinite( gpuRes.hitDepthZ ) || !std::isfinite( cpuRes.hitDepthZ ) ) {
			++nanInfCount;
		}
		CHECK( gpuRes.hitValid == cpuRes.hitValid );
		CHECK( gpuRes.hitEntityId == cpuRes.hitEntityId );
		CHECK( gpuRes.hitSubPartId == cpuRes.hitSubPartId );
		CHECK_NEAR( gpuRes.hitDepthZ, cpuRes.hitDepthZ, 1e-4f );
		return gpuRes;
	};

	const simd_float2 centerPx = simd_make_float2( static_cast<float>( vpW ) * 0.5f, static_cast<float>( vpH ) * 0.5f );

	// 1. Center pick (default flags): Hidden [0] skipped, Locked [1] at 3.0-0.4=2.6 m wins!
	const IdPickResultGpu rLocked = checkParity( makeUniforms( invVpStd, centerPx, kIdPickFlagNone ) );
	CHECK( rLocked.hitValid == 1u );
	CHECK( rLocked.hitEntityId == 1000u && rLocked.hitSubPartId == 7u );
	CHECK_NEAR( rLocked.hitDepthZ, 2.6f, 1e-4f );

	// 2. Center pick with kIdPickFlagIgnoreLocked: Nearest unlocked [2] at 5.0-0.5=4.5 m wins!
	const IdPickResultGpu rNearest = checkParity( makeUniforms( invVpStd, centerPx, kIdPickFlagIgnoreLocked ) );
	CHECK( rNearest.hitValid == 1u );
	CHECK( rNearest.hitEntityId == 1001u && rNearest.hitSubPartId == 11u );
	CHECK_NEAR( rNearest.hitDepthZ, 4.5f, 1e-4f );

	// 3. Same pick with Reversed-Z projection matrix -> exact same entity & depth!
	const IdPickResultGpu rRevZ = checkParity( makeUniforms( invVpRev, centerPx, kIdPickFlagIgnoreLocked ) );
	CHECK( rRevZ.hitValid == 1u );
	CHECK( rRevZ.hitEntityId == 1001u && rRevZ.hitSubPartId == 11u );
	CHECK_NEAR( rRevZ.hitDepthZ, 4.5f, 1e-4f );

	// 4. Center pick with kIdPickFlagGizmoPriority: Far gizmo [4] at 12.0-0.5=11.5 m beats closer geometry!
	const IdPickResultGpu rGizmo =
		checkParity( makeUniforms( invVpStd, centerPx, kIdPickFlagIgnoreLocked | kIdPickFlagGizmoPriority ) );
	CHECK( rGizmo.hitValid == 1u );
	CHECK( rGizmo.hitEntityId == 9001u && rGizmo.hitSubPartId == 3u );
	CHECK_NEAR( rGizmo.hitDepthZ, 11.5f, 1e-4f );

	// 5. Exact depth-tie pick -> deterministic lowest primitive index [5] (entity 2001) wins on BOTH CPU & GPU!
	const simd_float2 tiePx = projectToPixel( vpStd, simd_make_float3( 7.0f, -2.5f, 0.0f ) );
	const IdPickResultGpu rTie = checkParity( makeUniforms( invVpStd, tiePx, kIdPickFlagNone ) );
	CHECK( rTie.hitValid == 1u );
	CHECK( rTie.hitEntityId == 2001u && rTie.hitSubPartId == 1u );

	// 6. Empty sky corner pick -> clean miss (hitValid == 0).
	const IdPickResultGpu rMiss =
		checkParity( makeUniforms( invVpStd, simd_make_float2( 1.0f, 1.0f ), kIdPickFlagNone ) );
	CHECK( rMiss.hitValid == 0u && rMiss.hitEntityId == 0u && rMiss.hitDepthZ == 0.0f );

	// 7. 30-ray viewport sweep (hits & misses across both Standard-Z and Reversed-Z).
	uint32_t sweepHits = 0u;
	for ( int row = 0; row < 5; ++row ) {
		for ( int col = 0; col < 6; ++col ) {
			const float px = ( static_cast<float>( col ) + 0.5f ) / 6.0f * static_cast<float>( vpW );
			const float py = ( static_cast<float>( row ) + 0.5f ) / 5.0f * static_cast<float>( vpH );
			const bool useRev = ( ( row + col ) & 1 ) != 0;
			const IdPickResultGpu res = checkParity(
				makeUniforms( useRev ? invVpRev : invVpStd, simd_make_float2( px, py ), kIdPickFlagNone ) );
			if ( res.hitValid != 0u ) {
				++sweepHits;
			}
		}
	}
	CHECK( sweepHits > 0u );

	// 8. Reversed-Z Orthographic Picking & Far-Distance Sphere Precision Regression Checks (CPU + GPU).
	{
		auto makeOrthoStdZ = []( float halfW, float halfH, float zn, float zf ) noexcept -> simd_float4x4 {
			simd_float4x4 m{};
			m.columns[0] = simd_make_float4( 1.0f / halfW, 0.0f, 0.0f, 0.0f );
			m.columns[1] = simd_make_float4( 0.0f, 1.0f / halfH, 0.0f, 0.0f );
			m.columns[2] = simd_make_float4( 0.0f, 0.0f, -1.0f / ( zf - zn ), 0.0f );
			m.columns[3] = simd_make_float4( 0.0f, 0.0f, -zn / ( zf - zn ), 1.0f );
			return m;
		};
		auto makeOrthoRevZ = []( float halfW, float halfH, float zn, float zf ) noexcept -> simd_float4x4 {
			simd_float4x4 m{};
			m.columns[0] = simd_make_float4( 1.0f / halfW, 0.0f, 0.0f, 0.0f );
			m.columns[1] = simd_make_float4( 0.0f, 1.0f / halfH, 0.0f, 0.0f );
			m.columns[2] = simd_make_float4( 0.0f, 0.0f, 1.0f / ( zf - zn ), 0.0f );
			m.columns[3] = simd_make_float4( 0.0f, 0.0f, zf / ( zf - zn ), 1.0f );
			return m;
		};

		const simd_float4x4 invOrthoStd = simd_inverse( simd_mul( makeOrthoStdZ( 10.0f, 10.0f, 0.1f, 100.0f ), view ) );
		const simd_float4x4 invOrthoRev = simd_inverse( simd_mul( makeOrthoRevZ( 10.0f, 10.0f, 0.1f, 100.0f ), view ) );
		const simd_float4x4 invOrthoSymRev = simd_inverse( simd_mul( makeOrthoRevZ( 10.0f, 10.0f, -50.0f, 50.0f ), view ) );

		// Both Standard-Z and Reversed-Z Orthographic center picks must select front unlocked sphere [2] at x=5.0
		// (depth = 4.4 from near=0.1), NOT the rear gizmo sphere [4] at x=12.0!
		const IdPickResultGpu rOrthoStd = checkParity(
			makeUniforms( invOrthoStd, centerPx, kIdPickFlagOrthographic | kIdPickFlagIgnoreLocked ) );
		const IdPickResultGpu rOrthoRev = checkParity(
			makeUniforms( invOrthoRev, centerPx, kIdPickFlagOrthographic | kIdPickFlagIgnoreLocked ) );
		CHECK( rOrthoStd.hitValid == 1u && rOrthoStd.hitEntityId == 1001u );
		CHECK( rOrthoRev.hitValid == 1u && rOrthoRev.hitEntityId == 1001u );
		CHECK_NEAR( rOrthoStd.hitDepthZ, 4.4f, 1e-3f );
		CHECK_NEAR( rOrthoRev.hitDepthZ, 4.4f, 1e-3f );

		// Symmetric Reversed-Z Ortho [-50, +50] also starts on near plane (x=-50) and hits front sphere [2] (depth=54.5)!
		const IdPickResultGpu rOrthoSymRev = checkParity(
			makeUniforms( invOrthoSymRev, centerPx, kIdPickFlagOrthographic | kIdPickFlagIgnoreLocked ) );
		CHECK( rOrthoSymRev.hitValid == 1u && rOrthoSymRev.hitEntityId == 1001u );
		CHECK_NEAR( rOrthoSymRev.hitDepthZ, 54.5f, 1e-3f );

		// Far-distance ray-sphere precision check (x = 15,000 m, r = 0.5 m: old b^2 - c cancels catastrophically!).
		const PickablePrimitiveGpu farSphere = makePrim( 15000.0f, 0.2f, 0.0f, 0.5f, 7777u, 1u, kPickFlagNone );
		float farHitDepth = 0.0f;
		CHECK( editorIntersectRayPrimitive( simd_make_float3( 0.0f, 0.0f, 0.0f ),
											simd_make_float3( 1.0f, 0.0f, 0.0f ), farSphere, kIdPickFlagNone,
											farHitDepth ) );
		CHECK_NEAR( farHitDepth, 15000.0f - std::sqrt( 0.25f - 0.04f ), 1e-2f );
		const PickablePrimitiveGpu farMissSphere = makePrim( 15000.0f, 0.6f, 0.0f, 0.5f, 7778u, 1u, kPickFlagNone );
		CHECK( !editorIntersectRayPrimitive( simd_make_float3( 0.0f, 0.0f, 0.0f ),
											 simd_make_float3( 1.0f, 0.0f, 0.0f ), farMissSphere, kIdPickFlagNone,
											 farHitDepth ) );
	}
	CHECK( nanInfCount == 0u );

	const double avgGpuMs = ( dispatchCount > 0u ) ? ( totalGpuMs / static_cast<double>( dispatchCount ) ) : 0.0;
	std::printf( "  [GPU Pick Metrics] device=%s dispatches=%u sweepHits=%u avgGpuMs=%.4f vramBytes=%llu nanInf=%u\n",
				 gpu.name.UTF8String, dispatchCount, sweepHits, avgGpuMs,
				 static_cast<unsigned long long>( gpuPicker.vramBytesAllocated() ), nanInfCount );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path orraRoot = discoverOrraMetalRoot();
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			if ( gpu == nil ) {
				std::cerr << "[FAIL] No Apple Silicon Metal GPU device available.\n";
				return 1;
			}
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			if ( queue == nil ) {
				std::cerr << "[FAIL] Unable to create MTLCommandQueue.\n";
				return 1;
			}

			const std::filesystem::path hdrPath = orraRoot / "Engine/Tools/Editor/SceneEditorAndPrefabCore.h";
			const std::filesystem::path metalPath = orraRoot / "Engine/Tools/Editor/SceneEditorAndPrefabCore.metal";
			const std::string metalSrc = mergeMetalHeaderAndShader( hdrPath, metalPath );
			id<MTLLibrary> lib = compileMetal31Strict( gpu, metalSrc );

			const SceneEditorAndPrefabCoreConfig cfg = runSuite0( orraRoot, gpu, queue, lib );
			runSuite1( cfg );
			runSuite2( cfg );
			runSuite3( cfg );
			runSuite4( cfg );
			runSuite5( cfg, gpu, queue, lib );

			if ( gFailures != 0 ) {
				std::cerr << "SceneEditorAndPrefabCoreTest FAILED with " << gFailures << " failure(s).\n";
				return 1;
			}
			std::cout << "SceneEditorAndPrefabCoreTest PASSED (Suites 0..5, 0 failures, 0 NaN/Inf).\n";
			return 0;
		} catch ( const std::exception& ex ) {
			std::cerr << "[FATAL] Unhandled exception: " << ex.what() << "\n";
			return 1;
		}
	}
}
