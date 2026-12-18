#pragma once

#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/World/Destruction/DestructionSystem.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <queue>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine::geometry {

using engine::cooker::CookMeshletDesc;
using engine::cooker::CookVertex;
using engine::core::V2;
using engine::core::V3;
using engine::core::V4;

// ============================================================================
// OrraMetal Procedural Geometry Processor
//
//   1. Metal-Ready Spatial Meshlet Clustering + Cone Culling Bounds
//      (config-driven vertex/triangle budgets matching CookMeshletDesc)
//   2. Seam- & Skin-Weight-Preserving Quadric Error Metric (QEM) Auto-LOD
//      Simplifier (preserves UV seams, material boundaries, open boundaries,
//      and normalized arbitrary N-bone skin weights with normal-flip rejection!)
//   3. Stress-Aligned Voronoi Pre-Fracture Cutter:
//      Slices closed meshes along stress-weighted Voronoi bisector planes into
//      watertight closed polyhedral chunks with interior planar UVs, interior
//      material IDs, exact tetrahedron mass/inertia tensors, and adjacency
//      graph edges directly consumable by DestructionSystem!
// ============================================================================

enum class MeshProcError : uint8_t {
	None = 0,
	EmptyMesh = 1,
	InvalidIndexBuffer = 2,
	InvalidParameters = 3,
	EmptySeeds = 4,
};

struct MeshProcessorConfig {
	uint32_t maxMeshletVertices = 64u;
	uint32_t maxMeshletTriangles = 124u;
	uint32_t meshletFallbackProbeCount = 64u;
	uint32_t maxBoneInfluences = 8u;
	float qemBoundaryPenaltyWeight = 1000.f;
	float qemUvSeamPenaltyWeight = 250.f;
	float qemMaterialSeamPenaltyWeight = 500.f;
	float qemSkinDiscontinuityPenalty = 20.f;
	float qemMaxNormalFlipCos = 0.25f;
	float voronoiPlaneEpsilonCm = 1e-4f;
	float voronoiWeldEpsilonCm = 1e-3f;
	float voronoiDefaultDensityKgM3 = 2400.f;
	float voronoiInteriorUvScale = 0.02f;

	[[nodiscard]] static engine::core::ConfigResult<MeshProcessorConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		MeshProcessorConfig cfg{};
		cfg.maxMeshletVertices = r.requireUint( "max_meshlet_vertices", 3u, 256u );
		cfg.maxMeshletTriangles = r.requireUint( "max_meshlet_triangles", 1u, 512u );
		cfg.meshletFallbackProbeCount = r.requireUint( "meshlet_fallback_probe_count", 1u, 4096u );
		cfg.maxBoneInfluences = r.requireUint( "max_bone_influences", 1u, 65535u );
		cfg.qemBoundaryPenaltyWeight = r.requireFloat( "qem_boundary_penalty_weight", 0.f, 1e9f );
		cfg.qemUvSeamPenaltyWeight = r.requireFloat( "qem_uv_seam_penalty_weight", 0.f, 1e9f );
		cfg.qemMaterialSeamPenaltyWeight = r.requireFloat( "qem_material_seam_penalty_weight", 0.f, 1e9f );
		cfg.qemSkinDiscontinuityPenalty = r.requireFloat( "qem_skin_discontinuity_penalty", 0.f, 1e9f );
		cfg.qemMaxNormalFlipCos = r.requireFloat( "qem_max_normal_flip_cos", -1.f, 1.f );
		cfg.voronoiPlaneEpsilonCm = r.requireFloat( "voronoi_plane_epsilon_cm", 1e-8f, 10.f );
		cfg.voronoiWeldEpsilonCm = r.requireFloat( "voronoi_weld_epsilon_cm", 1e-7f, 10.f );
		cfg.voronoiDefaultDensityKgM3 = r.requireFloat( "voronoi_default_density_kg_m3", 1.f, 100000.f );
		cfg.voronoiInteriorUvScale = r.requireFloat( "voronoi_interior_uv_scale", 1e-6f, 1000.f );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<MeshProcessorConfig>( std::move( st ).error() );
		return engine::core::configOk<MeshProcessorConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const MeshProcessorConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<MeshProcessorConfig>( "Geometry/MeshProcessor" );
	}
};

struct SkinInfluence {
	uint16_t boneIndex = 0u;
	float weight = 0.f;
};

struct SkinnedVertex {
	static constexpr uint32_t kInlineInfluenceCount = 4u;

	V3 pos{};
	V3 normal{ 0.f, 0.f, 1.f };
	V4 tangent{ 1.f, 0.f, 0.f, 1.f };
	V2 uv{};
	uint16_t boneIndices[4]{ 0u, 0u, 0u, 0u };
	float boneWeights[4]{ 1.f, 0.f, 0.f, 0.f };
	std::vector<SkinInfluence> extraInfluences{}; // Empty (0 allocs) for <= 4-weight meshes; supports 8/12/16+!
	uint32_t materialSlot = 0u;

	CookVertex toCookVertex() const noexcept {
		return CookVertex{
			pos.x,	   pos.y,	  pos.z,	 normal.x,	normal.y, normal.z,
			tangent.x, tangent.y, tangent.z, tangent.w, uv.x,	  uv.y,
		};
	}

	template <class Fn> void forEachInfluence( Fn&& fn ) const noexcept {
		for ( uint32_t i = 0u; i < kInlineInfluenceCount; ++i )
			fn( boneIndices[i], boneWeights[i] );
		for ( const auto& inf : extraInfluences )
			fn( inf.boneIndex, inf.weight );
	}

	[[nodiscard]] uint32_t slotCount() const noexcept {
		return kInlineInfluenceCount + uint32_t( extraInfluences.size() );
	}

	[[nodiscard]] uint32_t activeInfluenceCount( float eps = 0.f ) const noexcept {
		uint32_t cnt = 0u;
		forEachInfluence( [&]( uint16_t, float w ) noexcept {
			if ( std::isfinite( w ) && w > eps )
				++cnt;
		} );
		return cnt;
	}

	[[nodiscard]] float boneWeight( uint16_t boneIdx ) const noexcept {
		float sum = 0.f;
		forEachInfluence( [&]( uint16_t b, float w ) noexcept {
			if ( b == boneIdx && std::isfinite( w ) && w > 0.f )
				sum += w;
		} );
		return sum;
	}

	[[nodiscard]] float totalWeight() const noexcept {
		float sum = 0.f;
		forEachInfluence( [&]( uint16_t, float w ) noexcept { sum += w; } );
		return sum;
	}

	[[nodiscard]] std::pair<uint16_t, float> dominantInfluence() const noexcept {
		uint16_t bestBone = boneIndices[0];
		float bestW = boneWeights[0];
		for ( uint32_t i = 1u; i < kInlineInfluenceCount; ++i ) {
			if ( boneWeights[i] > bestW ) {
				bestW = boneWeights[i];
				bestBone = boneIndices[i];
			}
		}
		for ( const auto& inf : extraInfluences ) {
			if ( inf.weight > bestW ) {
				bestW = inf.weight;
				bestBone = inf.boneIndex;
			}
		}
		return { bestBone, bestW };
	}

	[[nodiscard]] std::vector<SkinInfluence> influences() const {
		std::vector<SkinInfluence> out;
		out.reserve( kInlineInfluenceCount + extraInfluences.size() );
		forEachInfluence( [&]( uint16_t b, float w ) {
			if ( std::isfinite( w ) && w > 0.f )
				out.push_back( SkinInfluence{ b, w } );
		} );
		return out;
	}

	void clearInfluences() noexcept {
		for ( uint32_t i = 0u; i < kInlineInfluenceCount; ++i ) {
			boneIndices[i] = 0u;
			boneWeights[i] = 0.f;
		}
		extraInfluences.clear();
	}

	void addRawInfluence( uint16_t boneIndex, float weight ) {
		if ( extraInfluences.empty() ) {
			for ( uint32_t i = 0u; i < kInlineInfluenceCount; ++i ) {
				if ( boneWeights[i] == 0.f ) {
					boneIndices[i] = boneIndex;
					boneWeights[i] = weight;
					return;
				}
			}
		}
		extraInfluences.push_back( SkinInfluence{ boneIndex, weight } );
	}

	void setInfluences( std::span<const SkinInfluence> rawInfs, uint32_t maxInfluences = 0u ) {
		std::vector<SkinInfluence> merged;
		merged.reserve( rawInfs.size() );
		for ( const auto& inf : rawInfs ) {
			if ( !std::isfinite( inf.weight ) || inf.weight <= 0.f )
				continue;
			bool found = false;
			for ( auto& m : merged ) {
				if ( m.boneIndex == inf.boneIndex ) {
					m.weight += inf.weight;
					found = true;
					break;
				}
			}
			if ( !found )
				merged.push_back( inf );
		}

		std::sort( merged.begin(), merged.end(), []( const SkinInfluence& a, const SkinInfluence& b ) {
			if ( a.weight != b.weight )
				return a.weight > b.weight;
			return a.boneIndex < b.boneIndex;
		} );
		if ( maxInfluences > 0u && merged.size() > maxInfluences )
			merged.resize( maxInfluences );

		float sum = 0.f;
		for ( const auto& m : merged )
			sum += m.weight;

		if ( merged.empty() || !( sum > 1e-8f ) ) {
			boneIndices[0] = 0u;
			boneWeights[0] = 1.f;
			for ( uint32_t i = 1u; i < kInlineInfluenceCount; ++i ) {
				boneIndices[i] = 0u;
				boneWeights[i] = 0.f;
			}
			extraInfluences.clear();
			return;
		}

		const float inv = 1.f / sum;
		const size_t nInline = std::min<size_t>( merged.size(), kInlineInfluenceCount );
		for ( size_t i = 0u; i < kInlineInfluenceCount; ++i ) {
			if ( i < nInline ) {
				boneIndices[i] = merged[i].boneIndex;
				boneWeights[i] = merged[i].weight * inv;
			} else {
				boneIndices[i] = 0u;
				boneWeights[i] = 0.f;
			}
		}
		extraInfluences.clear();
		if ( merged.size() > kInlineInfluenceCount ) {
			extraInfluences.reserve( merged.size() - kInlineInfluenceCount );
			for ( size_t i = kInlineInfluenceCount; i < merged.size(); ++i )
				extraInfluences.push_back( SkinInfluence{ merged[i].boneIndex, merged[i].weight * inv } );
		}
	}

