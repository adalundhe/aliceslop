#pragma once
#ifndef ORRA_ENGINE_TOOLS_EDITOR_SCENE_EDITOR_AND_PREFAB_CORE_HPP
#define ORRA_ENGINE_TOOLS_EDITOR_SCENE_EDITOR_AND_PREFAB_CORE_HPP

// ============================================================================
// OrraMetal Cutting-Edge Pillar 7: SceneEditorAndPrefabCore
//
// 100% engine-generic C++20 + Metal 3.1 core editor foundation:
//   1. Strict Mirrored JSON Configuration (zero hard-coded policy limits)
//   2. NestedPrefabGraph (multi-level Base -> Variant -> SceneInstance,
//      sparse per-property overrides, automatic Base propagation, cycle
//      detection, and deterministic 3-way merge)
//   3. TransactionalUndoJournal (compound transactions, reverse rollback,
//      time-window drag-edit coalescing, bounded ring retention)
//   4. CollaborativeCrdtSync (Hybrid-Logical-Clock LWW-Register-Map CRDT:
//      provably commutative, associative, and idempotent)
//   5. ViewportGizmoSolver (ray-axis translate, ray-plane translate,
//      ray-circle & arcball rotate, uniform/axis scale, spline handles,
//      grid/angle/scale/surface-normal snapping, constant screen-space size)
//   6. DataDrivenInspectorRegistry (reflection metadata with clamping &
//      validation + hierarchical World Outliner traversal & search filtering)
//   7. CPU Reference & Metal 3.1 GPU ViewportIdPickGpuEngine (parallel ray
//      intersection + atomic depth nearest-hit selection, 0 B VRAM disabled)
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Tools/Editor/SceneEditorAndPrefabCore.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#if defined( __OBJC__ ) && defined( __APPLE__ )
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Render/MetalEncoding.hpp"
#endif

namespace engine::tools::editor {

// ============================================================================
// 1. Strict Mirrored Configuration Schema (Zero Hard-Coded Policy Limits)
//    Mirrored path:
//      Engine/Config/Tools/Editor/scene_editor_and_prefab_core_config.json
// ============================================================================

struct PrefabGraphConfig {
	uint32_t maxPrefabNestingDepth = 32u;
	uint32_t maxPrefabs = 16384u;
	uint32_t maxOverridesPerNode = 2048u;

	[[nodiscard]] bool operator==( const PrefabGraphConfig& ) const noexcept = default;
};

struct UndoJournalConfig {
	uint32_t maxUndoDepth = 512u;
	uint32_t dragCoalesceWindowMs = 350u;
	uint32_t maxEditsPerTransaction = 4096u;

	[[nodiscard]] bool operator==( const UndoJournalConfig& ) const noexcept = default;
};

struct CrdtSyncConfig {
	uint32_t maxCrdtPeers = 64u;
	uint32_t maxCrdtOps = 65536u;
	uint32_t maxClockDriftMs = 60000u;

	[[nodiscard]] bool operator==( const CrdtSyncConfig& ) const noexcept = default;
};

struct ViewportGizmoConfig {
	float screenRadiusPx = 90.0f;
	float axisHitThresholdPx = 12.0f;
	float gridSnapIncrementM = 0.25f;
	float angleSnapIncrementDeg = 15.0f;
	float scaleSnapIncrement = 0.1f;
	float minScaleFactor = 0.001f;
	float maxScaleFactor = 10000.0f;
	float surfaceNormalOffsetM = 0.0f;

	[[nodiscard]] bool operator==( const ViewportGizmoConfig& ) const noexcept = default;
};

struct ViewportIdPickConfig {
	uint32_t defaultViewportWidth = 1920u;
	uint32_t defaultViewportHeight = 1080u;
	uint32_t maxPickPrimitives = 65536u;
	uint64_t maxVramBudgetBytes = 16777216ull;
	uint32_t pickThreadgroupSize = 64u;

	[[nodiscard]] bool operator==( const ViewportIdPickConfig& ) const noexcept = default;
};

struct InspectorConfig {
	uint32_t maxRegisteredProperties = 8192u;
	uint32_t maxOutlinerNodes = 65536u;
	uint32_t maxHierarchyDepth = 64u;
	uint32_t maxSearchResults = 4096u;

	[[nodiscard]] bool operator==( const InspectorConfig& ) const noexcept = default;
};

struct SceneEditorAndPrefabCoreConfig {
	bool enabled = true;
	PrefabGraphConfig prefabs{};
	UndoJournalConfig undo{};
	CrdtSyncConfig crdt{};
	ViewportGizmoConfig gizmo{};
	ViewportIdPickConfig idPick{};
	InspectorConfig inspector{};

	[[nodiscard]] bool operator==( const SceneEditorAndPrefabCoreConfig& ) const noexcept = default;

	[[nodiscard]] uint64_t estimateGpuVramBytes() const noexcept {
		if ( !enabled ) {
			return 0ull;
		}
		const uint64_t primBytes = static_cast<uint64_t>( idPick.maxPickPrimitives ) *
								   static_cast<uint64_t>( sizeof( PickablePrimitiveGpu ) );
		const uint64_t depthKeyBytes =
			static_cast<uint64_t>( idPick.maxPickPrimitives ) * static_cast<uint64_t>( sizeof( uint32_t ) );
		const uint64_t atomicStateBytes = 2ull * static_cast<uint64_t>( sizeof( uint32_t ) );
		const uint64_t resultBytes = static_cast<uint64_t>( sizeof( IdPickResultGpu ) );
		return primBytes + depthKeyBytes + atomicStateBytes + resultBytes;
	}

	[[nodiscard]] bool isValid() const noexcept {
		const bool basicOk =
			prefabs.maxPrefabNestingDepth >= 1u && prefabs.maxPrefabs >= 1u && prefabs.maxOverridesPerNode >= 1u &&
			undo.maxUndoDepth >= 1u && undo.maxEditsPerTransaction >= 1u && crdt.maxCrdtPeers >= 1u &&
			crdt.maxCrdtOps >= 1u && crdt.maxClockDriftMs >= 1u && std::isfinite( gizmo.screenRadiusPx ) &&
			gizmo.screenRadiusPx >= 4.0f && std::isfinite( gizmo.axisHitThresholdPx ) &&
			gizmo.axisHitThresholdPx >= 1.0f && gizmo.axisHitThresholdPx <= gizmo.screenRadiusPx &&
			std::isfinite( gizmo.gridSnapIncrementM ) && gizmo.gridSnapIncrementM >= 1.0e-4f &&
			std::isfinite( gizmo.angleSnapIncrementDeg ) && gizmo.angleSnapIncrementDeg >= 0.01f &&
			gizmo.angleSnapIncrementDeg <= 180.0f && std::isfinite( gizmo.scaleSnapIncrement ) &&
			gizmo.scaleSnapIncrement >= 1.0e-4f && std::isfinite( gizmo.minScaleFactor ) &&
			gizmo.minScaleFactor > 0.0f && std::isfinite( gizmo.maxScaleFactor ) &&
			gizmo.minScaleFactor < gizmo.maxScaleFactor && std::isfinite( gizmo.surfaceNormalOffsetM ) &&
			idPick.defaultViewportWidth >= 1u && idPick.defaultViewportWidth <= 65535u &&
			idPick.defaultViewportHeight >= 1u && idPick.defaultViewportHeight <= 65535u &&
			idPick.maxPickPrimitives >= 1u && idPick.maxVramBudgetBytes >= 65536ull &&
			idPick.pickThreadgroupSize >= 16u && idPick.pickThreadgroupSize <= 1024u &&
			( idPick.pickThreadgroupSize & ( idPick.pickThreadgroupSize - 1u ) ) == 0u &&
			inspector.maxRegisteredProperties >= 1u && inspector.maxOutlinerNodes >= 1u &&
			inspector.maxHierarchyDepth >= 1u && inspector.maxSearchResults >= 1u;
		if ( !basicOk ) {
			return false;
		}
		if ( enabled && estimateGpuVramBytes() > idPick.maxVramBudgetBytes ) {
			return false;
		}
		return true;
	}

	[[nodiscard]] static engine::core::ConfigResult<SceneEditorAndPrefabCoreConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		SceneEditorAndPrefabCoreConfig cfg{};
		cfg.enabled = r.requireBool( "enabled" );

		r.requireObject( "prefabs", [&]( engine::core::ConfigReader& p ) {
			cfg.prefabs.maxPrefabNestingDepth = p.requireUintAtLeast( "max_prefab_nesting_depth", 1u );
			cfg.prefabs.maxPrefabs = p.requireUintAtLeast( "max_prefabs", 1u );
			cfg.prefabs.maxOverridesPerNode = p.requireUintAtLeast( "max_overrides_per_node", 1u );
		} );

		r.requireObject( "undo", [&]( engine::core::ConfigReader& u ) {
			cfg.undo.maxUndoDepth = u.requireUintAtLeast( "max_undo_depth", 1u );
			cfg.undo.dragCoalesceWindowMs = u.requireUintAtLeast( "drag_coalesce_window_ms", 0u );
			cfg.undo.maxEditsPerTransaction = u.requireUintAtLeast( "max_edits_per_transaction", 1u );
		} );

		r.requireObject( "crdt", [&]( engine::core::ConfigReader& c ) {
			cfg.crdt.maxCrdtPeers = c.requireUintAtLeast( "max_crdt_peers", 1u );
			cfg.crdt.maxCrdtOps = c.requireUintAtLeast( "max_crdt_ops", 1u );
			cfg.crdt.maxClockDriftMs = c.requireUintAtLeast( "max_clock_drift_ms", 1u );
		} );

		r.requireObject( "gizmo", [&]( engine::core::ConfigReader& g ) {
			cfg.gizmo.screenRadiusPx = g.requireFloatAtLeast( "screen_radius_px", 4.0f );
			cfg.gizmo.axisHitThresholdPx = g.requireFloatAtLeast( "axis_hit_threshold_px", 1.0f );
			cfg.gizmo.gridSnapIncrementM = g.requireFloatAtLeast( "grid_snap_increment_m", 1.0e-4f );
			cfg.gizmo.angleSnapIncrementDeg = g.requireFloat( "angle_snap_increment_deg", 0.01f, 180.0f );
			cfg.gizmo.scaleSnapIncrement = g.requireFloatAtLeast( "scale_snap_increment", 1.0e-4f );
			cfg.gizmo.minScaleFactor = g.requireFloat( "min_scale_factor", 1.0e-5f, 1.0f );
			cfg.gizmo.maxScaleFactor = g.requireFloatAtLeast( "max_scale_factor", 1.0e-4f );
			cfg.gizmo.surfaceNormalOffsetM = g.requireFloat( "surface_normal_offset_m", -1.0e5f, 1.0e5f );

			if ( g.ok() && cfg.gizmo.axisHitThresholdPx > cfg.gizmo.screenRadiusPx ) {
				g.fail( engine::core::ConfigErrorCode::RangeViolation, "axis_hit_threshold_px",
						"axis_hit_threshold_px cannot exceed screen_radius_px" );
			}
			if ( g.ok() && cfg.gizmo.minScaleFactor >= cfg.gizmo.maxScaleFactor ) {
				g.fail( engine::core::ConfigErrorCode::RangeViolation, "min_scale_factor",
						"min_scale_factor must be strictly less than max_scale_factor" );
			}
		} );

		r.requireObject( "id_pick", [&]( engine::core::ConfigReader& idp ) {
			// Hardware ABI upper bound of EditorUShort2 viewportDims is 65535 px.
			cfg.idPick.defaultViewportWidth = idp.requireUintAtLeast( "default_viewport_width", 1u, 65535u );
			cfg.idPick.defaultViewportHeight = idp.requireUintAtLeast( "default_viewport_height", 1u, 65535u );
			cfg.idPick.maxPickPrimitives = idp.requireUintAtLeast( "max_pick_primitives", 1u );
			cfg.idPick.maxVramBudgetBytes =
				static_cast<uint64_t>( idp.requireInt64AtLeast( "max_vram_budget_bytes", 65536ll ) );
			cfg.idPick.pickThreadgroupSize = idp.requirePowerOfTwoUint( "pick_threadgroup_size", 16u, 1024u );
			if ( idp.ok() && cfg.enabled && cfg.estimateGpuVramBytes() > cfg.idPick.maxVramBudgetBytes ) {
				idp.fail( engine::core::ConfigErrorCode::RangeViolation, "max_vram_budget_bytes",
						  "estimated GPU ID-pick VRAM exceeds configured max_vram_budget_bytes" );
			}
		} );

		r.requireObject( "inspector", [&]( engine::core::ConfigReader& ins ) {
			cfg.inspector.maxRegisteredProperties = ins.requireUintAtLeast( "max_registered_properties", 1u );
			cfg.inspector.maxOutlinerNodes = ins.requireUintAtLeast( "max_outliner_nodes", 1u );
			cfg.inspector.maxHierarchyDepth = ins.requireUintAtLeast( "max_hierarchy_depth", 1u );
			cfg.inspector.maxSearchResults = ins.requireUintAtLeast( "max_search_results", 1u );
		} );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<SceneEditorAndPrefabCoreConfig>( std::move( st ).error() );
		}
		if ( !cfg.isValid() ) {
			return engine::core::configErr<SceneEditorAndPrefabCoreConfig>( engine::core::ConfigError{
				engine::core::ConfigErrorCode::RangeViolation,
				std::string( filePath ),
				{},
				0u,
				0u,
				"SceneEditorAndPrefabCoreConfig failed post-parse invariant check",
			} );
		}
		return engine::core::configOk<SceneEditorAndPrefabCoreConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const SceneEditorAndPrefabCoreConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<SceneEditorAndPrefabCoreConfig>( "Tools/Editor/SceneEditorAndPrefabCore" );
	}
};

// ============================================================================
// 2. OrraMetal ECS Entity Key Bridge & Typed Property Value Model
// ============================================================================

[[nodiscard]] constexpr uint64_t packEntityKey( engine::ecs::Entity entity ) noexcept {
	return ( static_cast<uint64_t>( entity.generation ) << 32u ) | static_cast<uint64_t>( entity.index );
}

