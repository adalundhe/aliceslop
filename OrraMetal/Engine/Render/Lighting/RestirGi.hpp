#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/RestirGi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::lighting {

// ============================================================================
// RestirGiConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct RestirGiConfig {
	uint32_t bufferWidth = 640u;
	uint32_t bufferHeight = 360u;
	uint32_t maxLights = 100000u;
	uint32_t maxOccluders = kRestirDefaultMaxOccluders;
	uint32_t initialCandidates = 32u;
	uint32_t temporalMClamp = 20u;
	uint32_t spatialNeighbors = 4u;
	float spatialRadiusPx = 16.0f;
	float normalSimilarityCos = 0.90f;
	float depthSimilarityRel = 0.10f;
	bool useAliasTable = true;
	bool enableVisibilityPass = true;
	bool enableTemporalReuse = true;
	bool enableSpatialReuse = true;
	bool enableUnbiasedMis = true;

	[[nodiscard]] static engine::core::ConfigResult<RestirGiConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		RestirGiConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.bufferWidth = r.requireUint( "buffer_width", 32u, 3840u );
		cfg.bufferHeight = r.requireUint( "buffer_height", 32u, 2160u );
		cfg.maxLights = r.requireUint( "max_lights", 1u, kRestirMaxLights );
		cfg.maxOccluders = r.requireUint( "max_occluders", 1u, kRestirMaxOccluders );
		cfg.initialCandidates = r.requireUint( "initial_candidates", 1u, 128u );
		cfg.temporalMClamp = r.requireUint( "temporal_m_clamp", 1u, 256u );
		cfg.spatialNeighbors = r.requireUint( "spatial_neighbors", 0u, 8u );
		cfg.spatialRadiusPx = r.requireFloat( "spatial_radius_px", 1.0f, 128.0f );
		cfg.normalSimilarityCos = r.requireFloat( "normal_similarity_cos", 0.0f, 1.0f );
		cfg.depthSimilarityRel = r.requireFloat( "depth_similarity_rel", 0.001f, 2.0f );
		cfg.useAliasTable = r.requireBool( "use_alias_table" );
		cfg.enableVisibilityPass = r.requireBool( "enable_visibility_pass" );
		cfg.enableTemporalReuse = r.requireBool( "enable_temporal_reuse" );
		cfg.enableSpatialReuse = r.requireBool( "enable_spatial_reuse" );
		cfg.enableUnbiasedMis = r.requireBool( "enable_unbiased_mis" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<RestirGiConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<RestirGiConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const RestirGiConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<RestirGiConfig>( "Render/Lighting/RestirGi" );
	}
};

// ============================================================================
// CPU Builders, O(N) Vose Alias Table & Exact Ground-Truth Reference
// ============================================================================
inline RestirLight makeRestirPointLight( simd_float3 posCm, float radiusCm, simd_float3 colorRgb,
										 float intensity ) noexcept {
	RestirLight l{};
	l.posRadiusCm = simd_make_float4( posCm, radiusCm );
	l.colorRgba8 = restirPackRgba8( colorRgb.x, colorRgb.y, colorRgb.z, kRestirLightPoint );
	l.intensity = std::max( intensity, 0.0f );
	l.dirConePacked = 0u;
	const float lum = restirLuminance( restirUnpackRgb8( l.colorRgba8 ) );
	l.samplingPower = std::max( lum * l.intensity, 1e-6f );
	return l;
}

inline RestirSurface makeRestirSurface( simd_float3 posCm, simd_float3 normal, simd_float3 albedo,
										float roughness, float metallic, float viewDistCm,
										simd_float2 motionPx = simd_float2{ 0.0f, 0.0f } ) noexcept {
	RestirSurface s{};
	s.posViewDistCm = simd_make_float4( posCm, viewDistCm );
	s.normalOct32 = restirPackOct32( simd_normalize( normal ) );
	s.albedoRgba8 = restirPackRgba8( albedo.x, albedo.y, albedo.z, 255u );
	s.roughMetal16 = restirPackRoughMetal( roughness, metallic );
	s.motionPx16 = restirPackMotionPx( motionPx.x, motionPx.y );
	return s;
}

inline RestirOccluder makeRestirBoxOccluder( simd_float3 centerCm, simd_float3 halfExtCm ) noexcept {
	RestirOccluder o{};
	o.centerRadius = simd_make_float4( centerCm, 0.0f );
	o.halfExtentType = simd_make_float4( halfExtCm, 0.0f );
	return o;
}

inline RestirOccluder makeRestirSphereOccluder( simd_float3 centerCm, float radiusCm ) noexcept {
	RestirOccluder o{};
	o.centerRadius = simd_make_float4( centerCm, radiusCm );
	o.halfExtentType = simd_make_float4( radiusCm, radiusCm, radiusCm, 1.0f );
	return o;
}

// O(N) Vose's Alias Table construction for O(1) GPU light importance sampling.
// Returns total sampling power sum_k lights[k].samplingPower.
inline double buildRestirAliasTable( std::span<const RestirLight> lights, std::vector<RestirAliasEntry>& out,
									 std::vector<uint32_t>& smallScratch, std::vector<uint32_t>& largeScratch,
									 std::vector<double>& scaledScratch ) {
	const size_t n = lights.size();
	out.resize( std::max<size_t>( n, 1u ) );
	if ( n == 0u ) {
		out[0] = RestirAliasEntry{ 1.0f, 0u };
		return 0.0;
	}
	double totalPower = 0.0;
	for ( size_t i = 0u; i < n; ++i ) {
		totalPower += std::max( static_cast<double>( lights[i].samplingPower ), 1e-12 );
	}
	if ( totalPower <= 0.0 ) {
		for ( size_t i = 0u; i < n; ++i ) {
			out[i] = RestirAliasEntry{ 1.0f, static_cast<uint32_t>( i ) };
		}
		return 0.0;
	}

	scaledScratch.resize( n );
	smallScratch.clear();
	largeScratch.clear();
	smallScratch.reserve( n );
	largeScratch.reserve( n );

	const double scale = static_cast<double>( n ) / totalPower;
	for ( size_t i = 0u; i < n; ++i ) {
		const double p = std::max( static_cast<double>( lights[i].samplingPower ), 1e-12 ) * scale;
		scaledScratch[i] = p;
		if ( p < 1.0 ) {
			smallScratch.push_back( static_cast<uint32_t>( i ) );
		} else {
			largeScratch.push_back( static_cast<uint32_t>( i ) );
		}
	}

	while ( !smallScratch.empty() && !largeScratch.empty() ) {
		const uint32_t s = smallScratch.back();
		smallScratch.pop_back();
		const uint32_t l = largeScratch.back();
		largeScratch.pop_back();
		out[s].prob = static_cast<float>( std::clamp( scaledScratch[s], 0.0, 1.0 ) );
		out[s].alias = l;
		scaledScratch[l] = ( scaledScratch[l] + scaledScratch[s] ) - 1.0;
		if ( scaledScratch[l] < 1.0 ) {
			smallScratch.push_back( l );
		} else {
			largeScratch.push_back( l );
		}
	}
	while ( !largeScratch.empty() ) {
		const uint32_t l = largeScratch.back();
		largeScratch.pop_back();
		out[l].prob = 1.0f;
		out[l].alias = l;
	}
	while ( !smallScratch.empty() ) {
		const uint32_t s = smallScratch.back();
		smallScratch.pop_back();
		out[s].prob = 1.0f;
		out[s].alias = s;
	}
	return totalPower;
}

