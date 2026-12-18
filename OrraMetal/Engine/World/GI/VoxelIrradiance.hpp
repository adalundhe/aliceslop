#pragma once

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/World/GI/VoxelIrradiance.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace engine::world::gi {

// ============================================================================
// Decima Cascaded Multi-Ring Sparse 3D World Voxel Cache + 4-Key-Time GI &
// Hillaire 2020 Atmosphere Host Controller
//
// Stores ONLY physical surface properties (albedo, normal, translucency,
// opacity) inside sparse 8x8x8 bricks across two spatial cascades:
//   Cascade 0: high-resolution near-player architecture & foliage canopies
//   Cascade 1: wide city / horizon bounce & silhouette occlusion
// ============================================================================

struct VoxelCascadeConfig {
	simd_float3 originCm = { -1600.0f, -1600.0f, -200.0f };
	float voxelSizeCm = 50.0f;
	simd_uint3 brickDims = { 8u, 8u, 4u }; // total voxels = brickDims * 8
};

struct DynamicWeatherGiState {
	float overcast = 0.0f; // [0..1]
	float wetness = 0.0f;  // [0..1]
	simd_float3 overcastTint = { 0.72f, 0.80f, 0.92f };
	float ambientScale = 1.0f;
	simd_float3 dynamicLightningRgb = { 0.0f, 0.0f, 0.0f };
	float lightningActive = 0.0f; // [0..1]
	simd_float3 lightningDir = { 0.0f, 0.0f, 1.0f };
	float lightningDirectionality = 0.55f;
	float normalOffsetFrac = 0.25f;
	float glossyMaxDistCm = 1800.0f;
	float glossyStepScale = 0.75f;
	float glossySkyGain = 0.85f;
};

struct VoxelIrradianceConfig {
	VoxelCascadeConfig cascade0{};
	VoxelCascadeConfig cascade1{ { -6400.0f, -6400.0f, -800.0f }, 200.0f, { 8u, 8u, 4u } };
	uint32_t maxBricks = 1024u;
	DynamicWeatherGiState weather{};

	[[nodiscard]] static engine::core::ConfigResult<VoxelIrradianceConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		VoxelIrradianceConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		auto readCascade = []( engine::core::ConfigReader& c, VoxelCascadeConfig& dst ) {
			dst.originCm = c.requireVec3As<simd_float3>( "origin_cm", -1e7f, 1e7f );
			dst.voxelSizeCm = c.requireFloat( "voxel_size_cm", 1.f, 10000.f );
			const auto dims = c.requireIntVector( "brick_dims", 3u, 3u, 1, 64 );
			if ( dims.size() == 3u ) {
				dst.brickDims = simd_uint3{ static_cast<uint32_t>( dims[0] ), static_cast<uint32_t>( dims[1] ),
											static_cast<uint32_t>( dims[2] ) };
			}
		};
		r.requireObject( "cascade0", [&]( engine::core::ConfigReader& c ) { readCascade( c, cfg.cascade0 ); } );
		r.requireObject( "cascade1", [&]( engine::core::ConfigReader& c ) { readCascade( c, cfg.cascade1 ); } );
		cfg.maxBricks = r.requireUint( "max_bricks", 16u, 65536u );
		r.requireObject( "weather", [&]( engine::core::ConfigReader& w ) {
			cfg.weather.overcast = w.requireFloat( "overcast", 0.f, 1.f );
			cfg.weather.wetness = w.requireFloat( "wetness", 0.f, 1.f );
			cfg.weather.overcastTint = w.requireVec3As<simd_float3>( "overcast_tint", 0.f, 4.f );
			cfg.weather.ambientScale = w.requireFloat( "ambient_scale", 0.f, 8.f );
			cfg.weather.dynamicLightningRgb =
				w.requireVec3As<simd_float3>( "dynamic_lightning_rgb", 0.f, 100.f );
			cfg.weather.lightningActive = w.requireFloat( "lightning_active", 0.f, 1.f );
			cfg.weather.lightningDir = w.requireVec3As<simd_float3>( "lightning_dir", -1.f, 1.f );
			cfg.weather.lightningDirectionality = w.requireFloat( "lightning_directionality", 0.f, 1.f );
			cfg.weather.normalOffsetFrac = w.requireFloat( "normal_offset_frac", 0.f, 2.f );
			cfg.weather.glossyMaxDistCm = w.requireFloat( "glossy_max_dist_cm", 50.f, 100000.f );
			cfg.weather.glossyStepScale = w.requireFloat( "glossy_step_scale", 0.1f, 4.f );
			cfg.weather.glossySkyGain = w.requireFloat( "glossy_sky_gain", 0.f, 8.f );
		} );
		if ( auto status = r.finishStrict(); !status )
			return engine::core::configErr<VoxelIrradianceConfig>( std::move( status ).error() );
		return engine::core::configOk<VoxelIrradianceConfig>( cfg );
	}
};

struct KeyTimeLightingPreset {
	IrradianceKeyTime keyTime = kKeyTimeNoon;
	float hour = 12.0f;
	simd_float3 sunDir = { 0.18f, 0.12f, 0.976f };
	float sunIntensity = 22.0f;
	simd_float3 sunColor = { 1.0f, 0.97f, 0.92f };
	simd_float3 skyZenith = { 0.18f, 0.42f, 0.95f };
	simd_float3 skyHorizon = { 0.58f, 0.74f, 0.94f };
	float skyAmbientScale = 1.0f;
	float nightSkyFloor = 0.0f;
};