[[nodiscard]] constexpr engine::ecs::Entity unpackEntityKey( uint64_t key ) noexcept {
	return engine::ecs::Entity{
		static_cast<uint32_t>( key & 0xFFFFFFFFull ),
		static_cast<uint32_t>( key >> 32u ),
	};
}

struct EditorVec3 {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;

	[[nodiscard]] constexpr bool operator==( const EditorVec3& ) const noexcept = default;
	[[nodiscard]] simd_float3 toSimd() const noexcept { return simd_make_float3( x, y, z ); }
	[[nodiscard]] static EditorVec3 fromSimd( simd_float3 v ) noexcept { return EditorVec3{ v.x, v.y, v.z }; }
};

struct EditorQuat {
	float x = 0.0f;
	float y = 0.0f;
	float z = 0.0f;
	float w = 1.0f;

	[[nodiscard]] constexpr bool operator==( const EditorQuat& ) const noexcept = default;
	[[nodiscard]] simd_quatf toSimd() const noexcept { return simd_quaternion( x, y, z, w ); }
	[[nodiscard]] static EditorQuat fromSimd( simd_quatf q ) noexcept {
		return EditorQuat{ q.vector.x, q.vector.y, q.vector.z, q.vector.w };
	}
};

using PropertyValue = std::variant<bool, int64_t, double, EditorVec3, EditorQuat, std::string>;
using PropertyMap = std::map<std::string, PropertyValue>;

enum class PropertyValueKind : uint8_t {
	Bool = 0u,
	Int64 = 1u,
	Double = 2u,
	Vec3 = 3u,
	Quat = 4u,
	String = 5u,
};

[[nodiscard]] inline PropertyValueKind propertyValueKind( const PropertyValue& v ) noexcept {
	return static_cast<PropertyValueKind>( v.index() );
}

[[nodiscard]] inline bool propertyValueIsFinite( const PropertyValue& v ) noexcept {
	return std::visit(
		[]( const auto& val ) noexcept -> bool {
			using T = std::decay_t<decltype( val )>;
			if constexpr ( std::is_same_v<T, double> ) {
				return std::isfinite( val );
			} else if constexpr ( std::is_same_v<T, EditorVec3> ) {
				return std::isfinite( val.x ) && std::isfinite( val.y ) && std::isfinite( val.z );
			} else if constexpr ( std::is_same_v<T, EditorQuat> ) {
				return std::isfinite( val.x ) && std::isfinite( val.y ) && std::isfinite( val.z ) &&
					   std::isfinite( val.w );
			} else {
				return true;
			}
		},
		v );
}

namespace detail {

[[nodiscard]] inline uint64_t fnv1aMixBytes( uint64_t h, const void* data, size_t len ) noexcept {
	const auto* bytes = static_cast<const uint8_t*>( data );
	for ( size_t i = 0u; i < len; ++i ) {
		h ^= static_cast<uint64_t>( bytes[i] );
		h *= 1099511628211ull;
	}
	return h;
}

[[nodiscard]] inline uint64_t fnv1aMixU64( uint64_t h, uint64_t v ) noexcept {
	return fnv1aMixBytes( h, &v, sizeof( v ) );
}

[[nodiscard]] inline uint64_t fnv1aMixU32( uint64_t h, uint32_t v ) noexcept {
	return fnv1aMixBytes( h, &v, sizeof( v ) );
}

[[nodiscard]] inline uint64_t canonicalFloatBits32( float f ) noexcept {
	const float norm = ( f == 0.0f ) ? 0.0f : f;
	return static_cast<uint64_t>( std::bit_cast<uint32_t>( norm ) );
}

[[nodiscard]] inline uint64_t canonicalDoubleBits64( double d ) noexcept {
	const double norm = ( d == 0.0 ) ? 0.0 : d;
	return std::bit_cast<uint64_t>( norm );
}

[[nodiscard]] inline uint64_t hashPropertyValue64( uint64_t h, const PropertyValue& v ) noexcept {
	h = fnv1aMixU32( h, static_cast<uint32_t>( v.index() ) );
	return std::visit(
		[h]( const auto& val ) noexcept -> uint64_t {
			using T = std::decay_t<decltype( val )>;
			if constexpr ( std::is_same_v<T, bool> ) {
				return fnv1aMixU32( h, val ? 1u : 0u );
			} else if constexpr ( std::is_same_v<T, int64_t> ) {
				return fnv1aMixU64( h, static_cast<uint64_t>( val ) );
			} else if constexpr ( std::is_same_v<T, double> ) {
				return fnv1aMixU64( h, canonicalDoubleBits64( val ) );
			} else if constexpr ( std::is_same_v<T, EditorVec3> ) {
				uint64_t out = fnv1aMixU64( h, canonicalFloatBits32( val.x ) );
				out = fnv1aMixU64( out, canonicalFloatBits32( val.y ) );
				return fnv1aMixU64( out, canonicalFloatBits32( val.z ) );
			} else if constexpr ( std::is_same_v<T, EditorQuat> ) {
				uint64_t out = fnv1aMixU64( h, canonicalFloatBits32( val.x ) );
				out = fnv1aMixU64( out, canonicalFloatBits32( val.y ) );
				out = fnv1aMixU64( out, canonicalFloatBits32( val.z ) );
				return fnv1aMixU64( out, canonicalFloatBits32( val.w ) );
			} else {
				uint64_t out = fnv1aMixU64( h, static_cast<uint64_t>( val.size() ) );
				return fnv1aMixBytes( out, val.data(), val.size() );
			}
		},
		v );
}

[[nodiscard]] inline std::string toLowerAscii( std::string_view input ) {
	std::string out;
	out.reserve( input.size() );
	for ( const char ch : input ) {
		out.push_back( static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) ) );
	}
	return out;
}

[[nodiscard]] inline simd_float3 safeNormalize3( simd_float3 v, simd_float3 fallback ) noexcept {
	const float len = simd_length( v );
	if ( !std::isfinite( len ) || len <= 1.0e-6f ) {
		return fallback;
	}
	return v * ( 1.0f / len );
}

inline void buildOrthonormalBasis3( simd_float3 unitNormal, simd_float3& outU, simd_float3& outV ) noexcept {
	const simd_float3 ref = ( std::fabs( unitNormal.z ) < 0.9f ) ? simd_make_float3( 0.0f, 0.0f, 1.0f )
																 : simd_make_float3( 1.0f, 0.0f, 0.0f );
	outU = safeNormalize3( simd_cross( ref, unitNormal ), simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	outV = safeNormalize3( simd_cross( unitNormal, outU ), simd_make_float3( 0.0f, 1.0f, 0.0f ) );
}

} // namespace detail

// ============================================================================
// 3. NestedPrefabGraph & Deterministic 3-Way Prefab Merge
// ============================================================================

enum class PrefabNodeKind : uint8_t {
	BasePrefab = 0u,
	VariantPrefab = 1u,
	SceneInstance = 2u,
};

enum class PrefabGraphError : uint8_t {
	None = 0u,
	Disabled = 1u,
	InvalidId = 2u,
	DuplicateNodeId = 3u,
	NodeNotFound = 4u,
	ParentNotFound = 5u,
	CycleDetected = 6u,
	MaxNestingDepthExceeded = 7u,
	MaxPrefabsExceeded = 8u,
	MaxOverridesExceeded = 9u,
	InvalidPropertyName = 10u,
	NonFiniteValue = 11u,
};

struct PrefabNode {
	uint64_t id = 0u;
	std::string name{};
	PrefabNodeKind kind = PrefabNodeKind::BasePrefab;
	uint64_t parentPrefabId = 0u;
	uint64_t hierarchyParentId = 0u;
	PropertyMap localProperties{};
	uint64_t revision = 0u;
};

struct ResolvedPrefabProperty {
	PropertyValue value{};
	uint64_t sourceNodeId = 0u;
	bool isOverriddenOnLeaf = false;
};

struct PrefabMergeConflict {
	std::string field{};
	std::optional<PropertyValue> baseValue{};
	std::optional<PropertyValue> localValue{};
	std::optional<PropertyValue> remoteValue{};
};

struct PrefabThreeWayMergeResult {
	PropertyMap merged{};
	std::vector<std::string> appliedLocalFields{};
	std::vector<std::string> appliedRemoteFields{};
	std::vector<std::string> convergentFields{};
	std::vector<PrefabMergeConflict> conflicts{};

	[[nodiscard]] bool hasConflicts() const noexcept { return !conflicts.empty(); }
};

// Deterministic 3-way merge of Base, Local, and Remote property sets:
//   - Disjoint edits from Local & Remote merge cleanly.
//   - Identical convergent edits from both peers merge without conflict.
//   - Divergent edits to the exact same field are recorded in `conflicts` and
//     resolved deterministically according to `preferLocalOnConflict`.
[[nodiscard]] inline PrefabThreeWayMergeResult
mergePrefabBaseLocalRemote( const PropertyMap& base, const PropertyMap& local, const PropertyMap& remote,
							bool preferLocalOnConflict = true ) {
	PrefabThreeWayMergeResult res{};
	std::set<std::string> allKeys;
	for ( const auto& [k, v] : base ) {
		(void)v;
		allKeys.insert( k );
	}
	for ( const auto& [k, v] : local ) {
		(void)v;
		allKeys.insert( k );
	}
	for ( const auto& [k, v] : remote ) {
		(void)v;
		allKeys.insert( k );
	}

	auto lookup = []( const PropertyMap& m, const std::string& key ) -> std::optional<PropertyValue> {
		const auto it = m.find( key );
		if ( it == m.end() ) {
			return std::nullopt;
		}
		return it->second;
	};

	for ( const std::string& key : allKeys ) {
		const std::optional<PropertyValue> b = lookup( base, key );
		const std::optional<PropertyValue> l = lookup( local, key );
		const std::optional<PropertyValue> r = lookup( remote, key );

		const bool localChanged = ( l != b );
		const bool remoteChanged = ( r != b );

		if ( !localChanged && !remoteChanged ) {
			if ( b.has_value() ) {
				res.merged.emplace( key, *b );
			}
		} else if ( localChanged && !remoteChanged ) {
			if ( l.has_value() ) {
				res.merged.emplace( key, *l );
			}
			res.appliedLocalFields.push_back( key );
		} else if ( !localChanged && remoteChanged ) {
			if ( r.has_value() ) {
				res.merged.emplace( key, *r );
			}
			res.appliedRemoteFields.push_back( key );
		} else if ( l == r ) {
			if ( l.has_value() ) {
				res.merged.emplace( key, *l );
			}
			res.convergentFields.push_back( key );
		} else {
			res.conflicts.push_back( PrefabMergeConflict{ key, b, l, r } );
			const std::optional<PropertyValue>& chosen = preferLocalOnConflict ? l : r;
			if ( chosen.has_value() ) {
				res.merged.emplace( key, *chosen );
			}
		}
	}
	return res;
}

class NestedPrefabGraph {
	SceneEditorAndPrefabCoreConfig cfg_{};
	std::map<uint64_t, PrefabNode> nodes_{};
	uint64_t globalRevision_ = 0u;

	[[nodiscard]] bool wouldCreateCycle( uint64_t nodeId, uint64_t candidateParentId ) const noexcept {
		uint64_t cur = candidateParentId;
		const uint32_t guardLimit = static_cast<uint32_t>( nodes_.size() ) + 2u;
		uint32_t steps = 0u;
		while ( cur != 0u && steps <= guardLimit ) {
			if ( cur == nodeId ) {
				return true;
			}
			const auto it = nodes_.find( cur );
			if ( it == nodes_.end() ) {
				break;
			}
			cur = it->second.parentPrefabId;
			++steps;
		}
		return false;
	}

	[[nodiscard]] uint32_t computeDepthFromParent( uint64_t parentId ) const noexcept {
		uint32_t depth = 1u;
		uint64_t cur = parentId;
		const uint32_t guardLimit = static_cast<uint32_t>( nodes_.size() ) + 2u;
		while ( cur != 0u && depth <= guardLimit ) {
			const auto it = nodes_.find( cur );
			if ( it == nodes_.end() ) {
				break;
			}
			++depth;
			cur = it->second.parentPrefabId;
		}
		return depth;
	}

	[[nodiscard]] uint32_t computeMaxSubtreeHeight( uint64_t rootId ) const {
		std::map<uint64_t, std::vector<uint64_t>> children;
		for ( const auto& [id, node] : nodes_ ) {
			if ( node.parentPrefabId != 0u ) {
				children[node.parentPrefabId].push_back( id );
			}
		}
		uint32_t maxExtraDepth = 0u;
		std::vector<std::pair<uint64_t, uint32_t>> stack;
		stack.emplace_back( rootId, 0u );
		std::set<uint64_t> visited;
		while ( !stack.empty() ) {
			const auto [curId, dist] = stack.back();
			stack.pop_back();
			if ( !visited.insert( curId ).second ) {
				continue;
			}
			maxExtraDepth = std::max( maxExtraDepth, dist );
			const auto it = children.find( curId );
			if ( it != children.end() ) {
				for ( const uint64_t childId : it->second ) {
					stack.emplace_back( childId, dist + 1u );
				}
			}
		}
		return maxExtraDepth;
	}

public:
	NestedPrefabGraph() = default;
	explicit NestedPrefabGraph( const SceneEditorAndPrefabCoreConfig& cfg ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] size_t nodeCount() const noexcept { return nodes_.size(); }
	[[nodiscard]] uint64_t globalRevision() const noexcept { return globalRevision_; }

	[[nodiscard]] PrefabGraphError createNode( uint64_t id, std::string name, PrefabNodeKind kind,
											   uint64_t parentPrefabId = 0u, uint64_t hierarchyParentId = 0u ) {
		if ( !cfg_.enabled ) {
			return PrefabGraphError::Disabled;
		}
		if ( id == 0u ) {
			return PrefabGraphError::InvalidId;
		}
		if ( nodes_.find( id ) != nodes_.end() ) {
			return PrefabGraphError::DuplicateNodeId;
		}
		if ( nodes_.size() >= static_cast<size_t>( cfg_.prefabs.maxPrefabs ) ) {
			return PrefabGraphError::MaxPrefabsExceeded;
		}
		if ( parentPrefabId != 0u ) {
			if ( parentPrefabId == id ) {
				return PrefabGraphError::CycleDetected;
			}
			if ( nodes_.find( parentPrefabId ) == nodes_.end() ) {
				return PrefabGraphError::ParentNotFound;
			}
			if ( wouldCreateCycle( id, parentPrefabId ) ) {
				return PrefabGraphError::CycleDetected;
			}
			const uint32_t newDepth = computeDepthFromParent( parentPrefabId );
			if ( newDepth > cfg_.prefabs.maxPrefabNestingDepth ) {
				return PrefabGraphError::MaxNestingDepthExceeded;
			}
		}

		PrefabNode node{};
		node.id = id;
		node.name = std::move( name );
		node.kind = kind;
		node.parentPrefabId = parentPrefabId;
		node.hierarchyParentId = hierarchyParentId;
		node.revision = ++globalRevision_;
		nodes_.emplace( id, std::move( node ) );
		return PrefabGraphError::None;
	}

	[[nodiscard]] PrefabGraphError setParentPrefab( uint64_t nodeId, uint64_t newParentPrefabId ) {
		if ( !cfg_.enabled ) {
			return PrefabGraphError::Disabled;
		}
		const auto it = nodes_.find( nodeId );
		if ( it == nodes_.end() ) {
			return PrefabGraphError::NodeNotFound;
		}
		if ( newParentPrefabId != 0u ) {
			if ( nodes_.find( newParentPrefabId ) == nodes_.end() ) {
				return PrefabGraphError::ParentNotFound;
			}
			if ( wouldCreateCycle( nodeId, newParentPrefabId ) ) {
				return PrefabGraphError::CycleDetected;
			}
			const uint32_t newDepth = computeDepthFromParent( newParentPrefabId );
			const uint32_t subtreeHeight = computeMaxSubtreeHeight( nodeId );
			if ( newDepth + subtreeHeight > cfg_.prefabs.maxPrefabNestingDepth ) {
				return PrefabGraphError::MaxNestingDepthExceeded;
			}
		}
		it->second.parentPrefabId = newParentPrefabId;
		it->second.revision = ++globalRevision_;
		return PrefabGraphError::None;
	}

	[[nodiscard]] PrefabGraphError setProperty( uint64_t nodeId, const std::string& field,
												const PropertyValue& value ) {
		if ( !cfg_.enabled ) {
			return PrefabGraphError::Disabled;
		}
		if ( field.empty() ) {
			return PrefabGraphError::InvalidPropertyName;
		}
		if ( !propertyValueIsFinite( value ) ) {
			return PrefabGraphError::NonFiniteValue;
		}
		const auto it = nodes_.find( nodeId );
		if ( it == nodes_.end() ) {
			return PrefabGraphError::NodeNotFound;
		}
		auto& props = it->second.localProperties;
		const bool alreadyPresent = ( props.find( field ) != props.end() );
		if ( !alreadyPresent && props.size() >= static_cast<size_t>( cfg_.prefabs.maxOverridesPerNode ) ) {
			return PrefabGraphError::MaxOverridesExceeded;
		}
		props[field] = value;
		it->second.revision = ++globalRevision_;
		return PrefabGraphError::None;
	}

	[[nodiscard]] PrefabGraphError revertOverride( uint64_t nodeId, const std::string& field ) {
		if ( !cfg_.enabled ) {
			return PrefabGraphError::Disabled;
		}
		const auto it = nodes_.find( nodeId );
		if ( it == nodes_.end() ) {
			return PrefabGraphError::NodeNotFound;
		}
		it->second.localProperties.erase( field );
		it->second.revision = ++globalRevision_;
		return PrefabGraphError::None;
	}

	[[nodiscard]] PrefabGraphError applyOverrideToParent( uint64_t nodeId, const std::string& field ) {
		if ( !cfg_.enabled ) {
			return PrefabGraphError::Disabled;
		}
		const auto it = nodes_.find( nodeId );
		if ( it == nodes_.end() ) {
			return PrefabGraphError::NodeNotFound;
		}
		if ( it->second.parentPrefabId == 0u ) {
			return PrefabGraphError::ParentNotFound;
		}
		const auto propIt = it->second.localProperties.find( field );
		if ( propIt == it->second.localProperties.end() ) {
			return PrefabGraphError::InvalidPropertyName;
		}
		const PropertyValue valCopy = propIt->second;
		const PrefabGraphError parentErr = setProperty( it->second.parentPrefabId, field, valCopy );
		if ( parentErr != PrefabGraphError::None ) {
			return parentErr;
		}
		it->second.localProperties.erase( field );
		it->second.revision = ++globalRevision_;
		return PrefabGraphError::None;
	}

	[[nodiscard]] const PrefabNode* findNode( uint64_t nodeId ) const noexcept {
		const auto it = nodes_.find( nodeId );
		return ( it != nodes_.end() ) ? &it->second : nullptr;
	}

	[[nodiscard]] bool isOverridden( uint64_t nodeId, const std::string& field ) const noexcept {
		const auto it = nodes_.find( nodeId );
		if ( it == nodes_.end() ) {
			return false;
		}
		return it->second.localProperties.find( field ) != it->second.localProperties.end();
	}

	[[nodiscard]] uint32_t inheritanceDepth( uint64_t nodeId ) const noexcept {
		const auto it = nodes_.find( nodeId );
		if ( it == nodes_.end() ) {
			return 0u;
		}
		return computeDepthFromParent( it->second.parentPrefabId );
	}

	[[nodiscard]] std::optional<ResolvedPrefabProperty> resolveProperty( uint64_t nodeId,
																		 const std::string& field ) const {
		uint64_t cur = nodeId;
		uint32_t hops = 0u;
		const uint32_t maxHops = cfg_.prefabs.maxPrefabNestingDepth + 2u;
		while ( cur != 0u && hops < maxHops ) {
			const auto it = nodes_.find( cur );
			if ( it == nodes_.end() ) {
				break;
			}
			const auto propIt = it->second.localProperties.find( field );
			if ( propIt != it->second.localProperties.end() ) {
				return ResolvedPrefabProperty{ propIt->second, cur, ( cur == nodeId ) };
			}
			cur = it->second.parentPrefabId;
			++hops;
		}
		return std::nullopt;
	}

	[[nodiscard]] PropertyMap resolveAllProperties( uint64_t nodeId ) const {
		std::vector<const PrefabNode*> chain;
		uint64_t cur = nodeId;
		uint32_t hops = 0u;
		const uint32_t maxHops = cfg_.prefabs.maxPrefabNestingDepth + 2u;
		while ( cur != 0u && hops < maxHops ) {
			const auto it = nodes_.find( cur );
			if ( it == nodes_.end() ) {
				break;
			}
			chain.push_back( &it->second );
			cur = it->second.parentPrefabId;
			++hops;
		}
		PropertyMap resolved{};
		for ( auto rit = chain.rbegin(); rit != chain.rend(); ++rit ) {
			for ( const auto& [k, v] : ( *rit )->localProperties ) {
				resolved[k] = v;
			}
		}
		return resolved;
	}

	[[nodiscard]] std::vector<uint64_t> collectDescendants( uint64_t prefabId ) const {
		std::map<uint64_t, std::vector<uint64_t>> children;
		for ( const auto& [id, node] : nodes_ ) {
			if ( node.parentPrefabId != 0u ) {
				children[node.parentPrefabId].push_back( id );
			}
		}
		std::vector<uint64_t> result;
		std::deque<uint64_t> queue;
		std::set<uint64_t> visited;
		if ( const auto rootIt = children.find( prefabId ); rootIt != children.end() ) {
			for ( const uint64_t cid : rootIt->second ) {
				if ( visited.insert( cid ).second ) {
					queue.push_back( cid );
				}
			}
		}
		while ( !queue.empty() ) {
			const uint64_t cur = queue.front();
			queue.pop_front();
			result.push_back( cur );
			if ( const auto it = children.find( cur ); it != children.end() ) {
				for ( const uint64_t cid : it->second ) {
					if ( visited.insert( cid ).second ) {
						queue.push_back( cid );
					}
				}
			}
		}
		std::sort( result.begin(), result.end() );
		return result;
	}
};

// ============================================================================
// 4. TransactionalUndoJournal (Compound Rollback + Drag-Edit Coalescing)
// ============================================================================

struct PropertyChangeRecord {
	uint64_t entityId = 0u;
	std::string field{};
	std::optional<PropertyValue> oldValue{};
	std::optional<PropertyValue> newValue{};
	uint64_t timestampMs = 0u;
	uint64_t coalesceGroupId = 0u;
};

struct UndoTransaction {
	uint64_t transactionId = 0u;
	std::string label{};
	uint64_t startTimeMs = 0u;
	uint64_t lastEditTimeMs = 0u;
	std::vector<PropertyChangeRecord> changes{};
	bool allowCoalesce = true;
};

class TransactionalUndoJournal {
	SceneEditorAndPrefabCoreConfig cfg_{};
	std::deque<UndoTransaction> undoStack_{};
	std::deque<UndoTransaction> redoStack_{};
	bool transactionOpen_ = false;
	UndoTransaction activeTx_{};
	uint64_t nextTxId_ = 1u;
	uint64_t coalescedEditCount_ = 0u;
	uint64_t evictedTransactionCount_ = 0u;

	[[nodiscard]] bool withinCoalesceWindow( uint64_t earlierMs, uint64_t laterMs ) const noexcept {
		if ( cfg_.undo.dragCoalesceWindowMs == 0u ) {
			return false;
		}
		if ( laterMs < earlierMs ) {
			return false;
		}
		return ( laterMs - earlierMs ) <= static_cast<uint64_t>( cfg_.undo.dragCoalesceWindowMs );
	}

	[[nodiscard]] bool canCoalesceSingleChange( const UndoTransaction& prevTx,
												const UndoTransaction& nextTx ) const noexcept {
		if ( !prevTx.allowCoalesce || !nextTx.allowCoalesce ) {
			return false;
		}
		if ( prevTx.changes.size() != 1u || nextTx.changes.size() != 1u ) {
			return false;
		}
		const PropertyChangeRecord& a = prevTx.changes[0];
		const PropertyChangeRecord& b = nextTx.changes[0];
		if ( a.entityId != b.entityId || a.field != b.field || a.coalesceGroupId != b.coalesceGroupId ) {
			return false;
		}
		// Never coalesce across a discontinuous intervening edit (e.g. remote collaborator change):
		// collapsing 0->1 and 40->41 into 0->41 would erase the remote edit on undo!
		if ( a.newValue != b.oldValue ) {
			return false;
		}
		return withinCoalesceWindow( prevTx.lastEditTimeMs, nextTx.startTimeMs );
	}

public:
	TransactionalUndoJournal() = default;
	explicit TransactionalUndoJournal( const SceneEditorAndPrefabCoreConfig& cfg ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] bool isTransactionOpen() const noexcept { return transactionOpen_; }
	[[nodiscard]] bool canUndo() const noexcept { return cfg_.enabled && !undoStack_.empty(); }
	[[nodiscard]] bool canRedo() const noexcept { return cfg_.enabled && !redoStack_.empty(); }
	[[nodiscard]] size_t undoDepth() const noexcept { return undoStack_.size(); }
	[[nodiscard]] size_t redoDepth() const noexcept { return redoStack_.size(); }
	[[nodiscard]] uint64_t coalescedEditCount() const noexcept { return coalescedEditCount_; }
	[[nodiscard]] uint64_t evictedTransactionCount() const noexcept { return evictedTransactionCount_; }

	void clear() noexcept {
		undoStack_.clear();
		redoStack_.clear();
		transactionOpen_ = false;
		activeTx_ = {};
	}

	[[nodiscard]] bool beginTransaction( std::string label, uint64_t timestampMs, bool allowCoalesce = true ) {
		if ( !cfg_.enabled || transactionOpen_ ) {
			return false;
		}
		transactionOpen_ = true;
		activeTx_ = {};
		activeTx_.transactionId = nextTxId_++;
		activeTx_.label = std::move( label );
		activeTx_.startTimeMs = timestampMs;
		activeTx_.lastEditTimeMs = timestampMs;
		activeTx_.allowCoalesce = allowCoalesce;
		return true;
	}

	[[nodiscard]] bool recordPropertyChange( uint64_t entityId, std::string field,
											 std::optional<PropertyValue> oldValue,
											 std::optional<PropertyValue> newValue, uint64_t timestampMs,
											 uint64_t coalesceGroupId = 0u ) {
		if ( !cfg_.enabled || !transactionOpen_ || field.empty() ) {
			return false;
		}
		if ( newValue.has_value() && !propertyValueIsFinite( *newValue ) ) {
			return false;
		}
		if ( activeTx_.allowCoalesce && !activeTx_.changes.empty() ) {
			PropertyChangeRecord& last = activeTx_.changes.back();
			if ( last.entityId == entityId && last.field == field && last.coalesceGroupId == coalesceGroupId &&
				 last.newValue == oldValue && withinCoalesceWindow( last.timestampMs, timestampMs ) ) {
				last.newValue = std::move( newValue );
				last.timestampMs = timestampMs;
				activeTx_.lastEditTimeMs = std::max( activeTx_.lastEditTimeMs, timestampMs );
				++coalescedEditCount_;
				return true;
			}
		}
		if ( activeTx_.changes.size() >= static_cast<size_t>( cfg_.undo.maxEditsPerTransaction ) ) {
			return false;
		}
		activeTx_.changes.push_back( PropertyChangeRecord{
			entityId,
			std::move( field ),
			std::move( oldValue ),
			std::move( newValue ),
			timestampMs,
			coalesceGroupId,
		} );
		activeTx_.lastEditTimeMs = std::max( activeTx_.lastEditTimeMs, timestampMs );
		return true;
	}

	[[nodiscard]] bool commitTransaction() {
		if ( !cfg_.enabled || !transactionOpen_ ) {
			return false;
		}
		transactionOpen_ = false;
		if ( activeTx_.changes.empty() ) {
			activeTx_ = {};
			return true;
		}

		redoStack_.clear();

		if ( !undoStack_.empty() && canCoalesceSingleChange( undoStack_.back(), activeTx_ ) ) {
			UndoTransaction& prev = undoStack_.back();
			prev.changes[0].newValue = std::move( activeTx_.changes[0].newValue );
			prev.changes[0].timestampMs = activeTx_.changes[0].timestampMs;
			prev.lastEditTimeMs = activeTx_.lastEditTimeMs;
			++coalescedEditCount_;
			activeTx_ = {};
			return true;
		}

		while ( undoStack_.size() >= static_cast<size_t>( cfg_.undo.maxUndoDepth ) ) {
			undoStack_.pop_front();
			++evictedTransactionCount_;
		}
		undoStack_.push_back( std::move( activeTx_ ) );
		activeTx_ = {};
		return true;
	}

	template <class ApplyFn> [[nodiscard]] bool rollbackActiveTransaction( ApplyFn&& applyFn ) {
		if ( !cfg_.enabled || !transactionOpen_ ) {
			return false;
		}
		for ( auto rit = activeTx_.changes.rbegin(); rit != activeTx_.changes.rend(); ++rit ) {
			applyFn( rit->entityId, rit->field, rit->oldValue );
		}
		activeTx_ = {};
		transactionOpen_ = false;
		return true;
	}

	template <class ApplyFn> [[nodiscard]] bool undo( ApplyFn&& applyFn ) {
		if ( !cfg_.enabled || transactionOpen_ || undoStack_.empty() ) {
			return false;
		}
		// Strong exception guarantee: apply batch BEFORE mutating undo/redo stacks,
		// compensating already-reverted edits in forward order if any host setter fails/throws.
		const UndoTransaction& tx = undoStack_.back();
		const size_t n = tx.changes.size();
		size_t nextToRevert = n;
		auto compensate = [&]( size_t firstReverted ) {
			for ( size_t j = firstReverted; j < n; ++j ) {
				try {
					(void)applyFn( tx.changes[j].entityId, tx.changes[j].field, tx.changes[j].newValue );
				} catch ( ... ) {
					// Best-effort rollback compensation; preserve original failure.
				}
			}
		};
		using RetT = std::decay_t<
			std::invoke_result_t<ApplyFn&, uint64_t, const std::string&, const std::optional<PropertyValue>&>>;
		try {
			while ( nextToRevert > 0u ) {
				const size_t idx = nextToRevert - 1u;
				const PropertyChangeRecord& rec = tx.changes[idx];
				if constexpr ( std::is_same_v<RetT, bool> ) {
					if ( !applyFn( rec.entityId, rec.field, rec.oldValue ) ) {
						compensate( nextToRevert );
						return false;
					}
				} else {
					applyFn( rec.entityId, rec.field, rec.oldValue );
				}
				nextToRevert = idx;
			}
		} catch ( ... ) {
			compensate( nextToRevert );
			throw;
		}

		UndoTransaction moved = std::move( undoStack_.back() );
		undoStack_.pop_back();
		while ( redoStack_.size() >= static_cast<size_t>( cfg_.undo.maxUndoDepth ) ) {
			redoStack_.pop_front();
		}
		redoStack_.push_back( std::move( moved ) );
		return true;
	}

	template <class ApplyFn> [[nodiscard]] bool redo( ApplyFn&& applyFn ) {
		if ( !cfg_.enabled || transactionOpen_ || redoStack_.empty() ) {
			return false;
		}
		// Strong exception guarantee: apply batch BEFORE mutating undo/redo stacks,
		// compensating already-applied edits in reverse order if any host setter fails/throws.
		const UndoTransaction& tx = redoStack_.back();
		const size_t n = tx.changes.size();
		size_t appliedCount = 0u;
		auto compensate = [&]( size_t count ) {
			for ( size_t j = count; j > 0u; --j ) {
				try {
					const PropertyChangeRecord& rec = tx.changes[j - 1u];
					(void)applyFn( rec.entityId, rec.field, rec.oldValue );
				} catch ( ... ) {
					// Best-effort rollback compensation; preserve original failure.
				}
			}
		};
		using RetT = std::decay_t<
			std::invoke_result_t<ApplyFn&, uint64_t, const std::string&, const std::optional<PropertyValue>&>>;
		try {
			for ( ; appliedCount < n; ++appliedCount ) {
				const PropertyChangeRecord& rec = tx.changes[appliedCount];
				if constexpr ( std::is_same_v<RetT, bool> ) {
					if ( !applyFn( rec.entityId, rec.field, rec.newValue ) ) {
						compensate( appliedCount );
						return false;
					}
				} else {
					applyFn( rec.entityId, rec.field, rec.newValue );
				}
			}
		} catch ( ... ) {
			compensate( appliedCount );
			throw;
		}

		UndoTransaction moved = std::move( redoStack_.back() );
		redoStack_.pop_back();
		while ( undoStack_.size() >= static_cast<size_t>( cfg_.undo.maxUndoDepth ) ) {
			undoStack_.pop_front();
			++evictedTransactionCount_;
		}
		undoStack_.push_back( std::move( moved ) );
		return true;
	}

	[[nodiscard]] const UndoTransaction* peekUndo() const noexcept {
		return undoStack_.empty() ? nullptr : &undoStack_.back();
	}

	[[nodiscard]] const UndoTransaction* peekRedo() const noexcept {
		return redoStack_.empty() ? nullptr : &redoStack_.back();
	}
};

// ============================================================================
// 5. CollaborativeCrdtSync (HLC-Backed LWW-Register-Map CRDT)
// ============================================================================

enum class CrdtOpKind : uint8_t {
	SetProperty = 0u,
	DeleteProperty = 1u,
};

enum class CrdtApplyStatus : uint8_t {
	Applied = 0u,
	IgnoredStale = 1u,
	IgnoredDuplicate = 2u,
	Disabled = 3u,
	RejectedInvalid = 4u,
	RejectedMaxPeers = 5u,
	RejectedMaxOps = 6u,
	RejectedClockDrift = 7u,
};

struct CrdtRegisterKey {
	uint64_t entityId = 0u;
	std::string field{};

	[[nodiscard]] auto operator<=>( const CrdtRegisterKey& ) const = default;
	[[nodiscard]] bool operator==( const CrdtRegisterKey& ) const = default;
};

struct CrdtOp {
	CrdtRegisterKey key{};
	CrdtOpKind kind = CrdtOpKind::SetProperty;
	PropertyValue value{};
	HybridLogicalClock timestamp{};

	[[nodiscard]] bool operator==( const CrdtOp& ) const = default;
};

struct CrdtRegisterEntry {
	HybridLogicalClock timestamp{};
	CrdtOpKind kind = CrdtOpKind::SetProperty;
	PropertyValue value{};

	[[nodiscard]] bool isAlive() const noexcept { return kind == CrdtOpKind::SetProperty; }
	[[nodiscard]] bool operator==( const CrdtRegisterEntry& ) const = default;
};

class CollaborativeCrdtSync {
	SceneEditorAndPrefabCoreConfig cfg_{};
	HybridLogicalClock clock_{};
	std::map<CrdtRegisterKey, CrdtRegisterEntry> registers_{};
	std::set<uint32_t> knownPeers_{};
	uint64_t totalAppliedOps_ = 0u;

	[[nodiscard]] static bool incomingWinsOnExactClockTie( const CrdtRegisterEntry& current,
														   const CrdtOp& incoming ) noexcept {
		if ( current.kind != incoming.kind ) {
			return static_cast<uint8_t>( incoming.kind ) > static_cast<uint8_t>( current.kind );
		}
		const uint64_t curHash = detail::hashPropertyValue64( 14695981039346656037ull, current.value );
		const uint64_t incHash = detail::hashPropertyValue64( 14695981039346656037ull, incoming.value );
		return incHash > curHash;
	}

	void advanceHlcReceive( const HybridLogicalClock& remote, uint64_t localWallTimeMs ) noexcept {
		constexpr uint32_t kMaxLogic = std::numeric_limits<uint32_t>::max();
		constexpr uint64_t kMaxPhys = std::numeric_limits<uint64_t>::max();
		const uint64_t lPrev = clock_.physicalTimeMs;
		const uint64_t lNext = std::max( { lPrev, remote.physicalTimeMs, localWallTimeMs } );
		auto incrementOrCarry = [&]( uint64_t basePhys, uint32_t baseLogic ) noexcept {
			if ( baseLogic == kMaxLogic ) {
				if ( basePhys < kMaxPhys ) {
					clock_.physicalTimeMs = basePhys + 1ull;
					clock_.logicalCounter = 0u;
				} else {
					clock_.physicalTimeMs = kMaxPhys;
					clock_.logicalCounter = kMaxLogic;
				}
			} else {
				clock_.physicalTimeMs = basePhys;
				clock_.logicalCounter = baseLogic + 1u;
			}
		};
		if ( lNext == lPrev && lNext == remote.physicalTimeMs ) {
			incrementOrCarry( lNext, std::max( clock_.logicalCounter, remote.logicalCounter ) );
		} else if ( lNext == lPrev ) {
			incrementOrCarry( lNext, clock_.logicalCounter );
		} else if ( lNext == remote.physicalTimeMs ) {
			incrementOrCarry( lNext, remote.logicalCounter );
		} else {
			clock_.physicalTimeMs = lNext;
			clock_.logicalCounter = 0u;
		}
	}

public:
	CollaborativeCrdtSync() = default;
	CollaborativeCrdtSync( const SceneEditorAndPrefabCoreConfig& cfg, uint32_t localPeerId,
						   uint64_t initialWallTimeMs = 0ull )
		: cfg_( cfg ), clock_{ initialWallTimeMs, 0u, localPeerId } {
		if ( cfg_.enabled && localPeerId != 0u ) {
			knownPeers_.insert( localPeerId );
		}
	}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] uint32_t localPeerId() const noexcept { return clock_.peerId; }
	[[nodiscard]] HybridLogicalClock currentClock() const noexcept { return clock_; }
	[[nodiscard]] size_t peerCount() const noexcept { return knownPeers_.size(); }
	[[nodiscard]] uint64_t totalAppliedOps() const noexcept { return totalAppliedOps_; }
	[[nodiscard]] const std::map<CrdtRegisterKey, CrdtRegisterEntry>& registers() const noexcept {
		return registers_;
	}

	// Strictly monotonic HLC local tick (Kulkarni et al. 2014) with UINT32_MAX carry guard.
	[[nodiscard]] HybridLogicalClock tickLocal( uint64_t wallTimeMs ) noexcept {
		constexpr uint32_t kMaxLogic = std::numeric_limits<uint32_t>::max();
		constexpr uint64_t kMaxPhys = std::numeric_limits<uint64_t>::max();
		const uint64_t prevPhys = clock_.physicalTimeMs;
		const uint64_t nextPhys = std::max( prevPhys, wallTimeMs );
		if ( nextPhys == prevPhys ) {
			if ( clock_.logicalCounter == kMaxLogic ) {
				if ( clock_.physicalTimeMs < kMaxPhys ) {
					++clock_.physicalTimeMs;
					clock_.logicalCounter = 0u;
				}
			} else {
				++clock_.logicalCounter;
			}
		} else {
			clock_.physicalTimeMs = nextPhys;
			clock_.logicalCounter = 0u;
		}
		return clock_;
	}

	[[nodiscard]] std::optional<CrdtOp> createSetOp( uint64_t entityId, std::string field, PropertyValue value,
													 uint64_t wallTimeMs ) {
		if ( !cfg_.enabled || entityId == 0u || field.empty() || !propertyValueIsFinite( value ) ) {
			return std::nullopt;
		}
		CrdtRegisterKey key{ entityId, std::move( field ) };
		if ( registers_.find( key ) == registers_.end() &&
			 registers_.size() >= static_cast<size_t>( cfg_.crdt.maxCrdtOps ) ) {
			return std::nullopt;
		}
		const HybridLogicalClock ts = tickLocal( wallTimeMs );
		CrdtOp op{ std::move( key ), CrdtOpKind::SetProperty, std::move( value ), ts };
		const CrdtApplyStatus st = applyRemoteOp( op, wallTimeMs, false );
		if ( st != CrdtApplyStatus::Applied && st != CrdtApplyStatus::IgnoredDuplicate ) {
			return std::nullopt;
		}
		return op;
	}

	[[nodiscard]] std::optional<CrdtOp> createDeleteOp( uint64_t entityId, std::string field,
														uint64_t wallTimeMs ) {
		if ( !cfg_.enabled || entityId == 0u || field.empty() ) {
			return std::nullopt;
		}
		CrdtRegisterKey key{ entityId, std::move( field ) };
		if ( registers_.find( key ) == registers_.end() &&
			 registers_.size() >= static_cast<size_t>( cfg_.crdt.maxCrdtOps ) ) {
			return std::nullopt;
		}
		const HybridLogicalClock ts = tickLocal( wallTimeMs );
		CrdtOp op{ std::move( key ), CrdtOpKind::DeleteProperty, PropertyValue{ false }, ts };
		const CrdtApplyStatus st = applyRemoteOp( op, wallTimeMs, false );
		if ( st != CrdtApplyStatus::Applied && st != CrdtApplyStatus::IgnoredDuplicate ) {
			return std::nullopt;
		}
		return op;
	}

	// Semilattice LWW-Register-Map join: provably commutative, associative, and idempotent.
	[[nodiscard]] CrdtApplyStatus applyRemoteOp( const CrdtOp& op, uint64_t localWallTimeMs,
												 bool enforceDriftCheck = false ) {
		if ( !cfg_.enabled ) {
			return CrdtApplyStatus::Disabled;
		}
		if ( op.key.entityId == 0u || op.key.field.empty() || op.timestamp.peerId == 0u ) {
			return CrdtApplyStatus::RejectedInvalid;
		}
		if ( op.kind == CrdtOpKind::SetProperty && !propertyValueIsFinite( op.value ) ) {
			return CrdtApplyStatus::RejectedInvalid;
		}
		if ( enforceDriftCheck && op.timestamp.physicalTimeMs > localWallTimeMs &&
			 ( op.timestamp.physicalTimeMs - localWallTimeMs ) >
				 static_cast<uint64_t>( cfg_.crdt.maxClockDriftMs ) ) {
			return CrdtApplyStatus::RejectedClockDrift;
		}
		if ( knownPeers_.find( op.timestamp.peerId ) == knownPeers_.end() &&
			 knownPeers_.size() >= static_cast<size_t>( cfg_.crdt.maxCrdtPeers ) ) {
			return CrdtApplyStatus::RejectedMaxPeers;
		}

		const auto it = registers_.find( op.key );
		if ( it == registers_.end() && registers_.size() >= static_cast<size_t>( cfg_.crdt.maxCrdtOps ) ) {
			return CrdtApplyStatus::RejectedMaxOps;
		}

		knownPeers_.insert( op.timestamp.peerId );

		// Update local causal clock only for remote peers (preserving local monotonic tick).
		if ( op.timestamp.peerId != clock_.peerId ) {
			advanceHlcReceive( op.timestamp, localWallTimeMs );
		}

		if ( it == registers_.end() ) {
			registers_.emplace( op.key, CrdtRegisterEntry{ op.timestamp, op.kind, op.value } );
			++totalAppliedOps_;
			return CrdtApplyStatus::Applied;
		}

		const std::strong_ordering ord = ( op.timestamp <=> it->second.timestamp );
		if ( ord < 0 ) {
			return CrdtApplyStatus::IgnoredStale;
		}
		if ( ord == 0 ) {
			if ( it->second.kind == op.kind && it->second.value == op.value ) {
				return CrdtApplyStatus::IgnoredDuplicate;
			}
			if ( !incomingWinsOnExactClockTie( it->second, op ) ) {
				return CrdtApplyStatus::IgnoredStale;
			}
		}

		// LWW overwrite of an existing register consumes zero additional register slots.
		it->second.timestamp = op.timestamp;
		it->second.kind = op.kind;
		it->second.value = op.value;
		++totalAppliedOps_;
		return CrdtApplyStatus::Applied;
	}

	// Full state-based CRDT semilattice merge (honoring max_clock_drift_ms when enforceDriftCheck is true).
	[[nodiscard]] uint32_t mergeState( const CollaborativeCrdtSync& other, uint64_t localWallTimeMs,
									   bool enforceDriftCheck = true ) {
		if ( !cfg_.enabled ) {
			return 0u;
		}
		uint32_t applied = 0u;
		for ( const auto& [key, entry] : other.registers_ ) {
			const CrdtOp op{ key, entry.kind, entry.value, entry.timestamp };
			if ( applyRemoteOp( op, localWallTimeMs, enforceDriftCheck ) == CrdtApplyStatus::Applied ) {
				++applied;
			}
		}
		return applied;
	}

	[[nodiscard]] std::optional<PropertyValue> getProperty( uint64_t entityId,
															const std::string& field ) const {
		const auto it = registers_.find( CrdtRegisterKey{ entityId, field } );
		if ( it == registers_.end() || !it->second.isAlive() ) {
			return std::nullopt;
		}
		return it->second.value;
	}

	// Deterministic 64-bit digest over complete sorted CRDT register state.
	[[nodiscard]] uint64_t computeStateDigest64() const noexcept {
		uint64_t h = 14695981039346656037ull;
		h = detail::fnv1aMixU64( h, static_cast<uint64_t>( registers_.size() ) );
		for ( const auto& [key, entry] : registers_ ) {
			h = detail::fnv1aMixU64( h, key.entityId );
			h = detail::fnv1aMixU64( h, static_cast<uint64_t>( key.field.size() ) );
			h = detail::fnv1aMixBytes( h, key.field.data(), key.field.size() );
			h = detail::fnv1aMixU64( h, entry.timestamp.physicalTimeMs );
			h = detail::fnv1aMixU32( h, entry.timestamp.logicalCounter );
			h = detail::fnv1aMixU32( h, entry.timestamp.peerId );
			h = detail::fnv1aMixU32( h, static_cast<uint32_t>( entry.kind ) );
			if ( entry.isAlive() ) {
				h = detail::hashPropertyValue64( h, entry.value );
			}
		}
		return h;
	}
};

