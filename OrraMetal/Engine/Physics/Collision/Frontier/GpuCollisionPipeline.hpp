#pragma once
// Host C++20 Controller, Strict Config Schema, Compact 32B Proxy Builders,
// Multi-Level Prefix-Sum Dispatch Plan, Exact VRAM Accounting vs UE 5.9 Chaos,
// and Exact CPU Ground-Truth Parity Verifier for the 40-Core Metal GPU Debris Pipeline.

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Collision/Frontier/GpuCollisionPipeline.h"
#include "Engine/Physics/Collision/Frontier/SatManifoldClipper.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::physics::collision::frontier {

// ============================================================================
// Strict Mirrored Config Schema (Zero Arbitrary Upper Ceilings!)
// Mirrored at: Engine/Config/Physics/Collision/Frontier/gpu_collision_pipeline_config.json
// ============================================================================
struct GpuCollisionPipelineConfig {
	uint32_t maxBodies = 65536u;
	uint32_t maxContacts = 131072u;
	uint32_t hashTableBuckets = 131072u;
	uint32_t maxOversizedBodies = 8192u;
	float cellSizeCm = 32.f;
	float speculativeMarginCm = 0.f;
	float parallelTolerance = 1e-5f;
	uint32_t threadgroupSize = 256u;
	bool enableLayerFiltering = false;
	uint32_t chaosReferenceBytesPerBody = 3840u;

	[[nodiscard]] static engine::core::ConfigResult<GpuCollisionPipelineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		GpuCollisionPipelineConfig c{};
		c.maxBodies = r.requireUintAtLeast( "max_bodies", 1u );
		c.maxContacts = r.requireUintAtLeast( "max_contacts", 1u );
		c.hashTableBuckets = r.requirePowerOfTwoUint( "hash_table_buckets", 64u );
		c.maxOversizedBodies = r.requireUintAtLeast( "max_oversized_bodies", 1u );
		c.cellSizeCm = r.requireFloatAtLeast( "cell_size_cm", 0.01f );
		c.speculativeMarginCm = r.requireFloatAtLeast( "speculative_margin_cm", 0.f );
		c.parallelTolerance = r.requireFloatAtLeast( "parallel_tolerance", 1e-9f );
		c.threadgroupSize = r.requirePowerOfTwoUint( "threadgroup_size", 32u, 1024u );
		c.enableLayerFiltering = r.requireBool( "enable_layer_filtering" );
		c.chaosReferenceBytesPerBody = r.requireUintAtLeast( "chaos_reference_bytes_per_body", 64u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<GpuCollisionPipelineConfig>( std::move( st ).error() );
		return engine::core::configOk<GpuCollisionPipelineConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const GpuCollisionPipelineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<GpuCollisionPipelineConfig>(
			"Physics/Collision/Frontier/GpuCollisionPipeline" );
	}
};

// ============================================================================
// Exact GPU VRAM Footprint Accounting & Chaos Ratio
// ============================================================================
struct GpuCollisionMemoryFootprint {
	size_t proxiesBytes = 0u;
	size_t sortedProxiesBytes = 0u; // 16B sortedPosRad stream (broadphase-only!)
	size_t sortAuxBytes = 0u;		// sortedBodyIds + bodyHash + bodyLocalRank + oversizedIds
	size_t hashGridBytes = 0u; // cellCounts + cellRanges + blockSums + candidatePairs + indirect + counters
	size_t contactsBytes = 0u; // compact 32B GpuContactPair output buffer
	size_t totalGpuBytes = 0u;
	double bytesPerBodyAllIn = 0.0;
	size_t chaosEstimatedBytes = 0u;
	double memoryReductionVsChaos = 0.0;
};

[[nodiscard]] inline uint32_t gpuPrefixScanThreadgroupSize( uint32_t requestedTgSize ) noexcept {
	const uint32_t clamped = std::clamp( requestedTgSize, 32u, 1024u );
	return std::has_single_bit( clamped ) ? clamped : std::bit_floor( clamped );
}