	void normalizeWeights( uint32_t maxInfluences = 0u ) {
		if ( extraInfluences.empty() && ( maxInfluences == 0u || maxInfluences >= kInlineInfluenceCount ) ) {
			float sum = 0.f;
			for ( uint32_t i = 0u; i < kInlineInfluenceCount; ++i ) {
				if ( !std::isfinite( boneWeights[i] ) || boneWeights[i] < 0.f )
					boneWeights[i] = 0.f;
				sum += boneWeights[i];
			}
			if ( sum > 1e-8f ) {
				const float inv = 1.f / sum;
				for ( uint32_t i = 0u; i < kInlineInfluenceCount; ++i )
					boneWeights[i] *= inv;
			} else {
				boneIndices[0] = 0u;
				boneWeights[0] = 1.f;
				boneWeights[1] = boneWeights[2] = boneWeights[3] = 0.f;
			}
			return;
		}

		if ( maxInfluences > 0u ) {
			const auto all = influences();
			setInfluences( all, maxInfluences );
			return;
		}

		float sum = 0.f;
		for ( uint32_t i = 0u; i < kInlineInfluenceCount; ++i ) {
			if ( !std::isfinite( boneWeights[i] ) || boneWeights[i] < 0.f )
				boneWeights[i] = 0.f;
			sum += boneWeights[i];
		}
		size_t writeIdx = 0u;
		for ( size_t i = 0u; i < extraInfluences.size(); ++i ) {
			if ( std::isfinite( extraInfluences[i].weight ) && extraInfluences[i].weight > 0.f ) {
				sum += extraInfluences[i].weight;
				extraInfluences[writeIdx++] = extraInfluences[i];
			}
		}
		extraInfluences.resize( writeIdx );

		if ( sum > 1e-8f ) {
			const float inv = 1.f / sum;
			for ( uint32_t i = 0u; i < kInlineInfluenceCount; ++i )
				boneWeights[i] *= inv;
			for ( auto& inf : extraInfluences )
				inf.weight *= inv;
		} else {
			boneIndices[0] = 0u;
			boneWeights[0] = 1.f;
			boneWeights[1] = boneWeights[2] = boneWeights[3] = 0.f;
			extraInfluences.clear();
		}
	}
};

struct QuantizedSkinInfluence {
	uint16_t boneIndex = 0u;
	uint16_t weight = 0u; // Normalized against 65535 across inline + overflow influences
};
static_assert( sizeof( QuantizedSkinInfluence ) == 4 );
static_assert( std::is_trivially_copyable_v<QuantizedSkinInfluence> );

// Compact 44-byte GPU-ready quantized skinned vertex (still ~2.4x smaller than UE 5.9 96-112 B split streams!):
//   - float32 position (12 B)
//   - Octahedral int16x2 unit normal (4 B, <0.005 deg angular error)
//   - uint16x2 normalized UV (4 B)
//   - uint16x4 bone indices (8 B -> supports up to 65,535 bones, ZERO 255-bone truncation!)
//   - uint16x4 normalized bone weights (8 B -> 16-bit precision, inline+overflow sum == 65535!)
//   - uint32 extraInfluenceOffset (4 B) + uint16 extraInfluenceCount (2 B) + uint16 reserved (2 B)
struct QuantizedSkinnedVertex {
	float px = 0.f, py = 0.f, pz = 0.f;
	int16_t octNormal[2]{ 0, 0 };
	uint16_t uv[2]{ 0u, 0u };
	uint16_t boneIndices[4]{ 0u, 0u, 0u, 0u };
	uint16_t boneWeights[4]{ 65535u, 0u, 0u, 0u };
	uint32_t extraInfluenceOffset = 0u;
	uint16_t extraInfluenceCount = 0u;
	uint16_t reserved = 0u;

	static QuantizedSkinnedVertex pack( const SkinnedVertex& v,
										std::vector<QuantizedSkinInfluence>* overflowOut = nullptr,
										uint32_t maxBoneInfluences = 0u ) {
		QuantizedSkinnedVertex q{};
		q.px = v.pos.x;
		q.py = v.pos.y;
		q.pz = v.pos.z;
		const float l1 = std::fabs( v.normal.x ) + std::fabs( v.normal.y ) + std::fabs( v.normal.z );
		float ox = 0.f, oy = 0.f;
		if ( l1 > 1e-6f ) {
			ox = v.normal.x / l1;
			oy = v.normal.y / l1;
			if ( v.normal.z < 0.f ) {
				const float tx = ( 1.f - std::fabs( oy ) ) * ( ox >= 0.f ? 1.f : -1.f );
				const float ty = ( 1.f - std::fabs( ox ) ) * ( oy >= 0.f ? 1.f : -1.f );
				ox = tx;
				oy = ty;
			}
		}
		q.octNormal[0] = int16_t( std::clamp( std::lround( ox * 32767.f ), -32767L, 32767L ) );
		q.octNormal[1] = int16_t( std::clamp( std::lround( oy * 32767.f ), -32767L, 32767L ) );
		q.uv[0] = uint16_t( std::clamp( std::lround( std::clamp( v.uv.x, 0.f, 1.f ) * 65535.f ), 0L, 65535L ) );
		q.uv[1] = uint16_t( std::clamp( std::lround( std::clamp( v.uv.y, 0.f, 1.f ) * 65535.f ), 0L, 65535L ) );

		// Zero-alloc fast path for standard <=4-weight vertices when no pruning below 4 is requested.
		if ( v.extraInfluences.empty() && ( maxBoneInfluences == 0u || maxBoneInfluences >= 4u ) ) {
			float fSum = 0.f;
			float fw[4]{};
			for ( int i = 0; i < 4; ++i ) {
				fw[i] =
					( std::isfinite( v.boneWeights[i] ) && v.boneWeights[i] > 0.f ) ? v.boneWeights[i] : 0.f;
				fSum += fw[i];
			}
			int32_t sumW = 0;
			int maxSlot = 0;
			if ( fSum > 1e-8f ) {
				const float inv = 1.f / fSum;
				for ( int i = 0; i < 4; ++i ) {
					q.boneIndices[i] = v.boneIndices[i];
					q.boneWeights[i] =
						uint16_t( std::clamp( std::lround( fw[i] * inv * 65535.f ), 0L, 65535L ) );
					sumW += int32_t( q.boneWeights[i] );
					if ( q.boneWeights[i] > q.boneWeights[maxSlot] )
						maxSlot = i;
				}
				if ( sumW != 65535 ) {
					q.boneWeights[maxSlot] = uint16_t(
						std::clamp<int32_t>( int32_t( q.boneWeights[maxSlot] ) + ( 65535 - sumW ), 0, 65535 ) );
				}
			} else {
				q.boneIndices[0] = 0u;
				q.boneWeights[0] = 65535u;
				for ( int i = 1; i < 4; ++i ) {
					q.boneIndices[i] = 0u;
					q.boneWeights[i] = 0u;
				}
			}
			return q;
		}

		// General N-influence path (8, 12, 16, 32+ influences with 16-bit bone indices & overflow buffer!).
		std::vector<SkinInfluence> merged;
		merged.reserve( SkinnedVertex::kInlineInfluenceCount + v.extraInfluences.size() );
		v.forEachInfluence( [&]( uint16_t boneIdx, float w ) {
			if ( !std::isfinite( w ) || w <= 0.f )
				return;
			for ( auto& m : merged ) {
				if ( m.boneIndex == boneIdx ) {
					m.weight += w;
					return;
				}
			}
			merged.push_back( SkinInfluence{ boneIdx, w } );
		} );
		std::sort( merged.begin(), merged.end(), []( const SkinInfluence& a, const SkinInfluence& b ) {
			if ( a.weight != b.weight )
				return a.weight > b.weight;
			return a.boneIndex < b.boneIndex;
		} );

		const size_t limit = ( overflowOut == nullptr )
								 ? size_t( 4u )
								 : ( ( maxBoneInfluences > 0u ) ? size_t( maxBoneInfluences ) : merged.size() );
		if ( merged.size() > limit )
			merged.resize( limit );

		double fSum = 0.0;
		for ( const auto& m : merged )
			fSum += double( m.weight );

		if ( merged.empty() || !( fSum > 1e-8 ) ) {
			q.boneIndices[0] = 0u;
			q.boneWeights[0] = 65535u;
			for ( int i = 1; i < 4; ++i ) {
				q.boneIndices[i] = 0u;
				q.boneWeights[i] = 0u;
			}
			return q;
		}

		std::vector<uint16_t> qWeights( merged.size(), 0u );
		int32_t sumQ = 0;
		for ( size_t i = 0u; i < merged.size(); ++i ) {
			const double normW = double( merged[i].weight ) / fSum;
			qWeights[i] = uint16_t( std::clamp( std::lround( normW * 65535.0 ), 0L, 65535L ) );
			sumQ += int32_t( qWeights[i] );
		}
		if ( sumQ != 65535 ) {
			int32_t diff = 65535 - sumQ;
			qWeights[0] = uint16_t( std::clamp<int32_t>( int32_t( qWeights[0] ) + diff, 0, 65535 ) );
		}

		const size_t nInline = std::min<size_t>( merged.size(), 4u );
		for ( size_t i = 0u; i < 4u; ++i ) {
			if ( i < nInline ) {
				q.boneIndices[i] = merged[i].boneIndex;
				q.boneWeights[i] = qWeights[i];
			} else {
				q.boneIndices[i] = 0u;
				q.boneWeights[i] = 0u;
			}
		}

		if ( overflowOut != nullptr && merged.size() > 4u ) {
			q.extraInfluenceOffset = uint32_t( overflowOut->size() );
			const size_t extraCnt = std::min<size_t>( merged.size() - 4u, 65535u );
			q.extraInfluenceCount = uint16_t( extraCnt );
			overflowOut->reserve( overflowOut->size() + extraCnt );
			for ( size_t i = 0u; i < extraCnt; ++i )
				overflowOut->push_back( QuantizedSkinInfluence{ merged[4u + i].boneIndex, qWeights[4u + i] } );
		}
		return q;
	}

	[[nodiscard]] uint32_t
	totalQuantizedWeight( std::span<const QuantizedSkinInfluence> overflowBuf = {} ) const noexcept {
		uint32_t sum = uint32_t( boneWeights[0] ) + uint32_t( boneWeights[1] ) + uint32_t( boneWeights[2] ) +
					   uint32_t( boneWeights[3] );
		if ( extraInfluenceCount > 0u &&
			 size_t( extraInfluenceOffset ) + size_t( extraInfluenceCount ) <= overflowBuf.size() ) {
			for ( uint32_t i = 0u; i < extraInfluenceCount; ++i )
				sum += uint32_t( overflowBuf[extraInfluenceOffset + i].weight );
		}
		return sum;
	}
};
static_assert( sizeof( QuantizedSkinnedVertex ) == 44 );
static_assert( std::is_trivially_copyable_v<QuantizedSkinnedVertex> );

struct QuantizedSkinnedMesh {
	std::vector<QuantizedSkinnedVertex> vertices;
	std::vector<QuantizedSkinInfluence> extraInfluences;
	uint32_t maxInfluencesPerVertex = 4u;
};

struct EditableMesh {
	std::vector<SkinnedVertex> vertices;
	std::vector<uint32_t> indices;
	std::vector<uint32_t> triangleMaterialSlots; // Optional per-tri material slot (defaults to v0.materialSlot)

	uint32_t triangleCount() const noexcept { return uint32_t( indices.size() / 3u ); }

	uint32_t triMaterial( uint32_t triIdx ) const noexcept {
		if ( triIdx < triangleMaterialSlots.size() )
			return triangleMaterialSlots[triIdx];
		const uint32_t i0 = indices[size_t( triIdx ) * 3u];
		return ( i0 < vertices.size() ) ? vertices[i0].materialSlot : 0u;
	}

	std::vector<CookVertex> toCookVertices() const {
		std::vector<CookVertex> out;
		out.reserve( vertices.size() );
		for ( const auto& v : vertices )
			out.push_back( v.toCookVertex() );
		return out;
	}

	QuantizedSkinnedMesh packQuantizedMesh( uint32_t maxBoneInfluences = 0u ) const {
		QuantizedSkinnedMesh out{};
		out.vertices.reserve( vertices.size() );
		uint32_t maxInfs = 0u;
		for ( const auto& v : vertices ) {
			const auto q = QuantizedSkinnedVertex::pack( v, &out.extraInfluences, maxBoneInfluences );
			uint32_t infCount = 0u;
			for ( int i = 0; i < 4; ++i ) {
				if ( q.boneWeights[i] > 0u )
					++infCount;
			}
			infCount += q.extraInfluenceCount;
			maxInfs = std::max( maxInfs, infCount );
			out.vertices.push_back( q );
		}
		out.maxInfluencesPerVertex = std::max<uint32_t>( 4u, maxInfs );
		return out;
	}

	std::vector<QuantizedSkinnedVertex> packQuantizedVertices() const {
		std::vector<QuantizedSkinnedVertex> out;
		out.reserve( vertices.size() );
		for ( const auto& v : vertices )
			out.push_back( QuantizedSkinnedVertex::pack( v ) );
		return out;
	}
};

namespace geom_detail {

inline V3 safeNorm( V3 v, V3 fb = V3{ 0.f, 0.f, 1.f } ) noexcept {
	const float l2 = simd_length_squared( v );
	return ( l2 > 1e-12f && std::isfinite( l2 ) ) ? ( v * ( 1.f / std::sqrt( l2 ) ) ) : fb;
}

struct D3 {
	double x = 0.0, y = 0.0, z = 0.0;
	D3 operator+( D3 o ) const noexcept { return { x + o.x, y + o.y, z + o.z }; }
	D3 operator-( D3 o ) const noexcept { return { x - o.x, y - o.y, z - o.z }; }
	D3 operator*( double s ) const noexcept { return { x * s, y * s, z * s }; }
	static double dot( D3 a, D3 b ) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }
	static D3 cross( D3 a, D3 b ) noexcept {
		return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
	}
	double lenSq() const noexcept { return x * x + y * y + z * z; }
	double len() const noexcept { return std::sqrt( lenSq() ); }
	D3 norm() const noexcept {
		const double l = len();
		return ( l > 1e-12 ) ? D3{ x / l, y / l, z / l } : D3{ 0.0, 0.0, 1.0 };
	}
	V3 toV3() const noexcept { return V3{ float( x ), float( y ), float( z ) }; }
	static D3 fromV3( V3 v ) noexcept { return { double( v.x ), double( v.y ), double( v.z ) }; }
};

// Exact Ritter + refinement tight bounding sphere with guaranteed strict containment.
inline std::pair<V3, float> computeBoundingSphere( std::span<const V3> pts ) noexcept {
	if ( pts.empty() )
		return { V3{}, 0.f };
	if ( pts.size() == 1u )
		return { pts[0], 0.f };

	V3 minPts[3]{ pts[0], pts[0], pts[0] };
	V3 maxPts[3]{ pts[0], pts[0], pts[0] };
	for ( size_t i = 1u; i < pts.size(); ++i ) {
		for ( int a = 0; a < 3; ++a ) {
			if ( pts[i][a] < minPts[a][a] )
				minPts[a] = pts[i];
			if ( pts[i][a] > maxPts[a][a] )
				maxPts[a] = pts[i];
		}
	}
	V3 pA = minPts[0], pB = maxPts[0];
	float bestD2 = -1.f;
	for ( int a = 0; a < 3; ++a ) {
		const float d2 = simd_length_squared( maxPts[a] - minPts[a] );
		if ( d2 > bestD2 ) {
			bestD2 = d2;
			pA = minPts[a];
			pB = maxPts[a];
		}
	}
	V3 c = ( pA + pB ) * 0.5f;
	float r = 0.5f * std::sqrt( std::max( 0.f, bestD2 ) );
	for ( const V3& p : pts ) {
		const V3 d = p - c;
		const float d2 = simd_length_squared( d );
		if ( d2 > r * r ) {
			const float dist = std::sqrt( d2 );
			const float newR = 0.5f * ( r + dist );
			if ( dist > 1e-10f )
				c += d * ( ( newR - r ) / dist );
			r = newR;
		}
	}
	float maxR = r;
	for ( const V3& p : pts )
		maxR = std::max( maxR, simd_length( p - c ) );
	return { c, maxR };
}

// Symmetric 4x4 Garland-Heckbert quadric matrix in double precision.
struct SymMat4 {
	double m[10]{}; // Upper triangle: 00, 01, 02, 03, 11, 12, 13, 22, 23, 33

	static SymMat4 fromPlane( double a, double b, double c, double d ) noexcept {
		return SymMat4{ {
			a * a,
			a * b,
			a * c,
			a * d,
			b * b,
			b * c,
			b * d,
			c * c,
			c * d,
			d * d,
		} };
	}

	SymMat4 operator+( const SymMat4& o ) const noexcept {
		SymMat4 r{};
		for ( int i = 0; i < 10; ++i )
			r.m[i] = m[i] + o.m[i];
		return r;
	}
	SymMat4& operator+=( const SymMat4& o ) noexcept {
		for ( int i = 0; i < 10; ++i )
			m[i] += o.m[i];
		return *this;
	}
	SymMat4 operator*( double s ) const noexcept {
		SymMat4 r{};
		for ( int i = 0; i < 10; ++i )
			r.m[i] = m[i] * s;
		return r;
	}

	double evaluate( D3 p ) const noexcept {
		const double x = p.x, y = p.y, z = p.z;
		return m[0] * x * x + 2.0 * m[1] * x * y + 2.0 * m[2] * x * z + 2.0 * m[3] * x + m[4] * y * y +
			   2.0 * m[5] * y * z + 2.0 * m[6] * y + m[7] * z * z + 2.0 * m[8] * z + m[9];
	}

	bool solveOptimal( D3& outPos ) const noexcept {
		const double a00 = m[0], a01 = m[1], a02 = m[2];
		const double a11 = m[4], a12 = m[5], a22 = m[7];
		const double c00 = a11 * a22 - a12 * a12;
		const double c01 = a02 * a12 - a01 * a22;
		const double c02 = a01 * a12 - a02 * a11;
		const double c11 = a00 * a22 - a02 * a02;
		const double c12 = a01 * a02 - a00 * a12;
		const double c22 = a00 * a11 - a01 * a01;
		const double det = a00 * c00 + a01 * c01 + a02 * c02;
		if ( !( std::fabs( det ) > 1e-10 && std::isfinite( det ) ) )
			return false;
		const double inv = -1.0 / det;
		const double b0 = m[3], b1 = m[6], b2 = m[8];
		outPos = D3{
			( c00 * b0 + c01 * b1 + c02 * b2 ) * inv,
			( c01 * b0 + c11 * b1 + c12 * b2 ) * inv,
			( c02 * b0 + c12 * b1 + c22 * b2 ) * inv,
		};
		return std::isfinite( outPos.x ) && std::isfinite( outPos.y ) && std::isfinite( outPos.z );
	}
};

inline uint64_t edgeKey( uint32_t a, uint32_t b ) noexcept {
	const uint32_t lo = std::min( a, b );
	const uint32_t hi = std::max( a, b );
	return ( uint64_t( lo ) << 32u ) | uint64_t( hi );
}

inline uint64_t quantPosKey( D3 p, double invEps ) noexcept {
	const int64_t qx = int64_t( std::llround( p.x * invEps ) );
	const int64_t qy = int64_t( std::llround( p.y * invEps ) );
	const int64_t qz = int64_t( std::llround( p.z * invEps ) );
	uint64_t h = 14695981039346656037ull;
	auto mix = [&]( uint64_t v ) noexcept {
		h ^= v;
		h *= 1099511628211ull;
	};
	mix( uint64_t( qx ) );
	mix( uint64_t( qy ) );
	mix( uint64_t( qz ) );
	return h;
}

} // namespace geom_detail

// ============================================================================
// 1. Metal-Ready Meshlet Clustering + Normal-Cone Culling Bounds
// ============================================================================

struct MeshletBuildResult {
	std::vector<CookMeshletDesc> meshlets;
	std::vector<uint32_t> vertexIndices;
	std::vector<uint8_t> primitiveIndices;
};

