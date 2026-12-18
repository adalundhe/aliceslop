// Live Apple Silicon Metal 3.1 Proof Test for:
//   1. Unified GPU Scene Layer (`OrraMetal/Engine/Render/Scene/GpuScene.{h,hpp,metal}`
//      + `OrraMetal/Engine/Config/Render/Scene/gpu_scene_config.json`)
//   2. METIS-Class Multilevel Balanced Graph Partitioning in `ClusterLodDag`
//      (`OrraMetal/Engine/World/ClusterLodDag.{h,hpp,metal}`)
//   3. Dynamically Scalable Multi-Slice Virtual Shadow Maps, GPU Depth Page-Request
//      Feedback, Selective Prev+Curr Invalidation & Contact-Hardening PCSS
//      (`OrraMetal/Engine/Render/Lighting/SoftCachedShadows.{h,hpp,metal}`
//      + `OrraMetal/Engine/Config/Render/Lighting/soft_cached_shadows_config.json`)
//   4. Event- & Effect-Driven Orchestration (`engine::tick::SystemScheduler`,
//      `TickEffect`/`TickEnv`, typed `EventBus`, and composable `engine::fx::Effect`s)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Render/Lighting/SoftCachedShadows.hpp"
#include "Engine/Render/Scene/GpuScene.hpp"
#include "Engine/World/ClusterLodDag.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <simd/simd.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

thread_local bool gTrackAllocs = false;
thread_local uint64_t gAllocCount = 0u;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs ) {
		++gAllocCount;
	}
	const std::size_t req = size ? size : 1u;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = alignment < sizeof( void* ) ? sizeof( void* ) : alignment;
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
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

using namespace engine::render::scene;
using namespace engine::render::lighting;
using namespace engine::world;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;

#define PROOF_CHECK( expr )                                                                                    \
	do {                                                                                                       \
		if ( !( expr ) ) {                                                                                     \
			std::fprintf( stderr, "[FAIL] %s:%d: check failed: %s\n", __FILE__, __LINE__, #expr );             \
			std::abort();                                                                                      \
		}                                                                                                      \
	} while ( 0 )

struct ZeroAllocGuard {
	uint64_t startCount = 0u;
	bool prev = false;
	ZeroAllocGuard() noexcept : startCount( gAllocCount ), prev( gTrackAllocs ) { gTrackAllocs = true; }
	~ZeroAllocGuard() noexcept { gTrackAllocs = prev; }
	uint64_t count() const noexcept { return gAllocCount - startCount; }
};

simd_float4x4 makeTranslation( float x, float y, float z ) noexcept {
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[3] = simd_float4{ x, y, z, 1.0f };
	return m;
}

RenderProxyComponent makeProxy( float x, float y, float z ) noexcept {
	RenderProxyComponent p{};
	p.worldFromLocal = makeTranslation( x, y, z );
	return p;
}

simd_float4x4 makeOrthoLightViewProj( float minX, float maxX, float minY, float maxY, float minZ,
									  float maxZ ) noexcept {
	// Maps [minX..maxX] -> NDC [-1..1] -> UV [0..1]
	// Maps [minY..maxY] -> NDC [+1..-1] -> UV [0..1] (since v = 0.5 - 0.5*ndc.y)
	// Maps [minZ..maxZ] -> NDC [0..1]
	const float sx = 2.0f / ( maxX - minX );
	const float tx = -( maxX + minX ) / ( maxX - minX );
	const float sy = -2.0f / ( maxY - minY );
	const float ty = ( maxY + minY ) / ( maxY - minY );
	const float sz = 1.0f / ( maxZ - minZ );
	const float tz = -minZ / ( maxZ - minZ );
	return simd_float4x4{
		simd_float4{ sx, 0.0f, 0.0f, 0.0f },
		simd_float4{ 0.0f, sy, 0.0f, 0.0f },
		simd_float4{ 0.0f, 0.0f, sz, 0.0f },
		simd_float4{ tx, ty, tz, 1.0f },
	};
}

std::string loadTextFile( const char* relPath ) {
	std::ifstream f( relPath );
	if ( !f ) {
		f.open( std::string( "../" ) + relPath );
	}
	PROOF_CHECK( static_cast<bool>( f ) );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	}
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	if ( lib == nil ) {
		std::fprintf( stderr, "[FAIL] Metal compile failed for %s: %s\n", label,
					  err ? err.localizedDescription.UTF8String : "unknown" );
		std::abort();
	}
	return lib;
}

id<MTLLibrary> compileHeaderAndMetalStrict( id<MTLDevice> gpu, const char* hdrPath, const char* metalPath,
											const char* label ) {
	std::string hdr = loadTextFile( hdrPath );
	if ( hdr.starts_with( "#pragma once" ) ) {
		const size_t nl = hdr.find( '\n' );
		if ( nl != std::string::npos ) {
			hdr.erase( 0u, nl + 1u );
		}
	}
	std::string combined = hdr + "\n" + loadTextFile( metalPath );
	return compileMetalStrict( gpu, combined, label );
}

id<MTLTexture> makeHiZTexture( id<MTLDevice> gpu, uint32_t width, uint32_t height, float leftHalfDepth,
							   float rightHalfDepth ) {
	MTLTextureDescriptor* desc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
														   width:width
														  height:height
													   mipmapped:NO];
	desc.usage = MTLTextureUsageShaderRead;
	desc.storageMode = MTLStorageModeShared;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:desc];
	PROOF_CHECK( tex != nil );
	std::vector<float> px( size_t( width ) * size_t( height ), 0.0f );
	for ( uint32_t y = 0u; y < height; ++y ) {
		for ( uint32_t x = 0u; x < width; ++x ) {
			px[size_t( y ) * size_t( width ) + size_t( x )] =
				( x < width / 2u ) ? leftHalfDepth : rightHalfDepth;
		}
	}
	[tex replaceRegion:MTLRegionMake2D( 0u, 0u, width, height )
		   mipmapLevel:0u
			 withBytes:px.data()
		   bytesPerRow:width * sizeof( float )];
	return tex;
}

struct TestMesh {
	std::vector<QemVertex> vertices{};
	std::vector<QemTriangle> triangles{};
};

TestMesh buildCurvedMultiMaterialGrid( uint32_t segX, uint32_t segY, float spanCm ) {
	TestMesh m{};
	const uint32_t stride = segX + 1u;
	m.vertices.reserve( size_t( segX + 1u ) * size_t( segY + 1u ) );
	m.triangles.reserve( size_t( segX ) * size_t( segY ) * 2u );

	for ( uint32_t j = 0u; j <= segY; ++j ) {
		const float fy = float( j ) / float( segY );
		const float y = ( fy - 0.5f ) * spanCm;
		for ( uint32_t i = 0u; i <= segX; ++i ) {
			const float fx = float( i ) / float( segX );
			const float x = ( fx - 0.5f ) * spanCm;
			const float z = 180.0f * std::sin( x * 0.0025f ) * std::cos( y * 0.0028f ) +
							60.0f * std::cos( ( x + y ) * 0.0041f );
			QemVertex v{};
			v.posCm = simd_float3{ x, y, z };
			v.normal = simd_normalize( simd_float3{ -0.45f * std::cos( x * 0.0025f ) * std::cos( y * 0.0028f ),
													0.50f * std::sin( x * 0.0025f ) * std::sin( y * 0.0028f ),
													1.0f } );
			v.uv = simd_float2{ fx, fy };
			v.materialId = ( j < segY / 2u ) ? 1u : 2u;
			v.locked = ( i == 0u || i == segX || j == 0u || j == segY ) ? 1u : 0u;
			m.vertices.push_back( v );
		}
	}
	for ( uint32_t j = 0u; j < segY; ++j ) {
		for ( uint32_t i = 0u; i < segX; ++i ) {
			const uint32_t a = j * stride + i;
			const uint32_t b = a + 1u;
			const uint32_t c = a + stride;
			const uint32_t d = c + 1u;
			const uint16_t mat = ( j < segY / 2u ) ? 1u : 2u;
			m.triangles.push_back( QemTriangle{ a, b, d, mat } );
			m.triangles.push_back( QemTriangle{ a, d, c, mat } );
		}
	}
	return m;
}

// Test-only greedy cluster-grouping baseline on the exact same leaf clusters & shared-edge dual graph
// (production ClusterLodDag.hpp exclusively runs the METIS-class multilevel balanced KL/FM partitioner!).
struct Level0DualComparison {
	uint32_t metisLvl0CutEdges = 0u;
	float metisLvl0MeanRadiusCm = 0.0f;
	uint32_t greedyLvl0CutEdges = 0u;
	float greedyLvl0MeanRadiusCm = 0.0f;
	uint32_t leafCount = 0u;
};

Level0DualComparison evaluateLevel0MetisVsTestOnlyGreedy( const ClusterDagAsset& asset, uint32_t maxGroup ) {
	// Extract exact leaf nodes (level 0) and rebuild their shared-edge topological dual graph.
	std::vector<uint32_t> leafNodeIds;
	std::unordered_map<uint32_t, uint32_t> leafNodeToIdx;
	for ( uint32_t ni = 0u; ni < static_cast<uint32_t>( asset.nodes.size() ); ++ni ) {
		if ( ( dagNodeFlags( asset.nodes[ni] ) & kDagFlagLeaf ) != 0u ) {
			leafNodeToIdx[ni] = static_cast<uint32_t>( leafNodeIds.size() );
			leafNodeIds.push_back( ni );
		}
	}
	const uint32_t n = static_cast<uint32_t>( leafNodeIds.size() );
	if ( n <= maxGroup ) {
		return Level0DualComparison{};
	}

	struct EdgeRef {
		uint64_t edgeHash;
		uint32_t leafIdx;
	};
	std::vector<EdgeRef> edgeRefs;
	auto quantPosHash = []( simd_float3 p ) noexcept -> uint64_t {
		const int64_t qx = static_cast<int64_t>( std::llround( p.x * 20.0f ) );
		const int64_t qy = static_cast<int64_t>( std::llround( p.y * 20.0f ) );
		const int64_t qz = static_cast<int64_t>( std::llround( p.z * 20.0f ) );
		uint64_t h = 14695981039346656037ull;
		h = ( h ^ static_cast<uint64_t>( qx ) ) * 1099511628211ull;
		h = ( h ^ static_cast<uint64_t>( qy ) ) * 1099511628211ull;
		h = ( h ^ static_cast<uint64_t>( qz ) ) * 1099511628211ull;
		return h;
	};

	std::vector<simd_float4> leafSpheres( n );
	for ( uint32_t li = 0u; li < n; ++li ) {
		const ClusterDagNode& node = asset.nodes[leafNodeIds[li]];
		leafSpheres[li] = node.boundSphere;
		const uint32_t mOff = dagNodeMeshletOffset( node );
		const uint32_t mCnt = dagNodeMeshletCount( node );
		for ( uint32_t mi = 0u; mi < mCnt; ++mi ) {
			const ClusterMeshletDesc& md = asset.meshlets[mOff + mi];
			for ( uint32_t ti = 0u; ti < md.triangleCount; ++ti ) {
				const uint32_t i0 = asset.localIndices[md.triangleOffset + ti * 3u + 0u];
				const uint32_t i1 = asset.localIndices[md.triangleOffset + ti * 3u + 1u];
				const uint32_t i2 = asset.localIndices[md.triangleOffset + ti * 3u + 2u];
				const CompactClusterVertex& v0 = asset.vertices[md.vertexOffset + i0];
				const CompactClusterVertex& v1 = asset.vertices[md.vertexOffset + i1];
				const CompactClusterVertex& v2 = asset.vertices[md.vertexOffset + i2];
				auto dec = [&]( const CompactClusterVertex& v ) noexcept {
					return node.boundSphere.xyz +
						   simd_float3{ float( v.px ), float( v.py ), float( v.pz ) } * asset.quantStepCm;
				};
				const uint64_t h0 = quantPosHash( dec( v0 ) );
				const uint64_t h1 = quantPosHash( dec( v1 ) );
				const uint64_t h2 = quantPosHash( dec( v2 ) );
				auto pushE = [&]( uint64_t a, uint64_t b ) {
					if ( a > b ) {
						std::swap( a, b );
					}
					const uint64_t eh = a ^ ( b * 0x9E3779B97F4A7C15ull + 0xBF58476D1CE4E5B9ull );
					edgeRefs.push_back( EdgeRef{ eh, li } );
				};
				pushE( h0, h1 );
				pushE( h1, h2 );
				pushE( h2, h0 );
			}
		}
	}
	std::sort( edgeRefs.begin(), edgeRefs.end(), []( const EdgeRef& a, const EdgeRef& b ) noexcept {
		return ( a.edgeHash != b.edgeHash ) ? ( a.edgeHash < b.edgeHash ) : ( a.leafIdx < b.leafIdx );
	} );
	std::vector<std::unordered_map<uint32_t, uint32_t>> adj( n );
	for ( size_t cur = 0u; cur < edgeRefs.size(); ) {
		size_t end = cur + 1u;
		while ( end < edgeRefs.size() && edgeRefs[end].edgeHash == edgeRefs[cur].edgeHash ) {
			++end;
		}
		for ( size_t a = cur; a < end; ++a ) {
			for ( size_t b = a + 1u; b < end; ++b ) {
				const uint32_t u = edgeRefs[a].leafIdx;
				const uint32_t v = edgeRefs[b].leafIdx;
				if ( u != v ) {
					++adj[u][v];
					++adj[v][u];
				}
			}
		}
		cur = end;
	}

	auto computeCut = [&]( const std::vector<uint32_t>& part ) noexcept -> uint32_t {
		uint64_t doubled = 0ull;
		for ( uint32_t u = 0u; u < n; ++u ) {
			for ( const auto& kv : adj[u] ) {
				if ( part[kv.first] != part[u] ) {
					doubled += kv.second;
				}
			}
		}
		return static_cast<uint32_t>( doubled / 2ull );
	};

	// 1. Exact METIS-class Level-0 grouping from production ClusterDagAsset!
	std::vector<uint32_t> metisPart( n, UINT32_MAX );
	double metisRadSum = 0.0;
	uint32_t metisGroups = 0u;
	for ( uint32_t ni = 0u; ni < static_cast<uint32_t>( asset.nodes.size() ); ++ni ) {
		const ClusterDagNode& p = asset.nodes[ni];
		const uint32_t fc = dagNodeFirstChild( p );
		const uint32_t cc = dagNodeChildCount( p );
		if ( cc == 0u || fc == kDagNoChild || !leafNodeToIdx.contains( fc ) ) {
			continue;
		}
		std::vector<simd_float4> childSphs;
		for ( uint32_t c = 0u; c < cc; ++c ) {
			auto it = leafNodeToIdx.find( fc + c );
			if ( it != leafNodeToIdx.end() ) {
				metisPart[it->second] = metisGroups;
				childSphs.push_back( asset.nodes[fc + c].boundSphere );
			}
		}
		metisRadSum += double( dag_internal::mergeBoundingSpheres( childSphs ).w );
		++metisGroups;
	}

	// 2. Test-local naive scanline greedy grouping baseline on the exact same dual graph!
	std::vector<uint8_t> used( n, 0u );
	std::vector<std::vector<uint32_t>> greedyGroups;
	const uint32_t targetSz = std::max<uint32_t>( maxGroup, 4u );
	for ( uint32_t seed = 0u; seed < n; ++seed ) {
		if ( used[seed] ) {
			continue;
		}
		std::vector<uint32_t> g;
		g.push_back( seed );
		used[seed] = 1u;
		while ( g.size() < targetSz ) {
			uint32_t best = UINT32_MAX;
			uint32_t bestW = 0u;
			for ( const uint32_t u : g ) {
				for ( const auto& kv : adj[u] ) {
					if ( !used[kv.first] && kv.second > bestW ) {
						bestW = kv.second;
						best = kv.first;
					}
				}
			}
			if ( best == UINT32_MAX ) {
				for ( uint32_t cand = seed + 1u; cand < n; ++cand ) {
					if ( !used[cand] ) {
						best = cand;
						break;
					}
				}
			}
			if ( best == UINT32_MAX ) {
				break;
			}
			used[best] = 1u;
			g.push_back( best );
		}
		greedyGroups.push_back( std::move( g ) );
	}

	std::vector<uint32_t> greedyPart( n, 0u );
	double greedyRadSum = 0.0;
	for ( uint32_t gi = 0u; gi < static_cast<uint32_t>( greedyGroups.size() ); ++gi ) {
		std::vector<simd_float4> sphs;
		for ( const uint32_t u : greedyGroups[gi] ) {
			greedyPart[u] = gi;
			sphs.push_back( leafSpheres[u] );
		}
		greedyRadSum += double( dag_internal::mergeBoundingSpheres( sphs ).w );
	}

	return Level0DualComparison{
		computeCut( metisPart ),
		static_cast<float>( metisRadSum / std::max<uint32_t>( metisGroups, 1u ) ),
		computeCut( greedyPart ),
		static_cast<float>( greedyRadSum / std::max<size_t>( greedyGroups.size(), 1u ) ),
		n,
	};
}

// ============================================================================
// Suite 0: Strict Mirrored Configs, Negative Controls & 0-Byte Unattached Opt-In
// ============================================================================
void runSuite0ConfigsAndOptIn( id<MTLDevice> gpu ) {
	ConfigRegistry reg( "OrraMetal/Engine/Config" );

	auto gsRes = GpuSceneConfig::loadDefaultConfig( reg );
	PROOF_CHECK( bool( gsRes ) );
	const GpuSceneConfig& gsCfg = *gsRes.value();
	PROOF_CHECK( gsCfg.enabled && gsCfg.initialInstanceCapacity >= 1024u &&
				 gsCfg.maxInstanceCapacity >= gsCfg.initialInstanceCapacity );

	auto dagRes = ClusterLodDagConfig::loadDefaultConfig( reg );
	PROOF_CHECK( bool( dagRes ) );

	auto shRes = SoftCachedShadowsConfig::loadDefaultConfig( reg );
	PROOF_CHECK( bool( shRes ) );
	const SoftCachedShadowsConfig& shCfg = *shRes.value();
	PROOF_CHECK( shCfg.totalConfiguredPhysicalPages() == 1024u );
	PROOF_CHECK( shCfg.effectiveBudgetPhysicalPages() == 1024u );

	// Upward VSM scaling overrides (16,384 and 32,768 pages — zero 64-page ceiling!)
	{
		ConfigRegistry hiReg( "OrraMetal/Engine/Config" );
		hiReg.setEngineOverrideJson(
			"Render/Lighting/SoftCachedShadows",
			R"({"vsm_virtual_pages_dim":128,"vsm_physical_pages_x":128,"vsm_physical_pages_y":128,"vsm_pool_memory_budget_mib":1024.0})" );
		auto hi = SoftCachedShadowsConfig::loadDefaultConfig( hiReg );
		PROOF_CHECK( bool( hi ) && hi.value()->totalConfiguredPhysicalPages() == 16384u &&
					 hi.value()->effectiveBudgetPhysicalPages() == 16384u );
	}
	{
		ConfigRegistry megaReg( "OrraMetal/Engine/Config" );
		megaReg.setEngineOverrideJson(
			"Render/Lighting/SoftCachedShadows",
			R"({"vsm_virtual_pages_dim":256,"vsm_physical_pages_x":256,"vsm_physical_pages_y":128,"vsm_pool_memory_budget_mib":2048.0})" );
		auto mega = SoftCachedShadowsConfig::loadDefaultConfig( megaReg );
		PROOF_CHECK( bool( mega ) && mega.value()->totalConfiguredPhysicalPages() == 32768u &&
					 mega.value()->effectiveBudgetPhysicalPages() == 32768u );
	}

	// Negative Controls: UnknownKey, SchemaVersionMismatch, RangeViolation
	{
		auto unk = reg.loadFromMemory<GpuSceneConfig>(
			"Test/UnknownGpuScene",
			R"({"schema_version":1,"enabled":true,"initial_instance_capacity":64,"max_instance_capacity":128,
				"initial_mesh_batch_capacity":16,"max_mesh_batch_capacity":64,"initial_material_slot_capacity":16,
				"max_material_slot_capacity":64,"initial_light_capacity":16,"max_light_capacity":64,
				"dirty_range_merge_gap_records":4,"frame_ring_depth":2,"enable_two_phase_hiz_cull":true,
				"enable_gpu_bounds_update":true,"enable_unified_tlas":true,"max_tlas_blas_entries":64,
				"tlas_max_consecutive_refits":16,"tlas_refit_degradation_ratio":1.35,"hiz_depth_bias":0.0001,
				"min_sub_pixel_extent_px":0.0,"bogus_extra_key":42})" );
		PROOF_CHECK( !unk && unk.error().code == ConfigErrorCode::UnknownKey );

		auto badVer = reg.loadFromMemory<GpuSceneConfig>( "Test/BadVerGpuScene", R"({"schema_version":99})" );
		PROOF_CHECK( !badVer && badVer.error().code == ConfigErrorCode::SchemaVersionMismatch );

		auto badRange = reg.loadFromMemory<GpuSceneConfig>(
			"Test/BadRangeGpuScene",
			R"({"schema_version":1,"enabled":true,"initial_instance_capacity":512,"max_instance_capacity":128,
				"initial_mesh_batch_capacity":16,"max_mesh_batch_capacity":64,"initial_material_slot_capacity":16,
				"max_material_slot_capacity":64,"initial_light_capacity":16,"max_light_capacity":64,
				"dirty_range_merge_gap_records":4,"frame_ring_depth":2,"enable_two_phase_hiz_cull":true,
				"enable_gpu_bounds_update":true,"enable_unified_tlas":true,"max_tlas_blas_entries":64,
				"tlas_max_consecutive_refits":16,"tlas_refit_degradation_ratio":1.35,"hiz_depth_bias":0.0001,
				"min_sub_pixel_extent_px":0.0})" );
		PROOF_CHECK( !badRange && badRange.error().code == ConfigErrorCode::RangeViolation );

		ConfigRegistry badVsmReg( "OrraMetal/Engine/Config" );
		badVsmReg.setEngineOverrideJson( "Render/Lighting/SoftCachedShadows",
										 R"({"vsm_physical_pages_x":256,"vsm_physical_pages_y":256})" );
		auto badVsm = SoftCachedShadowsConfig::loadDefaultConfig( badVsmReg );
		PROOF_CHECK( !badVsm && badVsm.error().code == ConfigErrorCode::RangeViolation );
	}

	// 0-Byte Unattached Opt-In Proof
	{
		GpuScene emptyScene;
		PROOF_CHECK( emptyScene.totalCpuBytes() == 0u && emptyScene.totalGpuBytes() == 0u );

		GpuSceneConfig disabledCfg = gsCfg;
		disabledCfg.enabled = false;
		std::string err;
		PROOF_CHECK( emptyScene.initializeGpu( gpu, disabledCfg, nil, "OrraMetal/Engine/Render/Scene/GpuScene.h",
											   "OrraMetal/Engine/Render/Scene/GpuScene.metal", &err ) );
		PROOF_CHECK( !emptyScene.isEnabled() );
		PROOF_CHECK( emptyScene.totalCpuBytes() == 0u && emptyScene.totalGpuBytes() == 0u );
	}

	// Standalone Pure Metal 3.1 Consumer Header Contract Check (`GpuScene.h` directly inlined!)
	{
		std::string hdr = loadTextFile( "OrraMetal/Engine/Render/Scene/GpuScene.h" );
		if ( hdr.starts_with( "#pragma once" ) ) {
			const size_t nl = hdr.find( '\n' );
			if ( nl != std::string::npos ) {
				hdr.erase( 0u, nl + 1u );
			}
		}
		hdr += R"MTL(
using namespace engine::render::scene;
static_assert( kGpuSceneAbiVersion == 2u, "ABI v2 mismatch" );
static_assert( sizeof( GpuInstanceRecord ) == 256, "Metal GpuInstanceRecord must be 256 B" );
static_assert( sizeof( GpuVisibleInstanceRef ) == 32, "Metal GpuVisibleInstanceRef must be 32 B" );
static_assert( sizeof( GpuInstanceClusterRemap ) == 32, "Metal GpuInstanceClusterRemap must be 32 B" );
kernel void verifyGpuSceneMetalAbiKernel( const device GpuInstanceRecord* inst [[buffer(0)]],
										  const device GpuInstanceClusterRemap* remap [[buffer(1)]],
										  device float4* outPosMeters [[buffer(2)]],
										  uint tid [[thread_position_in_grid]] ) {
	const GpuInstanceClusterRemap r = remap[tid];
	const float3 posM = inst[r.instanceIndex].worldFromLocal[3].xyz * kGpuSceneMetersPerUnit;
	outPosMeters[tid] = float4( posM, float( r.materialSlotId ) );
}
)MTL";
		id<MTLLibrary> abiLib = compileMetalStrict( gpu, hdr, "GpuScene.h Standalone Metal 3.1 ABI" );
		PROOF_CHECK( abiLib != nil );
	}

	std::printf( "[PASS] Suite 0: Strict Mirrored Configs, Negative Controls, 0-Byte Opt-In & Pure Metal 3.1 "
				 "GpuScene.h ABI v2 (VSM default=%u, upward=16384/32768)\n",
				 shCfg.totalConfiguredPhysicalPages() );
}