inline KeyTimeLightingPreset defaultKeyTimePreset( IrradianceKeyTime keyTime ) noexcept {
	auto norm3 = []( simd_float3 v ) noexcept {
		const float l = simd_length( v );
		return ( l > 1e-6f ) ? ( v / l ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	};
	switch ( keyTime ) {
		case kKeyTimeDawn:
			return { kKeyTimeDawn,
					 6.0f,
					 norm3( simd_float3{ 0.995f, 0.04f, 0.090f } ),
					 9.0f,
					 { 1.0f, 0.64f, 0.38f },
					 { 0.14f, 0.24f, 0.52f },
					 { 0.92f, 0.48f, 0.26f },
					 0.65f,
					 0.002f };
		case kKeyTimeNoon:
			return { kKeyTimeNoon,
					 12.0f,
					 norm3( simd_float3{ -0.30f, -0.10f, 0.948f } ),
					 26.0f,
					 { 1.0f, 0.97f, 0.92f },
					 { 0.20f, 0.48f, 1.05f },
					 { 0.62f, 0.78f, 0.96f },
					 1.0f,
					 0.0f };
		case kKeyTimeDusk:
			return { kKeyTimeDusk,
					 18.0f,
					 norm3( simd_float3{ -0.997f, 0.02f, 0.065f } ),
					 8.0f,
					 { 1.0f, 0.48f, 0.22f },
					 { 0.12f, 0.16f, 0.38f },
					 { 0.96f, 0.36f, 0.16f },
					 0.60f,
					 0.003f };
		case kKeyTimeNight:
		default:
			return { kKeyTimeNight,
					 0.0f,
					 norm3( simd_float3{ 0.35f, -0.40f, 0.847f } ),
					 1.2f,
					 { 0.58f, 0.72f, 1.0f },
					 { 0.015f, 0.025f, 0.055f },
					 { 0.030f, 0.045f, 0.080f },
					 0.25f,
					 0.008f };
	}
}

class VoxelCache {
	struct CascadeStorage {
		VoxelCascadeConfig cfg{};
		uint32_t tableOffset = 0u;
		uint32_t poolBaseBrick = 0u;
		uint32_t allocatedBricks = 0u;
		uint32_t maxBricks = 0u;
		uint32_t droppedBricksCount = 0u;
		uint32_t droppedGeometryCount = 0u;
		uint64_t droppedVoxelCount = 0ull;
		std::vector<uint32_t> brickTable;
		std::vector<uint8_t> overflowBrickMask;
		std::vector<VoxelCell> voxels;
	};

	std::array<CascadeStorage, kVoxelCascades> cascades{};
	std::vector<uint32_t> packedBrickTable;
	std::vector<VoxelCell> packedVoxelPool;
	std::vector<VoxelBrickSummary> packedSummaries;
	uint32_t totalDroppedGeometryCount = 0u;
	bool packedDirty = true;

	static uint32_t flatBrickIdx( const CascadeStorage& c, uint32_t bx, uint32_t by, uint32_t bz ) noexcept {
		return bx + c.cfg.brickDims.x * ( by + c.cfg.brickDims.y * bz );
	}

	static void computeAxisVoxelBounds( float minCoordCm, float maxCoordCm, float originCm, float voxelSizeCm,
										uint32_t gridDim, int32_t& outLo, int32_t& outHi ) noexcept {
		const float loF = ( minCoordCm - originCm ) / voxelSizeCm;
		const float hiF = ( maxCoordCm - originCm ) / voxelSizeCm;
		constexpr float kBoundaryEps = 1e-5f;
		int32_t rawLo = 0;
		int32_t rawHi = -1;
		if ( hiF - loF <= 2.0f * kBoundaryEps ) {
			// Zero-thickness (or sub-epsilon) sheet maps conservatively to the single voxel containing loF.
			rawLo = int32_t( std::floor( loF + kBoundaryEps ) );
			rawHi = rawLo;
		} else {
			// Voxel v covers half-open [v, v + 1): overlaps open interior (loF, hiF) iff
			// v >= floor(loF) and v <= ceil(hiF) - 1, preserving exact thickness on grid-aligned slabs.
			rawLo = int32_t( std::floor( loF + kBoundaryEps ) );
			rawHi = std::max( rawLo, int32_t( std::ceil( hiF - kBoundaryEps ) ) - 1 );
		}
		outLo = std::max<int32_t>( 0, rawLo );
		outHi = std::min<int32_t>( int32_t( gridDim ) - 1, rawHi );
	}

	uint32_t ensureBrick( CascadeStorage& c, uint32_t bx, uint32_t by, uint32_t bz ) {
		const uint32_t idx = flatBrickIdx( c, bx, by, bz );
		uint32_t& slot = c.brickTable[idx];
		if ( slot != kVoxelEmptyBrick )
			return slot;
		if ( c.allocatedBricks >= c.maxBricks ) {
			if ( idx < c.overflowBrickMask.size() && c.overflowBrickMask[idx] == 0u ) {
				c.overflowBrickMask[idx] = 1u;
				++c.droppedBricksCount;
			}
			return kVoxelEmptyBrick;
		}
		slot = c.allocatedBricks++;
		const size_t need = size_t( c.allocatedBricks ) * kVoxelBrickVolume;
		if ( c.voxels.capacity() < need ) {
			const size_t grow = std::min<size_t>( size_t( c.maxBricks ) * kVoxelBrickVolume,
												  std::max<size_t>( need, c.voxels.capacity() * 2u ) );
			c.voxels.reserve( grow );
		}
		c.voxels.resize( need, VoxelCell{} );
		packedDirty = true;
		return slot;
	}

	// Returns false only when a voxel inside the cascade is dropped due to brick pool exhaustion.
	bool writeVoxel( CascadeStorage& c, uint32_t vx, uint32_t vy, uint32_t vz, const VoxelCell& cell ) {
		const uint32_t bx = vx >> 3u;
		const uint32_t by = vy >> 3u;
		const uint32_t bz = vz >> 3u;
		if ( bx >= c.cfg.brickDims.x || by >= c.cfg.brickDims.y || bz >= c.cfg.brickDims.z )
			return true;
		const uint32_t brickId = ensureBrick( c, bx, by, bz );
		if ( brickId == kVoxelEmptyBrick ) {
			++c.droppedVoxelCount;
			return false;
		}
		const uint32_t lx = vx & 7u;
		const uint32_t ly = vy & 7u;
		const uint32_t lz = vz & 7u;
		c.voxels[size_t( brickId ) * kVoxelBrickVolume + lx + ( ly << 3u ) + ( lz << 6u )] = cell;
		packedDirty = true;
		return true;
	}

	// Precomputed triangle SAT planes & 9 edge-cross axes for O(1) per-voxel overlap tests.
	struct TriSatPrecomp {
		simd_float3 v0, v1, v2;
		simd_float3 n;
		float planeD;
		float planeR;
		simd_float3 axes[9];
		float axisRad[9];
		bool axisActive[9];
		float axisMin[9];
		float axisMax[9];

		static TriSatPrecomp build( simd_float3 a, simd_float3 b, simd_float3 c, float halfVox ) noexcept {
			TriSatPrecomp p{};
			p.v0 = a;
			p.v1 = b;
			p.v2 = c;
			const simd_float3 e0 = b - a;
			const simd_float3 e1 = c - b;
			const simd_float3 e2 = a - c;
			p.n = simd_cross( e0, e1 );
			p.planeD = simd_dot( p.n, a );
			p.planeR = halfVox * ( std::abs( p.n.x ) + std::abs( p.n.y ) + std::abs( p.n.z ) ) + 1e-4f;

			const simd_float3 edges[3] = { e0, e1, e2 };
			const simd_float3 card[3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
			int k = 0;
			for ( int ei = 0; ei < 3; ++ei ) {
				for ( int ai = 0; ai < 3; ++ai, ++k ) {
					const simd_float3 ax = simd_cross( edges[ei], card[ai] );
					p.axes[k] = ax;
					const float len2 = simd_dot( ax, ax );
					p.axisActive[k] = ( len2 >= 1e-10f );
					if ( p.axisActive[k] ) {
						const float p0 = simd_dot( a, ax );
						const float p1 = simd_dot( b, ax );
						const float p2 = simd_dot( c, ax );
						p.axisMin[k] = std::min( p0, std::min( p1, p2 ) );
						p.axisMax[k] = std::max( p0, std::max( p1, p2 ) );
						p.axisRad[k] =
							halfVox * ( std::abs( ax.x ) + std::abs( ax.y ) + std::abs( ax.z ) ) + 1e-4f;
					}
				}
			}
			return p;
		}

		bool overlaps( simd_float3 center ) const noexcept {
			if ( std::abs( planeD - simd_dot( n, center ) ) > planeR )
				return false;
			for ( int k = 0; k < 9; ++k ) {
				if ( !axisActive[k] )
					continue;
				const float cProj = simd_dot( center, axes[k] );
				if ( axisMin[k] - cProj > axisRad[k] || axisMax[k] - cProj < -axisRad[k] )
					return false;
			}
			return true;
		}
	};

	void repackIfDirty() {
		if ( !packedDirty )
			return;
		size_t totalTable = 0u;
		size_t totalVoxels = 0u;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			totalTable += cascades[ci].brickTable.size();
			totalVoxels += cascades[ci].voxels.size();
		}
		packedBrickTable.resize( std::max<size_t>( totalTable, 1u ) );
		packedVoxelPool.resize( std::max<size_t>( totalVoxels, kVoxelBrickVolume ) );

		size_t tableOff = 0u;
		size_t voxOff = 0u;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			auto& c = cascades[ci];
			c.tableOffset = uint32_t( tableOff );
			c.poolBaseBrick = uint32_t( voxOff / kVoxelBrickVolume );
			if ( !c.brickTable.empty() ) {
				std::memcpy( packedBrickTable.data() + tableOff, c.brickTable.data(),
							 c.brickTable.size() * sizeof( uint32_t ) );
				tableOff += c.brickTable.size();
			}
			if ( !c.voxels.empty() ) {
				std::memcpy( packedVoxelPool.data() + voxOff, c.voxels.data(),
							 c.voxels.size() * sizeof( VoxelCell ) );
				voxOff += c.voxels.size();
			}
		}
		if ( totalTable == 0u )
			packedBrickTable[0] = kVoxelEmptyBrick;
		if ( totalVoxels == 0u )
			std::memset( packedVoxelPool.data(), 0, kVoxelBrickVolume * sizeof( VoxelCell ) );

		rebuildSummariesInternal();
		packedDirty = false;
	}

	void rebuildSummariesInternal() {
		const uint32_t totalBricks = uint32_t( packedVoxelPool.size() / kVoxelBrickVolume );
		packedSummaries.resize( totalBricks );
		const auto* pool = packedVoxelPool.data();
		auto* summaries = packedSummaries.data();

		auto summarizeBrick = [pool, summaries]( uint32_t b ) noexcept {
			const VoxelCell* cells = pool + size_t( b ) * kVoxelBrickVolume;
			float albR = 0.0f, albG = 0.0f, albB = 0.0f;
			float trR = 0.0f, trG = 0.0f, trB = 0.0f;
			float nX = 0.0f, nY = 0.0f, nZ = 0.0f;
			float opSum = 0.0f;
			float trStrSum = 0.0f;
			uint32_t occ = 0u;
			uint32_t occMaskLo = 0u;
			uint32_t occMaskHi = 0u;
			constexpr float kInv255 = 1.0f / 255.0f;
			constexpr float kInvSnorm = 1.0f / 32767.0f;

			for ( uint32_t i = 0u; i < kVoxelBrickVolume; ++i ) {
				const uint32_t packedAO = cells[i].albedoOpacity;
				const uint32_t opByte = packedAO >> 24u;
				if ( opByte > 12u ) {
					const float op = float( opByte ) * kInv255;
					const float w = op * kInv255;
					albR += float( packedAO & 255u ) * w;
					albG += float( ( packedAO >> 8u ) & 255u ) * w;
					albB += float( ( packedAO >> 16u ) & 255u ) * w;
					opSum += op;

					const uint32_t packedTS = cells[i].translucencyStrength;
					const uint32_t tsByte = packedTS >> 24u;
					if ( tsByte != 0u ) {
						const float ts = float( tsByte ) * kInv255;
						const float tw = ts * kInv255;
						trR += float( packedTS & 255u ) * tw;
						trG += float( ( packedTS >> 8u ) & 255u ) * tw;
						trB += float( ( packedTS >> 16u ) & 255u ) * tw;
						trStrSum += ts;
					}

					const float nw = op * kInvSnorm;
					nX += float( cells[i].nx ) * nw;
					nY += float( cells[i].ny ) * nw;
					nZ += float( cells[i].nz ) * nw;
					++occ;
					const uint32_t subBit = ( ( i & 7u ) >> 1u ) | ( ( ( ( i >> 3u ) & 7u ) >> 1u ) << 2u ) |
											( ( ( i >> 6u ) >> 1u ) << 4u );
					if ( subBit < 32u )
						occMaskLo |= ( 1u << subBit );
					else
						occMaskHi |= ( 1u << ( subBit - 32u ) );
				}
			}

			VoxelBrickSummary s{};
			if ( occ > 0u && opSum > 1e-4f ) {
				const float invOp = 1.0f / opSum;
				const float occFrac = std::clamp( opSum * ( 1.0f / float( kVoxelBrickVolume ) ), 0.0f, 1.0f );
				const float invTr = ( trStrSum > 1e-4f ) ? ( 1.0f / trStrSum ) : 0.0f;
				const float avgTrStr = std::clamp( trStrSum / float( occ ), 0.0f, 1.0f );
				const float nLen2 = nX * nX + nY * nY + nZ * nZ;
				float avgNx = 0.0f, avgNy = 0.0f, avgNz = 1.0f;
				if ( nLen2 > 1e-8f ) {
					const float invN = 1.0f / std::sqrt( nLen2 );
					avgNx = nX * invN;
					avgNy = nY * invN;
					avgNz = nZ * invN;
				}
				s.avgAlbedoOpacity = packVoxelRgba8( albR * invOp, albG * invOp, albB * invOp, occFrac );
				s.avgTranslucency = packVoxelRgba8( trR * invTr, trG * invTr, trB * invTr, avgTrStr );
				s.avgNx = packSnorm16( avgNx );
				s.avgNy = packSnorm16( avgNy );
				s.avgNz = packSnorm16( avgNz );
				s.occupiedCount = uint16_t( occ );
				s.occMaskLo = occMaskLo;
				s.occMaskHi = occMaskHi;
			} else {
				s.avgNz = 32767;
			}
			summaries[b] = s;
		};

		if ( totalBricks >= 256u ) {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				totalBricks, 16u, [&]( size_t begin, size_t end, uint32_t ) noexcept {
					for ( uint32_t b = uint32_t( begin ); b < uint32_t( end ); ++b )
						summarizeBrick( b );
				} );
		} else {
			for ( uint32_t b = 0u; b < totalBricks; ++b )
				summarizeBrick( b );
		}
	}

	void ensureConfigured() {
		if ( cascades[0].brickTable.empty() ) {
			VoxelCascadeConfig c0{};
			c0.originCm = { -1600.0f, -1600.0f, -200.0f };
			c0.voxelSizeCm = 50.0f;
			c0.brickDims = { 8u, 8u, 4u };

			VoxelCascadeConfig c1{};
			c1.originCm = { -6400.0f, -6400.0f, -800.0f };
			c1.voxelSizeCm = 200.0f;
			c1.brickDims = { 8u, 8u, 4u };
			configure( c0, c1 );
		}
	}

public:
	// Default constructor is strictly lazy (0 B heap until configure() or first voxelization).
	VoxelCache() noexcept = default;

	void configure( const VoxelCascadeConfig& nearCascade, const VoxelCascadeConfig& wideCascade,
					uint32_t maxBricksPerCascade = 1024u ) {
		const VoxelCascadeConfig cfgs[kVoxelCascades] = { nearCascade, wideCascade };
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			auto& c = cascades[ci];
			c.cfg = cfgs[ci];
			c.allocatedBricks = 0u;
			c.maxBricks = std::max( maxBricksPerCascade, 1u );
			c.droppedBricksCount = 0u;
			c.droppedGeometryCount = 0u;
			c.droppedVoxelCount = 0ull;
			const size_t totalSlots = size_t( c.cfg.brickDims.x ) * c.cfg.brickDims.y * c.cfg.brickDims.z;
			c.brickTable.assign( totalSlots, kVoxelEmptyBrick );
			c.overflowBrickMask.assign( totalSlots, 0u );
			c.voxels.clear();
		}
		totalDroppedGeometryCount = 0u;
		packedDirty = true;
	}

	// Incremental AABB voxelization across all overlapping cascades (never bakes light!).
	void voxelizeBox( simd_float3 minCm, simd_float3 maxCm, simd_float3 albedo,
					  simd_float3 translucencyRgb = { 0.0f, 0.0f, 0.0f }, float opacity = 1.0f,
					  float translucencyStrength = 0.0f, uint16_t flags = kVoxelFlagNone,
					  simd_float3 explicitNormal = { 0.0f, 0.0f, 0.0f } ) {
		ensureConfigured();
		if ( maxCm.x < minCm.x || maxCm.y < minCm.y || maxCm.z < minCm.z )
			return;
		const bool hasExplicitN = ( simd_length_squared( explicitNormal ) > 1e-4f );
		const simd_float3 fixedN =
			hasExplicitN ? simd_normalize( explicitNormal ) : simd_float3{ 0.0f, 0.0f, 1.0f };
		const simd_float3 boxCenter = 0.5f * ( minCm + maxCm );
		const simd_float3 invBoxHalf =
			1.0f / simd_max( 0.5f * ( maxCm - minCm ), simd_float3{ 1.0f, 1.0f, 1.0f } );

		VoxelCell baseCell{};
		baseCell.albedoOpacity = packVoxelRgba8( albedo.x, albedo.y, albedo.z, opacity );
		baseCell.translucencyStrength =
			packVoxelRgba8( translucencyRgb.x, translucencyRgb.y, translucencyRgb.z, translucencyStrength );
		baseCell.nx = packSnorm16( fixedN.x );
		baseCell.ny = packSnorm16( fixedN.y );
		baseCell.nz = packSnorm16( fixedN.z );
		baseCell.flags = flags;

		bool anyCascadeDropped = false;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			auto& c = cascades[ci];
			const float vs = c.cfg.voxelSizeCm;
			const simd_uint3 vDims = c.cfg.brickDims * kVoxelBrickDim;
			int32_t x0 = 0, x1 = -1;
			int32_t y0 = 0, y1 = -1;
			int32_t z0 = 0, z1 = -1;
			computeAxisVoxelBounds( minCm.x, maxCm.x, c.cfg.originCm.x, vs, vDims.x, x0, x1 );
			computeAxisVoxelBounds( minCm.y, maxCm.y, c.cfg.originCm.y, vs, vDims.y, y0, y1 );
			computeAxisVoxelBounds( minCm.z, maxCm.z, c.cfg.originCm.z, vs, vDims.z, z0, z1 );
			if ( x0 > x1 || y0 > y1 || z0 > z1 )
				continue;

			bool cascadeDropped = false;
			for ( int32_t vz = z0; vz <= z1; ++vz ) {
				const float relZ =
					( c.cfg.originCm.z + ( float( vz ) + 0.5f ) * vs - boxCenter.z ) * invBoxHalf.z;
				const float absZ = std::abs( relZ );
				const uint32_t bz = uint32_t( vz ) >> 3u;
				const uint32_t lzOff = ( uint32_t( vz ) & 7u ) << 6u;
				for ( int32_t vy = y0; vy <= y1; ++vy ) {
					const float relY =
						( c.cfg.originCm.y + ( float( vy ) + 0.5f ) * vs - boxCenter.y ) * invBoxHalf.y;
					const float absY = std::abs( relY );
					const uint32_t by = uint32_t( vy ) >> 3u;
					const uint32_t lyzOff = lzOff + ( ( uint32_t( vy ) & 7u ) << 3u );
					uint32_t curBx = 0xFFFFFFFFu;
					VoxelCell* brickPtr = nullptr;
					for ( int32_t vx = x0; vx <= x1; ++vx ) {
						const uint32_t bx = uint32_t( vx ) >> 3u;
						if ( bx != curBx ) {
							curBx = bx;
							const uint32_t bid = ensureBrick( c, bx, by, bz );
							brickPtr = ( bid != kVoxelEmptyBrick )
										   ? ( c.voxels.data() + size_t( bid ) * kVoxelBrickVolume )
										   : nullptr;
						}
						if ( !brickPtr ) {
							++c.droppedVoxelCount;
							cascadeDropped = true;
							continue;
						}
						VoxelCell cell = baseCell;
						if ( !hasExplicitN ) {
							const float relX =
								( c.cfg.originCm.x + ( float( vx ) + 0.5f ) * vs - boxCenter.x ) * invBoxHalf.x;
							const float absX = std::abs( relX );
							if ( absX >= absY && absX >= absZ ) {
								cell.nx = relX >= 0.0f ? 32767 : -32767;
								cell.ny = 0;
								cell.nz = 0;
							} else if ( absY >= absZ ) {
								cell.nx = 0;
								cell.ny = relY >= 0.0f ? 32767 : -32767;
								cell.nz = 0;
							} else {
								cell.nx = 0;
								cell.ny = 0;
								cell.nz = relZ >= 0.0f ? 32767 : -32767;
							}
						}
						brickPtr[lyzOff + ( uint32_t( vx ) & 7u )] = cell;
					}
				}
			}
			if ( cascadeDropped ) {
				++c.droppedGeometryCount;
				anyCascadeDropped = true;
			}
			packedDirty = true;
		}
		if ( anyCascadeDropped )
			++totalDroppedGeometryCount;
	}

	// Incremental conservative 3D triangle voxelization (static architecture / terrain meshes).
	void voxelizeTriangle( simd_float3 v0, simd_float3 v1, simd_float3 v2, simd_float3 albedo,
						   simd_float3 translucencyRgb = { 0.0f, 0.0f, 0.0f }, float opacity = 1.0f,
						   float translucencyStrength = 0.0f, uint16_t flags = kVoxelFlagNone ) {
		ensureConfigured();
		const simd_float3 rawN = simd_cross( v1 - v0, v2 - v0 );
		const float len = simd_length( rawN );
		if ( len < 1e-6f )
			return;
		const simd_float3 n = rawN / len;
		const simd_float3 triMin = simd_min( v0, simd_min( v1, v2 ) );
		const simd_float3 triMax = simd_max( v0, simd_max( v1, v2 ) );

		VoxelCell cell{};
		cell.albedoOpacity = packVoxelRgba8( albedo.x, albedo.y, albedo.z, opacity );
		cell.translucencyStrength =
			packVoxelRgba8( translucencyRgb.x, translucencyRgb.y, translucencyRgb.z, translucencyStrength );
		cell.nx = packSnorm16( n.x );
		cell.ny = packSnorm16( n.y );
		cell.nz = packSnorm16( n.z );
		cell.flags = flags;

		bool anyCascadeDropped = false;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			auto& c = cascades[ci];
			const float vs = c.cfg.voxelSizeCm;
			const float invVs = 1.0f / vs;
			const simd_uint3 vDims = c.cfg.brickDims * kVoxelBrickDim;
			const simd_float3 loF = ( triMin - c.cfg.originCm ) * invVs;
			const simd_float3 hiF = ( triMax - c.cfg.originCm ) * invVs;
			const int32_t x0 = std::max<int32_t>( 0, int32_t( std::floor( loF.x ) ) );
			const int32_t y0 = std::max<int32_t>( 0, int32_t( std::floor( loF.y ) ) );
			const int32_t z0 = std::max<int32_t>( 0, int32_t( std::floor( loF.z ) ) );
			const int32_t x1 = std::min<int32_t>( int32_t( vDims.x ) - 1, int32_t( std::floor( hiF.x ) ) );
			const int32_t y1 = std::min<int32_t>( int32_t( vDims.y ) - 1, int32_t( std::floor( hiF.y ) ) );
			const int32_t z1 = std::min<int32_t>( int32_t( vDims.z ) - 1, int32_t( std::floor( hiF.z ) ) );
			if ( x0 > x1 || y0 > y1 || z0 > z1 )
				continue;
			bool cascadeDropped = false;
			const TriSatPrecomp sat = TriSatPrecomp::build( v0, v1, v2, vs * 0.5f );
			for ( int32_t vz = z0; vz <= z1; ++vz ) {
				const float cz = c.cfg.originCm.z + ( float( vz ) + 0.5f ) * vs;
				for ( int32_t vy = y0; vy <= y1; ++vy ) {
					const float cy = c.cfg.originCm.y + ( float( vy ) + 0.5f ) * vs;
					for ( int32_t vx = x0; vx <= x1; ++vx ) {
						const float cx = c.cfg.originCm.x + ( float( vx ) + 0.5f ) * vs;
						if ( sat.overlaps( simd_float3{ cx, cy, cz } ) ) {
							if ( !writeVoxel( c, uint32_t( vx ), uint32_t( vy ), uint32_t( vz ), cell ) )
								cascadeDropped = true;
						}
					}
				}
			}
			if ( cascadeDropped ) {
				++c.droppedGeometryCount;
				anyCascadeDropped = true;
			}
		}
		if ( anyCascadeDropped )
			++totalDroppedGeometryCount;
	}

	// Incremental translucent foliage canopy voxelization (radial leaf normals + green transmission).
	void voxelizeFoliageCanopy( simd_float3 centerCm, float radiusCm, simd_float3 albedo,
								simd_float3 translucencyRgb, float opacity = 0.72f,
								float translucencyStrength = 0.85f ) {
		ensureConfigured();
		if ( radiusCm <= 0.0f )
			return;
		const float r2 = radiusCm * radiusCm;
		const simd_float3 minCm = centerCm - simd_float3{ radiusCm, radiusCm, radiusCm };
		const simd_float3 maxCm = centerCm + simd_float3{ radiusCm, radiusCm, radiusCm };
		VoxelCell baseCell{};
		baseCell.albedoOpacity = packVoxelRgba8( albedo.x, albedo.y, albedo.z, opacity );
		baseCell.translucencyStrength =
			packVoxelRgba8( translucencyRgb.x, translucencyRgb.y, translucencyRgb.z, translucencyStrength );
		baseCell.flags = kVoxelFlagFoliage;

		bool anyCascadeDropped = false;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			auto& c = cascades[ci];
			const float vs = c.cfg.voxelSizeCm;
			const simd_uint3 vDims = c.cfg.brickDims * kVoxelBrickDim;
			int32_t x0 = 0, x1 = -1;
			int32_t y0 = 0, y1 = -1;
			int32_t z0 = 0, z1 = -1;
			computeAxisVoxelBounds( minCm.x, maxCm.x, c.cfg.originCm.x, vs, vDims.x, x0, x1 );
			computeAxisVoxelBounds( minCm.y, maxCm.y, c.cfg.originCm.y, vs, vDims.y, y0, y1 );
			computeAxisVoxelBounds( minCm.z, maxCm.z, c.cfg.originCm.z, vs, vDims.z, z0, z1 );
			if ( x0 > x1 || y0 > y1 || z0 > z1 )
				continue;
			bool cascadeDropped = false;
			for ( int32_t vz = z0; vz <= z1; ++vz ) {
				const float dz = c.cfg.originCm.z + ( float( vz ) + 0.5f ) * vs - centerCm.z;
				const float dz2 = dz * dz;
				if ( dz2 > r2 )
					continue;
				for ( int32_t vy = y0; vy <= y1; ++vy ) {
					const float dy = c.cfg.originCm.y + ( float( vy ) + 0.5f ) * vs - centerCm.y;
					const float dyz2 = dy * dy + dz2;
					if ( dyz2 > r2 )
						continue;
					for ( int32_t vx = x0; vx <= x1; ++vx ) {
						const float dx = c.cfg.originCm.x + ( float( vx ) + 0.5f ) * vs - centerCm.x;
						const float d2 = dx * dx + dyz2;
						if ( d2 > r2 )
							continue;
						VoxelCell cell = baseCell;
						if ( d2 > 1e-8f ) {
							const float invL = 1.0f / std::sqrt( d2 );
							cell.nx = packSnorm16( dx * invL );
							cell.ny = packSnorm16( dy * invL );
							cell.nz = packSnorm16( dz * invL );
						} else {
							cell.nx = 0;
							cell.ny = 0;
							cell.nz = 32767;
						}
						if ( !writeVoxel( c, uint32_t( vx ), uint32_t( vy ), uint32_t( vz ), cell ) )
							cascadeDropped = true;
					}
				}
			}
			if ( cascadeDropped ) {
				++c.droppedGeometryCount;
				anyCascadeDropped = true;
			}
		}
		if ( anyCascadeDropped )
			++totalDroppedGeometryCount;
	}

	// Incremental terrain heightfield surface voxelization across overlapping cascades.
	void voxelizeHeightfield( simd_float2 originXYCm, simd_float2 spanXYCm, const float* heightsCm,
							  uint32_t width, uint32_t height, simd_float3 albedo ) {
		ensureConfigured();
		if ( !heightsCm || width < 2u || height < 2u || spanXYCm.x <= 0.0f || spanXYCm.y <= 0.0f )
			return;
		const float invSpanX = 1.0f / spanXYCm.x;
		const float invSpanY = 1.0f / spanXYCm.y;
		const float maxU = float( width - 1u );
		const float maxV = float( height - 1u );
		const uint32_t packedAlb = packVoxelRgba8( albedo.x, albedo.y, albedo.z, 1.0f );
		auto sampleH = [&]( float wx, float wy ) noexcept -> float {
			const float u = std::clamp( ( wx - originXYCm.x ) * invSpanX, 0.0f, 1.0f ) * maxU;
			const float v = std::clamp( ( wy - originXYCm.y ) * invSpanY, 0.0f, 1.0f ) * maxV;
			const uint32_t x0 = std::min( uint32_t( u ), width - 2u );
			const uint32_t y0 = std::min( uint32_t( v ), height - 2u );
			const float fx = u - float( x0 );
			const float fy = v - float( y0 );
			const float* row0 = heightsCm + size_t( y0 ) * width + x0;
			const float* row1 = row0 + width;
			const float h0 = row0[0] + ( row0[1] - row0[0] ) * fx;
			const float h1 = row1[0] + ( row1[1] - row1[0] ) * fx;
			return h0 + ( h1 - h0 ) * fy;
		};
		bool anyCascadeDropped = false;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			auto& c = cascades[ci];
			const float vs = c.cfg.voxelSizeCm;
			const float invVs = 1.0f / vs;
			const float twoVs = 2.0f * vs;
			const simd_uint3 vDims = c.cfg.brickDims * kVoxelBrickDim;
			const uint32_t vy0 = uint32_t( std::max<int32_t>(
				0, int32_t( std::ceil( ( originXYCm.y - c.cfg.originCm.y ) * invVs - 0.5f ) ) ) );
			const uint32_t vy1 = std::min<uint32_t>(
				vDims.y, uint32_t( std::max<int32_t>(
							 0, int32_t( std::floor( ( originXYCm.y + spanXYCm.y - c.cfg.originCm.y ) * invVs -
													 0.5f ) ) +
									1 ) ) );
			const uint32_t vx0 = uint32_t( std::max<int32_t>(
				0, int32_t( std::ceil( ( originXYCm.x - c.cfg.originCm.x ) * invVs - 0.5f ) ) ) );
			const uint32_t vx1 = std::min<uint32_t>(
				vDims.x, uint32_t( std::max<int32_t>(
							 0, int32_t( std::floor( ( originXYCm.x + spanXYCm.x - c.cfg.originCm.x ) * invVs -
													 0.5f ) ) +
									1 ) ) );
			bool cascadeDropped = false;
			for ( uint32_t vy = vy0; vy < vy1; ++vy ) {
				const float wy = c.cfg.originCm.y + ( float( vy ) + 0.5f ) * vs;
				for ( uint32_t vx = vx0; vx < vx1; ++vx ) {
					const float wx = c.cfg.originCm.x + ( float( vx ) + 0.5f ) * vs;
					const float h = sampleH( wx, wy );
					const int32_t vz = int32_t( std::floor( ( h - c.cfg.originCm.z ) * invVs ) );
					if ( vz < 0 || vz >= int32_t( vDims.z ) )
						continue;
					const float nxF = sampleH( wx - vs, wy ) - sampleH( wx + vs, wy );
					const float nyF = sampleH( wx, wy - vs ) - sampleH( wx, wy + vs );
					const float invLen = 1.0f / std::sqrt( nxF * nxF + nyF * nyF + twoVs * twoVs );
					VoxelCell cell{};
					cell.albedoOpacity = packedAlb;
					cell.nx = packSnorm16( nxF * invLen );
					cell.ny = packSnorm16( nyF * invLen );
					cell.nz = packSnorm16( twoVs * invLen );
					cell.flags = kVoxelFlagTerrain;
					if ( !writeVoxel( c, vx, vy, uint32_t( vz ), cell ) )
						cascadeDropped = true;
				}
			}
			if ( cascadeDropped ) {
				++c.droppedGeometryCount;
				anyCascadeDropped = true;
			}
		}
		if ( anyCascadeDropped )
			++totalDroppedGeometryCount;
	}

	uint32_t allocatedBrickCount( uint32_t cascadeIdx ) const noexcept {
		return ( cascadeIdx < kVoxelCascades ) ? cascades[cascadeIdx].allocatedBricks : 0u;
	}

	uint32_t totalBrickSlotCount( uint32_t cascadeIdx ) const noexcept {
		return ( cascadeIdx < kVoxelCascades ) ? uint32_t( cascades[cascadeIdx].brickTable.size() ) : 0u;
	}

	// Explicit brick-pool overflow telemetry (unique dropped bricks, primitives, and voxels).
	uint32_t droppedBricksCount( uint32_t cascadeIdx ) const noexcept {
		return ( cascadeIdx < kVoxelCascades ) ? cascades[cascadeIdx].droppedBricksCount : 0u;
	}

	uint32_t droppedBricksCount() const noexcept {
		uint32_t total = 0u;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci )
			total += cascades[ci].droppedBricksCount;
		return total;
	}

	uint32_t droppedGeometryCount( uint32_t cascadeIdx ) const noexcept {
		return ( cascadeIdx < kVoxelCascades ) ? cascades[cascadeIdx].droppedGeometryCount : 0u;
	}

	uint32_t droppedGeometryCount() const noexcept { return totalDroppedGeometryCount; }

	uint64_t droppedVoxelCount( uint32_t cascadeIdx ) const noexcept {
		return ( cascadeIdx < kVoxelCascades ) ? cascades[cascadeIdx].droppedVoxelCount : 0ull;
	}

	uint64_t droppedVoxelCount() const noexcept {
		uint64_t total = 0ull;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci )
			total += cascades[ci].droppedVoxelCount;
		return total;
	}

	bool hasBrickOverflow() const noexcept {
		return droppedBricksCount() > 0u || droppedVoxelCount() > 0ull;
	}

	// Fraction of bricks that are empty/unallocated across both cascades (higher = sparser).
	float sparsityRatio() const noexcept {
		uint64_t totalSlots = 0u, allocSlots = 0u;
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			totalSlots += cascades[ci].brickTable.size();
			allocSlots += cascades[ci].allocatedBricks;
		}
		return ( totalSlots > 0u ) ? ( 1.0f - float( allocSlots ) / float( totalSlots ) ) : 0.0f;
	}

	const std::vector<uint32_t>& brickTable() {
		repackIfDirty();
		return packedBrickTable;
	}

	const std::vector<VoxelCell>& voxelPool() {
		repackIfDirty();
		return packedVoxelPool;
	}

	const std::vector<VoxelBrickSummary>& brickSummaries() {
		repackIfDirty();
		return packedSummaries;
	}

	std::array<VoxelCascadeDesc, kVoxelCascades> cascadeDescs() {
		repackIfDirty();
		std::array<VoxelCascadeDesc, kVoxelCascades> out{};
		for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci ) {
			const auto& c = cascades[ci];
			out[ci].originVoxelSizeCm = simd_make_float4( c.cfg.originCm, c.cfg.voxelSizeCm );
			out[ci].brickDimsOffset =
				simd_uint4{ c.cfg.brickDims.x, c.cfg.brickDims.y, c.cfg.brickDims.z, c.tableOffset };
			out[ci].poolMeta = simd_uint4{ c.poolBaseBrick, c.allocatedBricks, c.maxBricks, ci };
		}
		return out;
	}
};

// Builds Hillaire 2020 physical Earth Rayleigh / Mie / Ozone atmospheric scattering parameters.
inline AtmosphereLutParams makeAtmosphereLutParams( const KeyTimeLightingPreset& preset,
													simd_float3 cameraPosKm, simd_float4x4 invViewProj,
													float weatherTurbidity = 1.0f,
													float aerialMaxDistKm = 32.0f ) noexcept {
	AtmosphereLutParams p{};
	p.invViewProj = invViewProj;
	p.cameraPosKm = simd_make_float4( cameraPosKm, std::max( aerialMaxDistKm, 1.0f ) );
	const float len = simd_length( preset.sunDir );
	const simd_float3 sDir = ( len > 1e-6f ) ? ( preset.sunDir / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	p.sunDirIntensity = simd_make_float4( sDir, preset.sunIntensity );
	p.sunColor = simd_make_float4( preset.sunColor, preset.nightSkyFloor );
	p.planetRadiiKm = simd_float4{ 6360.0f, 6460.0f, 8.0f, 1.2f };
	p.rayleighScatterKm = simd_float4{ 5.802e-3f, 13.558e-3f, 33.1e-3f, 25.0f };
	p.mieScatterExtG = simd_float4{ 3.996e-3f, 4.40e-3f, 0.80f, 15.0f };
	p.ozoneAbsorbWeather = simd_float4{ 0.650e-3f, 1.881e-3f, 0.085e-3f, std::max( weatherTurbidity, 0.25f ) };
	p.groundAlbedoMulti = simd_float4{ 0.28f, 0.25f, 0.22f, 1.0f };
	p.skyLutMeta = simd_float4{ float( kAtmoSkyViewW ), float( kAtmoSkyViewH ), float( kAtmoAerialDim ),
								std::max( cameraPosKm.z, 0.002f ) };
	return p;
}

inline VoxelRelightParams makeVoxelRelightParams( VoxelCache& cache, const KeyTimeLightingPreset& preset,
												  simd_float3 probeOriginCm, float probePitchCm,
												  simd_uint3 probeDims, uint32_t bounceIndex = 0u,
												  bool useSkyViewLut = true ) {
	VoxelRelightParams p{};
	const auto descs = cache.cascadeDescs();
	for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci )
		p.cascades[ci] = descs[ci];
	p.probeOriginPitchCm = simd_make_float4( probeOriginCm, std::max( probePitchCm, 10.0f ) );
	p.probeDimsBounce = simd_uint4{ probeDims.x, probeDims.y, probeDims.z, bounceIndex };
	const float len = simd_length( preset.sunDir );
	const simd_float3 sDir = ( len > 1e-6f ) ? ( preset.sunDir / len ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	p.sunDirIntensity = simd_make_float4( sDir, preset.sunIntensity );
	p.sunColor = simd_make_float4( preset.sunColor, preset.skyAmbientScale );
	p.skyZenithColor = simd_make_float4( preset.skyZenith, float( preset.keyTime ) );
	p.skyHorizonColor = simd_make_float4( preset.skyHorizon, 0.85f );
	p.rayConfig = simd_float4{ 4800.0f, 4800.0f, 1.15f, useSkyViewLut ? 1.0f : 0.0f };
	p.groundColorTime = simd_float4{ 0.16f, 0.15f, 0.14f, preset.hour };
	return p;
}

inline IrradianceSampleParams makeIrradianceSampleParams( VoxelCache& cache, simd_float3 probeOriginCm,
														  float probePitchCm, simd_uint3 probeDims,
														  float timeOfDayHours,
														  const DynamicWeatherGiState& weather = {} ) {
	IrradianceSampleParams p{};
	const auto descs = cache.cascadeDescs();
	for ( uint32_t ci = 0u; ci < kVoxelCascades; ++ci )
		p.cascades[ci] = descs[ci];
	p.probeOriginPitchCm = simd_make_float4( probeOriginCm, std::max( probePitchCm, 10.0f ) );
	p.probeDimsFlags = simd_uint4{ probeDims.x, probeDims.y, probeDims.z, 0u };
	p.timeWeather = simd_float4{ timeOfDayHours, std::clamp( weather.overcast, 0.0f, 1.0f ),
								 std::clamp( weather.wetness, 0.0f, 1.0f ), weather.normalOffsetFrac };
	p.dynamicLightningRgb =
		simd_make_float4( weather.dynamicLightningRgb, std::clamp( weather.lightningActive, 0.0f, 1.0f ) );
	const float lLen = simd_length( weather.lightningDir );
	const simd_float3 lDir =
		( lLen > 1e-6f ) ? ( weather.lightningDir / lLen ) : simd_float3{ 0.0f, 0.0f, 1.0f };
	p.lightningDirBias = simd_make_float4( lDir, std::clamp( weather.lightningDirectionality, 0.0f, 1.0f ) );
	p.overcastTint = simd_make_float4( weather.overcastTint, weather.ambientScale );
	p.glossyConfig =
		simd_float4{ weather.glossyMaxDistCm, weather.glossyStepScale, weather.glossySkyGain, 0.0f };
	return p;
}

// Helper for dispatching relightVoxelIrradianceCoop (1 SIMD-group = 32 lanes per probe, 4 probes per 128-thread
// TG).
inline uint32_t voxelRelightCoopThreadgroupCount( simd_uint3 probeDims, uint32_t probesPerTg = 4u ) noexcept {
	const uint32_t totalProbes = probeDims.x * probeDims.y * probeDims.z;
	const uint32_t p = std::max( probesPerTg, 1u );
	return ( totalProbes + p - 1u ) / p;
}

} // namespace engine::world::gi
