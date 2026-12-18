#pragma once
#include "Engine/Core/Config.hpp"
#include <simd/simd.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::core {
// World in cm, Z up, +X forward. Linear RGB. Vertex.p.w is a material
// index, n.w roughness, c.w emission, uv.zw available for surface data.
using V2 = simd_float2;
using V3 = simd_float3;
using V4 = simd_float4;
using M4 = simd_float4x4;

enum class SceneLimitError : uint8_t {
	MaxVerticesExceeded,
	MaxIndicesExceeded,
};

struct SceneConfig {
	uint32_t initialMeshVertexCapacity = 256u;
	uint32_t initialMeshIndexCapacity = 768u;
	uint32_t maxVerticesPerMesh = 0u; // 0 = unbounded (no artificial vertex cap)
	uint32_t maxIndicesPerMesh = 0u;  // 0 = unbounded (no artificial index cap)

	[[nodiscard]] constexpr bool exceedsVertexLimit( uint64_t vertexCount ) const noexcept {
		return maxVerticesPerMesh > 0u && vertexCount > uint64_t( maxVerticesPerMesh );
	}

	[[nodiscard]] constexpr bool exceedsIndexLimit( uint64_t indexCount ) const noexcept {
		return maxIndicesPerMesh > 0u && indexCount > uint64_t( maxIndicesPerMesh );
	}

	[[nodiscard]] constexpr engine::fx::Result<engine::fx::Unit, SceneLimitError>
	validateMeshCounts( uint64_t vertexCount, uint64_t indexCount ) const noexcept {
		if ( exceedsVertexLimit( vertexCount ) )
			return engine::fx::Result<engine::fx::Unit, SceneLimitError>::failure(
				SceneLimitError::MaxVerticesExceeded );
		if ( exceedsIndexLimit( indexCount ) )
			return engine::fx::Result<engine::fx::Unit, SceneLimitError>::failure(
				SceneLimitError::MaxIndicesExceeded );
		return engine::fx::Result<engine::fx::Unit, SceneLimitError>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] static ConfigResult<SceneConfig> fromConfig( const ConfigObject& obj,
															   std::string_view filePath ) {
		ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		SceneConfig cfg{};
		cfg.initialMeshVertexCapacity = r.requireUintAtLeast( "initial_mesh_vertex_capacity", 0u );
		cfg.initialMeshIndexCapacity = r.requireUintAtLeast( "initial_mesh_index_capacity", 0u );
		cfg.maxVerticesPerMesh = r.requireUintAtLeast( "max_vertices_per_mesh", 0u );
		cfg.maxIndicesPerMesh = r.requireUintAtLeast( "max_indices_per_mesh", 0u );
		if ( auto st = r.finishStrict(); !st )
			return configErr<SceneConfig>( std::move( st ).error() );
		return configOk<SceneConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static ConfigResult<const SceneConfig*> loadDefaultConfig( ConfigRegistry& registry ) {
		return registry.loadEngine<SceneConfig>( "Core/Scene" );
	}
};

struct Vertex {
	V4 p, n, c, uv;
};
struct Mesh {
	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices;

	void reserveFromConfig( const SceneConfig& cfg ) {
		const uint32_t vCap = cfg.maxVerticesPerMesh > 0u
								  ? std::min( cfg.initialMeshVertexCapacity, cfg.maxVerticesPerMesh )
								  : cfg.initialMeshVertexCapacity;
		const uint32_t iCap = cfg.maxIndicesPerMesh > 0u
								  ? std::min( cfg.initialMeshIndexCapacity, cfg.maxIndicesPerMesh )
								  : cfg.initialMeshIndexCapacity;
		if ( vCap > 0u )
			vertices.reserve( vCap );
		if ( iCap > 0u )
			indices.reserve( iCap );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, SceneLimitError>
	validateLimits( const SceneConfig& cfg ) const noexcept {
		return cfg.validateMeshCounts( uint64_t( vertices.size() ), uint64_t( indices.size() ) );
	}

	[[nodiscard]] engine::fx::Result<uint32_t, SceneLimitError> tryAddVertex( const Vertex& v,
																			  const SceneConfig& cfg ) {
		if ( cfg.exceedsVertexLimit( uint64_t( vertices.size() ) + 1ull ) )
			return engine::fx::Result<uint32_t, SceneLimitError>::failure(
				SceneLimitError::MaxVerticesExceeded );
		const uint32_t idx = static_cast<uint32_t>( vertices.size() );
		vertices.push_back( v );
		return engine::fx::Result<uint32_t, SceneLimitError>::success( idx );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, SceneLimitError> tryAddIndex( uint32_t index,
																					 const SceneConfig& cfg ) {
		if ( cfg.exceedsIndexLimit( uint64_t( indices.size() ) + 1ull ) )
			return engine::fx::Result<engine::fx::Unit, SceneLimitError>::failure(
				SceneLimitError::MaxIndicesExceeded );
		indices.push_back( index );
		return engine::fx::Result<engine::fx::Unit, SceneLimitError>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] engine::fx::Result<engine::fx::Unit, SceneLimitError>
	tryAddTriangle( uint32_t i0, uint32_t i1, uint32_t i2, const SceneConfig& cfg ) {
		if ( cfg.exceedsIndexLimit( uint64_t( indices.size() ) + 3ull ) )
			return engine::fx::Result<engine::fx::Unit, SceneLimitError>::failure(
				SceneLimitError::MaxIndicesExceeded );
		indices.push_back( i0 );
		indices.push_back( i1 );
		indices.push_back( i2 );
		return engine::fx::Result<engine::fx::Unit, SceneLimitError>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] static Mesh createReserved( const SceneConfig& cfg ) {
		Mesh m{};
		m.reserveFromConfig( cfg );
		return m;
	}
};
static_assert( sizeof( Vertex ) == 64 );
} // namespace engine::core