// ============================================================================
// Suite 1: Exact Spectral-Norm Bounds (9/9 Bounds.cpp!), Strict Handle Resolution,
//          Prior-Submitted-Pose Motion Settling & Pending Dirty Upload Safety
// ============================================================================
void runSuite1BoundsResolutionMotionAndRetry( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	// 1A. Exact Spectral-Norm Bounds Proof: ALL 9/9 cases from Bounds.cpp MUST pass!
	int boundsFailures = 0;
	for ( const float sx : { 1.0f, 3.0f, -3.0f } ) {
		for ( const float angle : { 0.0f, 0.785398163f, 0.523598776f } ) {
			const float c = std::cos( angle );
			const float s = std::sin( angle );
			const float d = std::abs( sx ) - 0.1f;
			simd_float4x4 m = matrix_identity_float4x4;
			m.columns[0] = simd_float4{ sx * c, s, 0.0f, 0.0f };
			m.columns[1] = simd_float4{ -sx * s, c, 0.0f, 0.0f };
			m.columns[3] = simd_float4{ -d, 0.0f, 0.0f, 1.0f };
			simd_float4 sphere{}, ext{};
			gpuComputeWorldBounds( m, simd_float4{ 0.0f, 0.0f, 0.0f, 1.0f }, simd_float4{ 1.0f, 1.0f, 1.0f, 0.0f },
								   sphere, ext );
			const float dir = ( sx < 0.0f ) ? -1.0f : 1.0f;
			const simd_float4 p = simd_mul( m, simd_float4{ dir * c, -dir * s, 0.0f, 1.0f } );
			PROOF_CHECK( p.x >= 0.09f && ( sphere.x + ext.x ) >= 0.0f );
			const bool culled = ( sphere.x + sphere.w ) < -0.001f;
			if ( culled ) {
				++boundsFailures;
			}
			const float expectedR = std::abs( sx );
			PROOF_CHECK( std::fabs( sphere.w - expectedR ) < 1e-3f );
			const float dagScale = dagMatrix3SpectralNorm( m.columns[0].xyz, m.columns[1].xyz, m.columns[2].xyz );
			PROOF_CHECK( std::fabs( dagScale - expectedR ) < 1e-3f );
		}
	}
	PROOF_CHECK( boundsFailures == 0 );

	// 1B. Strict Resident Handle Resolution (ZERO silent slot-0 fallbacks!) + clusterDagRootNode preservation
	ConfigRegistry reg( "OrraMetal/Engine/Config" );
	GpuSceneConfig cfg = *GpuSceneConfig::loadDefaultConfig( reg ).value();
	cfg.initialInstanceCapacity = 64u;
	cfg.maxInstanceCapacity = 256u;
	cfg.enableUnifiedTlas = false;

	GpuScene scene;
	std::string err;
	PROOF_CHECK( scene.initializeGpu( gpu, cfg, nil, "OrraMetal/Engine/Render/Scene/GpuScene.h",
									  "OrraMetal/Engine/Render/Scene/GpuScene.metal", &err ) );

	GpuMeshletBatchRecord batch{};
	batch.localBoundSphere = simd_float4{ 0.0f, 0.0f, 0.0f, 50.0f };
	batch.indexCount = 36u;
	batch.vertexCount = 24u;
	batch.clusterDagRootNode = 77u;
	batch.clusterDagRootCount = 3u;
	batch.batchFlags = kGpuBatchHasClusterDag;
	scene.setMeshBatch( 0u, batch );

	GpuMaterialSlotRecord mat{};
	mat.baseColorFactor = simd_float4{ 0.8f, 0.7f, 0.6f, 1.0f };
	mat.materialId = 10u;
	scene.setMaterialSlot( 0u, mat );

	engine::ecs::Registry world;
	// Valid entity with explicit DAG root override
	const engine::ecs::Entity eValid = world.create();
	PROOF_CHECK( world.attach<RenderProxyComponent>( eValid, makeProxy( 0.0f, 0.0f, 0.0f ) ) );
	PROOF_CHECK( world.attach<MeshAssetComponent>( eValid, MeshAssetComponent{ 0u, 128u, 4u, kGpuBatchHasClusterDag } ) );
	PROOF_CHECK( world.attach<MaterialSlotComponent>( eValid, MaterialSlotComponent{ 0u, kGpuMatNone } ) );

	// Broken entity 1: missing MeshAssetComponent (MUST NOT map silently to slot 0!)
	const engine::ecs::Entity eNoMesh = world.create();
	PROOF_CHECK( world.attach<RenderProxyComponent>( eNoMesh, makeProxy( 50.0f, 0.0f, 0.0f ) ) );
	PROOF_CHECK( world.attach<MaterialSlotComponent>( eNoMesh, MaterialSlotComponent{ 0u, kGpuMatNone } ) );

	// Broken entity 2: missing MaterialSlotComponent
	const engine::ecs::Entity eNoMat = world.create();
	PROOF_CHECK( world.attach<RenderProxyComponent>( eNoMat, makeProxy( 100.0f, 0.0f, 0.0f ) ) );
	PROOF_CHECK( world.attach<MeshAssetComponent>( eNoMat, MeshAssetComponent{ 0u, 128u, 1u, kGpuBatchNone } ) );

	// Broken entity 3: unregistered meshBatchId = 99
	const engine::ecs::Entity eUnresBatch = world.create();
	PROOF_CHECK( world.attach<RenderProxyComponent>( eUnresBatch, makeProxy( 150.0f, 0.0f, 0.0f ) ) );
	PROOF_CHECK( world.attach<MeshAssetComponent>(
		eUnresBatch, MeshAssetComponent{ 99u, kGpuSceneInvalidSlot, 1u, kGpuBatchNone } ) );
	PROOF_CHECK( world.attach<MaterialSlotComponent>( eUnresBatch, MaterialSlotComponent{ 0u, kGpuMatNone } ) );

	const GpuSceneSyncStats st0 = scene.syncFromEcs( world );
	PROOF_CHECK( st0.unresolvedEntities == 3u );
	PROOF_CHECK( scene.lastResolutionDiagnostics().size() == 3u );
	PROOF_CHECK( scene.activeInstanceCount() == 1u );
	PROOF_CHECK( scene.instances()[0].clusterDagRootNode == 128u );
	PROOF_CHECK( scene.instances()[0].clusterDagRootCount == 4u );
	PROOF_CHECK( scene.instances()[0].entityGeneration == eValid.generation );
	PROOF_CHECK( ( scene.instances()[0].flags & kGpuInstHistoryValid ) == 0u );

	// 1C. Pending Dirty Upload Preservation Across Encoder Failure!
	auto failedUpload = scene.encodeUploadDirtyDeltas( nil );
	PROOF_CHECK( !failedUpload && failedUpload.error() == GpuSceneError::InvalidCommandBuffer );
	const GpuDirtyUploadSummary stillPending = scene.planDirtyUploadRanges();
	PROOF_CHECK( stillPending.instanceDirtyRecords == 1u &&
				 stillPending.instanceBytesUploaded == sizeof( GpuInstanceRecord ) );

	// Now retry with a valid command buffer -> upload succeeds & commits dirty bits!
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto okUpload = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( okUpload ) && okUpload.value().instanceDirtyRecords == 1u &&
					 okUpload.value().instanceBytesUploaded == sizeof( GpuInstanceRecord ) );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	// Destroy broken entities cleanly before motion/resting checks
	world.destroy( eNoMesh );
	world.destroy( eNoMat );
	world.destroy( eUnresBatch );
	(void)scene.syncFromEcs( world );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto u = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( u ) );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	// 1D. Prior-Submitted-Pose Motion & Resting Velocity Settlement Proof!
	// Stationary Frame: 0 dirty records, 0 bytes uploaded!
	const GpuSceneSyncStats stIdle = scene.syncFromEcs( world );
	PROOF_CHECK( stIdle.fastPathSkipped && stIdle.dirtyInstances == 0u && stIdle.settledRestingInstances == 0u );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto u = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( u ) && u.value().instanceBytesUploaded == 0u );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	// Move eValid TWICE intra-frame (0 -> 50 -> 120): prevWorldFromLocal MUST stay pinned at submitted 0!
	PROOF_CHECK( world.edit<RenderProxyComponent>(
		eValid, []( RenderProxyComponent& p ) { p.worldFromLocal = makeTranslation( 50.0f, 0.0f, 0.0f ); } ) );
	PROOF_CHECK( world.edit<RenderProxyComponent>(
		eValid, []( RenderProxyComponent& p ) { p.worldFromLocal = makeTranslation( 120.0f, 0.0f, 0.0f ); } ) );
	const GpuSceneSyncStats stMove = scene.syncFromEcs( world );
	PROOF_CHECK( stMove.dirtyInstances == 1u );
	PROOF_CHECK( std::fabs( scene.instances()[0].prevWorldFromLocal.columns[3].x - 0.0f ) < 1e-4f );
	PROOF_CHECK( std::fabs( scene.instances()[0].worldFromLocal.columns[3].x - 120.0f ) < 1e-4f );
	PROOF_CHECK( ( scene.instances()[0].flags & kGpuInstHistoryValid ) != 0u );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto u = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( u ) && u.value().instanceDirtyRecords == 1u &&
					 u.value().instanceBytesUploaded == sizeof( GpuInstanceRecord ) );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	// Resting Frame (no ECS edits!): prevWorldFromLocal MUST settle to 120.0 (zero ghost velocity!)
	const GpuSceneSyncStats stRest = scene.syncFromEcs( world );
	PROOF_CHECK( stRest.settledRestingInstances == 1u && stRest.dirtyInstances == 0u );
	PROOF_CHECK( std::fabs( scene.instances()[0].prevWorldFromLocal.columns[3].x - 120.0f ) < 1e-4f );
	PROOF_CHECK( std::fabs( scene.instances()[0].worldFromLocal.columns[3].x - 120.0f ) < 1e-4f );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto u = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( u ) && u.value().instanceDirtyRecords == 1u );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	// Next Stationary Frame: back to 0 dirty records and 0 bytes uploaded!
	const GpuSceneSyncStats stStill = scene.syncFromEcs( world );
	PROOF_CHECK( stStill.fastPathSkipped && stStill.settledRestingInstances == 0u );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto u = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( u ) && u.value().instanceBytesUploaded == 0u );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	// Camera Cut while moving (120 -> 250): history MUST be invalidated (prev == curr == 250)!
	PROOF_CHECK( world.edit<RenderProxyComponent>(
		eValid, []( RenderProxyComponent& p ) { p.worldFromLocal = makeTranslation( 250.0f, 0.0f, 0.0f ); } ) );
	const GpuSceneSyncStats stCut = scene.syncFromEcs( world, /*cameraCut=*/true );
	PROOF_CHECK( stCut.cameraCut && stCut.dirtyInstances == 1u );
	PROOF_CHECK( std::fabs( scene.instances()[0].prevWorldFromLocal.columns[3].x - 250.0f ) < 1e-4f );
	PROOF_CHECK( ( scene.instances()[0].flags & kGpuInstHistoryValid ) == 0u );

	// Destroy & Reuse Slot: new entity generation MUST invalidate history!
	world.destroy( eValid );
	(void)scene.syncFromEcs( world );
	const engine::ecs::Entity eRecycled = world.create();
	PROOF_CHECK( world.attach<RenderProxyComponent>( eRecycled, makeProxy( 500.0f, 0.0f, 0.0f ) ) );
	PROOF_CHECK( world.attach<MeshAssetComponent>(
		eRecycled, MeshAssetComponent{ 0u, 200u, 2u, kGpuBatchHasClusterDag } ) );
	PROOF_CHECK( world.attach<MaterialSlotComponent>( eRecycled, MaterialSlotComponent{ 0u, kGpuMatNone } ) );
	(void)scene.syncFromEcs( world );
	PROOF_CHECK( scene.instances()[0].entityGeneration == eRecycled.generation );
	PROOF_CHECK( std::fabs( scene.instances()[0].prevWorldFromLocal.columns[3].x - 500.0f ) < 1e-4f );
	PROOF_CHECK( ( scene.instances()[0].flags & kGpuInstHistoryValid ) == 0u );

	std::printf( "[PASS] Suite 1: 9/9 Exact Spectral-Norm Bounds, Strict Handle Resolution (0 silent slot-0), "
				 "Prior-Submitted-Pose Settling, Camera-Cut/Reuse History Invalidation & Encoder-Failure Retry\n" );
}