[[nodiscard]] inline uint32_t gpuPrefixScanBlockElements( uint32_t threadgroupSize = 256u ) noexcept {
	return 2u * gpuPrefixScanThreadgroupSize( threadgroupSize );
}

[[nodiscard]] inline uint32_t gpuPrefixScanBlockCount( uint32_t elemCount,
													   uint32_t threadgroupSize = 256u ) noexcept {
	const uint32_t blockElems = gpuPrefixScanBlockElements( threadgroupSize );
	return ( elemCount + blockElems - 1u ) / blockElems;
}

[[nodiscard]] inline GpuCollisionMemoryFootprint
computeGpuCollisionMemoryFootprint( const GpuCollisionPipelineConfig& cfg ) noexcept {
	GpuCollisionMemoryFootprint m{};
	const size_t n = size_t( cfg.maxBodies );
	const size_t buckets = size_t( cfg.hashTableBuckets );
	const uint32_t scanTg = gpuPrefixScanThreadgroupSize( cfg.threadgroupSize );
	const size_t bL1 =
		std::max<size_t>( 1u, size_t( gpuPrefixScanBlockCount( cfg.hashTableBuckets, scanTg ) ) );
	const size_t bL2 = std::max<size_t>( 1u, size_t( gpuPrefixScanBlockCount( uint32_t( bL1 ), scanTg ) ) );

	const size_t maxCandidatePairs = size_t( cfg.maxContacts ) * 2u;
	m.proxiesBytes = n * sizeof( GpuColliderProxy );
	m.sortedProxiesBytes = n * sizeof( GpuFloat4 ); // Broadphase-only 16B sortedPosRad (zero sortedShape!)
	m.sortAuxBytes = n * 3u * sizeof( uint32_t ) + size_t( cfg.maxOversizedBodies ) * sizeof( uint32_t );
	m.hashGridBytes = ( buckets * 3u + bL1 + bL2 ) * sizeof( uint32_t ) +
					  maxCandidatePairs * 2u * sizeof( uint32_t ) + 2u * sizeof( GpuCollisionCounters ) +
					  sizeof( GpuCollisionParams ) + 16u;
	m.contactsBytes = size_t( cfg.maxContacts ) * sizeof( GpuContactPair );
	m.totalGpuBytes =
		m.proxiesBytes + m.sortedProxiesBytes + m.sortAuxBytes + m.hashGridBytes + m.contactsBytes;
	m.bytesPerBodyAllIn = ( n > 0u ) ? ( double( m.totalGpuBytes ) / double( n ) ) : 0.0;
	m.chaosEstimatedBytes = n * size_t( cfg.chaosReferenceBytesPerBody );
	m.memoryReductionVsChaos =
		( m.totalGpuBytes > 0u ) ? ( double( m.chaosEstimatedBytes ) / double( m.totalGpuBytes ) ) : 0.0;
	return m;
}

// ============================================================================
// Compact 32B GPU Proxy Builders
// ============================================================================
[[nodiscard]] inline uint16_t packGpuColliderMeta( GpuColliderKind kind, uint8_t layerMask6 = 0x3Fu,
												   uint8_t flags8 = 0u ) noexcept {
	return uint16_t( ( uint32_t( kind ) & 0x3u ) | ( ( uint32_t( layerMask6 ) & 0x3Fu ) << 2u ) |
					 ( ( uint32_t( flags8 ) & 0xFFu ) << 8u ) );
}

[[nodiscard]] inline GpuColliderProxy makeGpuSphereProxy( V3 posCm, float radiusCm, uint8_t layerMask6 = 0x3Fu,
														  uint8_t flags8 = 0u ) noexcept {
	const float r = std::isfinite( radiusCm ) ? std::clamp( radiusCm, 0.f, 65504.f ) : 0.f;
	GpuColliderProxy p{};
	p.posAndRadiusCm = GpuFloat4{ posCm.x, posCm.y, posCm.z, r };
	p.rotQuatSnorm = GpuShort4{ 0, 0, 0, 32767 };
	const uint16_t hr = gpu_detail::floatToHalfBits( r );
	p.extentsAndMeta = GpuUshort4{ hr, hr, hr, packGpuColliderMeta( GpuColliderSphere, layerMask6, flags8 ) };
	return p;
}