// Exact CPU analytic shadow test (bit-consistent with RestirGi.metal).
inline bool restirCpuRayVisible( simd_float3 surfPosCm, simd_float3 surfN, simd_float3 targetPosCm,
								 float biasCm, std::span<const RestirOccluder> occluders ) noexcept {
	if ( occluders.empty() ) {
		return true;
	}
	const simd_float3 ro = surfPosCm + surfN * biasCm;
	const simd_float3 seg = targetPosCm - ro;
	const float dist = simd_length( seg );
	if ( dist <= biasCm * 2.0f ) {
		return true;
	}
	const simd_float3 rd = seg / dist;
	const float maxT = dist - biasCm;

	for ( const auto& occ : occluders ) {
		if ( occ.halfExtentType.w < 0.5f ) {
			const simd_float3 bMin = occ.centerRadius.xyz - occ.halfExtentType.xyz;
			const simd_float3 bMax = occ.centerRadius.xyz + occ.halfExtentType.xyz;
			float tMin = 0.0f;
			float tMax = maxT;
			bool hit = true;
			for ( int a = 0; a < 3; ++a ) {
				const float d = rd[a];
				if ( std::abs( d ) < 1e-7f ) {
					if ( ro[a] < bMin[a] || ro[a] > bMax[a] ) {
						hit = false;
						break;
					}
				} else {
					const float invD = 1.0f / d;
					float t0 = ( bMin[a] - ro[a] ) * invD;
					float t1 = ( bMax[a] - ro[a] ) * invD;
					if ( t0 > t1 ) {
						std::swap( t0, t1 );
					}
					tMin = std::max( tMin, t0 );
					tMax = std::min( tMax, t1 );
					if ( tMin > tMax ) {
						hit = false;
						break;
					}
				}
			}
			if ( hit && tMax >= 0.0f && tMin <= maxT ) {
				return false;
			}
		} else {
			const simd_float3 oc = ro - occ.centerRadius.xyz;
			const float b = simd_dot( oc, rd );
			const float c = simd_dot( oc, oc ) - occ.centerRadius.w * occ.centerRadius.w;
			if ( c <= 0.0f ) {
				return false;
			}
			const float disc = b * b - c;
			if ( disc >= 0.0f ) {
				const float s = std::sqrt( disc );
				const float t0 = -b - s;
				const float t1 = -b + s;
				if ( ( t0 >= 0.0f && t0 <= maxT ) || ( t1 >= 0.0f && t1 <= maxT ) ) {
					return false;
				}
			}
		}
	}
	return true;
}

// ============================================================================
// Flat Preorder SAH BVH2 Builder for O(log N) Shadow Visibility Rays
// Zero steady-state allocations when scratch vectors are pre-reserved.
// ============================================================================
struct RestirBvhPrimInfo {
	simd_float3 bMin;
	simd_float3 bMax;
	simd_float3 centroid;
	uint32_t origIdx;
};

struct RestirBvhBuildTask {
	uint32_t start;
	uint32_t count;
	uint32_t nodeIdx;
	bool isPatch;
};