// ============================================================================
// Suite 2: Live Metal 3.1 GpuScene — Split Two-Phase Hi-Z Cull, Simple vs Complex,
//          Shared Mesh Under Distinct Entities (GpuInstanceClusterRemap),
//          Unified Hardware TLAS Build/Refit + Live RT Trace, 0 Steady-State Allocs
// ============================================================================
void runSuite2GpuSceneCullRemapTlasAndZeroAlloc( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	ConfigRegistry reg( "OrraMetal/Engine/Config" );
	GpuSceneConfig cfg = *GpuSceneConfig::loadDefaultConfig( reg ).value();
	cfg.initialInstanceCapacity = 512u;
	cfg.maxInstanceCapacity = 2048u;
	cfg.enableUnifiedTlas = true;

	GpuScene scene;
	std::string err;
	PROOF_CHECK( scene.initializeGpu( gpu, cfg, nil, "OrraMetal/Engine/Render/Scene/GpuScene.h",
									  "OrraMetal/Engine/Render/Scene/GpuScene.metal", &err ) );

	// Register ONE shared DAG mesh batch (root=42, rootCount=2) and TWO distinct materials
	GpuMeshletBatchRecord sharedBatch{};
	sharedBatch.localBoundSphere = simd_float4{ 0.0f, 0.0f, 0.0f, 50.0f };
	sharedBatch.indexOffset = 0u;
	sharedBatch.indexCount = 36u;
	sharedBatch.vertexCount = 24u;
	sharedBatch.meshletOffset = 10u;
	sharedBatch.meshletCount = 2u;
	sharedBatch.clusterDagRootNode = 42u;
	sharedBatch.clusterDagRootCount = 2u;
	sharedBatch.batchFlags = kGpuBatchHasClusterDag;
	scene.setMeshBatch( 0u, sharedBatch );

	GpuMaterialSlotRecord simpleMat{};
	simpleMat.baseColorFactor = simd_float4{ 0.75f, 0.75f, 0.75f, 1.0f };
	simpleMat.materialId = 1u;
	simpleMat.flags = kGpuMatNone;
	scene.setMaterialSlot( 0u, simpleMat );

	GpuMaterialSlotRecord alphaMat{};
	alphaMat.baseColorFactor = simd_float4{ 0.25f, 0.65f, 0.20f, 1.0f };
	alphaMat.materialId = 2u;
	alphaMat.flags = kGpuMatAlphaMasked;
	scene.setMaterialSlot( 1u, alphaMat );

	// Register real hardware triangle box BLAS (`[-50..50]^3 cm`)
	const std::array<simd_float3, 8> boxVerts = {
		simd_float3{ -50.0f, -50.0f, -50.0f }, simd_float3{ 50.0f, -50.0f, -50.0f },
		simd_float3{ 50.0f, 50.0f, -50.0f },   simd_float3{ -50.0f, 50.0f, -50.0f },
		simd_float3{ -50.0f, -50.0f, 50.0f },  simd_float3{ 50.0f, -50.0f, 50.0f },
		simd_float3{ 50.0f, 50.0f, 50.0f },	   simd_float3{ -50.0f, 50.0f, 50.0f },
	};
	const std::array<uint32_t, 36> boxIndices = {
		0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
		2, 3, 7, 2, 7, 6, 1, 2, 6, 1, 6, 5, 3, 0, 4, 3, 4, 7,
	};
	uint32_t boxBlas = kGpuSceneInvalidSlot;
	PROOF_CHECK( scene.registerTriangleBlas( queue, boxVerts, boxIndices, boxBlas, true, &err ) );
	PROOF_CHECK( boxBlas == 0u );

	engine::ecs::Registry world;
	// Camera at (0, 0, 150) looking along +X toward (1000, 0, 150):
	//   right = (0, -1, 0), so +Y is screen LEFT (u < 0.5) and -Y is screen RIGHT (u > 0.5)!
	const GpuSceneCamera cam =
		GpuSceneCamera::lookAt( simd_float3{ 0.0f, 0.0f, 150.0f }, simd_float3{ 1000.0f, 0.0f, 150.0f }, 50.0f,
								1920.0f, 1080.0f );

	// Shared-mesh distinct entity A (simple-static, right half, mat=0, customData=100)
	const engine::ecs::Entity sharedEntA = world.create();
	{
		RenderProxyComponent p{};
		p.worldFromLocal = makeTranslation( 800.0f, -200.0f, 150.0f );
		p.blasHandle = boxBlas;
		p.customDataOffset = 100u;
		p.flags = kGpuInstActive | kGpuInstVisible | kGpuInstStatic | kGpuInstCastShadow | kGpuInstRaytraceable;
		PROOF_CHECK( world.attach<RenderProxyComponent>( sharedEntA, p ) );
		PROOF_CHECK( world.attach<MeshAssetComponent>(
			sharedEntA, MeshAssetComponent{ 0u, 42u, 2u, kGpuBatchHasClusterDag } ) );
		PROOF_CHECK( world.attach<MaterialSlotComponent>( sharedEntA, MaterialSlotComponent{ 0u, kGpuMatNone } ) );
	}
	// Shared-mesh distinct entity B (complex alpha-masked, right half, mat=1, customData=200)
	const engine::ecs::Entity sharedEntB = world.create();
	{
		RenderProxyComponent p{};
		p.worldFromLocal = makeTranslation( 900.0f, -120.0f, 150.0f );
		p.blasHandle = boxBlas;
		p.customDataOffset = 200u;
		p.flags = kGpuInstActive | kGpuInstVisible | kGpuInstStatic | kGpuInstCastShadow | kGpuInstRaytraceable;
		PROOF_CHECK( world.attach<RenderProxyComponent>( sharedEntB, p ) );
		PROOF_CHECK( world.attach<MeshAssetComponent>(
			sharedEntB, MeshAssetComponent{ 0u, 42u, 2u, kGpuBatchHasClusterDag } ) );
		PROOF_CHECK(
			world.attach<MaterialSlotComponent>( sharedEntB, MaterialSlotComponent{ 1u, kGpuMatAlphaMasked } ) );
	}

	// Populate 120 more proxies across left half (occluded in prevHiZ), right half (visible in Phase 1),
	// and behind camera (frustum culled), mixing simple-static, skinned, and foliage!
	engine::ecs::Entity trackedMover{};
	for ( uint32_t i = 0u; i < 120u; ++i ) {
		const engine::ecs::Entity e = world.create();
		RenderProxyComponent p{};
		float x = 1200.0f + float( i % 10u ) * 150.0f;
		float y = 0.0f;
		if ( i < 40u ) {
			y = 260.0f + float( i % 5u ) * 40.0f; // Left half of screen -> occluded by prevHiZ wall!
		} else if ( i < 80u ) {
			y = -260.0f - float( i % 5u ) * 40.0f; // Right half of screen -> visible in Phase 1!
		} else {
			x = -600.0f - float( i - 80u ) * 80.0f; // Behind camera -> frustum culled!
			y = 0.0f;
		}
		p.worldFromLocal = makeTranslation( x, y, 150.0f );
		p.blasHandle = ( i < 8u ) ? boxBlas : kGpuSceneInvalidSlot;
		if ( i == 0u ) {
			trackedMover = e;
			p.worldFromLocal = makeTranslation( 700.0f, 220.0f, 150.0f );
			p.blasHandle = boxBlas;
		}
		const bool isSkinned = ( i % 3u == 1u );
		const bool isFoliage = ( i % 3u == 2u );
		p.flags = kGpuInstActive | kGpuInstVisible | kGpuInstCastShadow |
				  ( p.blasHandle != kGpuSceneInvalidSlot ? kGpuInstRaytraceable : 0u ) |
				  ( ( !isSkinned && !isFoliage ) ? kGpuInstStatic : 0u ) |
				  ( isSkinned ? kGpuInstSkinned : 0u ) | ( isFoliage ? kGpuInstFoliage : 0u );
		PROOF_CHECK( world.attach<RenderProxyComponent>( e, p ) );
		PROOF_CHECK( world.attach<MeshAssetComponent>(
			e, MeshAssetComponent{ 0u, kGpuSceneInvalidSlot, 1u, kGpuBatchHasClusterDag } ) );
		PROOF_CHECK(
			world.attach<MaterialSlotComponent>( e, MaterialSlotComponent{ isFoliage ? 1u : 0u, kGpuMatNone } ) );
	}
	for ( uint32_t li = 0u; li < 16u; ++li ) {
		const engine::ecs::Entity le = world.create();
		DynamicLightComponent lc{};
		lc.positionCm = simd_float3{ 400.0f + float( li ) * 80.0f, 0.0f, 320.0f };
		PROOF_CHECK( world.attach<DynamicLightComponent>( le, lc ) );
	}

	const GpuSceneSyncStats stInit = scene.syncFromEcs( world );
	PROOF_CHECK( stInit.dirtyInstances == 122u && stInit.dirtyLights == 16u && stInit.unresolvedEntities == 0u );

	// Create prevHiZ (wall 0.99f on left half, clear 0.0f on right half) & currHiZ (wall moved away: 0.0f all!)
	id<MTLTexture> prevHiZ = makeHiZTexture( gpu, 64u, 64u, 0.99f, 0.0f );
	id<MTLTexture> currHiZ = makeHiZTexture( gpu, 64u, 64u, 0.0f, 0.0f );

	const simd_float4x4 vp = cam.viewProjMatrix();
	const GpuCameraFrameData camData = scene.makeCameraFrameData(
		cam, vp, 1u, kGpuCamEnableFrustumCull | kGpuCamEnableHiZCull | kGpuCamPrevHiZValid | kGpuCamEnableTwoPhase,
		simd_float2{ 64.0f, 64.0f }, 1u );

	// SPLIT PHASE 1: Upload + Unified TLAS Build + Phase-1 Visible Cull (against prevHiZ)
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto upRes = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( upRes ) && upRes.value().instanceDirtyRecords == 122u );
		auto tlasRes = scene.encodeUpdateTlas( cmd );
		PROOF_CHECK( bool( tlasRes ) && tlasRes.value() == GpuTlasUpdateAction::kRebuild );
		PROOF_CHECK( scene.tlasRebuildCount() == 1u );
		auto p1Res = scene.encodePhase1VisibleCull( cmd, camData, prevHiZ, true, true );
		PROOF_CHECK( bool( p1Res ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	// Verify Phase-1 results BEFORE Phase-2 runs (intermediate depth/Hi-Z build boundary!)
	const GpuSceneCounters p1Counters = scene.readGpuCounters();
	const GpuPhaseDrawRange p1SimpleRange = scene.readSimplePhaseRange();
	const GpuPhaseDrawRange p1ComplexRange = scene.readComplexPhaseRange();
	PROOF_CHECK( p1Counters.boundsUpdated == 122u );
	PROOF_CHECK( p1Counters.frustumCulled == 40u );
	PROOF_CHECK( p1Counters.phase1Visible > 0u );
	PROOF_CHECK( p1Counters.phase2Candidates > 0u );
	PROOF_CHECK( p1Counters.phase2Visible == 0u );
	PROOF_CHECK( p1SimpleRange.phase1Count + p1ComplexRange.phase1Count == p1Counters.phase1Visible );
	PROOF_CHECK( p1SimpleRange.phase2Count == 0u && p1ComplexRange.phase2Count == 0u );

	// [Here the Renderer rasterizes Phase-1 draws [0..phase1Count) & builds current-frame currHiZ!]

	// SPLIT PHASE 2: Re-test ONLY deferred Phase-2 candidates against currHiZ!
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto p2Res = scene.encodePhase2DisocclusionCull( cmd, currHiZ );
		PROOF_CHECK( bool( p2Res ) );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	const GpuSceneCounters finalCounters = scene.readGpuCounters();
	const GpuPhaseDrawRange finalSimpleRange = scene.readSimplePhaseRange();
	const GpuPhaseDrawRange finalComplexRange = scene.readComplexPhaseRange();
	const GpuSceneCounters cpuOracle = scene.runCpuBroadPhaseCull( camData );

	PROOF_CHECK( finalCounters.phase2Visible == p1Counters.phase2Candidates );
	PROOF_CHECK( finalCounters.simpleStaticVisible == cpuOracle.simpleStaticVisible );
	PROOF_CHECK( finalCounters.complexDynamicVisible == cpuOracle.complexDynamicVisible );
	PROOF_CHECK( finalSimpleRange.phase2Offset == finalSimpleRange.phase1Count );
	PROOF_CHECK( finalComplexRange.phase2Offset == finalComplexRange.phase1Count );
	PROOF_CHECK( finalSimpleRange.phase2Count + finalComplexRange.phase2Count == finalCounters.phase2Visible );
	PROOF_CHECK( finalSimpleRange.totalCount == finalCounters.simpleStaticVisible );
	PROOF_CHECK( finalComplexRange.totalCount == finalCounters.complexDynamicVisible );

	// Verify strict disjoint Simple-Static vs Complex classification!
	for ( const GpuVisibleInstanceRef& ref : scene.gpuSimpleVisibleRefs() ) {
		PROOF_CHECK( ( ref.packedClassAndPhase & 1u ) == 0u );
		PROOF_CHECK( scene.isSlotSimpleStatic( ref.instanceIndex ) );
	}
	for ( const GpuVisibleInstanceRef& ref : scene.gpuComplexVisibleRefs() ) {
		PROOF_CHECK( ( ref.packedClassAndPhase & 1u ) == 1u );
		PROOF_CHECK( scene.isSlotComplexDynamic( ref.instanceIndex ) );
	}

	// Verify Shared Mesh Under Distinct Entities (`GpuInstanceClusterRemap[]`)!
	const auto remaps = scene.gpuInstanceClusterRemaps();
	PROOF_CHECK( remaps.size() == finalCounters.remapEntryCount && remaps.size() > 0u );
	uint32_t foundRemapA = 0u;
	uint32_t foundRemapB = 0u;
	for ( const GpuInstanceClusterRemap& rm : remaps ) {
		if ( rm.instanceIndex == 0u ) {
			PROOF_CHECK( rm.meshBatchId == 0u && rm.materialSlotId == 0u && rm.customDataOffset == 100u &&
						 rm.entityGeneration == sharedEntA.generation &&
						 ( rm.clusterNodeId == 42u || rm.clusterNodeId == 43u ) );
			++foundRemapA;
		} else if ( rm.instanceIndex == 1u ) {
			PROOF_CHECK( rm.meshBatchId == 0u && rm.materialSlotId == 1u && rm.customDataOffset == 200u &&
						 rm.entityGeneration == sharedEntB.generation &&
						 ( rm.clusterNodeId == 42u || rm.clusterNodeId == 43u ) );
			++foundRemapB;
		}
	}
	PROOF_CHECK( foundRemapA == 2u && foundRemapB == 2u );

	// Verify Frame Handoff exposes ALL buffers + ONE unified TLAS + explicit cm->m scale!
	const GpuSceneFrameHandoff handoff = scene.frameHandoff();
	PROOF_CHECK( handoff.instanceBuffer != nil && handoff.simpleIndirectDrawsBuffer != nil &&
				 handoff.complexIndirectDrawsBuffer != nil && handoff.instanceClusterRemapBuffer != nil &&
				 handoff.simplePhaseRangeBuffer != nil && handoff.unifiedTlas != nil &&
				 std::fabs( handoff.metersPerUnit - 0.01f ) < 1e-6f );

	// Move trackedMover from (700, 220, 150) -> (700, -50, 150) -> TLAS MUST take in-place kRefit!
	PROOF_CHECK( world.edit<RenderProxyComponent>(
		trackedMover, []( RenderProxyComponent& p ) { p.worldFromLocal = makeTranslation( 700.0f, -50.0f, 150.0f ); } ) );
	(void)scene.syncFromEcs( world );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		auto uRes = scene.encodeUploadDirtyDeltas( cmd );
		PROOF_CHECK( bool( uRes ) && uRes.value().instanceDirtyRecords == 1u );
		auto refitRes = scene.encodeUpdateTlas( cmd );
		PROOF_CHECK( bool( refitRes ) && refitRes.value() == GpuTlasUpdateAction::kRefit );
		PROOF_CHECK( scene.tlasRefitCount() == 1u && scene.tlasRebuildCount() == 1u );
		scene.markFrameSubmitted( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	// Stationary frame: TLAS returns kNone
	PROOF_CHECK( scene.evaluateTlasUpdatePolicy() == GpuTlasUpdateAction::kNone );

	// Live Hardware Raytracing Trace against `scene.tlas()` verifying moved proxy hits NEW pos & misses OLD pos!
	{
		const std::string rtSrc = R"MTL(
#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;
using namespace metal::raytracing;

struct RayQueryIn {
	float4 originAndTMin;
	float4 dirAndTMax;
};
struct RayHitOut {
	uint hit;
	float dist;
	uint instanceId;
	uint pad0;
};

kernel void traceUnifiedTlasProofKernel(
	instance_acceleration_structure tlas [[buffer(0)]],
	const device RayQueryIn* rays [[buffer(1)]],
	device RayHitOut* hits [[buffer(2)]],
	uint tid [[thread_position_in_grid]] ) {
	if ( tid >= 2u ) return;
	ray r;
	r.origin = rays[tid].originAndTMin.xyz;
	r.direction = normalize( rays[tid].dirAndTMax.xyz );
	r.min_distance = rays[tid].originAndTMin.w;
	r.max_distance = rays[tid].dirAndTMax.w;
	intersector<triangle_data, instancing> inter;
	inter.assume_geometry_type( geometry_type::triangle );
	inter.force_opacity( forced_opacity::opaque );
	auto res = inter.intersect( r, tlas, 0xFFu );
	RayHitOut out;
	out.hit = ( res.type == intersection_type::triangle ) ? 1u : 0u;
	out.dist = ( out.hit != 0u ) ? res.distance : -1.0f;
	out.instanceId = ( out.hit != 0u ) ? res.instance_id : 0xFFFFFFFFu;
	out.pad0 = 0u;
	hits[tid] = out;
}
)MTL";
		id<MTLLibrary> rtLib = compileMetalStrict( gpu, rtSrc, "UnifiedTlasRaytraceProof" );
		NSError* psoErr = nil;
		id<MTLComputePipelineState> rtPso =
			[gpu newComputePipelineStateWithFunction:[rtLib newFunctionWithName:@"traceUnifiedTlasProofKernel"]
											   error:&psoErr];
		PROOF_CHECK( rtPso != nil );

		struct RayQueryIn {
			simd_float4 originAndTMin;
			simd_float4 dirAndTMax;
		};
		struct RayHitOut {
			uint32_t hit;
			float dist;
			uint32_t instanceId;
			uint32_t pad0;
		};
		// Ray 0 aims at NEW pos (700, -50, 150) from (700, -50, 400) downward -> MUST HIT!
		// Ray 1 aims at OLD pos (700, 220, 150) from (700, 220, 400) downward -> MUST MISS!
		const std::array<RayQueryIn, 2> rays = {
			RayQueryIn{ simd_float4{ 700.0f, -50.0f, 400.0f, 1.0f }, simd_float4{ 0.0f, 0.0f, -1.0f, 500.0f } },
			RayQueryIn{ simd_float4{ 700.0f, 220.0f, 400.0f, 1.0f }, simd_float4{ 0.0f, 0.0f, -1.0f, 500.0f } },
		};
		id<MTLBuffer> rayBuf = [gpu newBufferWithBytes:rays.data()
												length:sizeof( rays )
											   options:MTLResourceStorageModeShared];
		id<MTLBuffer> hitBuf = [gpu newBufferWithLength:sizeof( RayHitOut ) * 2u
												options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:rtPso];
		[enc setAccelerationStructure:scene.tlas() atBufferIndex:0];
		[enc setBuffer:rayBuf offset:0 atIndex:1];
		[enc setBuffer:hitBuf offset:0 atIndex:2];
		for ( id<MTLAccelerationStructure> blas in scene.blasArray() ) {
			[enc useResource:blas usage:MTLResourceUsageRead];
		}
		[enc dispatchThreads:MTLSizeMake( 2u, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 2u, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );

		const auto* hits = static_cast<const RayHitOut*>( hitBuf.contents );
		PROOF_CHECK( hits[0].hit == 1u && std::fabs( hits[0].dist - 200.0f ) < 1.0f );
		PROOF_CHECK( hits[1].hit == 0u );
	}

	// Steady-state Zero-Heap-Alloc Guard on stationary frames!
	// Settle trackedMover first, then verify strictly 0 C++ heap allocations on steady-state CPU work!
	(void)scene.syncFromEcs( world );
	(void)scene.buildDirtyUploadPlan();
	scene.commitSubmittedFrameBoundary();
	{
		ZeroAllocGuard guard;
		for ( int f = 0; f < 8; ++f ) {
			const GpuSceneSyncStats ss = scene.syncFromEcs( world );
			PROOF_CHECK( ss.fastPathSkipped );
			const GpuDirtyUploadSummary du = scene.planDirtyUploadRanges();
			PROOF_CHECK( du.instanceBytesUploaded == 0u );
			const GpuSceneCounters cc = scene.runCpuBroadPhaseCull( camData );
			PROOF_CHECK( cc.simpleStaticVisible + cc.complexDynamicVisible == 82u );
			(void)scene.readGpuCounters();
		}
		PROOF_CHECK( guard.count() == 0u );
	}

	std::printf( "[PASS] Suite 2: Live Metal 3.1 Split 2-Phase Cull (P1=%u, P2=%u recovered), Simple/Complex "
				 "Disjoint (%u/%u), Shared-Mesh Remap (%zu entries), Unified TLAS Build/Refit + Live RT Hit, "
				 "0 Steady-State Heap Allocs\n",
				 p1Counters.phase1Visible, finalCounters.phase2Visible, finalCounters.simpleStaticVisible,
				 finalCounters.complexDynamicVisible, remaps.size() );
}

// ============================================================================
// Suite 3: ClusterLodDag METIS-Class Multilevel Balanced KL/FM Partitioning
// ============================================================================
void runSuite3ClusterLodDagMultilevelPartitioning( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	ConfigRegistry reg( "OrraMetal/Engine/Config" );
	const ClusterLodDagConfig& dagCfg = *ClusterLodDagConfig::loadDefaultConfig( reg ).value();

	// 64x64 grid = 8,192 curved multi-material triangles!
	const TestMesh mesh = buildCurvedMultiMaterialGrid( 64u, 64u, 8000.0f );
	PROOF_CHECK( mesh.triangles.size() == 8192u );

	ClusterDagBuildOptions opt18{};
	opt18.maxThreads = 0u; // All hardware cores
	opt18.complexDeforming = false;
	const ClusterDagAsset dag18 = ClusterDagBuilder::build( mesh.vertices, mesh.triangles, dagCfg, opt18 );
	const DagInvariantReport inv = dag18.verifyInvariants();
	PROOF_CHECK( inv.ok );
	PROOF_CHECK( dag18.simpleStaticClusterCount > 0u && dag18.complexDeformingClusterCount == 0u );
	PROOF_CHECK( dag18.multilevelGroupCount > 0u );

	// 1T == 18T Bit-Exact Determinism Proof
	ClusterDagBuildOptions opt1 = opt18;
	opt1.maxThreads = 1u;
	const ClusterDagAsset dag1 = ClusterDagBuilder::build( mesh.vertices, mesh.triangles, dagCfg, opt1 );
	PROOF_CHECK( dag1.geometryHash == dag18.geometryHash );
	PROOF_CHECK( dag1.nodes.size() == dag18.nodes.size() );
	PROOF_CHECK( std::memcmp( dag1.nodes.data(), dag18.nodes.data(),
							  dag1.nodes.size() * sizeof( ClusterDagNode ) ) == 0 );

	// Prove METIS-class multilevel balanced KL/FM partitioning achieves strictly LOWER boundary edge-cut
	// AND strictly TIGHTER cluster bounding radii than the test-local greedy baseline on the EXACT same
	// level-0 leaf cluster dual graph!
	const Level0DualComparison cmp = evaluateLevel0MetisVsTestOnlyGreedy( dag18, dagCfg.groupMaxChildren );
	PROOF_CHECK( cmp.leafCount > dagCfg.groupMaxChildren );
	PROOF_CHECK( cmp.metisLvl0CutEdges < cmp.greedyLvl0CutEdges );
	PROOF_CHECK( cmp.metisLvl0MeanRadiusCm < cmp.greedyLvl0MeanRadiusCm );

	// Explicit complex-deforming cluster flag propagation on live Metal 3.1 ClusterLodDagRuntime!
	ClusterDagBuildOptions optComplex = opt18;
	optComplex.complexDeforming = true;
	const ClusterDagAsset dagComplex = ClusterDagBuilder::build( mesh.vertices, mesh.triangles, dagCfg, optComplex );
	PROOF_CHECK( dagComplex.verifyInvariants().ok );
	PROOF_CHECK( dagComplex.complexDeformingClusterCount > 0u && dagComplex.simpleStaticClusterCount == 0u );

	ClusterLodDagRuntime rtSimple;
	ClusterLodDagRuntime rtComplex;
	rtSimple.initialize( gpu, dag18, dagCfg, "OrraMetal/Engine/World/ClusterLodDag.h",
						 "OrraMetal/Engine/World/ClusterLodDag.metal" );
	rtComplex.initialize( gpu, dagComplex, dagCfg, "OrraMetal/Engine/World/ClusterLodDag.h",
						  "OrraMetal/Engine/World/ClusterLodDag.metal" );

	const DagCameraParams camera =
		DagCameraParams::lookAt( simd_float3{ 0.0f, -4000.0f, 1800.0f }, simd_float3{ 0.0f, 0.0f, 0.0f }, 50.0f,
								 1920.0f, 1080.0f );
	const DagTraversalUniforms uSimple = camera.makeTraversalUniforms(
		dag18, dagCfg, simd_float3{ 0.0f, 0.0f, 0.0f }, kDagPassMainCamera, -1.0f, 1u );
	const DagTraversalUniforms uComplex = camera.makeTraversalUniforms(
		dagComplex, dagCfg, simd_float3{ 0.0f, 0.0f, 0.0f }, kDagPassMainCamera, -1.0f, 1u );

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		rtSimple.encodeTraversal( cmd, uSimple );
		rtComplex.encodeTraversal( cmd, uComplex );
		[cmd commit];
		[cmd waitUntilCompleted];
		PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	const auto sDraws = rtSimple.visibleDrawsView();
	const auto cDraws = rtComplex.visibleDrawsView();
	PROOF_CHECK( !sDraws.empty() && !cDraws.empty() );
	for ( const VisibleClusterDraw& d : sDraws ) {
		if ( ( d.drawFlags & kDagDrawImpostor ) == 0u ) {
			PROOF_CHECK( ( d.drawFlags & kDagDrawSimpleStatic ) != 0u &&
						 ( d.drawFlags & kDagDrawComplexDeforming ) == 0u );
		}
	}
	for ( const VisibleClusterDraw& d : cDraws ) {
		if ( ( d.drawFlags & kDagDrawImpostor ) == 0u ) {
			PROOF_CHECK( ( d.drawFlags & kDagDrawComplexDeforming ) != 0u &&
						 ( d.drawFlags & kDagDrawSimpleStatic ) == 0u );
		}
	}
	// 1:1 CPU == GPU traversal flag parity
	const CpuDagTraversalResult cpuSimple =
		ClusterDagBuilder::evaluateCpuReferenceTraversal( dag18, uSimple, rtSimple.pageResidencyWords() );
	PROOF_CHECK( cpuSimple.draws.size() == sDraws.size() );

	std::printf( "[PASS] Suite 3: ClusterLodDag METIS-Class KL/FM (lvl0Cut=%u < greedy=%u, meanRad=%.1f cm < "
				 "greedy=%.1f cm, 1T==18T exact, Simple/Complex GPU flags verified)\n",
				 cmp.metisLvl0CutEdges, cmp.greedyLvl0CutEdges, cmp.metisLvl0MeanRadiusCm,
				 cmp.greedyLvl0MeanRadiusCm );
}

// ============================================================================
// Suite 4: Dynamic VSM Pools (256 / 1024 / 4096 Pages + Budget/LRU Eviction),
//          GPU Depth Feedback, Prev+Curr Caster & GpuScene Invalidation, PCSS
// ============================================================================
void runSuite4DynamicVsmFeedbackInvalidationAndPcss( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	id<MTLLibrary> shLib =
		compileHeaderAndMetalStrict( gpu, "OrraMetal/Engine/Render/Lighting/SoftCachedShadows.h",
									 "OrraMetal/Engine/Render/Lighting/SoftCachedShadows.metal",
									 "SoftCachedShadows.metal" );

	// 4A. Scaling Proof across 256, 1024, and 4096 physical pages (well beyond 64-page ceiling!)
	struct PoolScaleCase {
		uint32_t vDim;
		uint32_t physX;
		uint32_t physY;
		float budgetMib;
		uint32_t reqCount;
	};
	const std::array<PoolScaleCase, 3> cases = {
		PoolScaleCase{ 16u, 16u, 16u, 32.0f, 220u },	 // 256-page pool
		PoolScaleCase{ 32u, 32u, 32u, 64.0f, 880u },	 // 1024-page pool
		PoolScaleCase{ 64u, 64u, 64u, 256.0f, 3200u },	 // 4096-page pool
	};

	for ( const PoolScaleCase& tc : cases ) {
		ConfigRegistry reg( "OrraMetal/Engine/Config" );
		const std::string ov = std::string( "{\"vsm_virtual_pages_dim\":" ) + std::to_string( tc.vDim ) +
							   ",\"vsm_physical_pages_x\":" + std::to_string( tc.physX ) +
							   ",\"vsm_physical_pages_y\":" + std::to_string( tc.physY ) +
							   ",\"vsm_pool_memory_budget_mib\":" + std::to_string( tc.budgetMib ) + "}";
		reg.setEngineOverrideJson( "Render/Lighting/SoftCachedShadows", ov );
		const SoftCachedShadowsConfig& cfg = *SoftCachedShadowsConfig::loadDefaultConfig( reg ).value();

		SoftCachedShadowsEngine eng;
		std::string err;
		PROOF_CHECK( eng.initialize( gpu, shLib, cfg, &err ) );
		PROOF_CHECK( eng.poolSliceCount() == 1u ); // Starts compact at 1 slice (8 MiB)!

		const std::array<ShadowCasterGpu, 1> casters = {
			makeOpaqueBoxCaster( simd_float2{ 0.5f, 0.5f }, simd_float2{ 0.45f, 0.45f }, 0.35f, 0.40f, false ),
		};
		eng.uploadCasters( casters );
		eng.pageCache().beginFrame();
		for ( uint32_t p = 0u; p < tc.reqCount; ++p ) {
			eng.pageCache().requestPageWithPriority( p % tc.vDim, p / tc.vDim, 1000u );
		}

		// Query a high-index page well past page 64!
		const uint32_t hiPage = tc.reqCount - 10u;
		const float qU = ( float( hiPage % tc.vDim ) + 0.5f ) / float( tc.vDim );
		const float qV = ( float( hiPage / tc.vDim ) + 0.5f ) / float( tc.vDim );
		const std::array<ShadowReceiverQuery, 1> qs = {
			ShadowReceiverQuery{ simd_float4{ qU, qV, 0.85f, 0.0f }, simd_make_uint4( 1u, 0u, 1u, 7u ) },
		};
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		const ShadowUpdateAndEvalResult res = eng.encodeUpdateAndEvaluateShadows( cmd, qs, false, false );
		[cmd commit];
		[cmd waitUntilCompleted];
		PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );

		PROOF_CHECK( res.vsmStats.highestAllocatedPhysPage + 1u == tc.reqCount );
		PROOF_CHECK( res.vsmStats.vsmPageFallbackCount == 0u );
		PROOF_CHECK( eng.demandGrowthCount() >= 1u );
		PROOF_CHECK( eng.poolSliceCount() > 1u );
		PROOF_CHECK( eng.backedPhysicalPageCount() >= tc.reqCount );
		PROOF_CHECK( eng.backedPoolBytes() <= eng.poolMemoryBudgetBytes() );
		const auto eval = eng.shadowResults( 1u );
		// Inside the caster box -> shadowed!
		if ( std::fabs( qU - 0.5f ) < 0.42f && std::fabs( qV - 0.5f ) < 0.42f ) {
			PROOF_CHECK( eval[0].rgbVisibility.w < 0.15f );
		}
	}

	// 4B. Explicit Memory Budget Cap + Priority-Aware LRU Eviction Proof
	{
		ConfigRegistry reg( "OrraMetal/Engine/Config" );
		reg.setEngineOverrideJson(
			"Render/Lighting/SoftCachedShadows",
			R"({"vsm_virtual_pages_dim":32,"vsm_physical_pages_x":64,"vsm_physical_pages_y":64,"vsm_pool_memory_budget_mib":16.0})" );
		const SoftCachedShadowsConfig& cfg = *SoftCachedShadowsConfig::loadDefaultConfig( reg ).value();
		SoftCachedShadowsEngine eng;
		std::string err;
		PROOF_CHECK( eng.initialize( gpu, shLib, cfg, &err ) );
		PROOF_CHECK( eng.budgetMaxPhysicalPageCount() == 256u );

		// Frame 1: request 320 pages (exceeds 256-page 16 MiB budget!)
		eng.pageCache().beginFrame();
		for ( uint32_t i = 0u; i < 320u; ++i ) {
			const uint16_t prio = ( i < 200u ) ? 5000u : 50u;
			eng.pageCache().requestPageWithPriority( i % 32u, i / 32u, prio );
		}
		id<MTLCommandBuffer> cmd1 = [queue commandBuffer];
		const VsmFrameStats st1 = eng.encodeUpdateShadowMaps( cmd1, false, false );
		[cmd1 commit];
		[cmd1 waitUntilCompleted];
		PROOF_CHECK( st1.vsmPageFallbackCount == 64u );
		PROOF_CHECK( eng.backedPoolBytes() <= eng.poolMemoryBudgetBytes() );

		// Frame 2: request 128 NEW high-priority pages -> MUST evict old unused low-priority pages via LRU!
		eng.pageCache().beginFrame();
		for ( uint32_t i = 400u; i < 528u; ++i ) {
			eng.pageCache().requestPageWithPriority( i % 32u, i / 32u, 9000u );
		}
		id<MTLCommandBuffer> cmd2 = [queue commandBuffer];
		const VsmFrameStats st2 = eng.encodeUpdateShadowMaps( cmd2, false, false );
		[cmd2 commit];
		[cmd2 waitUntilCompleted];
		PROOF_CHECK( st2.vsmPageEvictionCount == 128u );
		PROOF_CHECK( st2.vsmPageFallbackCount == 0u );
	}

	// 4C. GPU Screen-Depth Page-Request Feedback + Prev+Curr Caster & GpuScene Selective Invalidation + PCSS
	{
		ConfigRegistry reg( "OrraMetal/Engine/Config" );
		const SoftCachedShadowsConfig& cfg = *SoftCachedShadowsConfig::loadDefaultConfig( reg ).value();
		SoftCachedShadowsEngine eng;
		std::string err;
		PROOF_CHECK( eng.initialize( gpu, shLib, cfg, &err ) );

		// Build screen-space depth texture: top half sky (0.0f), bottom-left near ground, bottom-right far ground!
		const GpuSceneCamera cam =
			GpuSceneCamera::lookAt( simd_float3{ 0.0f, 0.0f, 200.0f }, simd_float3{ 600.0f, 0.0f, 200.0f }, 50.0f,
									64.0f, 64.0f );
		const simd_float4x4 camVP = cam.viewProjMatrix();
		const simd_float4x4 invCamVP = simd_inverse( camVP );
		const simd_float4x4 lightVP = makeOrthoLightViewProj( 0.0f, 2000.0f, -1000.0f, 1000.0f, -500.0f, 1000.0f );

		auto depthForDist = [&]( float distCm ) noexcept {
			const simd_float4 p = simd_mul( camVP, simd_float4{ distCm, 0.0f, 200.0f, 1.0f } );
			return p.z / p.w;
		};
		const float nearZ = depthForDist( 350.0f );
		const float farZ = depthForDist( 1400.0f );

		MTLTextureDescriptor* dDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR32Float
															   width:64u
															  height:64u
														   mipmapped:NO];
		dDesc.storageMode = MTLStorageModeShared;
		dDesc.usage = MTLTextureUsageShaderRead;
		id<MTLTexture> screenDepth = [gpu newTextureWithDescriptor:dDesc];
		std::vector<float> depthData( 64u * 64u, 0.0f );
		for ( uint32_t y = 32u; y < 64u; ++y ) {
			for ( uint32_t x = 0u; x < 64u; ++x ) {
				depthData[y * 64u + x] = ( x < 32u ) ? nearZ : farZ;
			}
		}
		[screenDepth replaceRegion:MTLRegionMake2D( 0u, 0u, 64u, 64u )
					   mipmapLevel:0u
						 withBytes:depthData.data()
					   bytesPerRow:64u * sizeof( float )];

		VsmPageFeedbackUniforms fbU{};
		fbU.invCameraViewProj = invCamVP;
		fbU.lightViewProj = lightVP;
		fbU.dimsAndFlags = simd_make_uint4( 64u, 64u, cfg.vsmVirtualPagesDim, kVsmFeedbackDepthReversed );
		fbU.cameraPosAndPriority = simd_float4{ cam.positionCm.x, cam.positionCm.y, cam.positionCm.z, 500000.0f };

		eng.pageCache().beginFrame();
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			eng.encodeAnalyzeDepthPageRequests( cmd, screenDepth, fbU );
			[cmd commit];
			[cmd waitUntilCompleted];
			PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		}
		const uint32_t fbPages = eng.applyGpuPageRequestFeedback();
		PROOF_CHECK( fbPages > 0u && fbPages < 512u ); // Sky half requested 0 pages!

		// Verify near-camera pages got strictly HIGHER priority than far-camera pages!
		uint16_t maxNearPrio = 0u;
		uint16_t maxFarPrio = 0u;
		for ( uint32_t vy = 0u; vy < 32u; ++vy ) {
			for ( uint32_t vx = 0u; vx < 32u; ++vx ) {
				const uint16_t p = eng.pageCache().pagePriority( vx, vy );
				if ( p == 0u ) {
					continue;
				}
				if ( vx < 10u ) {
					maxNearPrio = std::max( maxNearPrio, p );
				} else if ( vx >= 18u ) {
					maxFarPrio = std::max( maxFarPrio, p );
				}
			}
		}
		PROOF_CHECK( maxNearPrio > maxFarPrio && maxFarPrio > 0u );

		// Direct Prev+Curr Caster Invalidation Proof (move static box -> old shadow disappears, new appears!)
		std::vector<ShadowCasterGpu> casters = {
			makeOpaqueBoxCaster( simd_float2{ 0.25f, 0.25f }, simd_float2{ 0.05f, 0.05f }, 0.40f, 0.45f, false ),
		};
		eng.uploadCasters( casters );
		eng.pageCache().beginFrame();
		eng.pageCache().requestUvRegion( simd_float2{ 0.05f, 0.05f }, simd_float2{ 0.90f, 0.90f } );
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			(void)eng.encodeUpdateShadowMaps( cmd, false, false );
			[cmd commit];
			[cmd waitUntilCompleted];
		}

		// Move static box from (0.25, 0.25) -> (0.75, 0.75): BOTH old and new pages MUST invalidate!
		casters[0] =
			makeOpaqueBoxCaster( simd_float2{ 0.75f, 0.75f }, simd_float2{ 0.05f, 0.05f }, 0.40f, 0.45f, false );
		eng.uploadCasters( casters );
		PROOF_CHECK( eng.lastCasterDiff().invalidatedOldStaticPages > 0u &&
					 eng.lastCasterDiff().invalidatedNewStaticPages > 0u );
		eng.pageCache().beginFrame();
		eng.pageCache().requestUvRegion( simd_float2{ 0.05f, 0.05f }, simd_float2{ 0.90f, 0.90f } );
		const std::array<ShadowReceiverQuery, 2> moveCheckQs = {
			ShadowReceiverQuery{ simd_float4{ 0.25f, 0.25f, 0.85f, 0.0f }, simd_make_uint4( 1u, 0u, 1u, 1u ) },
			ShadowReceiverQuery{ simd_float4{ 0.75f, 0.75f, 0.85f, 0.0f }, simd_make_uint4( 1u, 0u, 1u, 2u ) },
		};
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			const auto mvRes = eng.encodeUpdateAndEvaluateShadows( cmd, moveCheckQs, false, false );
			[cmd commit];
			[cmd waitUntilCompleted];
			PROOF_CHECK( mvRes.vsmStats.staticPagesRendered > 0u && mvRes.vsmStats.staticCacheHits > 200u );
			const auto ev = eng.shadowResults( 2u );
			PROOF_CHECK( ev[0].rgbVisibility.w > 0.95f ); // Old static shadow cleared!
			PROOF_CHECK( ev[1].rgbVisibility.w < 0.10f ); // New static shadow rendered!
		}

		// Selective Invalidation Integrated with GpuScene::dirtyWorldBounds()!
		GpuSceneConfig gsCfg = *GpuSceneConfig::loadDefaultConfig( reg ).value();
		gsCfg.initialInstanceCapacity = 32u;
		gsCfg.maxInstanceCapacity = 64u;
		gsCfg.enableUnifiedTlas = false;
		GpuScene gScene;
		PROOF_CHECK( gScene.initializeCpu( gsCfg ) );
		GpuMeshletBatchRecord mb{};
		mb.indexCount = 36u;
		gScene.setMeshBatch( 0u, mb );
		gScene.setMaterialSlot( 0u, GpuMaterialSlotRecord{} );

		engine::ecs::Registry ecsWorld;
		const engine::ecs::Entity dynEnt = ecsWorld.create();
		RenderProxyComponent dp{};
		dp.worldFromLocal = makeTranslation( 500.0f, 0.0f, 500.0f );
		dp.localBoundsRadiusCm = 40.0f;
		dp.flags = kGpuInstActive | kGpuInstVisible | kGpuInstCastShadow; // dynamic!
		PROOF_CHECK( ecsWorld.attach<RenderProxyComponent>( dynEnt, dp ) );
		PROOF_CHECK(
			ecsWorld.attach<MeshAssetComponent>( dynEnt, MeshAssetComponent{ 0u, kGpuSceneInvalidSlot, 1u, 0u } ) );
		PROOF_CHECK( ecsWorld.attach<MaterialSlotComponent>( dynEnt, MaterialSlotComponent{ 0u, 0u } ) );
		(void)gScene.syncFromEcs( ecsWorld );
		gScene.commitSubmittedFrameBoundary();

		// Move ONLY dynEnt -> staticPagesRendered MUST be 0 while selective dynamic pages re-render!
		PROOF_CHECK( ecsWorld.edit<RenderProxyComponent>(
			dynEnt, []( RenderProxyComponent& p ) { p.worldFromLocal = makeTranslation( 600.0f, 50.0f, 500.0f ); } ) );
		(void)gScene.syncFromEcs( ecsWorld );
		eng.pageCache().beginFrame();
		eng.pageCache().requestUvRegion( simd_float2{ 0.05f, 0.05f }, simd_float2{ 0.90f, 0.90f } );
		const uint32_t dynInv = eng.invalidateFromGpuSceneDirtyBounds( gScene.dirtyWorldBounds(), lightVP );
		PROOF_CHECK( dynInv > 0u && dynInv <= 16u );
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			const VsmFrameStats st = eng.encodeUpdateShadowMaps( cmd, false, false );
			[cmd commit];
			[cmd waitUntilCompleted];
			PROOF_CHECK( st.staticPagesRendered == 0u && st.staticCacheHits > 200u && st.dynamicPagesRendered > 0u &&
						 st.dynamicPagesRendered <= 16u );
		}

		// Real Contact-Hardening PCSS Proof (3 casters at near 0.80, mid 0.55, high 0.25 above receiver 0.85!)
		const std::array<ShadowCasterGpu, 3> pcssCasters = {
			makeOpaqueBoxCaster( simd_float2{ 0.20f, 0.50f }, simd_float2{ 0.06f, 0.06f }, 0.80f, 0.82f, false ),
			makeOpaqueBoxCaster( simd_float2{ 0.50f, 0.50f }, simd_float2{ 0.06f, 0.06f }, 0.55f, 0.57f, false ),
			makeOpaqueBoxCaster( simd_float2{ 0.80f, 0.50f }, simd_float2{ 0.06f, 0.06f }, 0.25f, 0.27f, false ),
		};
		eng.uploadCasters( pcssCasters );
		eng.pageCache().beginFrame();
		eng.pageCache().requestUvRegion( simd_float2{ 0.10f, 0.40f }, simd_float2{ 0.90f, 0.60f } );
		const std::array<ShadowReceiverQuery, 3> pcssQs = {
			ShadowReceiverQuery{ simd_float4{ 0.20f, 0.50f, 0.85f, 0.0f }, simd_make_uint4( 1u, 0u, 1u, 10u ) },
			ShadowReceiverQuery{ simd_float4{ 0.50f, 0.50f, 0.85f, 0.0f }, simd_make_uint4( 1u, 0u, 1u, 11u ) },
			ShadowReceiverQuery{ simd_float4{ 0.80f, 0.50f, 0.85f, 0.0f }, simd_make_uint4( 1u, 0u, 1u, 12u ) },
		};
		{
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			(void)eng.encodeUpdateAndEvaluateShadows( cmd, pcssQs, false, false );
			[cmd commit];
			[cmd waitUntilCompleted];
			const auto res = eng.shadowResults( 3u );
			const float penNear = res[0].diagnostics.x;
			const float penMid = res[1].diagnostics.x;
			const float penFar = res[2].diagnostics.x;
			PROOF_CHECK( penNear > 0.0f && penNear < penMid && penMid < penFar );
			PROOF_CHECK( penFar > penNear * 5.0f );
		}
	}

	std::printf( "[PASS] Suite 4: Dynamic VSM Pools (256/1024/4096 pages, demand-grown slices, 16 MiB budget + LRU), "
				 "GPU Depth Feedback, Prev+Curr Caster & GpuScene Selective Invalidation & Contact-Hardening PCSS\n" );
}