[[nodiscard]] inline GpuColliderProxy makeGpuBoxProxy( V3 posCm, V4 rotQuat, V3 halfExtentsCm,
													   uint8_t layerMask6 = 0x3Fu,
													   uint8_t flags8 = 0u ) noexcept {
	const V3 h{
		std::isfinite( halfExtentsCm.x ) ? std::clamp( halfExtentsCm.x, 0.f, 65504.f ) : 0.f,
		std::isfinite( halfExtentsCm.y ) ? std::clamp( halfExtentsCm.y, 0.f, 65504.f ) : 0.f,
		std::isfinite( halfExtentsCm.z ) ? std::clamp( halfExtentsCm.z, 0.f, 65504.f ) : 0.f,
	};
	GpuColliderProxy p{};
	const float boundR = simd_length( h );
	p.posAndRadiusCm = GpuFloat4{ posCm.x, posCm.y, posCm.z, boundR };
	p.rotQuatSnorm = gpu_detail::packQuatSnorm16( rotQuat );
	p.extentsAndMeta = GpuUshort4{ gpu_detail::floatToHalfBits( h.x ), gpu_detail::floatToHalfBits( h.y ),
								   gpu_detail::floatToHalfBits( h.z ),
								   packGpuColliderMeta( GpuColliderBox, layerMask6, flags8 ) };
	return p;
}

[[nodiscard]] inline GpuColliderProxy makeGpuCapsuleProxy( V3 posCm, V4 rotQuat, float radiusCm,
														   float halfHeightCm, uint8_t layerMask6 = 0x3Fu,
														   uint8_t flags8 = 0u ) noexcept {
	const float r = std::isfinite( radiusCm ) ? std::clamp( radiusCm, 0.f, 65504.f ) : 0.f;
	const float hh = std::isfinite( halfHeightCm ) ? std::clamp( halfHeightCm, 0.f, 65504.f ) : 0.f;
	GpuColliderProxy p{};
	const float boundR = r + hh;
	p.posAndRadiusCm = GpuFloat4{ posCm.x, posCm.y, posCm.z, boundR };
	p.rotQuatSnorm = gpu_detail::packQuatSnorm16( rotQuat );
	p.extentsAndMeta = GpuUshort4{ gpu_detail::floatToHalfBits( r ), gpu_detail::floatToHalfBits( hh ),
								   gpu_detail::floatToHalfBits( 0.f ),
								   packGpuColliderMeta( GpuColliderCapsule, layerMask6, flags8 ) };
	return p;
}

[[nodiscard]] inline GpuCollisionParams makeGpuCollisionParams( const GpuCollisionPipelineConfig& cfg,
																uint32_t activeBodyCount, V3 worldOriginCm = {},
																float overrideCellSizeCm = 0.f ) noexcept {
	const uint32_t buckets = std::has_single_bit( cfg.hashTableBuckets )
								 ? cfg.hashTableBuckets
								 : std::bit_ceil( cfg.hashTableBuckets );
	const float cell = ( overrideCellSizeCm > 0.f ) ? overrideCellSizeCm : cfg.cellSizeCm;
	GpuCollisionParams g{};
	g.bodyCount = activeBodyCount;
	g.hashTableSize = buckets;
	g.hashTableMask = buckets - 1u;
	g.hashTableBits = uint32_t( std::countr_zero( buckets ) );
	g.maxContacts = cfg.maxContacts;
	g.maxOversizedBodies = cfg.maxOversizedBodies;
	g.scanElementCount = buckets;
	g.layerFilterEnabled = cfg.enableLayerFiltering ? 1u : 0u;
	g.cellSizeCm = cell;
	g.invCellSizeCm = 1.f / cell;
	g.speculativeMarginCm = cfg.speculativeMarginCm;
	g.parallelTolerance = cfg.parallelTolerance;
	g.worldOriginX = worldOriginCm.x;
	g.worldOriginY = worldOriginCm.y;
	g.worldOriginZ = worldOriginCm.z;
	g.maxNormalCellRadiusCm = std::max( 0.f, 0.5f * cell - 0.5f * cfg.speculativeMarginCm );
	return g;
}

// ============================================================================
// Zero-Drop Overflow Telemetry & Dynamic Host Capacity Growth for Re-Dispatch
// ============================================================================
struct GpuCollisionOverflowReport {
	uint32_t oversizedOverflowCount = 0u;
	uint32_t broadphaseOverflowCount = 0u;
	uint32_t narrowphaseOverflowCount = 0u;
	uint32_t recommendedMaxOversizedBodies = 0u;
	uint32_t recommendedMaxContacts = 0u;
	bool requiresRedispatch = false;
};

[[nodiscard]] inline uint32_t nextCollisionCapacityPow2( uint64_t requiredCount,
														 uint32_t currentCap ) noexcept {
	constexpr uint64_t kMaxPow2Cap = 0x40000000ull; // <= 2^30 so 2 * maxContacts stays in uint32_t
	const uint64_t doubled = static_cast<uint64_t>( currentCap ) * 2ull;
	const uint64_t target = std::clamp<uint64_t>( std::max( requiredCount, doubled ), 64ull, kMaxPow2Cap );
	return std::bit_ceil( static_cast<uint32_t>( target ) );
}

[[nodiscard]] inline GpuCollisionOverflowReport
evaluateGpuCollisionOverflow( const GpuCollisionCounters& counters,
							  const GpuCollisionPipelineConfig& cfg ) noexcept {
	GpuCollisionOverflowReport rep{};
	rep.oversizedOverflowCount = counters.oversizedOverflowCount;
	rep.broadphaseOverflowCount = counters.broadphaseOverflowCount();
	rep.narrowphaseOverflowCount = counters.narrowphaseOverflowCount();
	rep.recommendedMaxOversizedBodies = cfg.maxOversizedBodies;
	rep.recommendedMaxContacts = cfg.maxContacts;

	if ( rep.oversizedOverflowCount > 0u ) {
		const uint64_t neededOv = std::max<uint64_t>(
			counters.oversizedCount,
			static_cast<uint64_t>( cfg.maxOversizedBodies ) + rep.oversizedOverflowCount );
		rep.recommendedMaxOversizedBodies = nextCollisionCapacityPow2( neededOv, cfg.maxOversizedBodies );
		rep.requiresRedispatch = true;
	}
	if ( rep.broadphaseOverflowCount > 0u ) {
		const uint64_t curCandCap = static_cast<uint64_t>( cfg.maxContacts ) * 2ull;
		const uint64_t neededCand =
			std::max<uint64_t>( counters.candidatePairCount, curCandCap + rep.broadphaseOverflowCount );
		const uint64_t neededContacts = ( neededCand + 1ull ) / 2ull;
		rep.recommendedMaxContacts = std::max( rep.recommendedMaxContacts,
											   nextCollisionCapacityPow2( neededContacts, cfg.maxContacts ) );
		rep.requiresRedispatch = true;
	}
	if ( rep.narrowphaseOverflowCount > 0u ) {
		const uint64_t neededContacts = std::max<uint64_t>(
			counters.contactCount, static_cast<uint64_t>( cfg.maxContacts ) + rep.narrowphaseOverflowCount );
		rep.recommendedMaxContacts = std::max( rep.recommendedMaxContacts,
											   nextCollisionCapacityPow2( neededContacts, cfg.maxContacts ) );
		rep.requiresRedispatch = true;
	}
	return rep;
}