inline uint32_t buildRestirOccluderBvh2( std::span<const RestirOccluder> occluders,
										 std::vector<RestirOccluder>& outOrdered,
										 std::vector<RestirOccluderBvhNode>& outNodes,
										 std::vector<RestirBvhPrimInfo>& boundsScratch,
										 std::vector<RestirBvhBuildTask>& stackScratch ) {
	outOrdered.clear();
	outNodes.clear();
	boundsScratch.clear();
	stackScratch.clear();

	const uint32_t n = static_cast<uint32_t>( occluders.size() );
	if ( n == 0u ) {
		return 0u;
	}

	boundsScratch.resize( n );
	for ( uint32_t i = 0u; i < n; ++i ) {
		const RestirOccluder& occ = occluders[i];
		const simd_float3 c = occ.centerRadius.xyz;
		simd_float3 he{};
		if ( occ.halfExtentType.w < 0.5f ) {
			he = simd_max( simd_abs( occ.halfExtentType.xyz ), simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		} else {
			const float r = std::max( occ.centerRadius.w, 0.0f );
			he = simd_make_float3( r, r, r );
		}
		const simd_float3 rawMin = c - he;
		const simd_float3 rawMax = c + he;
		const float maxMin = std::max( std::abs( rawMin.x ), std::max( std::abs( rawMin.y ), std::abs( rawMin.z ) ) );
		const float maxMax = std::max( std::abs( rawMax.x ), std::max( std::abs( rawMax.y ), std::abs( rawMax.z ) ) );
		const float maxCoord = std::max( std::max( maxMin, maxMax ), 1.0f );
		const float pad = 1e-2f + 1e-5f * maxCoord;
		const simd_float3 padV = simd_make_float3( pad, pad, pad );
		boundsScratch[i] = RestirBvhPrimInfo{ rawMin - padV, rawMax + padV, c, i };
	}

	auto aabbHalfArea = []( simd_float3 mn, simd_float3 mx ) noexcept -> float {
		const simd_float3 d = simd_max( mx - mn, simd_make_float3( 0.0f, 0.0f, 0.0f ) );
		return d.x * d.y + d.y * d.z + d.z * d.x;
	};

	constexpr uint32_t kLeafMaxPrims = 4u;
	constexpr uint32_t kBins = 8u;
	const simd_float3 kInfPos = simd_make_float3( 1e30f, 1e30f, 1e30f );
	const simd_float3 kInfNeg = simd_make_float3( -1e30f, -1e30f, -1e30f );

	stackScratch.push_back( RestirBvhBuildTask{ 0u, n, 0u, false } );

	while ( !stackScratch.empty() ) {
		const RestirBvhBuildTask task = stackScratch.back();
		stackScratch.pop_back();

		if ( task.isPatch ) {
			outNodes[task.nodeIdx].missNext = static_cast<uint32_t>( outNodes.size() );
			continue;
		}

		const uint32_t start = task.start;
		const uint32_t count = task.count;
		const uint32_t myIdx = static_cast<uint32_t>( outNodes.size() );

		simd_float3 nodeMin = kInfPos;
		simd_float3 nodeMax = kInfNeg;
		simd_float3 cMin = kInfPos;
		simd_float3 cMax = kInfNeg;
		for ( uint32_t i = start; i < start + count; ++i ) {
			nodeMin = simd_min( nodeMin, boundsScratch[i].bMin );
			nodeMax = simd_max( nodeMax, boundsScratch[i].bMax );
			cMin = simd_min( cMin, boundsScratch[i].centroid );
			cMax = simd_max( cMax, boundsScratch[i].centroid );
		}

		if ( count <= kLeafMaxPrims ) {
			outNodes.push_back( RestirOccluderBvhNode{
				nodeMin.x, nodeMin.y, nodeMin.z, myIdx + 1u,
				nodeMax.x, nodeMax.y, nodeMax.z, ( start << 8u ) | ( count & 0xFFu ),
			} );
			continue;
		}

		int bestAxis = -1;
		uint32_t bestSplit = 0u;
		float bestInvExtent = 0.0f;
		float bestCost = 1e38f;

		for ( int a = 0; a < 3; ++a ) {
			const float extent = cMax[a] - cMin[a];
			if ( extent <= 1e-5f ) {
				continue;
			}
			uint32_t binCount[kBins]{};
			simd_float3 binMin[kBins];
			simd_float3 binMax[kBins];
			for ( uint32_t b = 0u; b < kBins; ++b ) {
				binMin[b] = kInfPos;
				binMax[b] = kInfNeg;
			}
			const float invExt = float( kBins ) / extent;
			for ( uint32_t i = start; i < start + count; ++i ) {
				const float rel = ( boundsScratch[i].centroid[a] - cMin[a] ) * invExt;
				const uint32_t b = std::min( static_cast<uint32_t>( std::max( rel, 0.0f ) ), kBins - 1u );
				++binCount[b];
				binMin[b] = simd_min( binMin[b], boundsScratch[i].bMin );
				binMax[b] = simd_max( binMax[b], boundsScratch[i].bMax );
			}

			float leftArea[kBins - 1u]{};
			uint32_t leftCnt[kBins - 1u]{};
			simd_float3 curMin = kInfPos;
			simd_float3 curMax = kInfNeg;
			uint32_t curCnt = 0u;
			for ( uint32_t s = 0u; s < kBins - 1u; ++s ) {
				if ( binCount[s] > 0u ) {
					curMin = simd_min( curMin, binMin[s] );
					curMax = simd_max( curMax, binMax[s] );
					curCnt += binCount[s];
				}
				leftCnt[s] = curCnt;
				leftArea[s] = ( curCnt > 0u ) ? aabbHalfArea( curMin, curMax ) : 0.0f;
			}

			curMin = kInfPos;
			curMax = kInfNeg;
			curCnt = 0u;
			for ( uint32_t s = kBins - 1u; s > 0u; --s ) {
				if ( binCount[s] > 0u ) {
					curMin = simd_min( curMin, binMin[s] );
					curMax = simd_max( curMax, binMax[s] );
					curCnt += binCount[s];
				}
				const uint32_t splitIdx = s - 1u;
				if ( leftCnt[splitIdx] > 0u && curCnt > 0u ) {
					const float rightArea = aabbHalfArea( curMin, curMax );
					const float cost =
						float( leftCnt[splitIdx] ) * leftArea[splitIdx] + float( curCnt ) * rightArea;
					if ( cost < bestCost ) {
						bestCost = cost;
						bestAxis = a;
						bestSplit = splitIdx;
						bestInvExtent = invExt;
					}
				}
			}
		}

		uint32_t mid = start + count / 2u;
		if ( bestAxis >= 0 ) {
			uint32_t lo = start;
			uint32_t hi = start + count;
			while ( lo < hi ) {
				const float rel = ( boundsScratch[lo].centroid[bestAxis] - cMin[bestAxis] ) * bestInvExtent;
				const uint32_t b = std::min( static_cast<uint32_t>( std::max( rel, 0.0f ) ), kBins - 1u );
				if ( b <= bestSplit ) {
					++lo;
				} else {
					--hi;
					std::swap( boundsScratch[lo], boundsScratch[hi] );
				}
			}
			if ( lo > start && lo < start + count ) {
				mid = lo;
			}
		}

		outNodes.push_back( RestirOccluderBvhNode{
			nodeMin.x, nodeMin.y, nodeMin.z, 0u,
			nodeMax.x, nodeMax.y, nodeMax.z, 0u,
		} );

		// LIFO order: left child executes immediately at myIdx + 1, then right child, then missNext patch.
		stackScratch.push_back( RestirBvhBuildTask{ 0u, 0u, myIdx, true } );
		stackScratch.push_back( RestirBvhBuildTask{ mid, start + count - mid, 0u, false } );
		stackScratch.push_back( RestirBvhBuildTask{ start, mid - start, 0u, false } );
	}

	outOrdered.resize( n );
	for ( uint32_t i = 0u; i < n; ++i ) {
		outOrdered[i] = occluders[boundsScratch[i].origIdx];
	}
	return static_cast<uint32_t>( outNodes.size() );
}

// Exact CPU BVH2 shadow test (bit-consistent with RestirGi.metal traceOccludersBvh).
inline bool restirCpuRayVisibleBvh( simd_float3 surfPosCm, simd_float3 surfN, simd_float3 targetPosCm,
									float biasCm, std::span<const RestirOccluder> orderedOccluders,
									std::span<const RestirOccluderBvhNode> bvhNodes ) noexcept {
	if ( orderedOccluders.empty() ) {
		return true;
	}
	if ( bvhNodes.empty() || orderedOccluders.size() <= 4u ) {
		return restirCpuRayVisible( surfPosCm, surfN, targetPosCm, biasCm, orderedOccluders );
	}
	const simd_float3 ro = surfPosCm + surfN * biasCm;
	const simd_float3 seg = targetPosCm - ro;
	const float dist = simd_length( seg );
	if ( dist <= biasCm * 2.0f ) {
		return true;
	}
	const simd_float3 rd = seg / dist;
	const float maxT = dist - biasCm;
	const simd_float3 invRd = simd_make_float3(
		std::copysign( 1.0f / std::max( std::abs( rd.x ), 1e-24f ), rd.x ),
		std::copysign( 1.0f / std::max( std::abs( rd.y ), 1e-24f ), rd.y ),
		std::copysign( 1.0f / std::max( std::abs( rd.z ), 1e-24f ), rd.z ) );

	const uint32_t nodeCount = static_cast<uint32_t>( bvhNodes.size() );
	uint32_t nodeIdx = 0u;
	while ( nodeIdx < nodeCount ) {
		const RestirOccluderBvhNode& node = bvhNodes[nodeIdx];
		const simd_float3 bMin = simd_make_float3( node.minX, node.minY, node.minZ );
		const simd_float3 bMax = simd_make_float3( node.maxX, node.maxY, node.maxZ );
		const simd_float3 t0 = ( bMin - ro ) * invRd;
		const simd_float3 t1 = ( bMax - ro ) * invRd;
		const simd_float3 lo = simd_min( t0, t1 );
		const simd_float3 hi = simd_max( t0, t1 );
		const float tNear = std::max( std::max( lo.x, lo.y ), std::max( lo.z, 0.0f ) );
		const float tFar = std::min( std::min( hi.x, hi.y ), std::min( hi.z, maxT ) );
		if ( tNear > tFar ) {
			nodeIdx = node.missNext;
			continue;
		}
		const uint32_t primCount = node.leafMeta & 0xFFu;
		if ( primCount > 0u ) {
			const uint32_t primFirst = node.leafMeta >> 8u;
			const std::span<const RestirOccluder> leafSpan = orderedOccluders.subspan( primFirst, primCount );
			if ( !restirCpuRayVisible( surfPosCm, surfN, targetPosCm, biasCm, leafSpan ) ) {
				return false;
			}
			nodeIdx = node.missNext;
		} else {
			++nodeIdx;
		}
	}
	return true;
}

// Brute-force exact ground-truth integration across all N dynamic lights (for unbiasedness proof!).
inline simd_float3 evaluateExactGroundTruthDirect( const RestirSurface& surf, simd_float3 cameraPosCm,
												   std::span<const RestirLight> lights,
												   std::span<const RestirOccluder> occluders,
												   float biasCm = 2.0f ) noexcept {
	if ( surf.posViewDistCm.w <= 0.0f || restirUnpackAlphaByte( surf.albedoRgba8 ) == 0u ) {
		return simd_float3{ 0.0f, 0.0f, 0.0f };
	}
	const simd_float3 pos = surf.posViewDistCm.xyz;
	const simd_float3 N = restirUnpackOct32( surf.normalOct32 );
	const simd_float3 V = simd_normalize( cameraPosCm - pos );
	const simd_float3 albedo = restirUnpackRgb8( surf.albedoRgba8 );
	const simd_float2 rm = restirUnpackRoughMetal( surf.roughMetal16 );

	double sumR = 0.0;
	double sumG = 0.0;
	double sumB = 0.0;
	for ( const auto& l : lights ) {
		const simd_float3 c = restirEvalLightContribution( pos, N, V, albedo, rm.x, rm.y, l );
		if ( c.x + c.y + c.z <= 0.0f ) {
			continue;
		}
		if ( !occluders.empty() && !restirCpuRayVisible( pos, N, l.posRadiusCm.xyz, biasCm, occluders ) ) {
			continue;
		}
		sumR += static_cast<double>( c.x );
		sumG += static_cast<double>( c.y );
		sumB += static_cast<double>( c.z );
	}
	return simd_float3{ static_cast<float>( sumR ), static_cast<float>( sumG ), static_cast<float>( sumB ) };
}

#ifdef __OBJC__

// ============================================================================
// RestirGiEngine: Zero-Steady-State-Alloc Metal GPU Driver (2-Buffer Ping-Pong)
// ============================================================================
class RestirGiEngine {
public:
	RestirGiEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const RestirGiConfig& cfg,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "RestirGiEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;

		if ( !buildPipeline( @"restirPackGBufferKernel", psoPackGBuffer_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"restirInitialCandidatesKernel", psoInitial_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"restirVisibilityPassKernel", psoVisibility_, errorOut, true, false ) ) {
			return false;
		}
		if ( !buildPipeline( @"restirTemporalReuseKernel", psoTemporal_, errorOut, true, false ) ) {
			return false;
		}
		if ( !buildPipeline( @"restirSpatialReuseKernel", psoSpatial_, errorOut, true, false ) ) {
			return false;
		}
		if ( !buildPipeline( @"restirFinalShadeKernel", psoFinalShade_, errorOut ) ) {
			return false;
		}
		if ( [device_ supportsRaytracing] ) {
			// Optional HW RT TLAS specialized pipelines (zero overhead when TLAS is not bound).
			(void)buildPipeline( @"restirVisibilityPassKernel", psoVisibilityHwRt_, nullptr, true, true );
			(void)buildPipeline( @"restirTemporalReuseKernel", psoTemporalHwRt_, nullptr, true, true );
			(void)buildPipeline( @"restirSpatialReuseKernel", psoSpatialHwRt_, nullptr, true, true );
		}

		const size_t pixelCount = size_t( cfg_.bufferWidth ) * size_t( cfg_.bufferHeight );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;

		// Only TWO 32-byte reservoir buffers needed (temporal updates bufA in-place!)
		resBufA_ = [device_ newBufferWithLength:pixelCount * sizeof( RestirReservoir ) options:priv];
		resBufB_ = [device_ newBufferWithLength:pixelCount * sizeof( RestirReservoir ) options:priv];

		// Shared host-upload G-buffer staging is allocated lazily on first uploadSurfaces() so live
		// GPU-buffer callers (bindExternalGBuffer / encodeFrameFromGpuBuffers) pay zero Shared staging RAM.
		surfCurrBuf_ = nil;
		surfPrevBuf_ = nil;
		gpuSurfCurrBuf_ = nil;
		gpuSurfPrevBuf_ = nil;
		extSurfCurrBuf_ = nil;
		extSurfPrevBuf_ = nil;
		hwTlas_ = nil;
		hwReferencedBlas_ = nil;
		hwRtRayMask_ = 0xFFu;

		lightsBuf_ =
			[device_ newBufferWithLength:size_t( cfg_.maxLights ) * sizeof( RestirLight ) options:shared];
		aliasBuf_ =
			[device_ newBufferWithLength:size_t( cfg_.maxLights ) * sizeof( RestirAliasEntry ) options:shared];
		occludersBuf_ =
			[device_ newBufferWithLength:size_t( cfg_.maxOccluders ) * sizeof( RestirOccluder ) options:shared];
		const size_t bvhNodeCap = std::max<size_t>( size_t( cfg_.maxOccluders ) * 2u, 1u );
		occluderBvhBuf_ =
			[device_ newBufferWithLength:bvhNodeCap * sizeof( RestirOccluderBvhNode ) options:shared];

		MTLTextureDescriptor* hdrDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
															   width:cfg_.bufferWidth
															  height:cfg_.bufferHeight
														   mipmapped:NO];
		hdrDesc.storageMode = MTLStorageModePrivate;
		hdrDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		outHdrTex_ = [device_ newTextureWithDescriptor:hdrDesc];

		if ( !resBufA_ || !resBufB_ || !lightsBuf_ || !aliasBuf_ || !occludersBuf_ || !occluderBvhBuf_ ||
			 !outHdrTex_ ) {
			setError( errorOut, "Failed to allocate RestirGiEngine GPU resources" );
			return false;
		}

		// Pre-reserve CPU scratch for zero steady-state allocs during alias & BVH2 rebuilds
		aliasHost_.reserve( cfg_.maxLights );
		aliasPowers_.reserve( cfg_.maxLights );
		smallScratch_.reserve( cfg_.maxLights );
		largeScratch_.reserve( cfg_.maxLights );
		scaledScratch_.reserve( cfg_.maxLights );
		bvhOrderedOccluders_.reserve( cfg_.maxOccluders );
		bvhNodesHost_.reserve( bvhNodeCap );
		bvhBoundsScratch_.reserve( cfg_.maxOccluders );
		bvhStackScratch_.reserve( std::max<size_t>( size_t( cfg_.maxOccluders ) * 3u, 64u ) );

		// Core ReSTIR VRAM footprint (excluding shared G-buffer owned by renderer):
		//   2x Reservoir buffers (32B/px) + packed Lights (32B/light) + Alias Table (8B/light) +
		//   Occluders + Occluder BVH2 + Output HDR
		vramBytes_ = size_t( resBufA_.length ) + size_t( resBufB_.length ) + size_t( lightsBuf_.length ) +
					 size_t( aliasBuf_.length ) + size_t( occludersBuf_.length ) +
					 size_t( occluderBvhBuf_.length ) + pixelCount * 8u;
		frameIndex_ = 0u;
		lightCount_ = 0u;
		occluderCount_ = 0u;
		occluderBvhNodeCount_ = 0u;
		invTotalLightPower_ = 1.0f;
		aliasTableValid_ = false;
		aliasLightCount_ = 0u;
		aliasPowers_.clear();
		hasHistory_ = false;
		return true;
	}

	uint32_t uploadLights( std::span<const RestirLight> lights, bool rebuildAlias = true ) {
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( lights.size(), cfg_.maxLights ) );
		if ( n < lightCount_ ) {
			hasHistory_ = false;
		}
		if ( n > 0u && lightsBuf_ != nil ) {
			std::memcpy( lightsBuf_.contents, lights.data(), n * sizeof( RestirLight ) );
		}
		lightCount_ = n;
		if ( n == 0u ) {
			aliasTableValid_ = false;
			aliasLightCount_ = 0u;
			aliasPowers_.clear();
			invTotalLightPower_ = 1.0f;
			return 0u;
		}
		if ( rebuildAlias ) {
			const double totalP = buildRestirAliasTable( lights.first( n ), aliasHost_, smallScratch_,
														 largeScratch_, scaledScratch_ );
			if ( totalP > 0.0 ) {
				invTotalLightPower_ = static_cast<float>( 1.0 / totalP );
				aliasTableValid_ = true;
				aliasLightCount_ = n;
				aliasPowers_.resize( n );
				for ( uint32_t i = 0u; i < n; ++i ) {
					aliasPowers_[i] = lights[i].samplingPower;
				}
			} else {
				invTotalLightPower_ = 1.0f / float( n );
				aliasTableValid_ = false;
				aliasLightCount_ = 0u;
				aliasPowers_.clear();
			}
			std::memcpy( aliasBuf_.contents, aliasHost_.data(), n * sizeof( RestirAliasEntry ) );
		} else {
			// Retain the cached alias table AND its matching normalization factor only while the
			// emitter sampling-power distribution is identical; invalidate both if anything changed.
			bool distributionMatches = aliasTableValid_ && aliasLightCount_ == n && aliasPowers_.size() == n;
			for ( uint32_t i = 0u; distributionMatches && i < n; ++i ) {
				if ( lights[i].samplingPower != aliasPowers_[i] ) {
					distributionMatches = false;
				}
			}
			if ( !distributionMatches ) {
				aliasTableValid_ = false;
				aliasLightCount_ = 0u;
				aliasPowers_.clear();
				invTotalLightPower_ = 1.0f / float( n );
			}
		}
		return n;
	}

	uint32_t uploadOccluders( std::span<const RestirOccluder> occluders ) noexcept {
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( occluders.size(), cfg_.maxOccluders ) );
		if ( n == 0u ) {
			occluderCount_ = 0u;
			occluderBvhNodeCount_ = 0u;
			return 0u;
		}
		const uint32_t nodeCount = buildRestirOccluderBvh2(
			occluders.first( n ), bvhOrderedOccluders_, bvhNodesHost_, bvhBoundsScratch_, bvhStackScratch_ );
		if ( occludersBuf_ != nil ) {
			std::memcpy( occludersBuf_.contents, bvhOrderedOccluders_.data(), n * sizeof( RestirOccluder ) );
		}
		if ( occluderBvhBuf_ != nil && nodeCount > 0u ) {
			std::memcpy( occluderBvhBuf_.contents, bvhNodesHost_.data(),
						 size_t( nodeCount ) * sizeof( RestirOccluderBvhNode ) );
		}
		occluderCount_ = n;
		occluderBvhNodeCount_ = nodeCount;
		return n;
	}

	// Binds StorageModePrivate (or any GPU-resident) RestirSurface G-buffers directly -> ZERO CPU memcpy!
	void bindExternalGBuffer( id<MTLBuffer> currSurfaceBuf, id<MTLBuffer> prevSurfaceBuf = nil ) noexcept {
		extSurfCurrBuf_ = currSurfaceBuf;
		extSurfPrevBuf_ = ( prevSurfaceBuf != nil ) ? prevSurfaceBuf : currSurfaceBuf;
	}

	void clearExternalGBuffer() noexcept {
		extSurfCurrBuf_ = nil;
		extSurfPrevBuf_ = nil;
	}

	// Binds an optional Metal Hardware RT TLAS (with referenced BLASes for Apple Silicon residency).
	void bindHardwareTlas( id<MTLAccelerationStructure> tlas,
						   NSArray<id<MTLAccelerationStructure>>* referencedBlas = nil,
						   uint32_t rayMask = 0xFFu ) noexcept {
		hwTlas_ = tlas;
		hwReferencedBlas_ = referencedBlas;
		hwRtRayMask_ = ( rayMask != 0u ) ? ( rayMask & 0xFFu ) : 0xFFu;
	}

	void clearHardwareTlas() noexcept {
		hwTlas_ = nil;
		hwReferencedBlas_ = nil;
		hwRtRayMask_ = 0xFFu;
	}

	// Uploads current frame surface G-buffer from host memory (unit-test & CPU-driven path).
	// Clears external GPU G-buffer bindings and copies prior current into prev for temporal validation.
	void uploadSurfaces( std::span<const RestirSurface> surfaces ) noexcept {
		extSurfCurrBuf_ = nil;
		extSurfPrevBuf_ = nil;
		if ( !ensureHostSurfaceBuffers() ) {
			return;
		}
		const size_t pixelCount = size_t( cfg_.bufferWidth ) * size_t( cfg_.bufferHeight );
		const size_t n = std::min( surfaces.size(), pixelCount );
		if ( hasHistory_ ) {
			std::swap( surfCurrBuf_, surfPrevBuf_ );
		}
		if ( n > 0u ) {
			std::memcpy( surfCurrBuf_.contents, surfaces.data(), n * sizeof( RestirSurface ) );
		}
		if ( !hasHistory_ && n > 0u ) {
			std::memcpy( surfPrevBuf_.contents, surfaces.data(), n * sizeof( RestirSurface ) );
		}
	}

	void resetHistory() noexcept {
		hasHistory_ = false;
		frameIndex_ = 0u;
	}

	// Encodes all 5 ReSTIR compute stages directly into an existing compute encoder (zero split encoders!).
	void encodeFrameIntoEncoder( id<MTLComputeCommandEncoder> enc, id<MTLBuffer> currSurfaceBuf,
								 id<MTLBuffer> prevSurfaceBuf, simd_float3 cameraPosCm,
								 uint32_t rngSeed = 0x51A7F00Du, float shadowBiasCm = 2.0f,
								 id<MTLBuffer> lightsBufOverride = nil, uint32_t lightCountOverride = 0u,
								 id<MTLBuffer> aliasBufOverride = nil,
								 float invTotalLightPowerOverride = 0.0f ) {
		if ( enc == nil || currSurfaceBuf == nil ) {
			return;
		}
		id<MTLBuffer> activePrevSurf = ( prevSurfaceBuf != nil ) ? prevSurfaceBuf : currSurfaceBuf;
		id<MTLBuffer> activeLights = ( lightsBufOverride != nil ) ? lightsBufOverride : lightsBuf_;
		const uint32_t activeLightCount = ( lightsBufOverride != nil ) ? lightCountOverride : lightCount_;
		const bool useAlias =
			( lightsBufOverride != nil )
				? ( cfg_.useAliasTable && aliasBufOverride != nil && invTotalLightPowerOverride > 0.0f )
				: ( cfg_.useAliasTable && aliasTableValid_ );
		id<MTLBuffer> activeAlias = ( aliasBufOverride != nil ) ? aliasBufOverride : aliasBuf_;
		const float activeInvPower =
			( lightsBufOverride != nil )
				? ( useAlias ? invTotalLightPowerOverride
							 : ( activeLightCount > 0u ? ( 1.0f / float( activeLightCount ) ) : 1.0f ) )
				: invTotalLightPower_;

		const bool useHwRt = cfg_.enableVisibilityPass && hwTlas_ != nil && psoVisibilityHwRt_ != nil &&
							 psoTemporalHwRt_ != nil && psoSpatialHwRt_ != nil;

		uint32_t flags = kRestirPassNone;
		if ( useAlias ) {
			flags |= kRestirPassUseAliasTable;
		}
		if ( cfg_.enableVisibilityPass ) {
			flags |= kRestirPassCheckVisibility;
		}
		if ( cfg_.enableTemporalReuse ) {
			flags |= kRestirPassTemporalReuse;
		}
		if ( cfg_.enableSpatialReuse ) {
			flags |= kRestirPassSpatialReuse;
		}
		if ( cfg_.enableUnbiasedMis ) {
			flags |= kRestirPassUnbiasedMis;
		}
		if ( hasHistory_ ) {
			flags |= kRestirPassHasHistory;
		}
		if ( useHwRt ) {
			flags |= kRestirPassUseHwRtTlas;
			if ( hwReferencedBlas_ != nil ) {
				for ( id<MTLAccelerationStructure> blas in hwReferencedBlas_ ) {
					[enc useResource:blas usage:MTLResourceUsageRead];
				}
			}
		}

		RestirUniforms u{};
		u.dimsAndCounts =
			simd_make_uint4( cfg_.bufferWidth, cfg_.bufferHeight, activeLightCount, occluderCount_ );
		u.samplingMeta =
			simd_make_uint4( cfg_.initialCandidates, cfg_.temporalMClamp, cfg_.spatialNeighbors, frameIndex_ );
		u.flagsAndSeed = simd_make_uint4( flags, rngSeed, occluderBvhNodeCount_, hwRtRayMask_ );
		u.cameraPosCm = simd_make_float4( cameraPosCm, activeInvPower );
		u.reuseParams = simd_make_float4( cfg_.spatialRadiusPx, cfg_.normalSimilarityCos,
										  cfg_.depthSimilarityRel, shadowBiasCm );

		const MTLSize grid = MTLSizeMake( cfg_.bufferWidth, cfg_.bufferHeight, 1u );
		const MTLSize tg = MTLSizeMake( 16u, 16u, 1u );
		const MTLBarrierScope barrierAll = MTLBarrierScopeBuffers | MTLBarrierScopeTextures;

		// Pass 1: Initial RIS candidates -> resBufA_
		[enc setComputePipelineState:psoInitial_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:currSurfaceBuf offset:0 atIndex:1];
		[enc setBuffer:activeLights offset:0 atIndex:2];
		[enc setBuffer:activeAlias offset:0 atIndex:3];
		[enc setBuffer:resBufA_ offset:0 atIndex:4];
		[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		[enc memoryBarrierWithScope:barrierAll];

		// Pass 2: Visibility validation (in-place on resBufA_, BVH2 + optional HW RT TLAS)
		if ( cfg_.enableVisibilityPass && ( occluderCount_ > 0u || useHwRt ) ) {
			[enc setComputePipelineState:( useHwRt ? psoVisibilityHwRt_ : psoVisibility_ )];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:currSurfaceBuf offset:0 atIndex:1];
			[enc setBuffer:activeLights offset:0 atIndex:2];
			[enc setBuffer:occludersBuf_ offset:0 atIndex:3];
			[enc setBuffer:resBufA_ offset:0 atIndex:4];
			[enc setBuffer:occluderBvhBuf_ offset:0 atIndex:5];
			if ( useHwRt ) {
				[enc setAccelerationStructure:hwTlas_ atBufferIndex:6];
			}
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
			[enc memoryBarrierWithScope:barrierAll];
		}

		// Pass 3: Temporal reuse (reads resBufB_ = previous frame, updates resBufA_ IN-PLACE!)
		if ( cfg_.enableTemporalReuse && hasHistory_ ) {
			[enc setComputePipelineState:( useHwRt ? psoTemporalHwRt_ : psoTemporal_ )];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:currSurfaceBuf offset:0 atIndex:1];
			[enc setBuffer:activePrevSurf offset:0 atIndex:2];
			[enc setBuffer:activeLights offset:0 atIndex:3];
			[enc setBuffer:occludersBuf_ offset:0 atIndex:4];
			[enc setBuffer:resBufB_ offset:0 atIndex:5];
			[enc setBuffer:resBufA_ offset:0 atIndex:6];
			[enc setBuffer:occluderBvhBuf_ offset:0 atIndex:7];
			if ( useHwRt ) {
				[enc setAccelerationStructure:hwTlas_ atBufferIndex:8];
			}
			[enc dispatchThreads:grid threadsPerThreadgroup:tg];
			[enc memoryBarrierWithScope:barrierAll];
		}

		// Pass 4: Spatial Pairwise MIS reuse (reads resBufA_, writes resBufB_ which also becomes next frame's
		// prev!)
		[enc setComputePipelineState:( useHwRt ? psoSpatialHwRt_ : psoSpatial_ )];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:currSurfaceBuf offset:0 atIndex:1];
		[enc setBuffer:activeLights offset:0 atIndex:2];
		[enc setBuffer:occludersBuf_ offset:0 atIndex:3];
		[enc setBuffer:resBufA_ offset:0 atIndex:4];
		[enc setBuffer:resBufB_ offset:0 atIndex:5];
		[enc setBuffer:occluderBvhBuf_ offset:0 atIndex:6];
		if ( useHwRt ) {
			[enc setAccelerationStructure:hwTlas_ atBufferIndex:7];
		}
		[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		[enc memoryBarrierWithScope:barrierAll];

		// Pass 5: Final unbiased shade -> outHdrTex_
		[enc setComputePipelineState:psoFinalShade_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:currSurfaceBuf offset:0 atIndex:1];
		[enc setBuffer:activeLights offset:0 atIndex:2];
		[enc setBuffer:resBufB_ offset:0 atIndex:3];
		[enc setTexture:outHdrTex_ atIndex:0];
		[enc dispatchThreads:grid threadsPerThreadgroup:tg];

		hasHistory_ = true;
		++frameIndex_;
	}

	// Zero-CPU-memcpy entry point feeding caller-owned StorageModePrivate GPU G-buffers directly!
	void encodeFrameFromGpuBuffers( id<MTLCommandBuffer> cmd, id<MTLBuffer> currSurfaceBuf,
									id<MTLBuffer> prevSurfaceBuf, simd_float3 cameraPosCm,
									uint32_t rngSeed = 0x51A7F00Du, float shadowBiasCm = 2.0f,
									id<MTLBuffer> lightsBufOverride = nil, uint32_t lightCountOverride = 0u,
									id<MTLBuffer> aliasBufOverride = nil,
									float invTotalLightPowerOverride = 0.0f ) {
		if ( cmd == nil || currSurfaceBuf == nil ) {
			return;
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"RestirGi.FullPipeline";
		encodeFrameIntoEncoder( enc, currSurfaceBuf, prevSurfaceBuf, cameraPosCm, rngSeed, shadowBiasCm,
								lightsBufOverride, lightCountOverride, aliasBufOverride,
								invTotalLightPowerOverride );
		[enc endEncoding];
	}

	// Zero-CPU-memcpy GPU-texture entry point: packs StorageModePrivate G-buffer textures directly inside
	// the SAME single fused MTLComputeCommandEncoder right before Passes 1-5!
	void encodeFrameFromGBufferTextures( id<MTLCommandBuffer> cmd, id<MTLTexture> texWorldPosDist,
										 id<MTLTexture> texNormalRough, id<MTLTexture> texAlbedoMetal,
										 id<MTLTexture> texMotionPx, simd_float3 cameraPosCm,
										 uint32_t rngSeed = 0x51A7F00Du, float shadowBiasCm = 2.0f ) {
		if ( cmd == nil || texWorldPosDist == nil || texNormalRough == nil || texAlbedoMetal == nil ||
			 texMotionPx == nil || !ensureGpuPrivateSurfaceBuffers() ) {
			return;
		}
		if ( hasHistory_ ) {
			std::swap( gpuSurfCurrBuf_, gpuSurfPrevBuf_ );
		}
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"RestirGi.FullPipeline";

		RestirUniforms packU{};
		packU.dimsAndCounts = simd_make_uint4( cfg_.bufferWidth, cfg_.bufferHeight, lightCount_, occluderCount_ );
		const MTLSize grid = MTLSizeMake( cfg_.bufferWidth, cfg_.bufferHeight, 1u );
		const MTLSize tg = MTLSizeMake( 16u, 16u, 1u );

		// Pass 0: GPU-direct G-buffer texture pack -> gpuSurfCurrBuf_ (StorageModePrivate)
		[enc setComputePipelineState:psoPackGBuffer_];
		[enc setBytes:&packU length:sizeof( packU ) atIndex:0];
		[enc setBuffer:gpuSurfCurrBuf_ offset:0 atIndex:1];
		[enc setTexture:texWorldPosDist atIndex:0];
		[enc setTexture:texNormalRough atIndex:1];
		[enc setTexture:texAlbedoMetal atIndex:2];
		[enc setTexture:texMotionPx atIndex:3];
		[enc dispatchThreads:grid threadsPerThreadgroup:tg];
		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers | MTLBarrierScopeTextures];

		id<MTLBuffer> prevBuf = hasHistory_ ? gpuSurfPrevBuf_ : gpuSurfCurrBuf_;
		encodeFrameIntoEncoder( enc, gpuSurfCurrBuf_, prevBuf, cameraPosCm, rngSeed, shadowBiasCm );
		[enc endEncoding];
	}

	// Standard entry point: uses externally bound GPU G-buffers (bindExternalGBuffer) when set,
	// else uses host-uploaded surface buffers (uploadSurfaces).
	void encodeFrame( id<MTLCommandBuffer> cmd, simd_float3 cameraPosCm, uint32_t rngSeed = 0x51A7F00Du,
					  float shadowBiasCm = 2.0f ) {
		id<MTLBuffer> currBuf = extSurfCurrBuf_;
		id<MTLBuffer> prevBuf = extSurfPrevBuf_;
		if ( currBuf == nil ) {
			if ( !ensureHostSurfaceBuffers() ) {
				return;
			}
			currBuf = surfCurrBuf_;
			prevBuf = surfPrevBuf_;
		}
		encodeFrameFromGpuBuffers( cmd, currBuf, prevBuf, cameraPosCm, rngSeed, shadowBiasCm );
	}

	id<MTLTexture> outputHdrTexture() const noexcept { return outHdrTex_; }
	id<MTLBuffer> finalReservoirBuffer() const noexcept { return resBufB_; }
	size_t vramBytes() const noexcept { return vramBytes_; }
	uint32_t occluderBvhNodeCount() const noexcept { return occluderBvhNodeCount_; }
	bool hasHardwareTlas() const noexcept { return hwTlas_ != nil; }
	bool usingExternalGBuffer() const noexcept { return extSurfCurrBuf_ != nil; }
	const RestirGiConfig& config() const noexcept { return cfg_; }
	void setConfigFlags( bool useAlias, bool checkVis, bool temporal, bool spatial,
						 bool unbiasedMis ) noexcept {
		cfg_.useAliasTable = useAlias;
		cfg_.enableVisibilityPass = checkVis;
		cfg_.enableTemporalReuse = temporal;
		cfg_.enableSpatialReuse = spatial;
		cfg_.enableUnbiasedMis = unbiasedMis;
	}

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool ensureHostSurfaceBuffers() noexcept {
		if ( surfCurrBuf_ != nil && surfPrevBuf_ != nil ) {
			return true;
		}
		if ( device_ == nil ) {
			return false;
		}
		const size_t bytes = size_t( cfg_.bufferWidth ) * size_t( cfg_.bufferHeight ) * sizeof( RestirSurface );
		surfCurrBuf_ = [device_ newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		surfPrevBuf_ = [device_ newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		return surfCurrBuf_ != nil && surfPrevBuf_ != nil;
	}

	bool ensureGpuPrivateSurfaceBuffers() noexcept {
		if ( gpuSurfCurrBuf_ != nil && gpuSurfPrevBuf_ != nil ) {
			return true;
		}
		if ( device_ == nil ) {
			return false;
		}
		const size_t bytes = size_t( cfg_.bufferWidth ) * size_t( cfg_.bufferHeight ) * sizeof( RestirSurface );
		gpuSurfCurrBuf_ = [device_ newBufferWithLength:bytes options:MTLResourceStorageModePrivate];
		gpuSurfPrevBuf_ = [device_ newBufferWithLength:bytes options:MTLResourceStorageModePrivate];
		return gpuSurfCurrBuf_ != nil && gpuSurfPrevBuf_ != nil;
	}

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
						std::string* errorOut, bool useFunctionConst = false, bool useHwRtTlas = false ) {
		NSError* err = nil;
		id<MTLFunction> fn = nil;
		if ( useFunctionConst ) {
			MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
			const bool rtFlag = useHwRtTlas;
			[cv setConstantValue:&rtFlag type:MTLDataTypeBool atIndex:kRestirConstUseHwRtTlas];
			fn = [library_ newFunctionWithName:fnName constantValues:cv error:&err];
		} else {
			fn = [library_ newFunctionWithName:fnName];
		}
		if ( fn == nil ) {
			setError( errorOut, "Missing RestirGi Metal function", err );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile RestirGi pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	RestirGiConfig cfg_{};
	id<MTLComputePipelineState> psoPackGBuffer_ = nil;
	id<MTLComputePipelineState> psoInitial_ = nil;
	id<MTLComputePipelineState> psoVisibility_ = nil;
	id<MTLComputePipelineState> psoTemporal_ = nil;
	id<MTLComputePipelineState> psoSpatial_ = nil;
	id<MTLComputePipelineState> psoVisibilityHwRt_ = nil;
	id<MTLComputePipelineState> psoTemporalHwRt_ = nil;
	id<MTLComputePipelineState> psoSpatialHwRt_ = nil;
	id<MTLComputePipelineState> psoFinalShade_ = nil;

	id<MTLBuffer> resBufA_ = nil;
	id<MTLBuffer> resBufB_ = nil;
	id<MTLBuffer> surfCurrBuf_ = nil;
	id<MTLBuffer> surfPrevBuf_ = nil;
	id<MTLBuffer> gpuSurfCurrBuf_ = nil;
	id<MTLBuffer> gpuSurfPrevBuf_ = nil;
	id<MTLBuffer> extSurfCurrBuf_ = nil;
	id<MTLBuffer> extSurfPrevBuf_ = nil;
	id<MTLBuffer> lightsBuf_ = nil;
	id<MTLBuffer> aliasBuf_ = nil;
	id<MTLBuffer> occludersBuf_ = nil;
	id<MTLBuffer> occluderBvhBuf_ = nil;
	id<MTLTexture> outHdrTex_ = nil;
	id<MTLAccelerationStructure> hwTlas_ = nil;
	NSArray<id<MTLAccelerationStructure>>* hwReferencedBlas_ = nil;

	std::vector<RestirAliasEntry> aliasHost_{};
	std::vector<float> aliasPowers_{};
	std::vector<uint32_t> smallScratch_{};
	std::vector<uint32_t> largeScratch_{};
	std::vector<double> scaledScratch_{};
	std::vector<RestirOccluder> bvhOrderedOccluders_{};
	std::vector<RestirOccluderBvhNode> bvhNodesHost_{};
	std::vector<RestirBvhPrimInfo> bvhBoundsScratch_{};
	std::vector<RestirBvhBuildTask> bvhStackScratch_{};

	uint32_t lightCount_ = 0u;
	uint32_t aliasLightCount_ = 0u;
	uint32_t occluderCount_ = 0u;
	uint32_t occluderBvhNodeCount_ = 0u;
	uint32_t hwRtRayMask_ = 0xFFu;
	uint32_t frameIndex_ = 0u;
	float invTotalLightPower_ = 1.0f;
	bool aliasTableValid_ = false;
	bool hasHistory_ = false;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting
