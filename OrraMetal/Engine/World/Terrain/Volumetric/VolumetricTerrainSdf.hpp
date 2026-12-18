#pragma once
// Host C++20 Controller, Strict Config Loader, Sparse 16^3 Brick Pool Allocator,
// 18-Core CPU CSG & Lockstep Visual <-> Physics/IK Query Bridge for Volumetric SDF Terrain.

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <vector>

namespace engine::world::terrain::volumetric {

struct VolumetricTerrainSdfConfig {
	float voxelSizeCm = 25.0f;
	float narrowBandCm = 100.0f;
	uint32_t maxBricks = 1024u;
	uint32_t hashTableCapacity = 4096u;
	uint32_t maxExtractedVertices = 262144u;
	uint32_t maxExtractedTriangles = 524288u;
	int32_t portalOriginBrickX = -64;
	int32_t portalOriginBrickY = -64;
	uint32_t portalWidthBricks = 128u;
	uint32_t portalHeightBricks = 128u;
	float defaultSmoothBlendCm = 35.0f;
	uint32_t qefProjectionIterations = 3u;
	uint32_t bisectionIterations = 14u;
	float surfaceSearchHalfRangeCm = 800.0f;
	uint32_t defaultMaterialId = 1u;
	uint32_t cpuParallelChunk = 64u;

	[[nodiscard]] static engine::core::ConfigResult<VolumetricTerrainSdfConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		VolumetricTerrainSdfConfig c{};
		c.voxelSizeCm = r.requireFloat( "voxel_size_cm", 2.0f, 200.0f );
		c.narrowBandCm = r.requireFloat( "narrow_band_cm", 10.0f, 2000.0f );
		c.maxBricks = r.requireUint( "max_bricks", 16u, 65536u );
		c.hashTableCapacity = r.requireUint( "hash_table_capacity", 64u, 262144u );
		c.maxExtractedVertices = r.requireUint( "max_extracted_vertices", 1024u, 8388608u );
		c.maxExtractedTriangles = r.requireUint( "max_extracted_triangles", 1024u, 16777216u );
		c.portalOriginBrickX = r.requireInt( "portal_grid_origin_brick_x", -4096, 4096 );
		c.portalOriginBrickY = r.requireInt( "portal_grid_origin_brick_y", -4096, 4096 );
		c.portalWidthBricks = r.requireUint( "portal_grid_width_bricks", 8u, 1024u );
		c.portalHeightBricks = r.requireUint( "portal_grid_height_bricks", 8u, 1024u );
		c.defaultSmoothBlendCm = r.requireFloat( "default_smooth_blend_cm", 0.0f, 500.0f );
		c.qefProjectionIterations = r.requireUint( "qef_projection_iterations", 1u, 8u );
		c.bisectionIterations = r.requireUint( "bisection_iterations", 6u, 24u );
		c.surfaceSearchHalfRangeCm = r.requireFloat( "surface_search_half_range_cm", 50.0f, 10000.0f );
		c.defaultMaterialId = r.requireUint( "default_material_id", 0u, 15u );
		c.cpuParallelChunk = r.requireUint( "cpu_parallel_chunk", 1u, 4096u );
		if ( r.ok() && ( c.hashTableCapacity & ( c.hashTableCapacity - 1u ) ) != 0u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "hash_table_capacity",
					"hash_table_capacity must be a power of two" );
		}
		if ( r.ok() && c.hashTableCapacity < c.maxBricks * 2u ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "hash_table_capacity",
					"hash_table_capacity must be >= 2 * max_bricks for O(1) probing" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<VolumetricTerrainSdfConfig>( std::move( st ).error() );
		return engine::core::configOk<VolumetricTerrainSdfConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const VolumetricTerrainSdfConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<VolumetricTerrainSdfConfig>(
			"World/Terrain/Volumetric/VolumetricTerrainSdf" );
	}
};

struct VolumetricVramReport {
	size_t activeBricks = 0u;
	size_t allocatedBrickPoolBytes = 0u;
	size_t activeBrickBytes = 0u;
	size_t sparseBrickPoolBytes = 0u;
	size_t hashAndPortalBytes = 0u;
	size_t totalSparseBytes = 0u;
	size_t equivalentDenseVoxelBytes = 0u;
	double compressionRatio = 1.0;
};

class VolumetricTerrainSdfSystem {
	VolumetricTerrainSdfConfig cfg_{};
	std::vector<SdfBrickHashEntry> hashTable_{};
	std::vector<SdfBrickMeta> brickMeta_{};
	std::vector<uint16_t> brickPool_{};
	std::vector<uint32_t> portalMask_{};

	// Optional backing 2.5D heightfield for seamless heightfield-to-brick continuity.
	std::vector<float> heightfieldCm_{};
	float hfOriginXCm_ = -102400.0f;
	float hfOriginYCm_ = -102400.0f;
	float hfCellSizeCm_ = 100.0f;
	uint32_t hfWidth_ = 0u;
	uint32_t hfHeight_ = 0u;
	float hfBaseHeightCm_ = 0.0f;

	[[nodiscard]] bool isWithinPortal( int32_t bx, int32_t by ) const noexcept {
		const int32_t lx = bx - cfg_.portalOriginBrickX;
		const int32_t ly = by - cfg_.portalOriginBrickY;
		return lx >= 0 && ly >= 0 && uint32_t( lx ) < cfg_.portalWidthBricks &&
			   uint32_t( ly ) < cfg_.portalHeightBricks;
	}

	bool markPortalColumn( int32_t bx, int32_t by ) noexcept {
		if ( !isWithinPortal( bx, by ) || portalMask_.empty() )
			return false;
		const uint32_t lx = uint32_t( bx - cfg_.portalOriginBrickX );
		const uint32_t ly = uint32_t( by - cfg_.portalOriginBrickY );
		const uint32_t bitIdx = ly * cfg_.portalWidthBricks + lx;
		portalMask_[bitIdx >> 5u] |= ( 1u << ( bitIdx & 31u ) );
		return true;
	}

	void initializeBrickFromHeightfield( uint32_t slot, int32_t bx, int32_t by, int32_t bz ) noexcept {
		const SdfVolumeParams p = makeParams();
		const float* hfPtr = heightfieldCm_.empty() ? nullptr : heightfieldCm_.data();
		uint16_t* dst = brickPool_.data() + size_t( slot ) * kSdfBrickVoxels;
		const int32_t baseX = bx * int32_t( kSdfBrickDim );
		const int32_t baseY = by * int32_t( kSdfBrickDim );
		const int32_t baseZ = bz * int32_t( kSdfBrickDim );
		for ( uint32_t lz = 0u; lz < kSdfBrickDim; ++lz ) {
			const float wz = float( baseZ + int32_t( lz ) ) * p.voxelSizeCm;
			for ( uint32_t ly = 0u; ly < kSdfBrickDim; ++ly ) {
				const float wy = float( baseY + int32_t( ly ) ) * p.voxelSizeCm;
				for ( uint32_t lx = 0u; lx < kSdfBrickDim; ++lx ) {
					const float wx = float( baseX + int32_t( lx ) ) * p.voxelSizeCm;
					const float hCm = sampleSdfHeightfieldCm( p, hfPtr, wx, wy );
					dst[( lz << 8u ) + ( ly << 4u ) + lx] =
						packSdfVoxel( wz - hCm, p.defaultMaterialId, p.invNarrowBandCm );
				}
			}
		}
	}

public:
	// Default constructor is strictly lazy (0 B heap until reset() or first brick allocation).
	VolumetricTerrainSdfSystem() noexcept = default;
	explicit VolumetricTerrainSdfSystem( const VolumetricTerrainSdfConfig& cfg ) { reset( cfg ); }

	void reset( const VolumetricTerrainSdfConfig& cfg ) {
		cfg_ = cfg;
		hashTable_.assign( cfg_.hashTableCapacity, SdfBrickHashEntry{ 0, 0, 0, kInvalidSdfBrickSlot } );
		brickMeta_.clear();
		brickMeta_.reserve( cfg_.maxBricks );
		brickPool_.clear();
		const uint32_t totalCols = cfg_.portalWidthBricks * cfg_.portalHeightBricks;
		portalMask_.assign( ( totalCols + 31u ) / 32u, 0u );
	}

	void setFlatHeightfield( float baseHeightCm ) {
		heightfieldCm_.clear();
		hfWidth_ = 0u;
		hfHeight_ = 0u;
		hfBaseHeightCm_ = baseHeightCm;
	}

	bool setHeightfield( std::span<const float> heightsCm, uint32_t width, uint32_t height, float originXCm,
						 float originYCm, float cellSizeCm ) {
		const size_t required = size_t( width ) * size_t( height );
		if ( width == 0u || height == 0u || heightsCm.size() < required ) {
			return false;
		}
		hfWidth_ = width;
		hfHeight_ = height;
		hfOriginXCm_ = originXCm;
		hfOriginYCm_ = originYCm;
		hfCellSizeCm_ = std::max( 1.0f, cellSizeCm );
		heightfieldCm_.assign( heightsCm.begin(), heightsCm.begin() + static_cast<ptrdiff_t>( required ) );
		return true;
	}

	[[nodiscard]] const VolumetricTerrainSdfConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] uint32_t activeBrickCount() const noexcept { return uint32_t( brickMeta_.size() ); }
	[[nodiscard]] const std::vector<SdfBrickHashEntry>& hashTable() const noexcept { return hashTable_; }
	[[nodiscard]] const std::vector<SdfBrickMeta>& brickMeta() const noexcept { return brickMeta_; }
	[[nodiscard]] const std::vector<uint16_t>& brickPool() const noexcept { return brickPool_; }
	[[nodiscard]] std::vector<uint16_t>& mutableBrickPool() noexcept { return brickPool_; }
	[[nodiscard]] const std::vector<uint32_t>& portalMask() const noexcept { return portalMask_; }
	[[nodiscard]] const std::vector<float>& heightfieldCm() const noexcept { return heightfieldCm_; }

	[[nodiscard]] SdfVolumeParams makeParams() const noexcept {
		SdfVolumeParams p{};
		p.voxelSizeCm = cfg_.voxelSizeCm;
		p.invVoxelSizeCm = 1.0f / std::max( 1.0f, cfg_.voxelSizeCm );
		p.narrowBandCm = cfg_.narrowBandCm;
		p.invNarrowBandCm = 1.0f / std::max( 1.0f, cfg_.narrowBandCm );
		p.activeBrickCount = uint32_t( brickMeta_.size() );
		p.maxBricks = uint32_t( brickPool_.size() / kSdfBrickVoxels );
		p.hashTableMask = hashTable_.empty() ? 0u : ( uint32_t( hashTable_.size() ) - 1u );
		p.maxVertices = cfg_.maxExtractedVertices;
		p.maxTriangles = cfg_.maxExtractedTriangles;
		p.qefIterations = cfg_.qefProjectionIterations;
		p.bisectionIterations = cfg_.bisectionIterations;
		p.defaultMaterialId = cfg_.defaultMaterialId;
		p.hfOriginXCm = hfOriginXCm_;
		p.hfOriginYCm = hfOriginYCm_;
		p.hfCellSizeCm = hfCellSizeCm_;
		p.hfInvCellSizeCm = 1.0f / std::max( 1.0f, hfCellSizeCm_ );
		p.hfWidth = hfWidth_;
		p.hfHeight = hfHeight_;
		p.hfBaseHeightCm = hfBaseHeightCm_;
		p.searchHalfRangeCm = cfg_.surfaceSearchHalfRangeCm;
		p.portalOriginBrickX = cfg_.portalOriginBrickX;
		p.portalOriginBrickY = cfg_.portalOriginBrickY;
		p.portalWidthBricks = portalMask_.empty() ? 0u : cfg_.portalWidthBricks;
		p.portalHeightBricks = portalMask_.empty() ? 0u : cfg_.portalHeightBricks;
		return p;
	}

	// Allocates or retrieves the brick slot for (bx, by, bz), initializing new bricks seamlessly
	// from the backing 2.5D heightfield so untouched boundaries have 0.000 mm discontinuity.
	// Rejects out-of-portal brick coordinates so GPU Dual-Contouring and CPU/physics portalMask stay 100%
	// lockstep.
	[[nodiscard]] uint32_t ensureBrick( int32_t bx, int32_t by, int32_t bz ) {
		if ( !isWithinPortal( bx, by ) ) {
			return kInvalidSdfBrickSlot;
		}
		if ( hashTable_.empty() ) {
			reset( cfg_ );
		}
		const uint32_t mask = uint32_t( hashTable_.size() ) - 1u;
		uint32_t idx = hashSdfBrickCoord( bx, by, bz ) & mask;
		for ( uint32_t probe = 0u; probe < kMaxSdfHashProbes; ++probe ) {
			auto& e = hashTable_[idx];
			if ( e.brickSlot == kInvalidSdfBrickSlot ) {
				if ( brickMeta_.size() >= cfg_.maxBricks )
					return kInvalidSdfBrickSlot;
				const uint32_t slot = uint32_t( brickMeta_.size() );
				e = SdfBrickHashEntry{ bx, by, bz, slot };
				brickMeta_.push_back(
					SdfBrickMeta{ bx, by, bz, kSdfFlagActive | kSdfFlagDirty, 0u, 0u, 0u, 0u } );
				brickPool_.resize( size_t( slot + 1u ) * kSdfBrickVoxels, 0u );
				(void)markPortalColumn( bx, by );
				initializeBrickFromHeightfield( slot, bx, by, bz );
				return slot;
			}
			if ( e.bx == bx && e.by == by && e.bz == bz ) {
				brickMeta_[e.brickSlot].flags |= kSdfFlagDirty;
				return e.brickSlot;
			}
			idx = ( idx + 1u ) & mask;
		}
		return kInvalidSdfBrickSlot;
	}

	// Computes conservative world AABB of a CSG edit (including smooth blend & rim margin)
	// and allocates only the sparse 16^3 bricks intersecting it.
	std::vector<uint32_t> allocateBricksForEdit( const SdfCsgEdit& edit ) {
		const float margin =
			cfg_.narrowBandCm + std::max( 0.0f, edit.p1AndSmoothCm.w ) + cfg_.voxelSizeCm * 2.0f;
		VsdfF3 minCm{};
		VsdfF3 maxCm{};
		if ( edit.shapeKind == SdfShapeSphere ) {
			const float r = std::max( 1.0f, edit.p0AndRadiusCm.w ) + margin;
			minCm = VsdfF3{ edit.p0AndRadiusCm.x - r, edit.p0AndRadiusCm.y - r, edit.p0AndRadiusCm.z - r };
			maxCm = VsdfF3{ edit.p0AndRadiusCm.x + r, edit.p0AndRadiusCm.y + r, edit.p0AndRadiusCm.z + r };
		} else if ( edit.shapeKind == SdfShapeCapsule ) {
			const float r = std::max( 1.0f, edit.p0AndRadiusCm.w ) + margin;
			minCm = VsdfF3{ std::min( edit.p0AndRadiusCm.x, edit.p1AndSmoothCm.x ) - r,
							std::min( edit.p0AndRadiusCm.y, edit.p1AndSmoothCm.y ) - r,
							std::min( edit.p0AndRadiusCm.z, edit.p1AndSmoothCm.z ) - r };
			maxCm = VsdfF3{ std::max( edit.p0AndRadiusCm.x, edit.p1AndSmoothCm.x ) + r,
							std::max( edit.p0AndRadiusCm.y, edit.p1AndSmoothCm.y ) + r,
							std::max( edit.p0AndRadiusCm.z, edit.p1AndSmoothCm.z ) + r };
		} else if ( edit.shapeKind == SdfShapeCrater || edit.opKind == SdfOpBlastCrater ) {
			const float rXY =
				std::max( 10.0f, edit.p0AndRadiusCm.w ) + std::max( 0.0f, edit.craterParams.z ) + margin;
			const float rZDown = std::max( 5.0f, edit.craterParams.x ) + margin;
			const float rZUp = std::max( 5.0f, edit.craterParams.y ) + margin;
			minCm =
				VsdfF3{ edit.p0AndRadiusCm.x - rXY, edit.p0AndRadiusCm.y - rXY, edit.p0AndRadiusCm.z - rZDown };
			maxCm =
				VsdfF3{ edit.p0AndRadiusCm.x + rXY, edit.p0AndRadiusCm.y + rXY, edit.p0AndRadiusCm.z + rZUp };
		} else {
			const float ex = std::max( 1.0f, edit.p1AndSmoothCm.x ) + margin;
			const float ey = std::max( 1.0f, edit.p1AndSmoothCm.y ) + margin;
			const float ez = std::max( 1.0f, edit.p1AndSmoothCm.z ) + margin;
			minCm = VsdfF3{ edit.p0AndRadiusCm.x - ex, edit.p0AndRadiusCm.y - ey, edit.p0AndRadiusCm.z - ez };
			maxCm = VsdfF3{ edit.p0AndRadiusCm.x + ex, edit.p0AndRadiusCm.y + ey, edit.p0AndRadiusCm.z + ez };
		}

		const float invBrickSpan = 1.0f / ( cfg_.voxelSizeCm * float( kSdfBrickDim ) );
		const int32_t bxMin = int32_t( std::floor( minCm.x * invBrickSpan ) );
		const int32_t byMin = int32_t( std::floor( minCm.y * invBrickSpan ) );
		const int32_t bzMin = int32_t( std::floor( minCm.z * invBrickSpan ) );
		const int32_t bxMax = int32_t( std::floor( maxCm.x * invBrickSpan ) );
		const int32_t byMax = int32_t( std::floor( maxCm.y * invBrickSpan ) );
		const int32_t bzMax = int32_t( std::floor( maxCm.z * invBrickSpan ) );

		std::vector<uint32_t> touched{};
		for ( int32_t bz = bzMin; bz <= bzMax; ++bz ) {
			for ( int32_t by = byMin; by <= byMax; ++by ) {
				for ( int32_t bx = bxMin; bx <= bxMax; ++bx ) {
					const uint32_t slot = ensureBrick( bx, by, bz );
					if ( slot != kInvalidSdfBrickSlot )
						touched.push_back( slot );
				}
			}
		}
		return touched;
	}

	// Applies a 3D CSG edit directly on 18-core CPU (exact same math as Metal GPU kernel).
	void applyCsgEditCpu( const SdfCsgEdit& edit ) {
		const std::vector<uint32_t> slots = allocateBricksForEdit( edit );
		if ( slots.empty() )
			return;
		const SdfVolumeParams p = makeParams();
		engine::core::allCoreTeam().parallelForDeterministic( slots.size(), [&]( size_t i ) {
			const uint32_t slot = slots[i];
			const SdfBrickMeta meta = brickMeta_[slot];
			uint16_t* brick = brickPool_.data() + size_t( slot ) * kSdfBrickVoxels;
			const int32_t baseX = meta.bx * int32_t( kSdfBrickDim );
			const int32_t baseY = meta.by * int32_t( kSdfBrickDim );
			const int32_t baseZ = meta.bz * int32_t( kSdfBrickDim );
			for ( uint32_t lz = 0u; lz < kSdfBrickDim; ++lz ) {
				const float wz = float( baseZ + int32_t( lz ) ) * p.voxelSizeCm;
				for ( uint32_t ly = 0u; ly < kSdfBrickDim; ++ly ) {
					const float wy = float( baseY + int32_t( ly ) ) * p.voxelSizeCm;
					for ( uint32_t lx = 0u; lx < kSdfBrickDim; ++lx ) {
						const float wx = float( baseX + int32_t( lx ) ) * p.voxelSizeCm;
						const uint32_t idx = ( lz << 8u ) + ( ly << 4u ) + lx;
						const uint16_t prev = brick[idx];
						float d = unpackSdfDistanceCm( prev, p.narrowBandCm );
						uint32_t mat = unpackSdfMaterialId( prev );
						d = applySdfCsgEdit( d, VsdfF3{ wx, wy, wz }, edit, mat );
						brick[idx] = packSdfVoxel( d, mat, p.invNarrowBandCm );
					}
				}
			}
		} );
	}

	// Lockstep CPU query (identical math to GPU `queryAuthoritativeSurfaceBatchKernel`).
	[[nodiscard]] AuthoritativeSurfaceHit querySurfaceCpu( VsdfF3 probeWorldCm,
														   float deformNetCm = 0.0f ) const noexcept {
		const SdfVolumeParams p = makeParams();
		const float* hfPtr = heightfieldCm_.empty() ? nullptr : heightfieldCm_.data();
		return queryAuthoritativeSurface( p, hashTable_.data(), brickPool_.data(), portalMask_.data(), hfPtr,
										  probeWorldCm, deformNetCm );
	}

	// 18-core CPU batched Physics/IK surface query (zero heap allocations).
	void querySurfaceBatchCpu( std::span<const AuthoritativeSurfaceQuery> queries,
							   std::span<AuthoritativeSurfaceHit> outHits ) const {
		const size_t n = std::min( queries.size(), outHits.size() );
		if ( n == 0u )
			return;
		const SdfVolumeParams p = makeParams();
		const float* hfPtr = heightfieldCm_.empty() ? nullptr : heightfieldCm_.data();
		engine::core::allCoreTeam().parallelForDynamic( n, cfg_.cpuParallelChunk, [&]( size_t i ) {
			const auto q = queries[i].worldProbeAndDeformCm;
			outHits[i] = queryAuthoritativeSurface( p, hashTable_.data(), brickPool_.data(), portalMask_.data(),
													hfPtr, VsdfF3{ q.x, q.y, q.z }, q.w );
		} );
	}

	// Computes sparse VRAM footprint vs an equivalent dense 3D voxel world spanning (worldSpanX, worldSpanY,
	// worldSpanZ).
	[[nodiscard]] VolumetricVramReport computeVramReport( float worldSpanXCm, float worldSpanYCm,
														  float worldSpanZCm ) const noexcept {
		VolumetricVramReport rep{};
		rep.activeBricks = brickMeta_.size();
		rep.allocatedBrickPoolBytes = brickPool_.size() * sizeof( uint16_t );
		rep.activeBrickBytes = rep.activeBricks * kSdfBrickBytes;
		rep.sparseBrickPoolBytes = rep.allocatedBrickPoolBytes;
		rep.hashAndPortalBytes = hashTable_.size() * sizeof( SdfBrickHashEntry ) +
								 brickMeta_.size() * sizeof( SdfBrickMeta ) +
								 portalMask_.size() * sizeof( uint32_t );
		rep.totalSparseBytes = rep.sparseBrickPoolBytes + rep.hashAndPortalBytes;
		const double vx = std::ceil( double( worldSpanXCm ) / double( cfg_.voxelSizeCm ) );
		const double vy = std::ceil( double( worldSpanYCm ) / double( cfg_.voxelSizeCm ) );
		const double vz = std::ceil( double( worldSpanZCm ) / double( cfg_.voxelSizeCm ) );
		rep.equivalentDenseVoxelBytes = size_t( vx * vy * vz * double( sizeof( uint16_t ) ) );
		rep.compressionRatio = rep.totalSparseBytes > 0u
								   ? double( rep.equivalentDenseVoxelBytes ) / double( rep.totalSparseBytes )
								   : 1.0;
		return rep;
	}

	// Convenience builders for canonical 3D terrain edits.
	[[nodiscard]] static SdfCsgEdit makeHorizontalTunnel( VsdfF3 startCm, VsdfF3 endCm, float radiusCm,
														  float smoothBlendCm = 30.0f,
														  uint32_t materialId = 3u ) noexcept {
		SdfCsgEdit e{};
		e.p0AndRadiusCm = VsdfF4{ startCm.x, startCm.y, startCm.z, radiusCm };
		e.p1AndSmoothCm = VsdfF4{ endCm.x, endCm.y, endCm.z, smoothBlendCm };
		e.opKind = SdfOpSmoothSubtract;
		e.shapeKind = SdfShapeCapsule;
		e.materialId = materialId;
		return e;
	}

	[[nodiscard]] static SdfCsgEdit makeBlastCrater( VsdfF3 centerCm, float radiusCm, float depthCm,
													 float rimHeightCm, float rimWidthCm,
													 float smoothBlendCm = 25.0f,
													 uint32_t materialId = 4u ) noexcept {
		SdfCsgEdit e{};
		e.p0AndRadiusCm = VsdfF4{ centerCm.x, centerCm.y, centerCm.z, radiusCm };
		e.p1AndSmoothCm = VsdfF4{ radiusCm, radiusCm, depthCm, smoothBlendCm };
		e.craterParams = VsdfF4{ depthCm, rimHeightCm, rimWidthCm, smoothBlendCm * 0.8f };
		e.opKind = SdfOpBlastCrater;
		e.shapeKind = SdfShapeCrater;
		e.materialId = materialId;
		return e;
	}
};

} // namespace engine::world::terrain::volumetric