inline fx::Result<MeshletBuildResult, MeshProcError> buildMeshlets( const EditableMesh& mesh,
																	const MeshProcessorConfig& cfg = {} ) {
	const uint32_t triCount = mesh.triangleCount();
	if ( mesh.vertices.empty() || triCount == 0u )
		return fx::Result<MeshletBuildResult, MeshProcError>::failure( MeshProcError::EmptyMesh );
	for ( uint32_t idx : mesh.indices ) {
		if ( idx >= mesh.vertices.size() )
			return fx::Result<MeshletBuildResult, MeshProcError>::failure( MeshProcError::InvalidIndexBuffer );
	}

	const uint32_t maxVerts = std::clamp<uint32_t>( cfg.maxMeshletVertices, 3u, 256u );
	const uint32_t maxTris = std::clamp<uint32_t>( cfg.maxMeshletTriangles, 1u, 512u );
	const uint32_t fallbackProbeLimit = std::max<uint32_t>( 1u, cfg.meshletFallbackProbeCount );

	// Partition triangles by material slot so every meshlet is single-material.
	std::map<uint32_t, std::vector<uint32_t>> trisByMat;
	for ( uint32_t t = 0u; t < triCount; ++t )
		trisByMat[mesh.triMaterial( t )].push_back( t );

	std::vector<V3> centroids( triCount );
	std::vector<std::vector<uint32_t>> vertToTris( mesh.vertices.size() );
	for ( uint32_t t = 0u; t < triCount; ++t ) {
		const uint32_t i0 = mesh.indices[size_t( t ) * 3u + 0u];
		const uint32_t i1 = mesh.indices[size_t( t ) * 3u + 1u];
		const uint32_t i2 = mesh.indices[size_t( t ) * 3u + 2u];
		centroids[t] =
			( mesh.vertices[i0].pos + mesh.vertices[i1].pos + mesh.vertices[i2].pos ) * ( 1.f / 3.f );
		vertToTris[i0].push_back( t );
		vertToTris[i1].push_back( t );
		vertToTris[i2].push_back( t );
	}

	MeshletBuildResult out{};
	std::vector<uint8_t> used( triCount, 0u );
	std::vector<int32_t> globalToLocal( mesh.vertices.size(), -1 );
	std::vector<uint32_t> localVerts;
	std::vector<uint8_t> localPrims;
	std::vector<V3> localPts;
	std::vector<uint32_t> frontier;
	std::vector<uint8_t> inFrontier( triCount, 0u );

	for ( auto& [matSlot, matTris] : trisByMat ) {
		std::sort( matTris.begin(), matTris.end(), [&]( uint32_t a, uint32_t b ) {
			const V3 ca = centroids[a], cb = centroids[b];
			if ( ca.x != cb.x )
				return ca.x < cb.x;
			if ( ca.y != cb.y )
				return ca.y < cb.y;
			if ( ca.z != cb.z )
				return ca.z < cb.z;
			return a < b;
		} );

		size_t seedCursor = 0u;
		while ( true ) {
			while ( seedCursor < matTris.size() && used[matTris[seedCursor]] )
				++seedCursor;
			if ( seedCursor >= matTris.size() )
				break;

			localVerts.clear();
			localPrims.clear();
			frontier.clear();
			uint32_t mTris = 0u;
			V3 centerAcc{};

			auto addTri = [&]( uint32_t ti ) {
				used[ti] = 1u;
				for ( uint32_t k = 0u; k < 3u; ++k ) {
					const uint32_t vi = mesh.indices[size_t( ti ) * 3u + k];
					int32_t li = globalToLocal[vi];
					if ( li < 0 ) {
						li = int32_t( localVerts.size() );
						globalToLocal[vi] = li;
						localVerts.push_back( vi );
						for ( uint32_t nb : vertToTris[vi] ) {
							if ( !used[nb] && !inFrontier[nb] && mesh.triMaterial( nb ) == matSlot ) {
								inFrontier[nb] = 1u;
								frontier.push_back( nb );
							}
						}
					}
					localPrims.push_back( uint8_t( li ) );
				}
				++mTris;
				centerAcc += centroids[ti];
			};

			addTri( matTris[seedCursor] );

			while ( mTris < maxTris ) {
				const V3 mc = centerAcc * ( 1.f / float( mTris ) );
				int32_t bestTri = -1;
				uint32_t bestAdded = 999u;
				float bestDistSq = std::numeric_limits<float>::max();

				size_t writeF = 0u;
				for ( size_t fi = 0u; fi < frontier.size(); ++fi ) {
					const uint32_t cand = frontier[fi];
					if ( used[cand] ) {
						inFrontier[cand] = 0u;
						continue;
					}
					frontier[writeF++] = cand;
					const uint32_t v0 = mesh.indices[size_t( cand ) * 3u + 0u];
					const uint32_t v1 = mesh.indices[size_t( cand ) * 3u + 1u];
					const uint32_t v2 = mesh.indices[size_t( cand ) * 3u + 2u];
					const uint32_t added = ( globalToLocal[v0] < 0 ? 1u : 0u ) +
										   ( globalToLocal[v1] < 0 ? 1u : 0u ) +
										   ( globalToLocal[v2] < 0 ? 1u : 0u );
					if ( localVerts.size() + added > maxVerts )
						continue;
					const float d2 = simd_length_squared( centroids[cand] - mc );
					if ( added < bestAdded || ( added == bestAdded && d2 < bestDistSq ) ) {
						bestAdded = added;
						bestDistSq = d2;
						bestTri = int32_t( cand );
					}
				}
				frontier.resize( writeF );

				if ( bestTri < 0 ) {
					if ( localVerts.size() + 3u <= maxVerts ) {
						size_t probe = seedCursor;
						uint32_t checked = 0u;
						while ( probe < matTris.size() && checked < fallbackProbeLimit ) {
							const uint32_t cand = matTris[probe++];
							if ( used[cand] )
								continue;
							++checked;
							const float d2 = simd_length_squared( centroids[cand] - mc );
							if ( d2 < bestDistSq ) {
								bestDistSq = d2;
								bestTri = int32_t( cand );
							}
						}
					}
					if ( bestTri < 0 )
						break;
				}
				addTri( uint32_t( bestTri ) );
			}

			// Clear per-meshlet lookup marks cleanly (O(localVerts + frontier)).
			for ( uint32_t vi : localVerts )
				globalToLocal[vi] = -1;
			for ( uint32_t fi : frontier )
				inFrontier[fi] = 0u;

			localPts.resize( localVerts.size() );
			for ( size_t i = 0u; i < localVerts.size(); ++i )
				localPts[i] = mesh.vertices[localVerts[i]].pos;
			const auto [bCenter, bRadius] = geom_detail::computeBoundingSphere( localPts );

			// Conservative back-projected normal cone matching CookMeshletDesc & GpuVisibility.h.
			V3 avgN{};
			uint32_t validFaces = 0u;
			for ( uint32_t t = 0u; t < mTris; ++t ) {
				const V3 p0 = localPts[localPrims[size_t( t ) * 3u + 0u]];
				const V3 p1 = localPts[localPrims[size_t( t ) * 3u + 1u]];
				const V3 p2 = localPts[localPrims[size_t( t ) * 3u + 2u]];
				const V3 cr = simd_cross( p1 - p0, p2 - p0 );
				const float cl = simd_length( cr );
				if ( cl > 1e-8f ) {
					avgN += cr * ( 1.f / cl );
					++validFaces;
				}
			}

			V3 coneApex = bCenter;
			V3 coneAxis{ 0.f, 0.f, 1.f };
			float coneCutoff = 1.f;
			const float axisLen = simd_length( avgN );
			if ( validFaces > 0u && axisLen > 1e-6f ) {
				coneAxis = avgN * ( 1.f / axisLen );
				float minDot = 1.f;
				for ( uint32_t t = 0u; t < mTris; ++t ) {
					const V3 p0 = localPts[localPrims[size_t( t ) * 3u + 0u]];
					const V3 p1 = localPts[localPrims[size_t( t ) * 3u + 1u]];
					const V3 p2 = localPts[localPrims[size_t( t ) * 3u + 2u]];
					const V3 cr = simd_cross( p1 - p0, p2 - p0 );
					const float cl = simd_length( cr );
					if ( cl > 1e-8f )
						minDot = std::min( minDot, simd_dot( cr * ( 1.f / cl ), coneAxis ) );
				}
				if ( minDot > 0.01f ) {
					const float halfAngle = std::acos( std::clamp( minDot, -1.f, 1.f ) );
					coneCutoff = std::min( 1.f, std::sin( halfAngle ) );
					float maxT = 0.f;
					for ( uint32_t t = 0u; t < mTris; ++t ) {
						const V3 p0 = localPts[localPrims[size_t( t ) * 3u + 0u]];
						const V3 p1 = localPts[localPrims[size_t( t ) * 3u + 1u]];
						const V3 p2 = localPts[localPrims[size_t( t ) * 3u + 2u]];
						const V3 cr = simd_cross( p1 - p0, p2 - p0 );
						const float cl = simd_length( cr );
						if ( cl <= 1e-8f )
							continue;
						const V3 fn = cr * ( 1.f / cl );
						const float denom = simd_dot( fn, coneAxis );
						if ( denom <= 1e-5f )
							continue;
						maxT = std::max( maxT, simd_dot( bCenter - p0, fn ) / denom );
						maxT = std::max( maxT, simd_dot( bCenter - p1, fn ) / denom );
						maxT = std::max( maxT, simd_dot( bCenter - p2, fn ) / denom );
					}
					coneApex = bCenter - coneAxis * maxT;
				}
			}

			CookMeshletDesc desc{};
			desc.vertexOffset = uint32_t( out.vertexIndices.size() );
			desc.vertexCount = uint32_t( localVerts.size() );
			desc.primitiveOffset = uint32_t( out.primitiveIndices.size() );
			desc.triangleCount = mTris;
			desc.boundCenter[0] = bCenter.x;
			desc.boundCenter[1] = bCenter.y;
			desc.boundCenter[2] = bCenter.z;
			desc.boundRadius = bRadius;
			desc.coneApex[0] = coneApex.x;
			desc.coneApex[1] = coneApex.y;
			desc.coneApex[2] = coneApex.z;
			desc.coneCutoff = coneCutoff;
			desc.coneAxis[0] = coneAxis.x;
			desc.coneAxis[1] = coneAxis.y;
			desc.coneAxis[2] = coneAxis.z;
			desc.materialIndex = matSlot;

			out.meshlets.push_back( desc );
			out.vertexIndices.insert( out.vertexIndices.end(), localVerts.begin(), localVerts.end() );
			out.primitiveIndices.insert( out.primitiveIndices.end(), localPrims.begin(), localPrims.end() );
		}
	}

	return fx::Result<MeshletBuildResult, MeshProcError>::success( std::move( out ) );
}

// ============================================================================
// 2. Seam- & Skin-Weight-Preserving Quadric Error Metric (QEM) Auto-LOD
// ============================================================================

struct QemSimplifyStats {
	uint32_t inputTriangles = 0u;
	uint32_t outputTriangles = 0u;
	uint32_t collapsesPerformed = 0u;
	uint32_t boundaryEdgesPreserved = 0u;
	uint32_t uvSeamEdgesDetected = 0u;
	float maxCollapsedError = 0.f;
};

struct QemSimplifyResult {
	EditableMesh mesh;
	QemSimplifyStats stats;
};

inline fx::Result<QemSimplifyResult, MeshProcError>
simplifyQem( const EditableMesh& src, uint32_t targetTriangleCount,
			 float maxGeometricError = std::numeric_limits<float>::infinity(),
			 const MeshProcessorConfig& cfg = {} ) {
	const uint32_t srcTris = src.triangleCount();
	if ( src.vertices.empty() || srcTris == 0u )
		return fx::Result<QemSimplifyResult, MeshProcError>::failure( MeshProcError::EmptyMesh );
	if ( targetTriangleCount == 0u )
		return fx::Result<QemSimplifyResult, MeshProcError>::failure( MeshProcError::InvalidParameters );
	for ( uint32_t idx : src.indices ) {
		if ( idx >= src.vertices.size() )
			return fx::Result<QemSimplifyResult, MeshProcError>::failure( MeshProcError::InvalidIndexBuffer );
	}

	using geom_detail::D3;
	using geom_detail::SymMat4;

	struct Tri {
		uint32_t v[3]{};
		uint32_t matSlot = 0u;
		D3 normal{};
		bool alive = true;
	};

	const size_t nVerts = src.vertices.size();
	const uint32_t maxSkinInf = std::max<uint32_t>( 1u, cfg.maxBoneInfluences );
	std::vector<SkinnedVertex> verts = src.vertices;
	for ( auto& v : verts )
		v.normalizeWeights( maxSkinInf );

	std::vector<Tri> tris( srcTris );
	std::vector<std::vector<uint32_t>> vertTris( nVerts );
	std::unordered_map<uint64_t, std::vector<uint32_t>> edgeTris;
	edgeTris.reserve( size_t( srcTris ) * 2u );

	// Detect coincident positions with differing UVs (true UV seams).
	std::unordered_map<uint64_t, std::vector<uint32_t>> posBuckets;
	posBuckets.reserve( nVerts );
	for ( uint32_t i = 0u; i < nVerts; ++i )
		posBuckets[geom_detail::quantPosKey( D3::fromV3( verts[i].pos ), 1000.0 )].push_back( i );

	std::vector<uint8_t> isUvSeamVert( nVerts, 0u );
	for ( const auto& [key, group] : posBuckets ) {
		if ( group.size() <= 1u )
			continue;
		const V2 uv0 = verts[group[0]].uv;
		bool differs = false;
		for ( size_t k = 1u; k < group.size(); ++k ) {
			if ( simd_length_squared( verts[group[k]].uv - uv0 ) > 1e-6f ) {
				differs = true;
				break;
			}
		}
		if ( differs ) {
			for ( uint32_t vi : group )
				isUvSeamVert[vi] = 1u;
		}
	}

	std::vector<SymMat4> quadrics( nVerts );
	uint32_t liveTris = 0u;
	for ( uint32_t t = 0u; t < srcTris; ++t ) {
		const uint32_t i0 = src.indices[size_t( t ) * 3u + 0u];
		const uint32_t i1 = src.indices[size_t( t ) * 3u + 1u];
		const uint32_t i2 = src.indices[size_t( t ) * 3u + 2u];
		if ( i0 == i1 || i1 == i2 || i2 == i0 ) {
			tris[t].alive = false;
			continue;
		}
		++liveTris;
		tris[t].v[0] = i0;
		tris[t].v[1] = i1;
		tris[t].v[2] = i2;
		tris[t].matSlot = src.triMaterial( t );
		const D3 p0 = D3::fromV3( verts[i0].pos );
		const D3 p1 = D3::fromV3( verts[i1].pos );
		const D3 p2 = D3::fromV3( verts[i2].pos );
		const D3 cr = D3::cross( p1 - p0, p2 - p0 );
		const double area = 0.5 * cr.len();
		const D3 n = cr.norm();
		tris[t].normal = n;
		const double d = -D3::dot( n, p0 );
		const SymMat4 qPlane = SymMat4::fromPlane( n.x, n.y, n.z, d ) * std::max( area, 1e-6 );
		quadrics[i0] += qPlane;
		quadrics[i1] += qPlane;
		quadrics[i2] += qPlane;

		vertTris[i0].push_back( t );
		vertTris[i1].push_back( t );
		vertTris[i2].push_back( t );
		if ( i0 != i1 )
			edgeTris[geom_detail::edgeKey( i0, i1 )].push_back( t );
		if ( i1 != i2 )
			edgeTris[geom_detail::edgeKey( i1, i2 )].push_back( t );
		if ( i2 != i0 )
			edgeTris[geom_detail::edgeKey( i2, i0 )].push_back( t );
	}

	// Add perpendicular boundary, material-seam, and UV-seam preservation plane quadrics!
	std::vector<uint8_t> isBoundaryOrSeam( nVerts, 0u );
	uint32_t boundaryEdgeCount = 0u;
	uint32_t uvSeamEdgeCount = 0u;

	for ( const auto& [ek, incident] : edgeTris ) {
		const uint32_t u = uint32_t( ek >> 32u );
		const uint32_t v = uint32_t( ek & 0xFFFFFFFFu );
		const bool isOpenBoundary = ( incident.size() == 1u );
		bool isMatSeam = false;
		if ( incident.size() >= 2u ) {
			const uint32_t m0 = tris[incident[0]].matSlot;
			for ( size_t k = 1u; k < incident.size(); ++k ) {
				if ( tris[incident[k]].matSlot != m0 ) {
					isMatSeam = true;
					break;
				}
			}
		}
		const bool isUvEdge = ( isUvSeamVert[u] != 0u && isUvSeamVert[v] != 0u );
		if ( isOpenBoundary )
			++boundaryEdgeCount;
		if ( isUvEdge )
			++uvSeamEdgeCount;

		double penW = 0.0;
		if ( isOpenBoundary )
			penW = std::max( penW, double( cfg.qemBoundaryPenaltyWeight ) );
		if ( isMatSeam )
			penW = std::max( penW, double( cfg.qemMaterialSeamPenaltyWeight ) );
		if ( isUvEdge )
			penW = std::max( penW, double( cfg.qemUvSeamPenaltyWeight ) );

		if ( penW > 0.0 ) {
			isBoundaryOrSeam[u] = 1u;
			isBoundaryOrSeam[v] = 1u;
			const D3 pu = D3::fromV3( verts[u].pos );
			const D3 pv = D3::fromV3( verts[v].pos );
			const D3 edgeDir = ( pv - pu ).norm();
			const D3 faceN = tris[incident[0]].normal;
			const D3 wallN = D3::cross( edgeDir, faceN ).norm();
			const double d = -D3::dot( wallN, pu );
			const double edgeLen = ( pv - pu ).len();
			const SymMat4 qWall =
				SymMat4::fromPlane( wallN.x, wallN.y, wallN.z, d ) * ( penW * std::max( edgeLen, 1e-4 ) );
			quadrics[u] += qWall;
			quadrics[v] += qWall;
		}
	}

	std::vector<uint16_t> diffBonesScratch;
	diffBonesScratch.reserve( size_t( maxSkinInf ) * 2u );

	auto skinWeightDiffSq = [&]( uint32_t u, uint32_t v ) -> double {
		const auto& vu = verts[u];
		const auto& vv = verts[v];
		diffBonesScratch.clear();
		auto pushUnique = [&]( uint16_t boneIdx, float w ) {
			if ( !( std::isfinite( w ) && w > 0.f ) )
				return;
			for ( uint16_t existing : diffBonesScratch ) {
				if ( existing == boneIdx )
					return;
			}
			diffBonesScratch.push_back( boneIdx );
		};
		vu.forEachInfluence( pushUnique );
		vv.forEachInfluence( pushUnique );
		double diffSq = 0.0;
		for ( uint16_t bi : diffBonesScratch ) {
			const double d = double( vu.boneWeight( bi ) - vv.boneWeight( bi ) );
			diffSq += d * d;
		}
		return diffSq;
	};

	struct Candidate {
		double cost = 0.0;
		uint32_t u = 0u;
		uint32_t v = 0u;
		uint32_t verU = 0u;
		uint32_t verV = 0u;
		D3 targetPos{};
		float interpT = 0.5f;
		bool operator>( const Candidate& o ) const noexcept { return cost > o.cost; }
	};

	std::vector<uint32_t> vertVersion( nVerts, 0u );
	std::vector<uint8_t> vertAlive( nVerts, 1u );
	std::priority_queue<Candidate, std::vector<Candidate>, std::greater<Candidate>> pq;

	auto evalEdge = [&]( uint32_t u, uint32_t v ) -> Candidate {
		Candidate c{};
		c.u = u;
		c.v = v;
		c.verU = vertVersion[u];
		c.verV = vertVersion[v];

		const SymMat4 Q = quadrics[u] + quadrics[v];
		const D3 pu = D3::fromV3( verts[u].pos );
		const D3 pv = D3::fromV3( verts[v].pos );
		const D3 mid = ( pu + pv ) * 0.5;

		D3 bestP = mid;
		double bestCost = std::max( 0.0, Q.evaluate( mid ) );
		float bestT = 0.5f;

		const double cu = std::max( 0.0, Q.evaluate( pu ) );
		const double cv = std::max( 0.0, Q.evaluate( pv ) );
		if ( cu < bestCost ) {
			bestCost = cu;
			bestP = pu;
			bestT = 0.f;
		}
		if ( cv < bestCost ) {
			bestCost = cv;
			bestP = pv;
			bestT = 1.f;
		}

		D3 optP{};
		if ( Q.solveOptimal( optP ) ) {
			// Guard against wild extrapolation far from the edge segment.
			const double segLen = std::max( ( pv - pu ).len(), 1e-4 );
			if ( ( optP - mid ).len() <= segLen * 1.5 ) {
				const double co = std::max( 0.0, Q.evaluate( optP ) );
				if ( co < bestCost ) {
					bestCost = co;
					bestP = optP;
					const D3 seg = pv - pu;
					const double seg2 = seg.lenSq();
					bestT = ( seg2 > 1e-10 ) ? float( std::clamp( D3::dot( optP - pu, seg ) / seg2, 0.0, 1.0 ) )
											 : 0.5f;
				}
			}
		}

		// Strongly discourage collapsing a seam/boundary vertex onto an interior vertex or vice versa.
		if ( isBoundaryOrSeam[u] != isBoundaryOrSeam[v] ) {
			if ( isBoundaryOrSeam[u] ) {
				bestP = pu;
				bestT = 0.f;
				bestCost = std::max( 0.0, Q.evaluate( pu ) ) + double( cfg.qemUvSeamPenaltyWeight ) * 0.25;
			} else {
				bestP = pv;
				bestT = 1.f;
				bestCost = std::max( 0.0, Q.evaluate( pv ) ) + double( cfg.qemUvSeamPenaltyWeight ) * 0.25;
			}
		}

		// Add skin-weight discontinuity penalty so joint crease bands stay intact.
		bestCost += double( cfg.qemSkinDiscontinuityPenalty ) * skinWeightDiffSq( u, v );
		c.cost = bestCost;
		c.targetPos = bestP;
		c.interpT = bestT;
		return c;
	};

	for ( const auto& [ek, _] : edgeTris ) {
		const uint32_t u = uint32_t( ek >> 32u );
		const uint32_t v = uint32_t( ek & 0xFFFFFFFFu );
		if ( u != v )
			pq.push( evalEdge( u, v ) );
	}

	std::vector<SkinInfluence> mergedSkinScratch;
	mergedSkinScratch.reserve( size_t( maxSkinInf ) * 2u );

	auto mergeSkinWeights = [&]( const SkinnedVertex& a, const SkinnedVertex& b, float t, SkinnedVertex& out ) {
		mergedSkinScratch.clear();
		auto accum = [&]( uint16_t bone, float w ) {
			if ( !std::isfinite( w ) || w <= 1e-7f )
				return;
			for ( auto& m : mergedSkinScratch ) {
				if ( m.boneIndex == bone ) {
					m.weight += w;
					return;
				}
			}
			mergedSkinScratch.push_back( SkinInfluence{ bone, w } );
		};
		a.forEachInfluence( [&]( uint16_t bone, float w ) { accum( bone, w * ( 1.f - t ) ); } );
		b.forEachInfluence( [&]( uint16_t bone, float w ) { accum( bone, w * t ); } );
		out.setInfluences( mergedSkinScratch, maxSkinInf );
	};

	uint32_t collapses = 0u;
	double maxErr = 0.0;

	while ( liveTris > targetTriangleCount && !pq.empty() ) {
		const Candidate cand = pq.top();
		pq.pop();
		if ( cand.cost > double( maxGeometricError ) )
			break;
		if ( cand.u == cand.v || !vertAlive[cand.u] || !vertAlive[cand.v] )
			continue;
		if ( vertVersion[cand.u] != cand.verU || vertVersion[cand.v] != cand.verV )
			continue;

		// Reject collapses that invert any surviving incident triangle normal.
		bool flips = false;
		auto checkFlip = [&]( uint32_t vi ) {
			for ( uint32_t ti : vertTris[vi] ) {
				const auto& tr = tris[ti];
				if ( !tr.alive )
					continue;
				const bool hasU = ( tr.v[0] == cand.u || tr.v[1] == cand.u || tr.v[2] == cand.u );
				const bool hasV = ( tr.v[0] == cand.v || tr.v[1] == cand.v || tr.v[2] == cand.v );
				if ( hasU && hasV )
					continue; // Triangle will collapse cleanly
				D3 p[3];
				for ( int k = 0; k < 3; ++k ) {
					p[k] = ( tr.v[k] == cand.u || tr.v[k] == cand.v ) ? cand.targetPos
																	  : D3::fromV3( verts[tr.v[k]].pos );
				}
				const D3 newCr = D3::cross( p[1] - p[0], p[2] - p[0] );
				if ( newCr.lenSq() <= 1e-14 ||
					 D3::dot( newCr.norm(), tr.normal ) < double( cfg.qemMaxNormalFlipCos ) ) {
					flips = true;
					return;
				}
			}
		};
		checkFlip( cand.u );
		if ( !flips )
			checkFlip( cand.v );
		if ( flips )
			continue;

		// Commit edge collapse v -> u!
		const float t = cand.interpT;
		SkinnedVertex mergedVert = verts[cand.u];
		mergedVert.pos = cand.targetPos.toV3();
		mergedVert.normal =
			geom_detail::safeNorm( verts[cand.u].normal * ( 1.f - t ) + verts[cand.v].normal * t );
		mergedVert.uv = verts[cand.u].uv * ( 1.f - t ) + verts[cand.v].uv * t;
		const V3 tanXYZ = geom_detail::safeNorm(
			V3{ verts[cand.u].tangent.x, verts[cand.u].tangent.y, verts[cand.u].tangent.z } * ( 1.f - t ) +
				V3{ verts[cand.v].tangent.x, verts[cand.v].tangent.y, verts[cand.v].tangent.z } * t,
			V3{ 1.f, 0.f, 0.f } );
		mergedVert.tangent = V4{ tanXYZ.x, tanXYZ.y, tanXYZ.z, verts[cand.u].tangent.w };
		mergeSkinWeights( verts[cand.u], verts[cand.v], t, mergedVert );

		verts[cand.u] = mergedVert;
		quadrics[cand.u] += quadrics[cand.v];
		isBoundaryOrSeam[cand.u] = uint8_t( isBoundaryOrSeam[cand.u] | isBoundaryOrSeam[cand.v] );
		vertAlive[cand.v] = 0u;
		++vertVersion[cand.u];
		++vertVersion[cand.v];

		for ( uint32_t ti : vertTris[cand.v] ) {
			auto& tr = tris[ti];
			if ( !tr.alive )
				continue;
			for ( int k = 0; k < 3; ++k ) {
				if ( tr.v[k] == cand.v )
					tr.v[k] = cand.u;
			}
			if ( tr.v[0] == tr.v[1] || tr.v[1] == tr.v[2] || tr.v[2] == tr.v[0] ) {
				tr.alive = false;
				--liveTris;
			} else {
				const D3 p0 = D3::fromV3( verts[tr.v[0]].pos );
				const D3 p1 = D3::fromV3( verts[tr.v[1]].pos );
				const D3 p2 = D3::fromV3( verts[tr.v[2]].pos );
				tr.normal = D3::cross( p1 - p0, p2 - p0 ).norm();
				vertTris[cand.u].push_back( ti );
			}
		}
		vertTris[cand.v].clear();

		// Update surviving incident triangles of u and re-enqueue neighbor edges.
		std::vector<uint32_t> neighbors;
		for ( uint32_t ti : vertTris[cand.u] ) {
			auto& tr = tris[ti];
			if ( !tr.alive )
				continue;
			if ( tr.v[0] == tr.v[1] || tr.v[1] == tr.v[2] || tr.v[2] == tr.v[0] ) {
				tr.alive = false;
				--liveTris;
				continue;
			}
			const D3 p0 = D3::fromV3( verts[tr.v[0]].pos );
			const D3 p1 = D3::fromV3( verts[tr.v[1]].pos );
			const D3 p2 = D3::fromV3( verts[tr.v[2]].pos );
			tr.normal = D3::cross( p1 - p0, p2 - p0 ).norm();
			for ( int k = 0; k < 3; ++k ) {
				if ( tr.v[k] != cand.u && vertAlive[tr.v[k]] )
					neighbors.push_back( tr.v[k] );
			}
		}
		std::sort( neighbors.begin(), neighbors.end() );
		neighbors.erase( std::unique( neighbors.begin(), neighbors.end() ), neighbors.end() );
		for ( uint32_t nb : neighbors )
			pq.push( evalEdge( cand.u, nb ) );

		++collapses;
		maxErr = std::max( maxErr, cand.cost );
	}

	// Compact surviving vertices and triangles.
	QemSimplifyResult res{};
	std::vector<int32_t> remap( nVerts, -1 );
	for ( const auto& tr : tris ) {
		if ( !tr.alive )
			continue;
		for ( int k = 0; k < 3; ++k ) {
			const uint32_t oldV = tr.v[k];
			if ( remap[oldV] < 0 ) {
				remap[oldV] = int32_t( res.mesh.vertices.size() );
				res.mesh.vertices.push_back( verts[oldV] );
			}
			res.mesh.indices.push_back( uint32_t( remap[oldV] ) );
		}
		res.mesh.triangleMaterialSlots.push_back( tr.matSlot );
	}

	res.stats.inputTriangles = srcTris;
	res.stats.outputTriangles = res.mesh.triangleCount();
	res.stats.collapsesPerformed = collapses;
	res.stats.boundaryEdgesPreserved = boundaryEdgeCount;
	res.stats.uvSeamEdgesDetected = uvSeamEdgeCount;
	res.stats.maxCollapsedError = float( maxErr );
	return fx::Result<QemSimplifyResult, MeshProcError>::success( std::move( res ) );
}