// ============================================================================
// 6. ViewportGizmoSolver (3D Translate / Rotate / Scale / Spline + Snapping)
// ============================================================================

struct EditorRay {
	simd_float3 origin{ 0.0f, 0.0f, 0.0f };
	simd_float3 direction{ 1.0f, 0.0f, 0.0f };
};

struct EditorTransform {
	simd_float3 position{ 0.0f, 0.0f, 0.0f };
	simd_quatf rotation = simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
	simd_float3 scale{ 1.0f, 1.0f, 1.0f };
};

struct GizmoSnapSettings {
	bool enableGridSnap = false;
	bool enableAngleSnap = false;
	bool enableScaleSnap = false;
	bool enableSurfaceNormalSnap = false;
	float gridIncrementM = 0.0f;	// 0 => use configured default
	float angleIncrementDeg = 0.0f; // 0 => use configured default
	float scaleIncrement = 0.0f;	// 0 => use configured default
	float surfaceOffsetM = 0.0f;	// added to configured surfaceNormalOffsetM
};

struct SurfaceSnapHit {
	bool valid = false;
	simd_float3 hitPoint{ 0.0f, 0.0f, 0.0f };
	simd_float3 hitNormal{ 0.0f, 0.0f, 1.0f };
};

struct GizmoDragState {
	bool active = false;
	GizmoMode mode = kGizmoTranslate;
	GizmoAxisKind axis = kAxisNone;
	bool localSpace = false;
	EditorTransform startTransform{};
	simd_float3 axisDirWorld{ 1.0f, 0.0f, 0.0f };
	simd_float3 planeNormalWorld{ 0.0f, 0.0f, 1.0f };
	simd_float3 planeTangentU{ 1.0f, 0.0f, 0.0f };
	simd_float3 planeTangentV{ 0.0f, 1.0f, 0.0f };
	simd_float3 grabPointWorld{ 0.0f, 0.0f, 0.0f };
	float grabAxisParam = 0.0f;
	simd_float3 grabArcballVec{ 1.0f, 0.0f, 0.0f };
	float gizmoWorldRadius = 1.0f;
};

struct GizmoDragResult {
	bool valid = false;
	EditorTransform transform{};
	simd_float3 translationDelta{ 0.0f, 0.0f, 0.0f };
	float rotationDeltaRad = 0.0f;
	simd_float3 scaleFactor{ 1.0f, 1.0f, 1.0f };
	simd_float3 splineTangentDelta{ 0.0f, 0.0f, 0.0f };
};

class ViewportGizmoSolver {
	SceneEditorAndPrefabCoreConfig cfg_{};

	[[nodiscard]] static simd_float3 basisAxisWorld( GizmoAxisKind axis, simd_quatf rot,
													 bool localSpace ) noexcept {
		simd_float3 base{ 1.0f, 0.0f, 0.0f };
		switch ( axis ) {
			case kAxisX:
				base = simd_make_float3( 1.0f, 0.0f, 0.0f );
				break;
			case kAxisY:
				base = simd_make_float3( 0.0f, 1.0f, 0.0f );
				break;
			case kAxisZ:
				base = simd_make_float3( 0.0f, 0.0f, 1.0f );
				break;
			default:
				break;
		}
		return localSpace ? detail::safeNormalize3( simd_act( rot, base ), base ) : base;
	}

	static void planeBasisWorld( GizmoAxisKind axis, simd_quatf rot, bool localSpace, simd_float3& outNormal,
								 simd_float3& outU, simd_float3& outV ) noexcept {
		simd_float3 n{ 0.0f, 0.0f, 1.0f };
		simd_float3 u{ 1.0f, 0.0f, 0.0f };
		simd_float3 v{ 0.0f, 1.0f, 0.0f };
		switch ( axis ) {
			case kPlaneXY:
				n = simd_make_float3( 0.0f, 0.0f, 1.0f );
				u = simd_make_float3( 1.0f, 0.0f, 0.0f );
				v = simd_make_float3( 0.0f, 1.0f, 0.0f );
				break;
			case kPlaneXZ:
				n = simd_make_float3( 0.0f, 1.0f, 0.0f );
				u = simd_make_float3( 1.0f, 0.0f, 0.0f );
				v = simd_make_float3( 0.0f, 0.0f, 1.0f );
				break;
			case kPlaneYZ:
				n = simd_make_float3( 1.0f, 0.0f, 0.0f );
				u = simd_make_float3( 0.0f, 1.0f, 0.0f );
				v = simd_make_float3( 0.0f, 0.0f, 1.0f );
				break;
			default:
				break;
		}
		if ( localSpace ) {
			outNormal = detail::safeNormalize3( simd_act( rot, n ), n );
			outU = detail::safeNormalize3( simd_act( rot, u ), u );
			outV = detail::safeNormalize3( simd_act( rot, v ), v );
		} else {
			outNormal = n;
			outU = u;
			outV = v;
		}
	}

public:
	ViewportGizmoSolver() = default;
	explicit ViewportGizmoSolver( const SceneEditorAndPrefabCoreConfig& cfg ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] const ViewportGizmoConfig& gizmoConfig() const noexcept { return cfg_.gizmo; }

	[[nodiscard]] static float snapScalar( float value, float increment ) noexcept {
		if ( !std::isfinite( value ) || !std::isfinite( increment ) || increment <= 1.0e-7f ) {
			return value;
		}
		return std::round( value / increment ) * increment;
	}

	// Shortest-arc rotation quaternion aligning unit `fromDir` onto unit `toDir`.
	[[nodiscard]] static simd_quatf quatFromTo( simd_float3 fromDir, simd_float3 toDir ) noexcept {
		const simd_float3 a = detail::safeNormalize3( fromDir, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		const simd_float3 b = detail::safeNormalize3( toDir, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		const float cosTheta = std::clamp( simd_dot( a, b ), -1.0f, 1.0f );
		if ( cosTheta > 1.0f - 1.0e-6f ) {
			return simd_quaternion( 0.0f, 0.0f, 0.0f, 1.0f );
		}
		if ( cosTheta < -1.0f + 1.0e-6f ) {
			simd_float3 perp = simd_cross( simd_make_float3( 1.0f, 0.0f, 0.0f ), a );
			if ( simd_length_squared( perp ) < 1.0e-5f ) {
				perp = simd_cross( simd_make_float3( 0.0f, 1.0f, 0.0f ), a );
			}
			perp = detail::safeNormalize3( perp, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
			return simd_normalize( simd_quaternion( kEditorPi, perp ) );
		}
		const simd_float3 axis =
			detail::safeNormalize3( simd_cross( a, b ), simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		const float angle = std::acos( cosTheta );
		return simd_normalize( simd_quaternion( angle, axis ) );
	}

	// Screen-space constant gizmo sizing (perspective projection).
	[[nodiscard]] float computeWorldRadiusForConstantScreenSize( simd_float3 gizmoCenter, simd_float3 cameraPos,
																 simd_float3 cameraForward, float fovYRad,
																 float viewportHeightPx,
																 float overrideRadiusPx = 0.0f ) const noexcept {
		const float targetPx = ( overrideRadiusPx > 0.0f ) ? overrideRadiusPx : cfg_.gizmo.screenRadiusPx;
		const simd_float3 fwd = detail::safeNormalize3( cameraForward, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const float projDepth = simd_dot( gizmoCenter - cameraPos, fwd );
		const float depth =
			( projDepth > 1.0e-3f ) ? projDepth : std::max( simd_length( gizmoCenter - cameraPos ), 1.0e-3f );
		const float clampedFov = std::clamp( fovYRad, 0.02f, kEditorPi - 0.02f );
		const float worldHeightAtDepth = 2.0f * depth * std::tan( 0.5f * clampedFov );
		const float worldPerPx = worldHeightAtDepth / std::max( viewportHeightPx, 1.0f );
		return targetPx * worldPerPx;
	}

	// Screen-space constant gizmo sizing (orthographic projection).
	[[nodiscard]] float computeWorldRadiusForOrthoScreenSize( float orthoHalfHeightM, float viewportHeightPx,
															  float overrideRadiusPx = 0.0f ) const noexcept {
		const float targetPx = ( overrideRadiusPx > 0.0f ) ? overrideRadiusPx : cfg_.gizmo.screenRadiusPx;
		const float worldPerPx = ( 2.0f * std::max( orthoHalfHeightM, 1.0e-4f ) ) / std::max( viewportHeightPx, 1.0f );
		return targetPx * worldPerPx;
	}

	// Exact analytical closest point on 3D axis line A(s) = axisOrigin + s * axisDir to ray R(t).
	[[nodiscard]] static bool closestParamOnAxisFromRay( const EditorRay& ray, simd_float3 axisOrigin,
														 simd_float3 axisDir, float& outAxisParam,
														 float& outRayT ) noexcept {
		const simd_float3 u = detail::safeNormalize3( axisDir, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 d = detail::safeNormalize3( ray.direction, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 w0 = axisOrigin - ray.origin;
		const float b = simd_dot( u, d );
		const float denom = 1.0f - b * b;
		if ( !std::isfinite( denom ) || denom < 1.0e-6f ) {
			return false;
		}
		const float dTerm = simd_dot( u, w0 );
		const float eTerm = simd_dot( d, w0 );
		const float s = ( b * eTerm - dTerm ) / denom;
		const float t = ( eTerm - b * dTerm ) / denom;
		if ( !std::isfinite( s ) || !std::isfinite( t ) || t <= 0.0f ) {
			return false;
		}
		outAxisParam = s;
		outRayT = t;
		return true;
	}

	// Exact ray-plane intersection.
	[[nodiscard]] static bool intersectRayPlane( const EditorRay& ray, simd_float3 planeOrigin,
												 simd_float3 planeNormal, simd_float3& outPoint,
												 float& outRayT ) noexcept {
		const simd_float3 n = detail::safeNormalize3( planeNormal, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
		const simd_float3 d = detail::safeNormalize3( ray.direction, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const float denom = simd_dot( d, n );
		if ( !std::isfinite( denom ) || std::fabs( denom ) < 1.0e-6f ) {
			return false;
		}
		const float t = simd_dot( planeOrigin - ray.origin, n ) / denom;
		if ( !std::isfinite( t ) || t <= 0.0f ) {
			return false;
		}
		outRayT = t;
		outPoint = ray.origin + d * t;
		return std::isfinite( outPoint.x ) && std::isfinite( outPoint.y ) && std::isfinite( outPoint.z );
	}

	// Exact ray-sphere projection for arcball rotation (projects miss smoothly onto silhouette rim).
	[[nodiscard]] static simd_float3 projectRayToArcballDir( const EditorRay& ray, simd_float3 center,
															 float radius ) noexcept {
		const float safeR = std::max( radius, 1.0e-4f );
		const simd_float3 d = detail::safeNormalize3( ray.direction, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		const simd_float3 oc = ray.origin - center;
		const float b = simd_dot( oc, d );
		const float c = simd_dot( oc, oc ) - safeR * safeR;
		const float disc = b * b - c;
		if ( disc >= 0.0f ) {
			const float sqrtDisc = std::sqrt( disc );
			const float tEnter = -b - sqrtDisc;
			const float tHit = ( tEnter > 0.0f ) ? tEnter : std::max( -b + sqrtDisc, 0.0f );
			const simd_float3 hitPt = ray.origin + d * tHit;
			return detail::safeNormalize3( hitPt - center, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		}
		const float tClosest = std::max( -b, 0.0f );
		const simd_float3 closestPt = ray.origin + d * tClosest;
		return detail::safeNormalize3( closestPt - center, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
	}

	// Hit-tests the 3 gizmo axes against configured pixel threshold at constant screen size.
	[[nodiscard]] GizmoAxisKind hitTestGizmoAxis( const EditorRay& ray, const EditorTransform& gizmoTransform,
												  bool localSpace, simd_float3 cameraPos,
												  simd_float3 cameraForward, float fovYRad,
												  float viewportHeightPx ) const noexcept {
		if ( !cfg_.enabled ) {
			return kAxisNone;
		}
		const float worldRadius = computeWorldRadiusForConstantScreenSize(
			gizmoTransform.position, cameraPos, cameraForward, fovYRad, viewportHeightPx );
		const float hitTolWorld =
			worldRadius * ( cfg_.gizmo.axisHitThresholdPx / std::max( cfg_.gizmo.screenRadiusPx, 1.0f ) );

		const std::array<GizmoAxisKind, 3> axes = { kAxisX, kAxisY, kAxisZ };
		GizmoAxisKind bestAxis = kAxisNone;
		float bestDist = hitTolWorld;
		const simd_float3 d = detail::safeNormalize3( ray.direction, simd_make_float3( 1.0f, 0.0f, 0.0f ) );
		for ( const GizmoAxisKind axis : axes ) {
			const simd_float3 u = basisAxisWorld( axis, gizmoTransform.rotation, localSpace );
			float s = 0.0f;
			float t = 0.0f;
			if ( !closestParamOnAxisFromRay( ray, gizmoTransform.position, u, s, t ) ) {
				continue;
			}
			const float sClamped = std::clamp( s, 0.0f, worldRadius );
			const simd_float3 ptAxis = gizmoTransform.position + u * sClamped;
			const float tProj = std::max( simd_dot( ptAxis - ray.origin, d ), 0.0f );
			const simd_float3 ptRay = ray.origin + d * tProj;
			const float dist = simd_length( ptAxis - ptRay );
			if ( std::isfinite( dist ) && dist < bestDist ) {
				bestDist = dist;
				bestAxis = axis;
			}
		}
		return bestAxis;
	}

	[[nodiscard]] GizmoDragState beginDrag( GizmoMode mode, GizmoAxisKind axis, bool localSpace,
											const EditorTransform& startTransform, const EditorRay& initialRay,
											simd_float3 cameraPos, simd_float3 cameraForward, float fovYRad,
											float viewportHeightPx ) const noexcept {
		GizmoDragState st{};
		if ( !cfg_.enabled || axis == kAxisNone ) {
			return st;
		}
		st.mode = mode;
		st.axis = axis;
		st.localSpace = localSpace;
		st.startTransform = startTransform;
		st.startTransform.rotation = simd_normalize( startTransform.rotation );
		st.gizmoWorldRadius = computeWorldRadiusForConstantScreenSize(
			startTransform.position, cameraPos, cameraForward, fovYRad, viewportHeightPx );

		const bool is1DAxis = ( axis == kAxisX || axis == kAxisY || axis == kAxisZ );
		const bool is2DPlane = ( axis == kPlaneXY || axis == kPlaneXZ || axis == kPlaneYZ );

		if ( mode == kGizmoTranslate || mode == kGizmoSplineHandle ) {
			if ( is1DAxis ) {
				st.axisDirWorld = basisAxisWorld( axis, st.startTransform.rotation, localSpace );
				float rayT = 0.0f;
				if ( !closestParamOnAxisFromRay( initialRay, st.startTransform.position, st.axisDirWorld,
												 st.grabAxisParam, rayT ) ) {
					return st;
				}
				st.grabPointWorld = st.startTransform.position + st.axisDirWorld * st.grabAxisParam;
				st.active = true;
				return st;
			}
			if ( is2DPlane ) {
				planeBasisWorld( axis, st.startTransform.rotation, localSpace, st.planeNormalWorld,
								 st.planeTangentU, st.planeTangentV );
				float rayT = 0.0f;
				if ( !intersectRayPlane( initialRay, st.startTransform.position, st.planeNormalWorld,
										 st.grabPointWorld, rayT ) ) {
					return st;
				}
				st.active = true;
				return st;
			}
			return st;
		}

		if ( mode == kGizmoRotate ) {
			if ( is1DAxis ) {
				st.axisDirWorld = basisAxisWorld( axis, st.startTransform.rotation, localSpace );
				st.planeNormalWorld = st.axisDirWorld;
				detail::buildOrthonormalBasis3( st.planeNormalWorld, st.planeTangentU, st.planeTangentV );
				float rayT = 0.0f;
				if ( !intersectRayPlane( initialRay, st.startTransform.position, st.planeNormalWorld,
										 st.grabPointWorld, rayT ) ) {
					return st;
				}
				if ( simd_length( st.grabPointWorld - st.startTransform.position ) <= 1.0e-5f ) {
					return st;
				}
				st.active = true;
				return st;
			}
			if ( axis == kArcballFree ) {
				st.grabArcballVec =
					projectRayToArcballDir( initialRay, st.startTransform.position, st.gizmoWorldRadius );
				st.active = true;
				return st;
			}
			return st;
		}

		if ( mode == kGizmoScale ) {
			if ( is1DAxis ) {
				st.axisDirWorld = basisAxisWorld( axis, st.startTransform.rotation, localSpace );
				float rayT = 0.0f;
				if ( !closestParamOnAxisFromRay( initialRay, st.startTransform.position, st.axisDirWorld,
												 st.grabAxisParam, rayT ) ) {
					return st;
				}
				st.grabPointWorld = st.startTransform.position + st.axisDirWorld * st.grabAxisParam;
				st.active = true;
				return st;
			}
			if ( axis == kAxisUniform ) {
				st.planeNormalWorld =
					detail::safeNormalize3( cameraPos - st.startTransform.position, -cameraForward );
				detail::buildOrthonormalBasis3( st.planeNormalWorld, st.planeTangentU, st.planeTangentV );
				float rayT = 0.0f;
				if ( !intersectRayPlane( initialRay, st.startTransform.position, st.planeNormalWorld,
										 st.grabPointWorld, rayT ) ) {
					return st;
				}
				st.active = true;
				return st;
			}
		}
		return st;
	}

	[[nodiscard]] GizmoDragResult updateDrag( const GizmoDragState& state, const EditorRay& currentRay,
											  const GizmoSnapSettings& snap = {},
											  const SurfaceSnapHit& surfaceHit = {} ) const noexcept {
		GizmoDragResult out{};
		out.transform = state.startTransform;
		if ( !cfg_.enabled || !state.active ) {
			return out;
		}

		const float gridStep =
			( snap.gridIncrementM > 0.0f ) ? snap.gridIncrementM : cfg_.gizmo.gridSnapIncrementM;
		const float angleStepRad = ( ( snap.angleIncrementDeg > 0.0f ) ? snap.angleIncrementDeg
																	   : cfg_.gizmo.angleSnapIncrementDeg ) *
								   kEditorDegToRad;
		const float scaleStep =
			( snap.scaleIncrement > 0.0f ) ? snap.scaleIncrement : cfg_.gizmo.scaleSnapIncrement;

		if ( state.mode == kGizmoTranslate || state.mode == kGizmoSplineHandle ) {
			if ( snap.enableSurfaceNormalSnap && surfaceHit.valid ) {
				const simd_float3 unitN =
					detail::safeNormalize3( surfaceHit.hitNormal, simd_make_float3( 0.0f, 0.0f, 1.0f ) );
				const float offset = cfg_.gizmo.surfaceNormalOffsetM + snap.surfaceOffsetM;
				const simd_float3 targetPos = surfaceHit.hitPoint + unitN * offset;
				const simd_float3 startUp = detail::safeNormalize3(
					simd_act( state.startTransform.rotation, simd_make_float3( 0.0f, 0.0f, 1.0f ) ),
					simd_make_float3( 0.0f, 0.0f, 1.0f ) );
				const simd_quatf alignQ = quatFromTo( startUp, unitN );
				out.transform.position = targetPos;
				out.transform.rotation = simd_normalize( simd_mul( alignQ, state.startTransform.rotation ) );
				out.translationDelta = targetPos - state.startTransform.position;
				if ( state.mode == kGizmoSplineHandle ) {
					out.splineTangentDelta = out.translationDelta;
				}
				out.valid = true;
				return out;
			}

			if ( state.axis == kAxisX || state.axis == kAxisY || state.axis == kAxisZ ) {
				float curParam = 0.0f;
				float rayT = 0.0f;
				if ( !closestParamOnAxisFromRay( currentRay, state.startTransform.position, state.axisDirWorld,
												 curParam, rayT ) ) {
					return out;
				}
				float deltaScalar = curParam - state.grabAxisParam;
				if ( snap.enableGridSnap ) {
					deltaScalar = snapScalar( deltaScalar, gridStep );
				}
				out.translationDelta = state.axisDirWorld * deltaScalar;
				out.transform.position = state.startTransform.position + out.translationDelta;
				if ( state.mode == kGizmoSplineHandle ) {
					out.splineTangentDelta = out.translationDelta;
				}
				out.valid = true;
				return out;
			}

			if ( state.axis == kPlaneXY || state.axis == kPlaneXZ || state.axis == kPlaneYZ ) {
				simd_float3 curPt{};
				float rayT = 0.0f;
				if ( !intersectRayPlane( currentRay, state.startTransform.position, state.planeNormalWorld, curPt,
										 rayT ) ) {
					return out;
				}
				simd_float3 deltaVec = curPt - state.grabPointWorld;
				if ( snap.enableGridSnap ) {
					const float du = snapScalar( simd_dot( deltaVec, state.planeTangentU ), gridStep );
					const float dv = snapScalar( simd_dot( deltaVec, state.planeTangentV ), gridStep );
					deltaVec = state.planeTangentU * du + state.planeTangentV * dv;
				}
				out.translationDelta = deltaVec;
				out.transform.position = state.startTransform.position + deltaVec;
				if ( state.mode == kGizmoSplineHandle ) {
					out.splineTangentDelta = deltaVec;
				}
				out.valid = true;
				return out;
			}
			return out;
		}

		if ( state.mode == kGizmoRotate ) {
			if ( state.axis == kAxisX || state.axis == kAxisY || state.axis == kAxisZ ) {
				simd_float3 curPt{};
				float rayT = 0.0f;
				if ( !intersectRayPlane( currentRay, state.startTransform.position, state.planeNormalWorld, curPt,
										 rayT ) ) {
					return out;
				}
				const simd_float3 v0Raw = state.grabPointWorld - state.startTransform.position;
				const simd_float3 v1Raw = curPt - state.startTransform.position;
				if ( simd_length( v0Raw ) <= 1.0e-5f || simd_length( v1Raw ) <= 1.0e-5f ) {
					return out;
				}
				const simd_float3 v0 = simd_normalize( v0Raw );
				const simd_float3 v1 = simd_normalize( v1Raw );
				const float sinA = simd_dot( simd_cross( v0, v1 ), state.axisDirWorld );
				const float cosA = std::clamp( simd_dot( v0, v1 ), -1.0f, 1.0f );
				float angleRad = std::atan2( sinA, cosA );
				if ( snap.enableAngleSnap ) {
					angleRad = snapScalar( angleRad, angleStepRad );
				}
				const simd_quatf deltaQ = simd_quaternion( angleRad, state.axisDirWorld );
				out.rotationDeltaRad = angleRad;
				out.transform.rotation = simd_normalize( simd_mul( deltaQ, state.startTransform.rotation ) );
				out.valid = true;
				return out;
			}

			if ( state.axis == kArcballFree ) {
				const simd_float3 v0 = state.grabArcballVec;
				const simd_float3 v1 =
					projectRayToArcballDir( currentRay, state.startTransform.position, state.gizmoWorldRadius );
				const float cosA = std::clamp( simd_dot( v0, v1 ), -1.0f, 1.0f );
				float angleRad = std::acos( cosA );
				if ( snap.enableAngleSnap ) {
					angleRad = snapScalar( angleRad, angleStepRad );
				}
				const simd_float3 crossV = simd_cross( v0, v1 );
				if ( simd_length( crossV ) > 1.0e-6f && std::fabs( angleRad ) > 1.0e-6f ) {
					const simd_float3 axis = simd_normalize( crossV );
					const simd_quatf deltaQ = simd_quaternion( angleRad, axis );
					out.transform.rotation = simd_normalize( simd_mul( deltaQ, state.startTransform.rotation ) );
					out.rotationDeltaRad = angleRad;
				}
				out.valid = true;
				return out;
			}
			return out;
		}

		if ( state.mode == kGizmoScale ) {
			const float safeRadius = std::max( state.gizmoWorldRadius, 1.0e-4f );
			if ( state.axis == kAxisX || state.axis == kAxisY || state.axis == kAxisZ ) {
				float curParam = 0.0f;
				float rayT = 0.0f;
				if ( !closestParamOnAxisFromRay( currentRay, state.startTransform.position, state.axisDirWorld,
												 curParam, rayT ) ) {
					return out;
				}
				float factor = 1.0f + ( curParam - state.grabAxisParam ) / safeRadius;
				if ( snap.enableScaleSnap ) {
					factor = snapScalar( factor, scaleStep );
				}
				factor = std::clamp( factor, cfg_.gizmo.minScaleFactor, cfg_.gizmo.maxScaleFactor );
				simd_float3 mult{ 1.0f, 1.0f, 1.0f };
				if ( state.axis == kAxisX ) {
					mult.x = factor;
				} else if ( state.axis == kAxisY ) {
					mult.y = factor;
				} else {
					mult.z = factor;
				}
				out.scaleFactor = mult;
				out.transform.scale = state.startTransform.scale * mult;
				out.valid = true;
				return out;
			}

			if ( state.axis == kAxisUniform ) {
				simd_float3 curPt{};
				float rayT = 0.0f;
				if ( !intersectRayPlane( currentRay, state.startTransform.position, state.planeNormalWorld, curPt,
										 rayT ) ) {
					return out;
				}
				const simd_float3 dragVec = curPt - state.grabPointWorld;
				const float signedDelta =
					simd_dot( dragVec, state.planeTangentU ) + simd_dot( dragVec, state.planeTangentV );
				float factor = 1.0f + signedDelta / safeRadius;
				if ( snap.enableScaleSnap ) {
					factor = snapScalar( factor, scaleStep );
				}
				factor = std::clamp( factor, cfg_.gizmo.minScaleFactor, cfg_.gizmo.maxScaleFactor );
				out.scaleFactor = simd_make_float3( factor, factor, factor );
				out.transform.scale = state.startTransform.scale * out.scaleFactor;
				out.valid = true;
				return out;
			}
		}
		return out;
	}
};

// ============================================================================
// 7. DataDrivenInspectorRegistry (Reflection Metadata + World Outliner)
// ============================================================================

struct PropertyDescriptor {
	std::string typeName{};
	std::string fieldName{};
	std::string displayName{};
	std::string category{};
	std::string unit{};
	PropertyValueKind valueKind = PropertyValueKind::Double;
	double minValue = -std::numeric_limits<double>::max();
	double maxValue = std::numeric_limits<double>::max();
	double step = 0.01;
	bool hasRange = false;
	bool readOnly = false;
	PropertyValue defaultValue{ 0.0 };
};

struct PropertyValidationResult {
	bool accepted = false;
	bool wasClamped = false;
	std::string reason{};
	PropertyValue sanitizedValue{};
};

struct OutlinerNode {
	uint64_t entityId = 0u;
	uint64_t parentId = 0u;
	std::string name{};
	std::string typeTag{};
	std::vector<std::string> tags{};
	bool visible = true;
	bool locked = false;
	uint64_t prefabId = 0u;
};

struct OutlinerTraversalEntry {
	uint64_t entityId = 0u;
	uint64_t parentId = 0u;
	uint32_t depth = 0u;
	const OutlinerNode* node = nullptr;
};

struct OutlinerFilter {
	std::string nameSubstring{};
	std::string typeTagFilter{};
	std::string requiredTag{};
	bool includeAncestorsOfMatches = true;
	bool visibleOnly = false;
	bool prefabsOnly = false;
};

class DataDrivenInspectorRegistry {
	SceneEditorAndPrefabCoreConfig cfg_{};
	std::map<std::pair<std::string, std::string>, PropertyDescriptor> properties_{};
	std::map<uint64_t, OutlinerNode> outliner_{};

	[[nodiscard]] bool wouldCreateOutlinerCycle( uint64_t entityId, uint64_t candidateParentId ) const noexcept {
		uint64_t cur = candidateParentId;
		const uint32_t guardLimit = static_cast<uint32_t>( outliner_.size() ) + 2u;
		uint32_t steps = 0u;
		while ( cur != 0u && steps <= guardLimit ) {
			if ( cur == entityId ) {
				return true;
			}
			const auto it = outliner_.find( cur );
			if ( it == outliner_.end() ) {
				break;
			}
			cur = it->second.parentId;
			++steps;
		}
		return false;
	}

	[[nodiscard]] uint32_t computeOutlinerDepthFromParent( uint64_t parentId ) const noexcept {
		uint32_t depth = 1u;
		uint64_t cur = parentId;
		const uint32_t guardLimit = static_cast<uint32_t>( outliner_.size() ) + 2u;
		while ( cur != 0u && depth <= guardLimit ) {
			const auto it = outliner_.find( cur );
			if ( it == outliner_.end() ) {
				break;
			}
			++depth;
			cur = it->second.parentId;
		}
		return depth;
	}

	[[nodiscard]] uint32_t computeOutlinerSubtreeHeight( uint64_t rootId ) const {
		std::map<uint64_t, std::vector<uint64_t>> children;
		for ( const auto& [id, node] : outliner_ ) {
			if ( node.parentId != 0u ) {
				children[node.parentId].push_back( id );
			}
		}
		uint32_t maxExtra = 0u;
		std::vector<std::pair<uint64_t, uint32_t>> stack;
		stack.emplace_back( rootId, 0u );
		std::set<uint64_t> visited;
		while ( !stack.empty() ) {
			const auto [curId, dist] = stack.back();
			stack.pop_back();
			if ( !visited.insert( curId ).second ) {
				continue;
			}
			maxExtra = std::max( maxExtra, dist );
			if ( const auto it = children.find( curId ); it != children.end() ) {
				for ( const uint64_t cid : it->second ) {
					stack.emplace_back( cid, dist + 1u );
				}
			}
		}
		return maxExtra;
	}

	[[nodiscard]] bool nodeMatchesFilter( const OutlinerNode& node, const OutlinerFilter& filter,
										  const std::string& lowerNeedle ) const {
		if ( filter.visibleOnly && !node.visible ) {
			return false;
		}
		if ( filter.prefabsOnly && node.prefabId == 0u ) {
			return false;
		}
		if ( !filter.typeTagFilter.empty() && node.typeTag != filter.typeTagFilter ) {
			return false;
		}
		if ( !filter.requiredTag.empty() ) {
			const bool hasTag =
				std::find( node.tags.begin(), node.tags.end(), filter.requiredTag ) != node.tags.end();
			if ( !hasTag ) {
				return false;
			}
		}
		if ( !lowerNeedle.empty() ) {
			const std::string lowerName = detail::toLowerAscii( node.name );
			if ( lowerName.find( lowerNeedle ) == std::string::npos ) {
				return false;
			}
		}
		return true;
	}

public:
	DataDrivenInspectorRegistry() = default;
	explicit DataDrivenInspectorRegistry( const SceneEditorAndPrefabCoreConfig& cfg ) noexcept : cfg_( cfg ) {}

	[[nodiscard]] bool isEnabled() const noexcept { return cfg_.enabled; }
	[[nodiscard]] size_t propertyCount() const noexcept { return properties_.size(); }
	[[nodiscard]] size_t outlinerNodeCount() const noexcept { return outliner_.size(); }

	[[nodiscard]] bool registerProperty( PropertyDescriptor desc ) {
		if ( !cfg_.enabled || desc.typeName.empty() || desc.fieldName.empty() ) {
			return false;
		}
		if ( desc.hasRange && desc.minValue > desc.maxValue ) {
			return false;
		}
		if ( !std::isfinite( desc.step ) || desc.step < 0.0 ) {
			return false;
		}
		const auto key = std::make_pair( desc.typeName, desc.fieldName );
		const bool exists = ( properties_.find( key ) != properties_.end() );
		if ( !exists && properties_.size() >= static_cast<size_t>( cfg_.inspector.maxRegisteredProperties ) ) {
			return false;
		}
		if ( desc.displayName.empty() ) {
			desc.displayName = desc.fieldName;
		}
		properties_[key] = std::move( desc );
		return true;
	}

	[[nodiscard]] const PropertyDescriptor* findProperty( std::string_view typeName,
														  std::string_view fieldName ) const {
		const auto it = properties_.find( std::make_pair( std::string( typeName ), std::string( fieldName ) ) );
		return ( it != properties_.end() ) ? &it->second : nullptr;
	}

	[[nodiscard]] std::vector<const PropertyDescriptor*> propertiesForType( std::string_view typeName ) const {
		std::vector<const PropertyDescriptor*> out;
		for ( const auto& [key, desc] : properties_ ) {
			if ( key.first == typeName ) {
				out.push_back( &desc );
			}
		}
		std::sort( out.begin(), out.end(), []( const PropertyDescriptor* a, const PropertyDescriptor* b ) {
			if ( a->category != b->category ) {
				return a->category < b->category;
			}
			return a->fieldName < b->fieldName;
		} );
		return out;
	}

	[[nodiscard]] std::vector<const PropertyDescriptor*>
	propertiesByCategory( std::string_view typeName, std::string_view category ) const {
		std::vector<const PropertyDescriptor*> out;
		for ( const PropertyDescriptor* desc : propertiesForType( typeName ) ) {
			if ( desc->category == category ) {
				out.push_back( desc );
			}
		}
		return out;
	}

	[[nodiscard]] PropertyValidationResult validateAndSanitize( std::string_view typeName,
																std::string_view fieldName,
																const PropertyValue& proposed ) const {
		PropertyValidationResult res{};
		if ( !cfg_.enabled ) {
			res.reason = "inspector disabled";
			return res;
		}
		const PropertyDescriptor* desc = findProperty( typeName, fieldName );
		if ( desc == nullptr ) {
			res.reason = "unknown property";
			return res;
		}
		if ( desc->readOnly ) {
			res.reason = "property is read-only";
			return res;
		}
		if ( propertyValueKind( proposed ) != desc->valueKind ) {
			res.reason = "property type mismatch";
			return res;
		}
		if ( !propertyValueIsFinite( proposed ) ) {
			res.reason = "non-finite property value";
			return res;
		}

		PropertyValue sanitized = proposed;
		bool clamped = false;
		if ( desc->hasRange ) {
			if ( const auto* dv = std::get_if<double>( &sanitized ) ) {
				const double c = std::clamp( *dv, desc->minValue, desc->maxValue );
				clamped = ( c != *dv );
				sanitized = c;
			} else if ( const auto* iv = std::get_if<int64_t>( &sanitized ) ) {
				constexpr double kSafeI64Bound = 9.0e18;
				const int64_t lo =
					static_cast<int64_t>( std::ceil( std::clamp( desc->minValue, -kSafeI64Bound, kSafeI64Bound ) ) );
				const int64_t hi =
					static_cast<int64_t>( std::floor( std::clamp( desc->maxValue, -kSafeI64Bound, kSafeI64Bound ) ) );
				const int64_t c = std::clamp( *iv, lo, hi );
				clamped = ( c != *iv );
				sanitized = c;
			} else if ( const auto* vv = std::get_if<EditorVec3>( &sanitized ) ) {
				constexpr double kMaxF32 = static_cast<double>( std::numeric_limits<float>::max() );
				const float lo = static_cast<float>( std::clamp( desc->minValue, -kMaxF32, kMaxF32 ) );
				const float hi = static_cast<float>( std::clamp( desc->maxValue, -kMaxF32, kMaxF32 ) );
				const EditorVec3 c{
					std::clamp( vv->x, lo, hi ),
					std::clamp( vv->y, lo, hi ),
					std::clamp( vv->z, lo, hi ),
				};
				clamped = !( c == *vv );
				sanitized = c;
			}
		}

		res.accepted = true;
		res.wasClamped = clamped;
		res.sanitizedValue = std::move( sanitized );
		return res;
	}

	[[nodiscard]] bool addOutlinerNode( OutlinerNode node ) {
		if ( !cfg_.enabled || node.entityId == 0u ) {
			return false;
		}
		if ( outliner_.find( node.entityId ) != outliner_.end() ) {
			return false;
		}
		if ( outliner_.size() >= static_cast<size_t>( cfg_.inspector.maxOutlinerNodes ) ) {
			return false;
		}
		if ( node.parentId != 0u ) {
			if ( node.parentId == node.entityId ) {
				return false;
			}
			if ( outliner_.find( node.parentId ) == outliner_.end() ) {
				return false;
			}
			if ( computeOutlinerDepthFromParent( node.parentId ) > cfg_.inspector.maxHierarchyDepth ) {
				return false;
			}
		}
		const uint64_t id = node.entityId;
		outliner_.emplace( id, std::move( node ) );
		return true;
	}

	[[nodiscard]] bool reparentOutlinerNode( uint64_t entityId, uint64_t newParentId ) {
		if ( !cfg_.enabled ) {
			return false;
		}
		const auto it = outliner_.find( entityId );
		if ( it == outliner_.end() ) {
			return false;
		}
		if ( newParentId != 0u ) {
			if ( outliner_.find( newParentId ) == outliner_.end() ) {
				return false;
			}
			if ( wouldCreateOutlinerCycle( entityId, newParentId ) ) {
				return false;
			}
			const uint32_t newDepth = computeOutlinerDepthFromParent( newParentId );
			const uint32_t subtreeHeight = computeOutlinerSubtreeHeight( entityId );
			if ( newDepth + subtreeHeight > cfg_.inspector.maxHierarchyDepth ) {
				return false;
			}
		}
		it->second.parentId = newParentId;
		return true;
	}

	[[nodiscard]] bool removeOutlinerNode( uint64_t entityId, bool recursive = true ) {
		if ( !cfg_.enabled ) {
			return false;
		}
		if ( outliner_.find( entityId ) == outliner_.end() ) {
			return false;
		}
		if ( !recursive ) {
			const uint64_t grandParent = outliner_[entityId].parentId;
			for ( auto& [id, node] : outliner_ ) {
				(void)id;
				if ( node.parentId == entityId ) {
					node.parentId = grandParent;
				}
			}
			outliner_.erase( entityId );
			return true;
		}
		std::unordered_map<uint64_t, std::vector<uint64_t>> children;
		children.reserve( outliner_.size() );
		for ( const auto& [id, node] : outliner_ ) {
			if ( node.parentId != 0u ) {
				children[node.parentId].push_back( id );
			}
		}
		std::vector<uint64_t> toErase;
		std::unordered_set<uint64_t> visited;
		std::deque<uint64_t> queue;
		queue.push_back( entityId );
		visited.insert( entityId );
		while ( !queue.empty() ) {
			const uint64_t cur = queue.front();
			queue.pop_front();
			toErase.push_back( cur );
			const auto childIt = children.find( cur );
			if ( childIt != children.end() ) {
				for ( const uint64_t childId : childIt->second ) {
					if ( visited.insert( childId ).second ) {
						queue.push_back( childId );
					}
				}
			}
		}
		for ( const uint64_t id : toErase ) {
			outliner_.erase( id );
		}
		return true;
	}

	[[nodiscard]] std::vector<OutlinerTraversalEntry> traverseDepthFirst() const {
		std::vector<OutlinerTraversalEntry> result;
		if ( !cfg_.enabled || outliner_.empty() ) {
			return result;
		}
		std::map<uint64_t, std::vector<const OutlinerNode*>> children;
		for ( const auto& [id, node] : outliner_ ) {
			(void)id;
			children[node.parentId].push_back( &node );
		}
		for ( auto& [parentId, vec] : children ) {
			(void)parentId;
			std::sort( vec.begin(), vec.end(), []( const OutlinerNode* a, const OutlinerNode* b ) {
				if ( a->name != b->name ) {
					return a->name < b->name;
				}
				return a->entityId < b->entityId;
			} );
		}

		std::function<void( uint64_t, uint32_t )> dfs = [&]( uint64_t parentId, uint32_t depth ) {
			if ( depth > cfg_.inspector.maxHierarchyDepth ) {
				return;
			}
			const auto it = children.find( parentId );
			if ( it == children.end() ) {
				return;
			}
			for ( const OutlinerNode* child : it->second ) {
				result.push_back( OutlinerTraversalEntry{ child->entityId, child->parentId, depth, child } );
				dfs( child->entityId, depth + 1u );
			}
		};
		dfs( 0u, 0u );
		return result;
	}

	[[nodiscard]] std::vector<OutlinerTraversalEntry> filterOutliner( const OutlinerFilter& filter ) const {
		std::vector<OutlinerTraversalEntry> filtered;
		if ( !cfg_.enabled || outliner_.empty() ) {
			return filtered;
		}
		const std::string lowerNeedle = detail::toLowerAscii( filter.nameSubstring );
		std::set<uint64_t> includedIds;
		for ( const auto& [id, node] : outliner_ ) {
			if ( nodeMatchesFilter( node, filter, lowerNeedle ) ) {
				includedIds.insert( id );
				if ( filter.includeAncestorsOfMatches ) {
					uint64_t anc = node.parentId;
					uint32_t hops = 0u;
					while ( anc != 0u && hops <= cfg_.inspector.maxHierarchyDepth ) {
						includedIds.insert( anc );
						const auto ancIt = outliner_.find( anc );
						if ( ancIt == outliner_.end() ) {
							break;
						}
						anc = ancIt->second.parentId;
						++hops;
					}
				}
			}
		}

		const auto ordered = traverseDepthFirst();
		filtered.reserve( std::min( includedIds.size(), static_cast<size_t>( cfg_.inspector.maxSearchResults ) ) );
		for ( const OutlinerTraversalEntry& entry : ordered ) {
			if ( includedIds.find( entry.entityId ) != includedIds.end() ) {
				if ( filtered.size() >= static_cast<size_t>( cfg_.inspector.maxSearchResults ) ) {
					break;
				}
				filtered.push_back( entry );
			}
		}
		return filtered;
	}
};

// ============================================================================
// 8. CPU Reference Viewport ID-Buffer Ray Picker (Exact Parity with Metal 3.1)
// ============================================================================

[[nodiscard]] inline IdPickResultGpu
evaluateIdPickRayCpu( const IdPickUniforms& uniforms, std::span<const PickablePrimitiveGpu> primitives ) noexcept {
	IdPickResultGpu result{};
	const uint32_t count =
		static_cast<uint32_t>( std::min<size_t>( primitives.size(), static_cast<size_t>( uniforms.primitiveCount ) ) );
	if ( count == 0u ) {
		return result;
	}

	EditorFloat3 rayOrigin{};
	EditorFloat3 rayDir{};
	if ( !editorUnprojectPickRay( uniforms, rayOrigin, rayDir ) ) {
		return result;
	}

	uint32_t bestKey = kEditorPickNoHitKey;
	uint32_t bestIdx = kEditorPickInvalidIndex;
	for ( uint32_t i = 0u; i < count; ++i ) {
		float hitDepth = 0.0f;
		if ( editorIntersectRayPrimitive( rayOrigin, rayDir, primitives[i], uniforms.flags, hitDepth ) ) {
			const uint32_t key = editorEncodePickDepthKey( hitDepth, primitives[i].flags, uniforms.flags );
			if ( key < bestKey ) {
				bestKey = key;
				bestIdx = i;
			}
		}
	}

	if ( bestKey < kEditorPickNoHitKey && bestIdx != kEditorPickInvalidIndex && bestIdx < count ) {
		result.hitEntityId = primitives[bestIdx].entityId;
		result.hitSubPartId = primitives[bestIdx].subPartId;
		result.hitDepthZ = editorDecodePickDepthKey( bestKey );
		result.hitValid = 1u;
	}
	return result;
}

// ============================================================================
// 9. Metal 3.1 GPU Viewport ID-Buffer Picking Engine (#ifdef __OBJC__)
// ============================================================================

#if defined( __OBJC__ ) && defined( __APPLE__ )

class ViewportIdPickGpuEngine {
	SceneEditorAndPrefabCoreConfig cfg_{};
	id<MTLDevice> gpu_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> pPickRay_ = nil;
	id<MTLComputePipelineState> pPickResolve_ = nil;
	id<MTLComputePipelineState> pPickFinalize_ = nil;
	id<MTLBuffer> bufPrimitives_ = nil;
	id<MTLBuffer> bufDepthKeys_ = nil;
	id<MTLBuffer> bufAtomicState_ = nil;
	id<MTLBuffer> bufResult_ = nil;
	uint64_t vramBytesAllocated_ = 0ull;
	uint32_t uploadedPrimitiveCount_ = 0u;
	double lastGpuMs_ = 0.0;
	bool initialized_ = false;

	static void requireOrThrow( bool ok, const char* msg ) {
		if ( !ok ) {
			throw std::runtime_error( msg );
		}
	}

	static id<MTLComputePipelineState> makePipeline( id<MTLDevice> dev, id<MTLLibrary> lib, const char* fnName ) {
		id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:fnName]];
		requireOrThrow( fn != nil, fnName );
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [dev newComputePipelineStateWithFunction:fn error:&err];
		if ( pso == nil ) {
			throw std::runtime_error( err ? err.localizedDescription.UTF8String : fnName );
		}
		return pso;
	}

public:
	ViewportIdPickGpuEngine() = default;

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const SceneEditorAndPrefabCoreConfig& cfg ) {
		cfg_ = cfg;
		gpu_ = nil;
		queue_ = nil;
		pPickRay_ = nil;
		pPickResolve_ = nil;
		pPickFinalize_ = nil;
		bufPrimitives_ = nil;
		bufDepthKeys_ = nil;
		bufAtomicState_ = nil;
		bufResult_ = nil;
		vramBytesAllocated_ = 0ull;
		uploadedPrimitiveCount_ = 0u;
		lastGpuMs_ = 0.0;
		initialized_ = false;

		// Zero-cost disabled path: 0 GPU allocations, 0 pipelines!
		if ( !cfg_.enabled ) {
			gpu_ = dev;
			queue_ = q;
			initialized_ = true;
			return;
		}

		requireOrThrow( dev != nil && q != nil && lib != nil,
						"ViewportIdPickGpuEngine::init requires valid Metal device, queue, and library" );
		const uint64_t estVram = cfg_.estimateGpuVramBytes();
		requireOrThrow( estVram <= cfg_.idPick.maxVramBudgetBytes,
						"ViewportIdPickGpuEngine VRAM exceeds configured max_vram_budget_bytes" );

		gpu_ = dev;
		queue_ = q;
		pPickRay_ = makePipeline( gpu_, lib, "editorIdBufferPickRay" );
		pPickResolve_ = makePipeline( gpu_, lib, "editorIdBufferPickResolve" );
		pPickFinalize_ = makePipeline( gpu_, lib, "editorIdBufferPickFinalize" );

		const MTLResourceOptions opts = MTLResourceStorageModeShared;
		const size_t primBytes =
			static_cast<size_t>( cfg_.idPick.maxPickPrimitives ) * sizeof( PickablePrimitiveGpu );
		const size_t keyBytes = static_cast<size_t>( cfg_.idPick.maxPickPrimitives ) * sizeof( uint32_t );
		const size_t atomicBytes = 2u * sizeof( uint32_t );
		const size_t resultBytes = sizeof( IdPickResultGpu );

		bufPrimitives_ = [gpu_ newBufferWithLength:primBytes options:opts];
		bufDepthKeys_ = [gpu_ newBufferWithLength:keyBytes options:opts];
		bufAtomicState_ = [gpu_ newBufferWithLength:atomicBytes options:opts];
		bufResult_ = [gpu_ newBufferWithLength:resultBytes options:opts];

		requireOrThrow( bufPrimitives_ != nil && bufDepthKeys_ != nil && bufAtomicState_ != nil &&
							bufResult_ != nil,
						"ViewportIdPickGpuEngine MTLBuffer allocation failed" );

		vramBytesAllocated_ = static_cast<uint64_t>( bufPrimitives_.length ) +
							  static_cast<uint64_t>( bufDepthKeys_.length ) +
							  static_cast<uint64_t>( bufAtomicState_.length ) +
							  static_cast<uint64_t>( bufResult_.length );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] uint64_t vramBytesAllocated() const noexcept { return vramBytesAllocated_; }
	[[nodiscard]] uint32_t uploadedPrimitiveCount() const noexcept { return uploadedPrimitiveCount_; }
	[[nodiscard]] double lastGpuMs() const noexcept { return lastGpuMs_; }
	[[nodiscard]] const SceneEditorAndPrefabCoreConfig& config() const noexcept { return cfg_; }

	uint32_t uploadPrimitives( std::span<const PickablePrimitiveGpu> primitives ) {
		if ( !isEnabled() ) {
			uploadedPrimitiveCount_ = 0u;
			return 0u;
		}
		const uint32_t n = static_cast<uint32_t>(
			std::min<size_t>( primitives.size(), static_cast<size_t>( cfg_.idPick.maxPickPrimitives ) ) );
		uploadedPrimitiveCount_ = n;
		if ( n > 0u ) {
			std::memcpy( bufPrimitives_.contents, primitives.data(),
						 static_cast<size_t>( n ) * sizeof( PickablePrimitiveGpu ) );
		}
		return n;
	}

	[[nodiscard]] IdPickResultGpu pickRay( IdPickUniforms uniforms, double* outGpuMs = nullptr ) {
		IdPickResultGpu result{};
		if ( !isEnabled() ) {
			if ( outGpuMs != nullptr ) {
				*outGpuMs = 0.0;
			}
			return result;
		}

		if ( uniforms.viewportDims.x == 0u || uniforms.viewportDims.y == 0u ) {
			uniforms.viewportDims =
				simd_make_ushort2( static_cast<uint16_t>( cfg_.idPick.defaultViewportWidth ),
								   static_cast<uint16_t>( cfg_.idPick.defaultViewportHeight ) );
		}
		if ( uniforms.primitiveCount == 0u ) {
			uniforms.primitiveCount = uploadedPrimitiveCount_;
		} else {
			uniforms.primitiveCount = std::min( uniforms.primitiveCount, uploadedPrimitiveCount_ );
		}
		if ( uniforms.primitiveCount == 0u ) {
			if ( outGpuMs != nullptr ) {
				*outGpuMs = 0.0;
			}
			return result;
		}

		auto* statePtr = static_cast<uint32_t*>( bufAtomicState_.contents );
		statePtr[0] = kEditorPickNoHitKey;
		statePtr[1] = kEditorPickInvalidIndex;
		std::memset( bufResult_.contents, 0, sizeof( IdPickResultGpu ) );

		const uint32_t maxTg = static_cast<uint32_t>( std::min( pPickRay_.maxTotalThreadsPerThreadgroup,
																pPickResolve_.maxTotalThreadsPerThreadgroup ) );
		const uint32_t tgSize = std::max<uint32_t>( 16u, std::min( cfg_.idPick.pickThreadgroupSize, maxTg ) );
		const uint32_t groupCount = ( uniforms.primitiveCount + tgSize - 1u ) / tgSize;

		id<MTLCommandBuffer> cmd = [queue_ commandBuffer];
		::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
			[enc setComputePipelineState:pPickRay_];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
			[enc setBuffer:bufPrimitives_ offset:0 atIndex:1];
			[enc setBuffer:bufDepthKeys_ offset:0 atIndex:2];
			[enc setBuffer:bufAtomicState_ offset:0 atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( groupCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgSize, 1u, 1u )];

			[enc setComputePipelineState:pPickResolve_];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
			[enc setBuffer:bufDepthKeys_ offset:0 atIndex:1];
			[enc setBuffer:bufAtomicState_ offset:0 atIndex:2];
			[enc dispatchThreadgroups:MTLSizeMake( groupCount, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( tgSize, 1u, 1u )];

			[enc setComputePipelineState:pPickFinalize_];
			[enc setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
			[enc setBuffer:bufPrimitives_ offset:0 atIndex:1];
			[enc setBuffer:bufAtomicState_ offset:0 atIndex:2];
			[enc setBuffer:bufResult_ offset:0 atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 1u, 1u, 1u )];
		} );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireOrThrow( cmd.status == MTLCommandBufferStatusCompleted,
						"ViewportIdPickGpuEngine Metal compute dispatch failed" );

		lastGpuMs_ = ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
		if ( outGpuMs != nullptr ) {
			*outGpuMs = lastGpuMs_;
		}
		std::memcpy( &result, bufResult_.contents, sizeof( IdPickResultGpu ) );
		return result;
	}
};

#endif // defined( __OBJC__ ) && defined( __APPLE__ )

} // namespace engine::tools::editor

#endif // ORRA_ENGINE_TOOLS_EDITOR_SCENE_EDITOR_AND_PREFAB_CORE_HPP
