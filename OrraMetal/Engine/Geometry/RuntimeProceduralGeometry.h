#pragma once
#ifndef ORRA_ENGINE_GEOMETRY_RUNTIME_PROCEDURAL_GEOMETRY_H_INCLUDED
#define ORRA_ENGINE_GEOMETRY_RUNTIME_PROCEDURAL_GEOMETRY_H_INCLUDED

// Shared C++20 / Metal 3.1 POD ABI for OrraMetal's Runtime Procedural Geometry Engine.
// Compiles cleanly in pure C++20 (without __OBJC__) and in Metal 3.1 shaders.

#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#define ORRA_RPG_CONST static constant constexpr
#define ORRA_RPG_INIT( x )
#define ORRA_RPG_INLINE inline
#define ORRA_RPG_NOEXCEPT
#define ORRA_RPG_NODISCARD
#else
#include <cstddef>
#include <cstdint>
#include <type_traits>
#define ORRA_RPG_CONST inline constexpr
#define ORRA_RPG_INIT( x ) = x
#define ORRA_RPG_INLINE inline constexpr
#define ORRA_RPG_NOEXCEPT noexcept
#define ORRA_RPG_NODISCARD [[nodiscard]]
#endif

namespace engine {
namespace geometry {
namespace procedural {

ORRA_RPG_CONST uint32_t kProceduralSchemaVersion = 1u;
ORRA_RPG_CONST uint32_t kProceduralInvalidIndex = 0xffffffffu;

enum CsgOperation : uint32_t {
	kCsgUnion = 0u,
	kCsgIntersection = 1u,
	kCsgDifference = 2u,
};

enum SubdivisionScheme : uint32_t {
	kSubdLoop = 0u,
	kSubdCatmullClark = 1u,
};

enum UvProjectionMode : uint32_t {
	kUvProjectionPlanar = 0u,
	kUvProjectionLscm = 1u,
	kUvProjectionAutoBest = 2u,
};

enum ProceduralMeshFlags : uint32_t {
	kProcFlagNone = 0u,
	kProcFlagWatertight = 1u << 0u,
	kProcFlagManifold = 1u << 1u,
	kProcFlagHasNormals = 1u << 2u,
	kProcFlagHasUvs = 1u << 3u,
	kProcFlagHasTangents = 1u << 4u,
	kProcFlagHasCreases = 1u << 5u,
	kProcFlagSharpFeatures = 1u << 6u,
};

enum ProceduralErrorCode : uint32_t {
	kProcOk = 0u,
	kProcDisabled = 1u,
	kProcEmptyInput = 2u,
	kProcInvalidTopology = 3u,
	kProcInvalidParameter = 4u,
	kProcNonFiniteInput = 5u,
	kProcBudgetExceeded = 6u,
	kProcDegenerateGeometry = 7u,
};

ORRA_RPG_NODISCARD ORRA_RPG_INLINE bool hasProceduralFlag( uint32_t mask, uint32_t flag ) ORRA_RPG_NOEXCEPT {
	return ( mask & flag ) == flag;
}

// GPU-ready procedural mesh vertex (48 bytes exact).
struct ProceduralVertexGpu {
	float px ORRA_RPG_INIT( 0.0f );
	float py ORRA_RPG_INIT( 0.0f );
	float pz ORRA_RPG_INIT( 0.0f );
	float nx ORRA_RPG_INIT( 0.0f );
	float ny ORRA_RPG_INIT( 0.0f );
	float nz ORRA_RPG_INIT( 1.0f );
	float tx ORRA_RPG_INIT( 1.0f );
	float ty ORRA_RPG_INIT( 0.0f );
	float tz ORRA_RPG_INIT( 0.0f );
	float tw ORRA_RPG_INIT( 1.0f );
	float u ORRA_RPG_INIT( 0.0f );
	float v ORRA_RPG_INIT( 0.0f );
};
static_assert( sizeof( ProceduralVertexGpu ) == 48, "ProceduralVertexGpu ABI must be 48 bytes" );

// Packed UV atlas chart metadata (32 bytes exact).
struct ProceduralUvChartGpu {
	uint32_t chartId ORRA_RPG_INIT( 0u );
	uint32_t triangleCount ORRA_RPG_INIT( 0u );
	float minU ORRA_RPG_INIT( 0.0f );
	float minV ORRA_RPG_INIT( 0.0f );
	float maxU ORRA_RPG_INIT( 0.0f );
	float maxV ORRA_RPG_INIT( 0.0f );
	float areaDistortion ORRA_RPG_INIT( 1.0f );
	float angleDistortion ORRA_RPG_INIT( 1.0f );
};
static_assert( sizeof( ProceduralUvChartGpu ) == 32, "ProceduralUvChartGpu ABI must be 32 bytes" );

// Topological and metric summary of a procedural mesh (48 bytes exact).
struct ProceduralMeshSummaryGpu {
	uint32_t vertexCount ORRA_RPG_INIT( 0u );
	uint32_t triangleCount ORRA_RPG_INIT( 0u );
	uint32_t boundaryEdgeCount ORRA_RPG_INIT( 0u );
	uint32_t nonManifoldEdgeCount ORRA_RPG_INIT( 0u );
	int32_t eulerCharacteristic ORRA_RPG_INIT( 0 );
	uint32_t flags ORRA_RPG_INIT( kProcFlagNone );
	float signedVolume ORRA_RPG_INIT( 0.0f );
	float surfaceArea ORRA_RPG_INIT( 0.0f );
	float boundsMinX ORRA_RPG_INIT( 0.0f );
	float boundsMinY ORRA_RPG_INIT( 0.0f );
	float boundsMinZ ORRA_RPG_INIT( 0.0f );
	float boundsMaxExtent ORRA_RPG_INIT( 0.0f );
};
static_assert( sizeof( ProceduralMeshSummaryGpu ) == 48, "ProceduralMeshSummaryGpu ABI must be 48 bytes" );

#ifndef __METAL_VERSION__
static_assert( std::is_trivially_copyable_v<ProceduralVertexGpu> );
static_assert( std::is_trivially_copyable_v<ProceduralUvChartGpu> );
static_assert( std::is_trivially_copyable_v<ProceduralMeshSummaryGpu> );
#endif

} // namespace procedural
} // namespace geometry
} // namespace engine

#undef ORRA_RPG_CONST
#undef ORRA_RPG_INIT
#undef ORRA_RPG_INLINE
#undef ORRA_RPG_NOEXCEPT
#undef ORRA_RPG_NODISCARD

#endif // ORRA_ENGINE_GEOMETRY_RUNTIME_PROCEDURAL_GEOMETRY_H_INCLUDED