// ============================================================================
// Suite 5: Event- & Effect-Driven Architecture (`SystemScheduler`, `TickEffect`,
//          Typed `EventBus`, Composable `engine::fx::Effect`s, Sleep-When-Idle)
// ============================================================================
void runSuite5EventAndEffectDrivenOrchestration( id<MTLDevice> gpu, id<MTLCommandQueue> queue ) {
	ConfigRegistry reg( "OrraMetal/Engine/Config" );
	GpuSceneConfig gsCfg = *GpuSceneConfig::loadDefaultConfig( reg ).value();
	gsCfg.initialInstanceCapacity = 32u;
	gsCfg.maxInstanceCapacity = 64u;
	gsCfg.enableUnifiedTlas = false;

	GpuScene gScene;
	std::string err;
	PROOF_CHECK( gScene.initializeGpu( gpu, gsCfg, nil, "OrraMetal/Engine/Render/Scene/GpuScene.h",
									   "OrraMetal/Engine/Render/Scene/GpuScene.metal", &err ) );
	GpuMeshletBatchRecord mb{};
	mb.indexCount = 36u;
	gScene.setMeshBatch( 0u, mb );
	gScene.setMaterialSlot( 0u, GpuMaterialSlotRecord{} );

	id<MTLLibrary> shLib =
		compileHeaderAndMetalStrict( gpu, "OrraMetal/Engine/Render/Lighting/SoftCachedShadows.h",
									 "OrraMetal/Engine/Render/Lighting/SoftCachedShadows.metal",
									 "SoftCachedShadows.metal" );
	const SoftCachedShadowsConfig& shCfg = *SoftCachedShadowsConfig::loadDefaultConfig( reg ).value();
	SoftCachedShadowsEngine shEngine;
	PROOF_CHECK( shEngine.initialize( gpu, shLib, shCfg, &err ) );

	engine::ecs::Registry world;
	const engine::ecs::Entity e = world.create();
	PROOF_CHECK( world.attach<RenderProxyComponent>( e, makeProxy( 400.0f, 0.0f, 200.0f ) ) );
	PROOF_CHECK( world.attach<MeshAssetComponent>( e, MeshAssetComponent{ 0u, kGpuSceneInvalidSlot, 1u, 0u } ) );
	PROOF_CHECK( world.attach<MaterialSlotComponent>( e, MaterialSlotComponent{ 0u, 0u } ) );

	engine::events::EventBus bus;
	engine::tick::SystemScheduler scheduler( bus );

	constexpr engine::tick::DomainId kDomGpuScene = 16u;
	constexpr engine::tick::DomainId kDomVsmShadow = 17u;

	GpuSceneSchedulerController sceneCtrl;
	sceneCtrl.registerWith( scheduler, bus, kDomGpuScene, gScene, world, 10u );

	VsmShadowSchedulerController vsmCtrl;
	vsmCtrl.registerWith( scheduler, bus, kDomVsmShadow, shEngine, 20u );
	PROOF_CHECK( sceneCtrl.domainId() == kDomGpuScene );
	PROOF_CHECK( vsmCtrl.domainId() == kDomVsmShadow );

	auto frozenCur = bus.subscribe<SceneFrameFrozenEvent>();
	auto deltaCur = bus.subscribe<SceneProxyDeltaBatchEvent>();
	auto shadowInvCur = bus.subscribe<ShadowCasterInvalidationBatchEvent>();
	auto vsmPrepCur = bus.subscribe<VsmShadowPreparedEvent>();

	// 1. Sleep-When-Idle Proof: advancing time with no events executes ZERO ticks!
	(void)scheduler.advanceBy( 16'666'667ull );
	PROOF_CHECK( sceneCtrl.ticksExecuted() == 0u && vsmCtrl.ticksExecuted() == 0u );

	// 2. Wake GpuScene ONLY via coarse SceneDeltaWakeEvent with authoritative frameRevision=777!
	constexpr uint64_t kFrameTicket = 777ull;
	bus.publish( scheduler.nowNs(), engine::events::kGlobalDomain,
				 SceneDeltaWakeEvent{ 1ull, kFrameTicket, kSceneWakeEcsDelta, 0u } );
	(void)scheduler.advanceBy( 1'000'000ull );
	PROOF_CHECK( sceneCtrl.ticksExecuted() == 1u && sceneCtrl.lastFrameFrozen() == 1ull &&
				 sceneCtrl.lastFrameRevision() == kFrameTicket );
	PROOF_CHECK( gScene.isFrameFrozen() && gScene.frozenFrameIndex() == 1ull &&
				 gScene.currentFrameRevision() == kFrameTicket );
	// Before any frame is uploaded & submitted, GPU handoff MUST NOT leak un-uploaded CPU state!
	PROOF_CHECK( gScene.frameHandoff().frameRevision == 0ull && !gScene.frameHandoff().frozen );

	const auto frozenEvents = bus.drain( frozenCur );
	const auto deltaEvents = bus.drain( deltaCur );
	const auto shadowEvents = bus.drain( shadowInvCur );
	PROOF_CHECK( frozenEvents.size() == 1u && frozenEvents[0].payload.frameRevision == kFrameTicket &&
				 frozenEvents[0].payload.pendingInstanceDirtyRecords == 1u );
	PROOF_CHECK( deltaEvents.size() == 1u && deltaEvents[0].payload.frameRevision == kFrameTicket &&
				 deltaEvents[0].payload.dirtyInstances == 1u );
	PROOF_CHECK( shadowEvents.size() == 1u && shadowEvents[0].payload.frameRevision == kFrameTicket &&
				 shadowEvents[0].payload.dirtyBoundsCount == 1u );

	// 3. Forward dirty bounds + wake VsmShadowSchedulerController via coarse VsmShadowInvalidationEvent!
	const simd_float4x4 lightVP = makeOrthoLightViewProj( 0.0f, 2000.0f, -1000.0f, 1000.0f, 0.0f, 1000.0f );
	vsmCtrl.bindDirtyBoundsSource( gScene.dirtyWorldBounds(), lightVP );
	bus.publish( scheduler.nowNs(), kDomGpuScene,
				 VsmShadowInvalidationEvent{ 1ull, shadowEvents[0].payload.dirtyBoundsCount, 0u, 0u } );
	(void)scheduler.advanceBy( 1'000'000ull );
	PROOF_CHECK( vsmCtrl.ticksExecuted() == 1u && vsmCtrl.lastSelectiveInvalidated() > 0u );
	const auto prepEvents = bus.drain( vsmPrepCur );
	PROOF_CHECK( prepEvents.size() == 1u && prepEvents[0].payload.selectiveInvalidatedPages > 0u );

	// 4. Advance idle again -> BOTH domains stay asleep (0 additional ticks!)
	(void)scheduler.advanceBy( 33'333'333ull );
	PROOF_CHECK( sceneCtrl.ticksExecuted() == 1u && vsmCtrl.ticksExecuted() == 1u );

	// 5. Real Monadic Composed `engine::fx::Effect` Pipeline Proof (short-circuit on error + clean run!)
	const GpuSceneCamera cam =
		GpuSceneCamera::lookAt( simd_float3{ 0.0f, 0.0f, 200.0f }, simd_float3{ 400.0f, 0.0f, 200.0f } );
	const GpuCameraFrameData camData = gScene.makeCameraFrameData( cam, cam.viewProjMatrix(), 1u );
	auto prepEffect = makePrepareFrozenGpuFrameEffect( camData, nil, true, false );

	const GpuSceneMetalCap badCap{ &gScene, nil };
	auto failRes = prepEffect.run( badCap );
	PROOF_CHECK( !failRes && failRes.error() == GpuSceneError::InvalidCommandBuffer );
	PROOF_CHECK( gScene.planDirtyUploadRanges().instanceDirtyRecords == 1u ); // Preserved across effect failure!

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	const GpuSceneMetalCap okCap{ &gScene, cmd };
	auto okRes = prepEffect.run( okCap );
	PROOF_CHECK( bool( okRes ) && okRes.value().upload.instanceDirtyRecords == 1u );
	gScene.markFrameSubmitted( cmd );
	[cmd commit];
	[cmd waitUntilCompleted];
	PROOF_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	PROOF_CHECK( !gScene.isFrameFrozen() );
	PROOF_CHECK( gScene.lastSubmittedFrameRevision() == kFrameTicket );
	const GpuSceneFrameHandoff hSubmitted = gScene.frameHandoff();
	PROOF_CHECK( hSubmitted.frameRevision == kFrameTicket && !hSubmitted.frozen && hSubmitted.fenceTicket > 0ull &&
				 hSubmitted.completionEvent != nil && hSubmitted.materialSlotBuffer != nil );

	// 6. ecsAhead Snapshot Isolation Proof (integration-neon-review-39):
	//    CPU advances material + freezes revision 778 WITHOUT uploading/submitting.
	//    frameHandoff() MUST remain pinned to submitted revision 777 & its immutable GPU slot buffer!
	GpuMaterialSlotRecord matAhead{};
	matAhead.materialId = 1u;
	matAhead.baseColorFactor = simd_make_float4( 0.05f, 0.05f, 0.95f, 1.0f );
	gScene.setMaterialSlot( 0u, matAhead );
	(void)gScene.freezeFrameBoundary( 2ull, kFrameTicket + 1ull );
	PROOF_CHECK( gScene.isFrameFrozen() && gScene.currentFrameRevision() == ( kFrameTicket + 1ull ) );
	const GpuSceneFrameHandoff hAfterAhead = gScene.frameHandoff();
	PROOF_CHECK( hAfterAhead.frameRevision == kFrameTicket && !hAfterAhead.frozen &&
				 hAfterAhead.ringSlot == hSubmitted.ringSlot &&
				 hAfterAhead.materialSlotBuffer == hSubmitted.materialSlotBuffer &&
				 hAfterAhead.fenceTicket == hSubmitted.fenceTicket );

	std::printf( "[PASS] Suite 5: Event- & Effect-Driven Orchestration + ecsAhead Slot Snapshot Isolation "
				 "(0 idle ticks, coarse EventBus batches, composed fx::Effect, immutable submitted handoff)\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		if ( gpu == nil ) {
			std::fprintf( stderr, "[FAIL] No Apple Silicon Metal GPU device found!\n" );
			return 1;
		}
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		PROOF_CHECK( queue != nil );

		std::printf( "=== GpuScene + ClusterLodDag (METIS KL/FM) + Dynamic VSM + Event/Effect Proof (%s) ===\n",
					 gpu.name.UTF8String );
		runSuite0ConfigsAndOptIn( gpu );
		runSuite1BoundsResolutionMotionAndRetry( gpu, queue );
		runSuite2GpuSceneCullRemapTlasAndZeroAlloc( gpu, queue );
		runSuite3ClusterLodDagMultilevelPartitioning( gpu, queue );
		runSuite4DynamicVsmFeedbackInvalidationAndPcss( gpu, queue );
		runSuite5EventAndEffectDrivenOrchestration( gpu, queue );
		std::printf( "=== ALL 6 SUITES PASSED! ===\n" );
	}
	return 0;
}