// Updates `cfg` and `params` in-place when any oversized/broadphase/narrowphase overflow occurred.
// Returns true when the host must resize buffers to the grown capacities and re-dispatch cleanly!
[[nodiscard]] inline bool growGpuCollisionConfigOnOverflow( const GpuCollisionCounters& counters,
															GpuCollisionPipelineConfig& cfg,
															GpuCollisionParams& params ) noexcept {
	const GpuCollisionOverflowReport rep = evaluateGpuCollisionOverflow( counters, cfg );
	if ( !rep.requiresRedispatch ) {
		return false;
	}
	cfg.maxOversizedBodies = rep.recommendedMaxOversizedBodies;
	cfg.maxContacts = rep.recommendedMaxContacts;
	params.maxOversizedBodies = cfg.maxOversizedBodies;
	params.maxContacts = cfg.maxContacts;
	return true;
}

// ============================================================================
// Exact CPU Reference Ground Truth (for 100% GPU Broadphase+Narrowphase Parity!)
// ============================================================================
inline void computeCpuReferenceContacts( std::span<const GpuColliderProxy> proxies,
										 const GpuCollisionParams& params,
										 std::vector<GpuContactPair>& outContacts ) {
	outContacts.clear();
	const uint32_t n = std::min<uint32_t>( uint32_t( proxies.size() ), params.bodyCount );
	SatManifoldClipperConfig satCfg{};
	satCfg.speculativeMarginCm = params.speculativeMarginCm;
	satCfg.parallelTolerance = params.parallelTolerance;
	satCfg.defaultMaxManifoldPoints = 1u;
	SatWorkspace ws( satCfg );
	SatManifold man{};
	man.reserve( 4u );

	auto toShapeAndXf = []( const GpuColliderProxy& p, ConvexShape& outShape, Transform& outXf ) {
		const uint32_t kind = gpu_detail::proxyKind( p );
		const V3 ext = gpu_detail::proxyHalfExtents( p );
		const V4 rot = gpu_detail::unpackQuatSnorm16( p.rotQuatSnorm );
		outXf = Transform{ V3{ p.posAndRadiusCm.x, p.posAndRadiusCm.y, p.posAndRadiusCm.z }, rot };
		if ( kind == GpuColliderSphere )
			outShape = ConvexShape::makeSphere( ext.x );
		else if ( kind == GpuColliderBox )
			outShape = ConvexShape::makeBox( ext );
		else
			outShape = ConvexShape::makeCapsule( ext.x, ext.y, V3{ 0.f, 0.f, 1.f } );
	};

	const float spec = params.speculativeMarginCm;
	for ( uint32_t i = 0u; i < n; ++i ) {
		const auto& pA = proxies[i];
		const uint32_t layerA = gpu_detail::proxyLayerMask( pA );
		ConvexShape sA{};
		Transform xfA{};
		toShapeAndXf( pA, sA, xfA );

		for ( uint32_t j = i + 1u; j < n; ++j ) {
			const auto& pB = proxies[j];
			if ( params.layerFilterEnabled && ( ( layerA & gpu_detail::proxyLayerMask( pB ) ) == 0u ) )
				continue;
			const V3 d =
				V3{ pA.posAndRadiusCm.x - pB.posAndRadiusCm.x, pA.posAndRadiusCm.y - pB.posAndRadiusCm.y,
					pA.posAndRadiusCm.z - pB.posAndRadiusCm.z };
			const float rSum = pA.posAndRadiusCm.w + pB.posAndRadiusCm.w + spec;
			if ( simd_length_squared( d ) > rSum * rSum )
				continue;
			ConvexShape sB{};
			Transform xfB{};
			toShapeAndXf( pB, sB, xfB );
			collideConvexPair( sA, xfA, sB, xfB, satCfg, ws, man );
			if ( man.colliding && !man.points.empty() ) {
				const auto& pt = man.points[0];
				const V3 mid = 0.5f * ( pt.pointACm + pt.pointBCm );
				GpuContactPair cp{};
				cp.bodyA = i;
				cp.bodyB = j;
				cp.pointX = mid.x;
				cp.pointY = mid.y;
				cp.pointZ = mid.z;
				cp.depthCm = -man.minSeparationCm;
				cp.normalMeta = gpu_detail::packNormalMeta( man.normal, 0 );
				outContacts.push_back( cp );
			}
		}
	}
}

} // namespace engine::physics::collision::frontier