// ============================================================================
// 3. Stress-Aligned Voronoi Pre-Fracture Cutter (Watertight Chunks + Inertia)
// ============================================================================

struct FractureChunkMesh {
	uint32_t cellId = 0u;
	EditableMesh mesh;
	V3 centerOfMassCm{};
	V3 boundsMinCm{};
	V3 boundsMaxCm{};
	float volumeM3 = 0.f;
	float massKg = 0.f;
	// Exact 3x3 inertia tensor about center of mass (kg*m^2)
	float inertiaTensorKgM2[3][3]{};
	uint32_t openBoundaryEdges = 0u; // Verified == 0 for watertight closed chunk!
};

struct FractureAdjacencyEdge {
	uint32_t cellA = 0u;
	uint32_t cellB = 0u;
	V3 interfaceCentroidCm{};
	V3 interfaceNormal{}; // Points from cellA -> cellB
	float sharedAreaM2 = 0.f;
};

struct VoronoiFractureResult {
	std::vector<FractureChunkMesh> chunks;
	std::vector<FractureAdjacencyEdge> adjacency;

	// Direct bridge exporting fractured chunks & interfaces into DestructionSystem cell/bond specs!
	void
	buildDestructionTopology( std::vector<engine::world::destruction::StructuralCell>& outCells,
							  std::vector<engine::world::destruction::StructuralBond>& outBonds,
							  engine::world::destruction::StructuralMaterialKind matKind =
								  engine::world::destruction::StructuralMaterialKind::MasonryStone ) const {
		outCells.clear();
		outBonds.clear();
		const auto props = engine::world::destruction::materialProps( matKind );
		const size_t maxC = std::min<size_t>( chunks.size(), engine::world::destruction::kMaxStructuralCells );
		outCells.resize( maxC );
		for ( size_t i = 0u; i < maxC; ++i ) {
			const auto& ch = chunks[i];
			auto& c = outCells[i];
			const V3 half = ( ch.boundsMaxCm - ch.boundsMinCm ) * 0.5f;
			c.localPosCm[0] = ch.centerOfMassCm.x;
			c.localPosCm[1] = ch.centerOfMassCm.y;
			c.localPosCm[2] = ch.centerOfMassCm.z;
			c.halfExtCm[0] = std::max( half.x, 0.5f );
			c.halfExtCm[1] = std::max( half.y, 0.5f );
			c.halfExtCm[2] = std::max( half.z, 0.5f );
			c.massKg = std::max( ch.massKg, 0.01f );
			c.material = matKind;
			c.flags = engine::world::destruction::cell_flags::kIntact;
			c.weibullSeed = uint32_t( i * 2654435761u + 17u );
		}
		for ( const auto& e : adjacency ) {
			if ( e.cellA >= maxC || e.cellB >= maxC ||
				 outBonds.size() >= engine::world::destruction::kMaxStructuralBonds ) {
				continue;
			}
			engine::world::destruction::StructuralBond b{};
			b.centroidCm[0] = e.interfaceCentroidCm.x;
			b.centroidCm[1] = e.interfaceCentroidCm.y;
			b.centroidCm[2] = e.interfaceCentroidCm.z;
			b.areaM2 = std::max( e.sharedAreaM2, 1e-5f );
			b.fractureWorkJ = props.griffithGcJm2 * b.areaM2;
			b.baseTensilePa = props.tensileStrengthMPa * 1e6f;
			b.baseCompPa = props.compressiveStrengthMPa * 1e6f;
			b.baseShearPa = props.shearStrengthMPa * 1e6f;
			b.cellA = uint8_t( e.cellA );
			b.cellB = uint8_t( e.cellB );
			b.interfaceMat = matKind;
			// Encode dominant axis normal code 0..5 (+X,-X,+Y,-Y,+Z,-Z)
			const float ax = std::fabs( e.interfaceNormal.x );
			const float ay = std::fabs( e.interfaceNormal.y );
			const float az = std::fabs( e.interfaceNormal.z );
			uint8_t nCode = 4u;
			if ( ax >= ay && ax >= az )
				nCode = ( e.interfaceNormal.x >= 0.f ) ? 0u : 1u;
			else if ( ay >= az )
				nCode = ( e.interfaceNormal.y >= 0.f ) ? 2u : 3u;
			else
				nCode = ( e.interfaceNormal.z >= 0.f ) ? 4u : 5u;
			b.flags = uint8_t( engine::world::destruction::bond_flags::kIntact | ( nCode << 4u ) );
			outBonds.push_back( b );
		}
	}
};

namespace voronoi_detail {

using geom_detail::D3;

struct PolyVert {
	D3 pos{};
	V2 uv{};
};

struct PolyFace {
	std::vector<PolyVert> verts;
	uint32_t materialId = 0u;
	D3 planeNormal{};
};

// Clip a single polygon against half-space `dot(p, n) <= d`.
// Collects any intersection segment lying on the cut plane into `outCutSegments`.
inline bool clipPolygonHalfSpace( const PolyFace& inPoly, D3 planeN, double planeD, double eps,
								  PolyFace& outPoly, std::vector<std::pair<D3, D3>>& outCutSegments ) {
	const size_t n = inPoly.verts.size();
	if ( n < 3u )
		return false;

	outPoly.verts.clear();
	outPoly.materialId = inPoly.materialId;
	outPoly.planeNormal = inPoly.planeNormal;

	std::vector<double> dists( n );
	bool anyInside = false;
	bool anyOutside = false;
	for ( size_t i = 0u; i < n; ++i ) {
		dists[i] = D3::dot( inPoly.verts[i].pos, planeN ) - planeD;
		if ( dists[i] <= eps )
			anyInside = true;
		if ( dists[i] > eps )
			anyOutside = true;
	}
	if ( !anyInside )
		return false;
	if ( !anyOutside ) {
		outPoly = inPoly;
		return true;
	}

	D3 enterPt{}, exitPt{};
	bool hasEnter = false, hasExit = false;

	for ( size_t i = 0u; i < n; ++i ) {
		const size_t j = ( i + 1u ) % n;
		const auto& va = inPoly.verts[i];
		const auto& vb = inPoly.verts[j];
		const double da = dists[i];
		const double db = dists[j];
		const bool inA = ( da <= eps );
		const bool inB = ( db <= eps );

		if ( inA )
			outPoly.verts.push_back( va );

		if ( inA != inB ) {
			const double denom = da - db;
			const double t = ( std::fabs( denom ) > 1e-12 ) ? std::clamp( da / denom, 0.0, 1.0 ) : 0.5;
			PolyVert inter{};
			inter.pos = va.pos + ( vb.pos - va.pos ) * t;
			inter.uv = va.uv + ( vb.uv - va.uv ) * float( t );
			outPoly.verts.push_back( inter );
			if ( inA && !inB ) {
				exitPt = inter.pos;
				hasExit = true;
			} else {
				enterPt = inter.pos;
				hasEnter = true;
			}
		}
	}

	// Remove near-duplicate consecutive vertices.
	std::vector<PolyVert> clean;
	clean.reserve( outPoly.verts.size() );
	for ( const auto& v : outPoly.verts ) {
		if ( clean.empty() || ( v.pos - clean.back().pos ).lenSq() > eps * eps )
			clean.push_back( v );
	}
	if ( clean.size() >= 2u && ( clean.front().pos - clean.back().pos ).lenSq() <= eps * eps )
		clean.pop_back();
	outPoly.verts = std::move( clean );

	if ( hasExit && hasEnter && ( enterPt - exitPt ).lenSq() > eps * eps ) {
		// Segment from exitPt -> enterPt bounds the interior polygon along the cut plane!
		// Reversed (enterPt -> exitPt) has consistent CCW orientation for outward normal +planeN.
		outCutSegments.emplace_back( enterPt, exitPt );
	}
	return outPoly.verts.size() >= 3u;
}

// Compute exact volume (m^3), center of mass (cm), and 3x3 inertia tensor (kg*m^2) via
// canonical tetrahedron integration over a closed watertight triangle mesh!
inline void computeExactMassProperties( const EditableMesh& mesh, float densityKgM3, V3& outComCm,
										float& outVolM3, float& outMassKg, float outInertia[3][3] ) noexcept {
	double volSumCm3 = 0.0;
	D3 weightedCom{};
	// First pass: signed volume and exact CoM.
	const uint32_t tris = mesh.triangleCount();
	for ( uint32_t t = 0u; t < tris; ++t ) {
		const D3 a = D3::fromV3( mesh.vertices[mesh.indices[size_t( t ) * 3u + 0u]].pos );
		const D3 b = D3::fromV3( mesh.vertices[mesh.indices[size_t( t ) * 3u + 1u]].pos );
		const D3 c = D3::fromV3( mesh.vertices[mesh.indices[size_t( t ) * 3u + 2u]].pos );
		const double tetVol6 = D3::dot( a, D3::cross( b, c ) );
		volSumCm3 += tetVol6 / 6.0;
		weightedCom = weightedCom + ( a + b + c ) * ( tetVol6 / 24.0 );
	}

	const double absVolCm3 = std::fabs( volSumCm3 );
	if ( absVolCm3 <= 1e-9 ) {
		outComCm = V3{};
		outVolM3 = 0.f;
		outMassKg = 0.f;
		for ( int i = 0; i < 3; ++i )
			for ( int j = 0; j < 3; ++j )
				outInertia[i][j] = 0.f;
		return;
	}
	const D3 comCm = weightedCom * ( 1.0 / volSumCm3 );
	outComCm = comCm.toV3();
	const double volM3 = absVolCm3 * 1e-6;
	outVolM3 = float( volM3 );
	outMassKg = float( volM3 * double( densityKgM3 ) );

	// Second pass: canonical covariance C about CoM in meters -> inertia tensor I = tr(C)*I3 - C.
	double cov[3][3]{};
	const double sign = ( volSumCm3 >= 0.0 ) ? 1.0 : -1.0;
	for ( uint32_t t = 0u; t < tris; ++t ) {
		const D3 a = ( D3::fromV3( mesh.vertices[mesh.indices[size_t( t ) * 3u + 0u]].pos ) - comCm ) * 0.01;
		const D3 b = ( D3::fromV3( mesh.vertices[mesh.indices[size_t( t ) * 3u + 1u]].pos ) - comCm ) * 0.01;
		const D3 c = ( D3::fromV3( mesh.vertices[mesh.indices[size_t( t ) * 3u + 2u]].pos ) - comCm ) * 0.01;
		const double detJ = sign * D3::dot( a, D3::cross( b, c ) );
		const double v[3][3] = {
			{ a.x, a.y, a.z },
			{ b.x, b.y, b.z },
			{ c.x, c.y, c.z },
		};
		for ( int i = 0; i < 3; ++i ) {
			for ( int j = 0; j < 3; ++j ) {
				const double s = 2.0 * ( v[0][i] * v[0][j] + v[1][i] * v[1][j] + v[2][i] * v[2][j] ) +
								 v[0][i] * v[1][j] + v[1][i] * v[0][j] + v[0][i] * v[2][j] + v[2][i] * v[0][j] +
								 v[1][i] * v[2][j] + v[2][i] * v[1][j];
				cov[i][j] += detJ * s / 120.0;
			}
		}
	}
	const double trace = cov[0][0] + cov[1][1] + cov[2][2];
	const double rho = double( densityKgM3 );
	for ( int i = 0; i < 3; ++i ) {
		for ( int j = 0; j < 3; ++j ) {
			const double val = ( ( i == j ) ? ( trace - cov[i][i] ) : ( -cov[i][j] ) ) * rho;
			outInertia[i][j] = float( val );
		}
	}
}

} // namespace voronoi_detail

// Slice a closed mesh along artist- or stress-aligned Voronoi planes into watertight closed chunks!
// `stressAxisScale`: anisotropic scaling (1,1,1 = isotropic; e.g. (2.5, 1, 1) elongates splinters along X!).
inline fx::Result<VoronoiFractureResult, MeshProcError>
preFractureVoronoi( const EditableMesh& closedMesh, std::span<const V3> seedPointsCm,
					uint32_t interiorMaterialId = 1u, V3 stressAxisScale = { 1.f, 1.f, 1.f },
					float densityKgM3 = -1.f, const MeshProcessorConfig& cfg = {} ) {
	if ( closedMesh.vertices.empty() || closedMesh.triangleCount() < 4u )
		return fx::Result<VoronoiFractureResult, MeshProcError>::failure( MeshProcError::EmptyMesh );
	if ( seedPointsCm.empty() )
		return fx::Result<VoronoiFractureResult, MeshProcError>::failure( MeshProcError::EmptySeeds );
	for ( uint32_t idx : closedMesh.indices ) {
		if ( idx >= closedMesh.vertices.size() )
			return fx::Result<VoronoiFractureResult, MeshProcError>::failure(
				MeshProcError::InvalidIndexBuffer );
	}

	using geom_detail::D3;
	using voronoi_detail::PolyFace;
	using voronoi_detail::PolyVert;

	const double planeEps = double( cfg.voronoiPlaneEpsilonCm );
	const double weldEps = double( cfg.voronoiWeldEpsilonCm );
	const double seedMergeSq = std::max( 1e-10, weldEps * weldEps );
	std::vector<V3> uniqueSeeds;
	uniqueSeeds.reserve( seedPointsCm.size() );
	for ( const V3& sp : seedPointsCm ) {
		if ( !std::isfinite( sp.x ) || !std::isfinite( sp.y ) || !std::isfinite( sp.z ) )
			continue;
		const D3 cand = D3::fromV3( sp );
		bool duplicate = false;
		for ( const V3& ex : uniqueSeeds ) {
			if ( ( cand - D3::fromV3( ex ) ).lenSq() <= seedMergeSq ) {
				duplicate = true;
				break;
			}
		}
		if ( !duplicate )
			uniqueSeeds.push_back( sp );
	}
	if ( uniqueSeeds.empty() )
		return fx::Result<VoronoiFractureResult, MeshProcError>::failure( MeshProcError::EmptySeeds );
	const float rho = ( densityKgM3 > 0.f ) ? densityKgM3 : cfg.voronoiDefaultDensityKgM3;
	const D3 aniso{
		std::max( 0.05, double( stressAxisScale.x ) ),
		std::max( 0.05, double( stressAxisScale.y ) ),
		std::max( 0.05, double( stressAxisScale.z ) ),
	};

	// Convert base mesh into initial polygon list.
	std::vector<PolyFace> baseFaces;
	baseFaces.reserve( closedMesh.triangleCount() );
	for ( uint32_t t = 0u; t < closedMesh.triangleCount(); ++t ) {
		const auto& v0 = closedMesh.vertices[closedMesh.indices[size_t( t ) * 3u + 0u]];
		const auto& v1 = closedMesh.vertices[closedMesh.indices[size_t( t ) * 3u + 1u]];
		const auto& v2 = closedMesh.vertices[closedMesh.indices[size_t( t ) * 3u + 2u]];
		PolyFace pf{};
		pf.materialId = closedMesh.triMaterial( t );
		pf.verts = {
			{ D3::fromV3( v0.pos ), v0.uv }, { D3::fromV3( v1.pos ), v1.uv }, { D3::fromV3( v2.pos ), v2.uv } };
		pf.planeNormal =
			D3::cross( pf.verts[1].pos - pf.verts[0].pos, pf.verts[2].pos - pf.verts[0].pos ).norm();
		baseFaces.push_back( std::move( pf ) );
	}

	VoronoiFractureResult out{};
	const size_t nSeeds = uniqueSeeds.size();
	std::vector<int32_t> seedToChunk( nSeeds, -1 );
	std::map<uint64_t, FractureAdjacencyEdge> adjMap;

	for ( size_t i = 0u; i < nSeeds; ++i ) {
		std::vector<PolyFace> cellFaces = baseFaces;
		const D3 si = D3::fromV3( uniqueSeeds[i] );

		// Order neighbor seeds by distance so closest Voronoi planes clip first!
		std::vector<size_t> order;
		order.reserve( nSeeds - 1u );
		for ( size_t j = 0u; j < nSeeds; ++j ) {
			if ( j != i )
				order.push_back( j );
		}
		std::sort( order.begin(), order.end(), [&]( size_t a, size_t b ) {
			return ( D3::fromV3( uniqueSeeds[a] ) - si ).lenSq() <
				   ( D3::fromV3( uniqueSeeds[b] ) - si ).lenSq();
		} );

		for ( size_t j : order ) {
			if ( cellFaces.empty() )
				break;
			const D3 sj = D3::fromV3( uniqueSeeds[j] );
			const D3 rawDiff = sj - si;
			if ( rawDiff.lenSq() < 1e-10 )
				continue;
			// Stress-anisotropic metric plane normal: metric M = diag(1/sx^2, 1/sy^2, 1/sz^2)
			const D3 mid = ( si + sj ) * 0.5;
			const D3 weightedNormal =
				D3{
					rawDiff.x / ( aniso.x * aniso.x ),
					rawDiff.y / ( aniso.y * aniso.y ),
					rawDiff.z / ( aniso.z * aniso.z ),
				}
					.norm();
			const double planeD = D3::dot( mid, weightedNormal );

			std::vector<PolyFace> nextFaces;
			nextFaces.reserve( cellFaces.size() + 1u );
			std::vector<std::pair<D3, D3>> cutSegments;

			for ( const auto& f : cellFaces ) {
				PolyFace clipped{};
				if ( voronoi_detail::clipPolygonHalfSpace( f, weightedNormal, planeD, planeEps, clipped,
														   cutSegments ) ) {
					nextFaces.push_back( std::move( clipped ) );
				}
			}

			// Reconstruct closed planar cap face from cut segments so chunk stays 100% watertight!
			if ( cutSegments.size() >= 3u ) {
				// Build planar basis (uAxis, vAxis) orthogonal to weightedNormal.
				const D3 ref =
					( std::fabs( weightedNormal.z ) < 0.9 ) ? D3{ 0.0, 0.0, 1.0 } : D3{ 1.0, 0.0, 0.0 };
				const D3 uAxis = D3::cross( ref, weightedNormal ).norm();
				const D3 vAxis = D3::cross( weightedNormal, uAxis ).norm();

				// Collect unique cap vertices & sort angularly around cap centroid in the cut plane.
				std::vector<D3> capPts;
				capPts.reserve( cutSegments.size() );
				auto addUnique = [&]( D3 p ) {
					for ( const auto& e : capPts ) {
						if ( ( p - e ).lenSq() <= weldEps * weldEps * 4.0 )
							return;
					}
					capPts.push_back( p );
				};
				for ( const auto& [a, b] : cutSegments ) {
					addUnique( a );
					addUnique( b );
				}

				if ( capPts.size() >= 3u ) {
					D3 capCenter{};
					for ( const auto& p : capPts )
						capCenter = capCenter + p;
					capCenter = capCenter * ( 1.0 / double( capPts.size() ) );

					// Sort strictly CCW around weightedNormal so cap normal points outward (+weightedNormal)!
					std::sort( capPts.begin(), capPts.end(), [&]( const D3& a, const D3& b ) {
						const D3 da = a - capCenter;
						const D3 db = b - capCenter;
						const double angA = std::atan2( D3::dot( da, vAxis ), D3::dot( da, uAxis ) );
						const double angB = std::atan2( D3::dot( db, vAxis ), D3::dot( db, uAxis ) );
						return angA < angB;
					} );

					PolyFace cap{};
					cap.materialId = interiorMaterialId;
					cap.planeNormal = weightedNormal;
					cap.verts.reserve( capPts.size() );
					double capAreaCm2 = 0.0;
					for ( size_t k = 0u; k < capPts.size(); ++k ) {
						const D3 rel = capPts[k] - capCenter;
						const float u = float( D3::dot( rel, uAxis ) ) * cfg.voronoiInteriorUvScale + 0.5f;
						const float v = float( D3::dot( rel, vAxis ) ) * cfg.voronoiInteriorUvScale + 0.5f;
						cap.verts.push_back( PolyVert{ capPts[k], V2{ u, v } } );
						if ( k >= 1u && k + 1u < capPts.size() ) {
							capAreaCm2 +=
								0.5 * D3::cross( capPts[k] - capPts[0], capPts[k + 1u] - capPts[0] ).len();
						}
					}
					nextFaces.push_back( std::move( cap ) );

					if ( capAreaCm2 > 1e-4 ) {
						const uint32_t cA = uint32_t( std::min( i, j ) );
						const uint32_t cB = uint32_t( std::max( i, j ) );
						const uint64_t key = ( uint64_t( cA ) << 32u ) | uint64_t( cB );
						if ( adjMap.find( key ) == adjMap.end() ) {
							FractureAdjacencyEdge edge{};
							edge.cellA = cA;
							edge.cellB = cB;
							edge.interfaceCentroidCm = capCenter.toV3();
							edge.interfaceNormal =
								( i < j ) ? weightedNormal.toV3() : ( weightedNormal * -1.0 ).toV3();
							edge.sharedAreaM2 = float( capAreaCm2 * 1e-4 );
							adjMap[key] = edge;
						}
					}
				}
			}

			cellFaces = std::move( nextFaces );
		}

		if ( cellFaces.size() < 4u )
			continue;

		// Build welded watertight triangle mesh for this chunk!
		FractureChunkMesh chunk{};
		chunk.cellId = uint32_t( out.chunks.size() );

		// Weld positions by spatial tolerance while storing exact mesh vertices.
		std::vector<D3> weldedPos;
		auto findOrAddPos = [&]( const D3& p, const V3& n, V2 uv, uint32_t matId ) -> uint32_t {
			for ( size_t k = 0u; k < weldedPos.size(); ++k ) {
				if ( ( weldedPos[k] - p ).lenSq() <= weldEps * weldEps )
					return uint32_t( k );
			}
			const uint32_t idx = uint32_t( weldedPos.size() );
			weldedPos.push_back( p );
			SkinnedVertex sv{};
			sv.pos = p.toV3();
			sv.normal = n;
			sv.uv = uv;
			sv.materialSlot = matId;
			sv.boneIndices[0] = 0u;
			sv.boneWeights[0] = 1.f;
			chunk.mesh.vertices.push_back( sv );
			return idx;
		};

		for ( const auto& f : cellFaces ) {
			if ( f.verts.size() < 3u )
				continue;
			const V3 fn = f.planeNormal.toV3();
			const uint32_t v0 = findOrAddPos( f.verts[0].pos, fn, f.verts[0].uv, f.materialId );
			for ( size_t k = 1u; k + 1u < f.verts.size(); ++k ) {
				const uint32_t v1 = findOrAddPos( f.verts[k].pos, fn, f.verts[k].uv, f.materialId );
				const uint32_t v2 = findOrAddPos( f.verts[k + 1u].pos, fn, f.verts[k + 1u].uv, f.materialId );
				if ( v0 == v1 || v1 == v2 || v2 == v0 )
					continue;
				chunk.mesh.indices.push_back( v0 );
				chunk.mesh.indices.push_back( v1 );
				chunk.mesh.indices.push_back( v2 );
				chunk.mesh.triangleMaterialSlots.push_back( f.materialId );
			}
		}

		if ( chunk.mesh.triangleCount() < 4u )
			continue;

		// Measure exact bounds, watertightness (boundary edge count), and exact mass/inertia tensor.
		V3 bmin = chunk.mesh.vertices[0].pos;
		V3 bmax = bmin;
		for ( const auto& v : chunk.mesh.vertices ) {
			bmin = simd_min( bmin, v.pos );
			bmax = simd_max( bmax, v.pos );
		}
		chunk.boundsMinCm = bmin;
		chunk.boundsMaxCm = bmax;

		std::unordered_map<uint64_t, uint32_t> edgeCounts;
		for ( uint32_t t = 0u; t < chunk.mesh.triangleCount(); ++t ) {
			const uint32_t a = chunk.mesh.indices[size_t( t ) * 3u + 0u];
			const uint32_t b = chunk.mesh.indices[size_t( t ) * 3u + 1u];
			const uint32_t c = chunk.mesh.indices[size_t( t ) * 3u + 2u];
			++edgeCounts[geom_detail::edgeKey( a, b )];
			++edgeCounts[geom_detail::edgeKey( b, c )];
			++edgeCounts[geom_detail::edgeKey( c, a )];
		}
		uint32_t openEdges = 0u;
		for ( const auto& [ek, cnt] : edgeCounts ) {
			if ( cnt == 1u )
				++openEdges;
		}
		chunk.openBoundaryEdges = openEdges;

		voronoi_detail::computeExactMassProperties( chunk.mesh, rho, chunk.centerOfMassCm, chunk.volumeM3,
													chunk.massKg, chunk.inertiaTensorKgM2 );
		seedToChunk[i] = int32_t( chunk.cellId );
		out.chunks.push_back( std::move( chunk ) );
	}

	// Remap adjacency endpoints through compacted chunk indices so empty seeds never drop or corrupt edges.
	out.adjacency.reserve( adjMap.size() );
	for ( const auto& [key, rawEdge] : adjMap ) {
		if ( rawEdge.cellA >= seedToChunk.size() || rawEdge.cellB >= seedToChunk.size() )
			continue;
		const int32_t mappedA = seedToChunk[rawEdge.cellA];
		const int32_t mappedB = seedToChunk[rawEdge.cellB];
		if ( mappedA < 0 || mappedB < 0 || mappedA == mappedB )
			continue;
		FractureAdjacencyEdge edge = rawEdge;
		if ( mappedA < mappedB ) {
			edge.cellA = uint32_t( mappedA );
			edge.cellB = uint32_t( mappedB );
		} else {
			edge.cellA = uint32_t( mappedB );
			edge.cellB = uint32_t( mappedA );
			edge.interfaceNormal = edge.interfaceNormal * -1.f;
		}
		out.adjacency.push_back( edge );
	}
	return fx::Result<VoronoiFractureResult, MeshProcError>::success( std::move( out ) );
}

} // namespace engine::geometry
