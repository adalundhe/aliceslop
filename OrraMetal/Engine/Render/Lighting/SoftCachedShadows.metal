// ============================================================================
// PCSS Contact-Hardening Soft Shadows, Cached Virtual Shadow Map (VSM)
// Physical Page Renderer, Colored Beer-Lambert Transmissive Shadow Map,
// and 4-Harmonic Fejer-Monotonic Fourier Opacity Maps (FOM) Compute Kernels
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_SOFT_CACHED_SHADOWS_H
#include "SoftCachedShadows.h"
#endif

using namespace metal;
using namespace engine::render::lighting;

#ifdef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
using ShadowLiquidSpeciesRecord = engine::physics::thermo::LiquidSpeciesGpu;
constant uint32_t kShadowLiquidSpeciesCount = engine::physics::thermo::kLiquidSpeciesBuiltinCount;
#else
struct ShadowLiquidSpeciesRecord {
	float4 blocks[12];
};
static_assert( sizeof( ShadowLiquidSpeciesRecord ) == 192,
			   "ShadowLiquidSpeciesRecord must match 192 B LiquidSpeciesGpu" );
constant uint32_t kShadowLiquidSpeciesCount = 14u;
#endif

namespace shadow_detail {

// Evaluates minimum front depth of an opaque box/sphere or procedural decay-perforated caster at UV.
inline float evalOpaqueCasterDepth( float2 uv, ShadowCasterGpu c ) {
	const float2 d = uv - c.uvCenterHalfExt.xy;
	const float2 he = max( c.uvCenterHalfExt.zw, float2( 1e-5f ) );
	if ( c.typeFlagsMask.x == kShadowCasterOpaqueBox ) {
		if ( fabs( d.x ) <= he.x && fabs( d.y ) <= he.y ) {
			return c.depthAndMeta.x;
		}
		return 1.0f;
	}
	if ( c.typeFlagsMask.x == kShadowCasterOpaqueSphere ) {
		const float2 q = d / he;
		const float r2 = dot( q, q );
		if ( r2 <= 1.0f ) {
			const float zMid = 0.5f * ( c.depthAndMeta.x + c.depthAndMeta.y );
			const float zRad = 0.5f * ( c.depthAndMeta.y - c.depthAndMeta.x );
			return zMid - zRad * sqrt( max( 1.0f - r2, 0.0f ) );
		}
		return 1.0f;
	}
	if ( c.typeFlagsMask.x == kShadowCasterDecayPerforated &&
		 ( c.typeFlagsMask.y & kShadowCasterFlagUseDecayAtlas ) == 0u ) {
		const float solidOpacity = ( c.colorOrSigmaRgb.z > 0.0f ) ? c.colorOrSigmaRgb.z : 1.0f;
		if ( solidOpacity >= 0.99f && fabs( d.x ) <= he.x && fabs( d.y ) <= he.y ) {
			const float2 localUv = clamp( d / ( 2.0f * he ) + 0.5f, float2( 0.0f ), float2( 1.0f ) );
			const uint32_t seed = uint32_t( max( c.colorOrSigmaRgb.y, 0.0f ) + 0.5f );
			const float perf =
				shadowEvalDecayPerforationMask( localUv, c.colorOrSigmaRgb.x, c.depthAndMeta.z, seed );
			const float cutoutThresh =
				clamp( ( c.depthAndMeta.w > 1e-4f ) ? c.depthAndMeta.w : 0.45f, 0.05f, 0.95f );
			// Perforated hole lets direct light leak cleanly through the shadow caster.
			if ( perf >= cutoutThresh ) {
				return 1.0f;
			}
			return c.depthAndMeta.x;
		}
		return 1.0f;
	}
	return 1.0f;
}

inline void resolveLiquidCasterOptics( ShadowCasterGpu c, device const ShadowLiquidSpeciesRecord* liquidSpecies,
									   thread float3& outSigmaRgb, thread float& outTurbidity,
									   thread float& outIor ) {
	outSigmaRgb = max( c.colorOrSigmaRgb.xyz, float3( 0.0f ) );
	outTurbidity = max( c.colorOrSigmaRgb.w, 0.0f );
	outIor = 1.333f;
	if ( c.depthAndMeta.w >= 0.5f && liquidSpecies != nullptr ) {
		const uint32_t rawIdx = uint32_t( c.depthAndMeta.w - 0.5f );
		const uint32_t spIdx = min( rawIdx, kShadowLiquidSpeciesCount - 1u );
		const ShadowLiquidSpeciesRecord sp = liquidSpecies[spIdx];
#ifdef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
		outIor = ( sp.ior589 > 1.0f ) ? sp.ior589 : 1.333f;
		if ( c.colorOrSigmaRgb.x < 0.0f ) {
			outSigmaRgb = max( sp.absorptionFreshRgbLoad.xyz, float3( 0.0f ) );
		}
		if ( c.colorOrSigmaRgb.w < 0.0f ) {
			outTurbidity = max( sp.turbidityScatterM, 0.0f );
		}
#else
		outIor = ( sp.blocks[4].x > 1.0f ) ? sp.blocks[4].x : 1.333f;
		if ( c.colorOrSigmaRgb.x < 0.0f ) {
			outSigmaRgb = max( sp.blocks[5].xyz, float3( 0.0f ) );
		}
		if ( c.colorOrSigmaRgb.w < 0.0f ) {
			outTurbidity = max( sp.blocks[4].z, 0.0f );
		}
#endif
	}
}

inline ShadowGridCell fetchShadowGridCell( float2 uv, constant ShadowGridHeader& gridHdr,
										   device const ShadowGridCell* gridCells ) {
	const uint32_t gDim = gridHdr.excludedFomAndMeta.z;
	if ( gDim == 0u || gridCells == nullptr ) {
		ShadowGridCell fallback;
		fallback.offset = 0u;
		fallback.count = kShadowGridCellOverflowFlag;
		return fallback;
	}
	const float2 clamped = clamp( uv, float2( 0.0f ), float2( 0.999999f ) );
	const uint2 c = min( uint2( clamped * float( gDim ) ), uint2( gDim - 1u ) );
	return gridCells[c.y * gDim + c.x];
}

// Decodes a 16-bit physical page index [0..65534] into (basePx, arraySlice) within the multi-slice
// MTLTextureType2DArray VSM physical pool (supports 16,384..65,534+ physical pages without hitting
// Metal's 16,384-texel 2D texture dimension ceiling!).
inline void decodeVsmPhysPageCoord( uint32_t physPage, uint32_t slicePagesX, uint32_t slicePagesY,
									uint32_t pDim, thread uint2& outBasePx, thread uint32_t& outSlice ) {
	const uint32_t sx = max( slicePagesX, 1u );
	const uint32_t sy = max( slicePagesY, 1u );
	const uint32_t pagesPerSlice = sx * sy;
	outSlice = physPage / pagesPerSlice;
	const uint32_t inSlice = physPage - outSlice * pagesPerSlice;
	outBasePx = uint2( ( inSlice % sx ) * pDim, ( inSlice / sx ) * pDim );
}

// Reads a 2x2 texel footprint from a resident VSM physical page slice, clamped strictly within page bounds.
inline float4 readVsmPage2x2( uint16_t physPage, float2 localFrac, uint32_t pDim, uint32_t slicePagesX,
							  uint32_t slicePagesY, texture2d_array<float, access::read> vsmPool,
							  thread float2& outFrac ) {
	uint2 basePx = uint2( 0u );
	uint32_t slice = 0u;
	decodeVsmPhysPageCoord( uint32_t( physPage ), slicePagesX, slicePagesY, pDim, basePx, slice );
	if ( slice >= vsmPool.get_array_size() ) {
		outFrac = float2( 0.0f );
		return float4( 1.0f );
	}
	const float2 fPos = localFrac * float( pDim ) - 0.5f;
	const int2 p0 = int2( floor( fPos ) );
	outFrac = clamp( fPos - float2( p0 ), float2( 0.0f ), float2( 1.0f ) );
	const int2 maxLocal = int2( int32_t( pDim ) - 1 );
	const uint2 c00 = basePx + uint2( clamp( p0 + int2( 0, 0 ), int2( 0 ), maxLocal ) );
	const uint2 c10 = basePx + uint2( clamp( p0 + int2( 1, 0 ), int2( 0 ), maxLocal ) );
	const uint2 c01 = basePx + uint2( clamp( p0 + int2( 0, 1 ), int2( 0 ), maxLocal ) );
	const uint2 c11 = basePx + uint2( clamp( p0 + int2( 1, 1 ), int2( 0 ), maxLocal ) );
	return float4( vsmPool.read( c00, slice ).r, vsmPool.read( c10, slice ).r, vsmPool.read( c01, slice ).r,
				   vsmPool.read( c11, slice ).r );
}

inline float4 readVsmCoarse2x2( float2 clampedUv, uint32_t cDim, texture2d<float, access::read> vsmCoarseTex,
								thread float2& outFrac ) {
	const float2 fPos = clampedUv * float( cDim ) - 0.5f;
	const int2 p0 = int2( floor( fPos ) );
	outFrac = clamp( fPos - float2( p0 ), float2( 0.0f ), float2( 1.0f ) );
	const int2 maxCoord = int2( int32_t( cDim ) - 1 );
	const uint2 c00 = uint2( clamp( p0 + int2( 0, 0 ), int2( 0 ), maxCoord ) );
	const uint2 c10 = uint2( clamp( p0 + int2( 1, 0 ), int2( 0 ), maxCoord ) );
	const uint2 c01 = uint2( clamp( p0 + int2( 0, 1 ), int2( 0 ), maxCoord ) );
	const uint2 c11 = uint2( clamp( p0 + int2( 1, 1 ), int2( 0 ), maxCoord ) );
	return float4( vsmCoarseTex.read( c00 ).r, vsmCoarseTex.read( c10 ).r, vsmCoarseTex.read( c01 ).r,
				   vsmCoarseTex.read( c11 ).r );
}

inline float evalBilinearPcf2x2( float4 d2x2, float2 frac, float cmpDepth ) {
	const float v00 = ( cmpDepth <= d2x2.x ) ? 1.0f : 0.0f;
	const float v10 = ( cmpDepth <= d2x2.y ) ? 1.0f : 0.0f;
	const float v01 = ( cmpDepth <= d2x2.z ) ? 1.0f : 0.0f;
	const float v11 = ( cmpDepth <= d2x2.w ) ? 1.0f : 0.0f;
	return mix( mix( v00, v10, frac.x ), mix( v01, v11, frac.x ), frac.y );
}

// Sentinel-safe 2x2 bilinear depth filter: never blends empty 1.0f background depth with blocker depth.
inline float evalBilinearDepth2x2( float4 d2x2, float2 frac ) {
	const float w00 = ( 1.0f - frac.x ) * ( 1.0f - frac.y );
	const float w10 = frac.x * ( 1.0f - frac.y );
	const float w01 = ( 1.0f - frac.x ) * frac.y;
	const float w11 = frac.x * frac.y;
	float occW = 0.0f;
	float occSum = 0.0f;
	if ( d2x2.x < 0.9999f ) {
		occW += w00;
		occSum += w00 * d2x2.x;
	}
	if ( d2x2.y < 0.9999f ) {
		occW += w10;
		occSum += w10 * d2x2.y;
	}
	if ( d2x2.z < 0.9999f ) {
		occW += w01;
		occSum += w01 * d2x2.z;
	}
	if ( d2x2.w < 0.9999f ) {
		occW += w11;
		occSum += w11 * d2x2.w;
	}
	return ( occW >= 0.5f ) ? ( occSum / occW ) : 1.0f;
}

inline bool vsmPageResident( VsmPageTableEntry e ) {
	return ( e.dynamicPhysPage != kVsmInvalidPage ) || ( e.staticPhysPage != kVsmInvalidPage );
}

// Smooth transition margin [0..1] into the coarse VSM fallback near resident/non-resident page borders,
// eliminating hard 16x resolution cliffs when stepping across a non-resident VSM page boundary.
inline float vsmCoarseBorderBlend( uint2 vPage, float2 localFrac, uint32_t vDim,
								   device const VsmPageTableEntry* pageTable ) {
	const float kMargin = 0.125f;
	float w = 0.0f;
	if ( localFrac.x < kMargin && vPage.x > 0u ) {
		if ( !vsmPageResident( pageTable[vPage.y * vDim + ( vPage.x - 1u )] ) ) {
			w = max( w, 1.0f - smoothstep( 0.0f, kMargin, localFrac.x ) );
		}
	} else if ( localFrac.x > ( 1.0f - kMargin ) && ( vPage.x + 1u ) < vDim ) {
		if ( !vsmPageResident( pageTable[vPage.y * vDim + ( vPage.x + 1u )] ) ) {
			w = max( w, 1.0f - smoothstep( 0.0f, kMargin, 1.0f - localFrac.x ) );
		}
	}
	if ( localFrac.y < kMargin && vPage.y > 0u ) {
		if ( !vsmPageResident( pageTable[( vPage.y - 1u ) * vDim + vPage.x] ) ) {
			w = max( w, 1.0f - smoothstep( 0.0f, kMargin, localFrac.y ) );
		}
	} else if ( localFrac.y > ( 1.0f - kMargin ) && ( vPage.y + 1u ) < vDim ) {
		if ( !vsmPageResident( pageTable[( vPage.y + 1u ) * vDim + vPage.x] ) ) {
			w = max( w, 1.0f - smoothstep( 0.0f, kMargin, 1.0f - localFrac.y ) );
		}
	}
	return w;
}

inline float blendFineCoarseDepth( float fineDepth, float coarseDepth, float coarseW ) {
	if ( coarseW <= 1e-4f ) {
		return fineDepth;
	}
	const bool fineOcc = ( fineDepth < 0.9999f );
	const bool coarseOcc = ( coarseDepth < 0.9999f );
	if ( fineOcc && coarseOcc ) {
		return mix( fineDepth, coarseDepth, coarseW );
	}
	if ( fineOcc ) {
		return ( ( 1.0f - coarseW ) >= 0.5f ) ? fineDepth : 1.0f;
	}
	if ( coarseOcc ) {
		return ( coarseW >= 0.5f ) ? coarseDepth : 1.0f;
	}
	return 1.0f;
}

// Reads shadow depth from the dynamically scaled multi-slice VSM physical page pool via the 8-byte page table.
// Uses sentinel-safe 2x2 bilinear filtering clamped within resident physical pages and a smooth
// transition margin into the always-resident coarsest-mip VSM atlas (zero hard 16x cliffs!).
inline float sampleVsmDepth( float2 uv, constant ShadowUniforms& u, device const VsmPageTableEntry* pageTable,
							 constant ShadowGridHeader& gridHdr, texture2d_array<float, access::read> vsmPool,
							 texture2d<float, access::read> vsmCoarseTex ) {
	const float2 clamped = clamp( uv, float2( 0.0f ), float2( 0.99999f ) );
	const uint32_t vDim = u.vsmDims.x;
	const uint32_t pDim = u.vsmDims.y;
	const uint32_t slicePagesX = u.vsmDims.z;
	const uint32_t slicePagesY = u.vsmDims.w;

	const float2 vCoord = clamped * float( vDim );
	const uint2 vPage = min( uint2( vCoord ), uint2( vDim - 1u ) );
	const float2 localFrac = fract( vCoord );
	const bool hasCoarse = ( gridHdr.coarseAndOverflow.y != 0u );

	const VsmPageTableEntry entry = pageTable[vPage.y * vDim + vPage.x];
	if ( entry.dynamicPhysPage != kVsmInvalidPage ) {
		float2 frac = float2( 0.0f );
		const float fineDepth = evalBilinearDepth2x2(
			readVsmPage2x2( entry.dynamicPhysPage, localFrac, pDim, slicePagesX, slicePagesY, vsmPool, frac ),
			frac );
		if ( hasCoarse ) {
			const float coarseW = vsmCoarseBorderBlend( vPage, localFrac, vDim, pageTable );
			if ( coarseW > 1e-4f ) {
				float2 cFrac = float2( 0.0f );
				const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
				const float coarseDepth = evalBilinearDepth2x2(
					readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac );
				return blendFineCoarseDepth( fineDepth, coarseDepth, coarseW );
			}
		}
		return fineDepth;
	}

	if ( entry.staticPhysPage != kVsmInvalidPage ) {
		float2 frac = float2( 0.0f );
		const float fineDepth = evalBilinearDepth2x2(
			readVsmPage2x2( entry.staticPhysPage, localFrac, pDim, slicePagesX, slicePagesY, vsmPool, frac ),
			frac );
		if ( hasCoarse ) {
			if ( ( entry.flags & kVsmPageFallbackCoarse ) != 0u ) {
				float2 cFrac = float2( 0.0f );
				const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
				const float coarseDepth = evalBilinearDepth2x2(
					readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac );
				return min( fineDepth, coarseDepth );
			}
			const float coarseW = vsmCoarseBorderBlend( vPage, localFrac, vDim, pageTable );
			if ( coarseW > 1e-4f ) {
				float2 cFrac = float2( 0.0f );
				const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
				const float coarseDepth = evalBilinearDepth2x2(
					readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac );
				return blendFineCoarseDepth( fineDepth, coarseDepth, coarseW );
			}
		}
		return fineDepth;
	}

	if ( hasCoarse ) {
		float2 cFrac = float2( 0.0f );
		const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
		return evalBilinearDepth2x2( readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac );
	}
	return 1.0f;
}

// Evaluates 2x2 bilinear PCF shadow visibility inside resident VSM pages (clamped safely within page bounds)
// with a C1 smooth transition margin when stepping into the coarse VSM fallback atlas.
inline float sampleVsmPcf( float2 uv, float cmpDepth, constant ShadowUniforms& u,
						   device const VsmPageTableEntry* pageTable, constant ShadowGridHeader& gridHdr,
						   texture2d_array<float, access::read> vsmPool,
						   texture2d<float, access::read> vsmCoarseTex ) {
	const float2 clamped = clamp( uv, float2( 0.0f ), float2( 0.99999f ) );
	const uint32_t vDim = u.vsmDims.x;
	const uint32_t pDim = u.vsmDims.y;
	const uint32_t slicePagesX = u.vsmDims.z;
	const uint32_t slicePagesY = u.vsmDims.w;

	const float2 vCoord = clamped * float( vDim );
	const uint2 vPage = min( uint2( vCoord ), uint2( vDim - 1u ) );
	const float2 localFrac = fract( vCoord );
	const bool hasCoarse = ( gridHdr.coarseAndOverflow.y != 0u );

	const VsmPageTableEntry entry = pageTable[vPage.y * vDim + vPage.x];
	if ( entry.dynamicPhysPage != kVsmInvalidPage ) {
		float2 frac = float2( 0.0f );
		const float fineVis = evalBilinearPcf2x2(
			readVsmPage2x2( entry.dynamicPhysPage, localFrac, pDim, slicePagesX, slicePagesY, vsmPool, frac ),
			frac, cmpDepth );
		if ( hasCoarse ) {
			const float coarseW = vsmCoarseBorderBlend( vPage, localFrac, vDim, pageTable );
			if ( coarseW > 1e-4f ) {
				float2 cFrac = float2( 0.0f );
				const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
				const float coarseVis = evalBilinearPcf2x2(
					readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac, cmpDepth );
				return mix( fineVis, coarseVis, coarseW );
			}
		}
		return fineVis;
	}

	if ( entry.staticPhysPage != kVsmInvalidPage ) {
		float2 frac = float2( 0.0f );
		const float fineVis = evalBilinearPcf2x2(
			readVsmPage2x2( entry.staticPhysPage, localFrac, pDim, slicePagesX, slicePagesY, vsmPool, frac ),
			frac, cmpDepth );
		if ( hasCoarse ) {
			if ( ( entry.flags & kVsmPageFallbackCoarse ) != 0u ) {
				float2 cFrac = float2( 0.0f );
				const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
				const float coarseVis = evalBilinearPcf2x2(
					readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac, cmpDepth );
				return min( fineVis, coarseVis );
			}
			const float coarseW = vsmCoarseBorderBlend( vPage, localFrac, vDim, pageTable );
			if ( coarseW > 1e-4f ) {
				float2 cFrac = float2( 0.0f );
				const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
				const float coarseVis = evalBilinearPcf2x2(
					readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac, cmpDepth );
				return mix( fineVis, coarseVis, coarseW );
			}
		}
		return fineVis;
	}

	if ( hasCoarse ) {
		float2 cFrac = float2( 0.0f );
		const uint32_t cDim = max( gridHdr.excludedFomAndMeta.w, 1u );
		return evalBilinearPcf2x2( readVsmCoarse2x2( clamped, cDim, vsmCoarseTex, cFrac ), cFrac, cmpDepth );
	}
	return 1.0f;
}

inline float fomSinc( float x ) {
	const float ax = fabs( x );
	return ( ax > 1e-4f ) ? ( sin( x ) / x ) : ( 1.0f - x * x * ( 1.0f / 6.0f ) );
}

// Fast per-pixel deterministic rotation angle in [0, 2*pi) for Vogel disk jitter.
inline float ignAngle( uint32_t seed ) {
	uint32_t x = seed * 747796405u + 2891336453u;
	x = ( ( x >> ( ( x >> 28u ) + 4u ) ) ^ x ) * 277803737u;
	x = ( x >> 22u ) ^ x;
	return float( x & 0xFFFFu ) * ( 6.28318530718f / 65536.0f );
}

inline bool casterExcludesReceiver( ShadowCasterGpu c, uint2 receiverMask ) {
	return ( ( c.typeFlagsMask.z & receiverMask.x ) | ( c.typeFlagsMask.w & receiverMask.y ) ) != 0u;
}

inline float evalFilteredOpaqueDepth( float2 uv, uint2 receiverMask, uint32_t casterCount,
									  device const ShadowCasterGpu* casters,
									  constant ShadowGridHeader& gridHdr,
									  device const ShadowGridCell* gridCells,
									  device const uint32_t* gridIndices ) {
	if ( casterCount == 0u || ( gridHdr.activeKindFlags.x | gridHdr.activeKindFlags.y ) == 0u ) {
		return 1.0f;
	}
	const float2 clamped = clamp( uv, float2( 0.0f ), float2( 0.99999f ) );
	const ShadowGridCell cell = fetchShadowGridCell( clamped, gridHdr, gridCells );
	const bool overflowed = ( cell.count & kShadowGridCellOverflowFlag ) != 0u;
	const uint32_t loopCount = overflowed ? casterCount : cell.count;
	float minDepth = 1.0f;
	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
		const ShadowCasterGpu c = casters[ci];
		const uint32_t kind = c.typeFlagsMask.x;
		if ( kind != kShadowCasterOpaqueBox && kind != kShadowCasterOpaqueSphere &&
			 kind != kShadowCasterDecayPerforated ) {
			continue;
		}
		if ( casterExcludesReceiver( c, receiverMask ) ) {
			continue;
		}
		minDepth = min( minDepth, evalOpaqueCasterDepth( clamped, c ) );
	}
	return minDepth;
}

inline float3 evalFilteredTransmissive( float2 uv, float dRecv, float bias, uint2 receiverMask,
										uint32_t casterCount, device const ShadowCasterGpu* casters,
										device const ShadowLiquidSpeciesRecord* liquidSpecies,
										texture2d<half, access::read> decayBrdfAtlas,
										constant ShadowGridHeader& gridHdr,
										device const ShadowGridCell* gridCells,
										device const uint32_t* gridIndices ) {
	if ( casterCount == 0u || casters == nullptr || gridHdr.activeKindFlags.z == 0u ) {
		return float3( 1.0f );
	}
	const float2 clamped = clamp( uv, float2( 0.0f ), float2( 1.0f ) );
	const ShadowGridCell cell = fetchShadowGridCell( clamped, gridHdr, gridCells );
	const bool overflowed = ( cell.count & kShadowGridCellOverflowFlag ) != 0u;
	const uint32_t loopCount = overflowed ? casterCount : cell.count;
	if ( loopCount == 0u ) {
		return float3( 1.0f );
	}
	const uint32_t atlasW = max( decayBrdfAtlas.get_width(), 1u );
	const uint32_t atlasH = max( decayBrdfAtlas.get_height(), 1u );
	float3 transmittance = float3( 1.0f );
	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
		const ShadowCasterGpu c = casters[ci];
		const uint32_t kind = c.typeFlagsMask.x;
		if ( kind != kShadowCasterTransmissiveBox && kind != kShadowCasterLiquidSurface &&
			 kind != kShadowCasterDecayPerforated ) {
			continue;
		}
		if ( casterExcludesReceiver( c, receiverMask ) ) {
			continue;
		}
		const float2 he = max( c.uvCenterHalfExt.zw, float2( 1e-5f ) );
		const float2 d = clamped - c.uvCenterHalfExt.xy;
		if ( fabs( d.x ) <= he.x && fabs( d.y ) <= he.y && dRecv > c.depthAndMeta.x + bias * 0.5f ) {
			if ( kind == kShadowCasterTransmissiveBox ) {
				transmittance *= shadowBeerLambertTransmittance( c.colorOrSigmaRgb.xyz, c.depthAndMeta.z );
			} else if ( kind == kShadowCasterLiquidSurface ) {
				float3 sigmaRgb = float3( 0.0f );
				float turbidity = 0.0f;
				float ior = 1.333f;
				resolveLiquidCasterOptics( c, liquidSpecies, sigmaRgb, turbidity, ior );
				transmittance *=
					shadowEvalLiquidSurfaceTransmittance( sigmaRgb, turbidity, c.depthAndMeta.z, ior );
			} else if ( kind == kShadowCasterDecayPerforated ) {
				const bool useAtlas = ( c.typeFlagsMask.y & kShadowCasterFlagUseDecayAtlas ) != 0u;
				const float solidOpacity =
					clamp( ( c.colorOrSigmaRgb.z > 0.0f ) ? c.colorOrSigmaRgb.z : 1.0f, 0.0f, 1.0f );
				if ( !useAtlas && solidOpacity >= 0.99f ) {
					// Fully opaque procedural decay cutout is evaluated on the opaque depth path.
					continue;
				}
				const float2 localUv = clamp( d / ( 2.0f * he ) + 0.5f, float2( 0.0f ), float2( 0.9999f ) );
				const float cutoutThresh =
					clamp( ( c.depthAndMeta.w > 1e-4f ) ? c.depthAndMeta.w : 0.45f, 0.05f, 0.95f );
				float perf01 = 0.0f;
				if ( useAtlas ) {
					const uint2 atlasPx = uint2( min( uint32_t( localUv.x * float( atlasW ) ), atlasW - 1u ),
												 min( uint32_t( localUv.y * float( atlasH ) ), atlasH - 1u ) );
					const float aoOrPerf = float( decayBrdfAtlas.read( atlasPx ).w );
					perf01 = ( aoOrPerf < 0.0f ) ? clamp( -aoOrPerf, 0.0f, 1.0f ) : 0.0f;
				} else {
					const uint32_t seed = uint32_t( max( c.colorOrSigmaRgb.y, 0.0f ) + 0.5f );
					perf01 = shadowEvalDecayPerforationMask( localUv, c.colorOrSigmaRgb.x, c.depthAndMeta.z, seed );
				}
				const float holeLeak = shadowSmoothstep( cutoutThresh - 0.05f, cutoutThresh + 0.05f, perf01 );
				transmittance *= float3( mix( 1.0f - solidOpacity, 1.0f, holeLeak ) );
			}
		}
	}
	return clamp( transmittance, float3( 0.0f ), float3( 1.0f ) );
}

inline float evalFilteredFom( float2 uv, float dRecv, uint32_t harmonics, uint2 receiverMask,
							  uint32_t casterCount, device const ShadowCasterGpu* casters,
							  constant ShadowGridHeader& gridHdr, device const ShadowGridCell* gridCells,
							  device const uint32_t* gridIndices ) {
	if ( casterCount == 0u || gridHdr.activeKindFlags.w == 0u ) {
		return 1.0f;
	}
	const float2 clamped = clamp( uv, float2( 0.0f ), float2( 1.0f ) );
	const ShadowGridCell cell = fetchShadowGridCell( clamped, gridHdr, gridCells );
	const bool overflowed = ( cell.count & kShadowGridCellOverflowFlag ) != 0u;
	const uint32_t loopCount = overflowed ? casterCount : cell.count;
	if ( loopCount == 0u ) {
		return 1.0f;
	}
	float zMin = 1.0f;
	float zMax = 0.0f;
	bool anySlab = false;
	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
		const ShadowCasterGpu c = casters[ci];
		if ( c.typeFlagsMask.x != kShadowCasterVolumetricSlab ) {
			continue;
		}
		if ( casterExcludesReceiver( c, receiverMask ) ) {
			continue;
		}
		const float2 d = fabs( clamped - c.uvCenterHalfExt.xy );
		if ( d.x <= c.uvCenterHalfExt.z && d.y <= c.uvCenterHalfExt.w ) {
			zMin = min( zMin, c.depthAndMeta.x );
			zMax = max( zMax, c.depthAndMeta.y );
			anySlab = true;
		}
	}
	if ( !anySlab || zMax <= zMin + 1e-6f ) {
		return 1.0f;
	}
	const float invSpan = 1.0f / ( zMax - zMin );
	float a0 = 0.0f;
	float a1 = 0.0f;
	float a2 = 0.0f;
	float a3 = 0.0f;
	float a4 = 0.0f;
	float totalTau = 0.0f;
	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
		const ShadowCasterGpu c = casters[ci];
		if ( c.typeFlagsMask.x != kShadowCasterVolumetricSlab ) {
			continue;
		}
		if ( casterExcludesReceiver( c, receiverMask ) ) {
			continue;
		}
		const float2 d = fabs( clamped - c.uvCenterHalfExt.xy );
		if ( d.x <= c.uvCenterHalfExt.z && d.y <= c.uvCenterHalfExt.w ) {
			const float rawTau = isfinite( c.depthAndMeta.z ) ? c.depthAndMeta.z : 0.0f;
			const float tau = clamp( rawTau, 0.0f, 4000.0f );
			const float u0 = clamp( ( c.depthAndMeta.x - zMin ) * invSpan, 0.0f, 1.0f );
			const float u1 = clamp( ( c.depthAndMeta.y - zMin ) * invSpan, 0.0f, 1.0f );
			const float du = max( u1 - u0, 0.0f );
			const float uMid = 0.5f * ( u0 + u1 );
			const float halfDu = 0.5f * du;
			// Bounded cancellation-free cosine projection: 2*tau*cos(k*pi*uMid)*sinc(k*pi*halfDu)
			// stays strictly finite (<= 2*tau) even for hair-thin slabs where du -> 0.
			const float sigmaEff = min( ( du > 1e-4f ) ? ( tau / du ) : 8000.0f, 8000.0f );
			const float tauBounded = ( du > 1e-4f ) ? min( tau, sigmaEff * du ) : tau;
			totalTau += tauBounded;
			a0 += 2.0f * tauBounded;
			if ( harmonics >= 1u ) {
				a1 += 2.0f * tauBounded * cos( 1.0f * kShadowPi * uMid ) * fomSinc( 1.0f * kShadowPi * halfDu );
			}
			if ( harmonics >= 2u ) {
				a2 += 2.0f * tauBounded * cos( 2.0f * kShadowPi * uMid ) * fomSinc( 2.0f * kShadowPi * halfDu );
			}
			if ( harmonics >= 3u ) {
				a3 += 2.0f * tauBounded * cos( 3.0f * kShadowPi * uMid ) * fomSinc( 3.0f * kShadowPi * halfDu );
			}
			if ( harmonics >= 4u ) {
				a4 += 2.0f * tauBounded * cos( 4.0f * kShadowPi * uMid ) * fomSinc( 4.0f * kShadowPi * halfDu );
			}
		}
	}
	return shadowEvaluateFejerFomTransmittance( float4( a0, a1, a2, a3 ), float4( a4, zMin, zMax, totalTau ),
												dRecv, harmonics );
}

} // namespace shadow_detail

// ============================================================================
// Kernel 1: Render Dirty VSM Physical Pages (Static Cache OR Dynamic Composite)
// Supports dynamically scaled multi-slice MTLTextureType2DArray pools (65K pages!)
// ============================================================================
kernel void shadowRenderVsmPagesKernel( constant ShadowUniforms& u [[buffer( 0 )]],
										device const VsmDirtyPageJob* jobs [[buffer( 1 )]],
										device const ShadowCasterGpu* casters [[buffer( 2 )]],
										constant ShadowGridHeader& gridHdr [[buffer( 3 )]],
										device const ShadowGridCell* gridCells [[buffer( 4 )]],
										device const uint32_t* gridIndices [[buffer( 5 )]],
										texture2d_array<float, access::read_write> vsmPool [[texture( 0 )]],
										uint3 gid [[thread_position_in_grid]] ) {
	const uint32_t pDim = u.vsmDims.y;
	if ( gid.x >= pDim || gid.y >= pDim || gid.z >= u.mapAndCounts.w ) {
		return;
	}

	const VsmDirtyPageJob job = jobs[gid.z];
	const uint32_t vDim = u.vsmDims.x;
	const uint32_t slicePagesX = u.vsmDims.z;
	const uint32_t slicePagesY = u.vsmDims.w;
	const bool isDynamicPass = ( u.modeParams.w > 0.5f );

	uint2 dstBase = uint2( 0u );
	uint32_t dstSlice = 0u;
	shadow_detail::decodeVsmPhysPageCoord( job.dstPhysPage, slicePagesX, slicePagesY, pDim, dstBase, dstSlice );
	if ( dstSlice >= vsmPool.get_array_size() ) {
		return;
	}
	const uint2 dstPx = dstBase + gid.xy;

	float minDepth = 1.0f;
	if ( isDynamicPass && job.srcStaticPhysPage != kVsmInvalidPage ) {
		// Copy cached static depth directly — ZERO re-rasterization of static casters!
		uint2 srcBase = uint2( 0u );
		uint32_t srcSlice = 0u;
		shadow_detail::decodeVsmPhysPageCoord( job.srcStaticPhysPage, slicePagesX, slicePagesY, pDim, srcBase,
											   srcSlice );
		if ( srcSlice < vsmPool.get_array_size() ) {
			minDepth = vsmPool.read( srcBase + gid.xy, srcSlice ).r;
		}
	}

	const float2 uv =
		( float2( float( job.vPageX ), float( job.vPageY ) ) + ( float2( gid.xy ) + 0.5f ) / float( pDim ) ) /
		float( vDim );

	const uint32_t casterCount = u.mapAndCounts.z;
	const bool hasClassCasters =
		isDynamicPass ? ( gridHdr.activeKindFlags.y != 0u ) : ( gridHdr.activeKindFlags.x != 0u );
	if ( casterCount > 0u && hasClassCasters ) {
		const ShadowGridCell cell = shadow_detail::fetchShadowGridCell( uv, gridHdr, gridCells );
		const bool overflowed = ( cell.count & kShadowGridCellOverflowFlag ) != 0u;
		const uint32_t loopCount = overflowed ? casterCount : cell.count;
		for ( uint32_t k = 0u; k < loopCount; ++k ) {
			const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
			const ShadowCasterGpu c = casters[ci];
			const uint32_t kind = c.typeFlagsMask.x;
			const bool isOpaqueDecay =
				( kind == kShadowCasterDecayPerforated &&
				  ( c.typeFlagsMask.y & kShadowCasterFlagUseDecayAtlas ) == 0u &&
				  ( ( c.colorOrSigmaRgb.z > 0.0f ) ? c.colorOrSigmaRgb.z : 1.0f ) >= 0.99f );
			if ( kind != kShadowCasterOpaqueBox && kind != kShadowCasterOpaqueSphere && !isOpaqueDecay ) {
				continue;
			}
			const bool casterDynamic = ( c.typeFlagsMask.y & kShadowCasterDynamic ) != 0u;
			if ( casterDynamic != isDynamicPass ) {
				continue;
			}
			const float d = shadow_detail::evalOpaqueCasterDepth( uv, c );
			minDepth = min( minDepth, d );
		}
	}

	vsmPool.write( float4( minDepth, 0.0f, 0.0f, 1.0f ), dstPx, dstSlice );
}

// ============================================================================
// Kernel 1b: Render Always-Resident Coarsest-Mip VSM Fallback Atlas
// Guarantees zero silent shadow drops when wide frustums exceed physical pages!
// ============================================================================
kernel void shadowRenderCoarseVsmKernel( constant ShadowUniforms& u [[buffer( 0 )]],
										 device const ShadowCasterGpu* casters [[buffer( 1 )]],
										 constant ShadowGridHeader& gridHdr [[buffer( 2 )]],
										 device const ShadowGridCell* gridCells [[buffer( 3 )]],
										 device const uint32_t* gridIndices [[buffer( 4 )]],
										 texture2d<float, access::read> srcStaticCoarseTex [[texture( 0 )]],
										 texture2d<float, access::write> dstCoarseTex [[texture( 1 )]],
										 uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t cDim = gridHdr.excludedFomAndMeta.w;
	if ( gid.x >= cDim || gid.y >= cDim ) {
		return;
	}
	const bool isDynamicPass = ( u.modeParams.w > 0.5f );
	float minDepth = isDynamicPass ? srcStaticCoarseTex.read( gid ).r : 1.0f;

	const uint32_t casterCount = u.mapAndCounts.z;
	const bool hasClassCasters =
		isDynamicPass ? ( gridHdr.activeKindFlags.y != 0u ) : ( gridHdr.activeKindFlags.x != 0u );
	if ( casterCount > 0u && hasClassCasters ) {
		const float2 uv = ( float2( gid ) + 0.5f ) / float( cDim );
		const ShadowGridCell cell = shadow_detail::fetchShadowGridCell( uv, gridHdr, gridCells );
		const bool overflowed = ( cell.count & kShadowGridCellOverflowFlag ) != 0u;
		const uint32_t loopCount = overflowed ? casterCount : cell.count;
		for ( uint32_t k = 0u; k < loopCount; ++k ) {
			const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
			const ShadowCasterGpu c = casters[ci];
			const uint32_t kind = c.typeFlagsMask.x;
			const bool isOpaqueDecay =
				( kind == kShadowCasterDecayPerforated &&
				  ( c.typeFlagsMask.y & kShadowCasterFlagUseDecayAtlas ) == 0u &&
				  ( ( c.colorOrSigmaRgb.z > 0.0f ) ? c.colorOrSigmaRgb.z : 1.0f ) >= 0.99f );
			if ( kind != kShadowCasterOpaqueBox && kind != kShadowCasterOpaqueSphere && !isOpaqueDecay ) {
				continue;
			}
			const bool casterDynamic = ( c.typeFlagsMask.y & kShadowCasterDynamic ) != 0u;
			if ( casterDynamic != isDynamicPass ) {
				continue;
			}
			minDepth = min( minDepth, shadow_detail::evalOpaqueCasterDepth( uv, c ) );
		}
	}

	dstCoarseTex.write( float4( minDepth, 0.0f, 0.0f, 1.0f ), gid );
}

// ============================================================================
// Kernel 2: Build Colored Beer-Lambert Transmissive Shadow Map (256x256 RGBA16F)
// Supports stained glass, liquid-surface Beer-Lambert colored transmission
// (via LiquidSpeciesGpu buffer(2)), and decay alpha-perforation light-leak
// cutout (procedural OR via DecayAndAgingDeformation brdfTex texture(1)).
// ============================================================================
kernel void shadowBuildTransmissiveMapKernel( constant ShadowUniforms& u [[buffer( 0 )]],
											  device const ShadowCasterGpu* casters [[buffer( 1 )]],
											  device const ShadowLiquidSpeciesRecord* liquidSpecies
											  [[buffer( 2 )]],
											  constant ShadowGridHeader& gridHdr [[buffer( 3 )]],
											  device const ShadowGridCell* gridCells [[buffer( 4 )]],
											  device const uint32_t* gridIndices [[buffer( 5 )]],
											  texture2d<half, access::write> transTex [[texture( 0 )]],
											  texture2d<half, access::read> decayBrdfAtlas [[texture( 1 )]],
											  uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t dim = u.mapAndCounts.x;
	if ( gid.x >= dim || gid.y >= dim ) {
		return;
	}
	const uint32_t casterCount = u.mapAndCounts.z;
	if ( casterCount == 0u || gridHdr.activeKindFlags.z == 0u ) {
		transTex.write( half4( 1.0h, 1.0h, 1.0h, 1.0h ), gid );
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float( dim );
	const ShadowGridCell cell = shadow_detail::fetchShadowGridCell( uv, gridHdr, gridCells );
	const bool overflowed = ( cell.count & kShadowGridCellOverflowFlag ) != 0u;
	const uint32_t loopCount = overflowed ? casterCount : cell.count;
	if ( loopCount == 0u ) {
		transTex.write( half4( 1.0h, 1.0h, 1.0h, 1.0h ), gid );
		return;
	}

	float3 transmittance = float3( 1.0f );
	float frontDepth = 1.0f;

	const uint32_t atlasW = max( decayBrdfAtlas.get_width(), 1u );
	const uint32_t atlasH = max( decayBrdfAtlas.get_height(), 1u );

	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
		const ShadowCasterGpu c = casters[ci];
		const uint32_t kind = c.typeFlagsMask.x;
		if ( kind != kShadowCasterTransmissiveBox && kind != kShadowCasterLiquidSurface &&
			 kind != kShadowCasterDecayPerforated ) {
			continue;
		}
		const float2 he = max( c.uvCenterHalfExt.zw, float2( 1e-5f ) );
		const float2 d = uv - c.uvCenterHalfExt.xy;
		if ( fabs( d.x ) > he.x || fabs( d.y ) > he.y ) {
			continue;
		}

		if ( kind == kShadowCasterTransmissiveBox ) {
			const float3 tRgb = shadowBeerLambertTransmittance( c.colorOrSigmaRgb.xyz, c.depthAndMeta.z );
			transmittance *= tRgb;
			frontDepth = min( frontDepth, c.depthAndMeta.x );
		} else if ( kind == kShadowCasterLiquidSurface ) {
			float3 sigmaRgb = float3( 0.0f );
			float turbidity = 0.0f;
			float ior = 1.333f;
			shadow_detail::resolveLiquidCasterOptics( c, liquidSpecies, sigmaRgb, turbidity, ior );
			const float3 tRgb =
				shadowEvalLiquidSurfaceTransmittance( sigmaRgb, turbidity, c.depthAndMeta.z, ior );
			transmittance *= tRgb;
			frontDepth = min( frontDepth, c.depthAndMeta.x );
		} else if ( kind == kShadowCasterDecayPerforated ) {
			const bool useAtlas = ( c.typeFlagsMask.y & kShadowCasterFlagUseDecayAtlas ) != 0u;
			const float solidOpacity =
				clamp( ( c.colorOrSigmaRgb.z > 0.0f ) ? c.colorOrSigmaRgb.z : 1.0f, 0.0f, 1.0f );
			if ( !useAtlas && solidOpacity >= 0.99f ) {
				// Fully opaque procedural decay cutout is already rasterized in the VSM depth pool.
				continue;
			}
			const float2 localUv = clamp( d / ( 2.0f * he ) + 0.5f, float2( 0.0f ), float2( 0.9999f ) );
			const float cutoutThresh =
				clamp( ( c.depthAndMeta.w > 1e-4f ) ? c.depthAndMeta.w : 0.45f, 0.05f, 0.95f );
			float perf01 = 0.0f;
			if ( useAtlas ) {
				const uint2 atlasPx = uint2( min( uint32_t( localUv.x * float( atlasW ) ), atlasW - 1u ),
											 min( uint32_t( localUv.y * float( atlasH ) ), atlasH - 1u ) );
				const float aoOrPerf = float( decayBrdfAtlas.read( atlasPx ).w );
				perf01 = ( aoOrPerf < 0.0f ) ? clamp( -aoOrPerf, 0.0f, 1.0f ) : 0.0f;
			} else {
				const uint32_t seed = uint32_t( max( c.colorOrSigmaRgb.y, 0.0f ) + 0.5f );
				perf01 = shadowEvalDecayPerforationMask( localUv, c.colorOrSigmaRgb.x, c.depthAndMeta.z, seed );
			}
			const float holeLeak = shadowSmoothstep( cutoutThresh - 0.05f, cutoutThresh + 0.05f, perf01 );
			const float transmitScalar = mix( 1.0f - solidOpacity, 1.0f, holeLeak );
			transmittance *= float3( transmitScalar );
			frontDepth = min( frontDepth, c.depthAndMeta.x );
		}
	}

	transTex.write( half4( float4( clamp( transmittance, float3( 0.0f ), float3( 1.0f ) ), frontDepth ) ),
					gid );
}

// ============================================================================
// Kernel 3: Build 4-Harmonic Fejer-Monotonic Fourier Opacity Map (FOM)
//
// Projects volumetric hair / smoke / textile slabs into normalized [zMin, zMax]
// half-range cosine Fourier expansion (a0, a1, a2, a3, a4) in two RGBA16F maps.
// ============================================================================
kernel void shadowBuildFomKernel( constant ShadowUniforms& u [[buffer( 0 )]],
								  device const ShadowCasterGpu* casters [[buffer( 1 )]],
								  constant ShadowGridHeader& gridHdr [[buffer( 2 )]],
								  device const ShadowGridCell* gridCells [[buffer( 3 )]],
								  device const uint32_t* gridIndices [[buffer( 4 )]],
								  texture2d<half, access::write> fomTex0 [[texture( 0 )]],
								  texture2d<half, access::write> fomTex1 [[texture( 1 )]],
								  uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t dim = u.mapAndCounts.y;
	if ( gid.x >= dim || gid.y >= dim ) {
		return;
	}
	const uint32_t casterCount = u.mapAndCounts.z;
	if ( casterCount == 0u || gridHdr.activeKindFlags.w == 0u ) {
		fomTex0.write( half4( 0.0h, 0.0h, 0.0h, 0.0h ), gid );
		fomTex1.write( half4( 0.0h, 1.0h, 0.0h, 0.0h ), gid );
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float( dim );
	const ShadowGridCell cell = shadow_detail::fetchShadowGridCell( uv, gridHdr, gridCells );
	const bool overflowed = ( cell.count & kShadowGridCellOverflowFlag ) != 0u;
	const uint32_t loopCount = overflowed ? casterCount : cell.count;
	if ( loopCount == 0u ) {
		fomTex0.write( half4( 0.0h, 0.0h, 0.0h, 0.0h ), gid );
		fomTex1.write( half4( 0.0h, 1.0h, 0.0h, 0.0h ), gid );
		return;
	}

	// Pass 1: find tight local depth bounds [zMin, zMax] for volumetric absorbers at this texel
	float zMin = 1.0f;
	float zMax = 0.0f;
	bool anySlab = false;
	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
		const ShadowCasterGpu c = casters[ci];
		if ( c.typeFlagsMask.x != kShadowCasterVolumetricSlab ) {
			continue;
		}
		const float2 d = fabs( uv - c.uvCenterHalfExt.xy );
		if ( d.x <= c.uvCenterHalfExt.z && d.y <= c.uvCenterHalfExt.w ) {
			zMin = min( zMin, c.depthAndMeta.x );
			zMax = max( zMax, c.depthAndMeta.y );
			anySlab = true;
		}
	}

	if ( !anySlab || zMax <= zMin + 1e-6f ) {
		fomTex0.write( half4( 0.0h, 0.0h, 0.0h, 0.0h ), gid );
		fomTex1.write( half4( 0.0h, 1.0h, 0.0h, 0.0h ), gid );
		return;
	}

	const uint32_t fomHarmonics = clamp( uint32_t( u.modeParams.z + 0.5f ), 1u, 4u );
	const float invSpan = 1.0f / ( zMax - zMin );
	float a0 = 0.0f;
	float a1 = 0.0f;
	float a2 = 0.0f;
	float a3 = 0.0f;
	float a4 = 0.0f;
	float totalTau = 0.0f;

	// Pass 2: exact analytic Fourier cosine projection of uniform extinction slab [u0, u1] in [0, 1]!
	for ( uint32_t k = 0u; k < loopCount; ++k ) {
		const uint32_t ci = overflowed ? k : gridIndices[cell.offset + k];
		const ShadowCasterGpu c = casters[ci];
		if ( c.typeFlagsMask.x != kShadowCasterVolumetricSlab ) {
			continue;
		}
		const float2 d = fabs( uv - c.uvCenterHalfExt.xy );
		if ( d.x <= c.uvCenterHalfExt.z && d.y <= c.uvCenterHalfExt.w ) {
			const float rawTau = isfinite( c.depthAndMeta.z ) ? c.depthAndMeta.z : 0.0f;
			const float tau = clamp( rawTau, 0.0f, 4000.0f );
			const float u0 = clamp( ( c.depthAndMeta.x - zMin ) * invSpan, 0.0f, 1.0f );
			const float u1 = clamp( ( c.depthAndMeta.y - zMin ) * invSpan, 0.0f, 1.0f );
			const float du = max( u1 - u0, 0.0f );
			const float uMid = 0.5f * ( u0 + u1 );
			const float halfDu = 0.5f * du;
			// Exact cancellation-free cosine projection + safe sigma bound (<= 8000) prevents FP16 Inf/NaN
			// overflow on dense hair/cloth slabs while preserving exact Fejer monotonicity.
			const float sigma = min( ( du > 1e-4f ) ? ( tau / du ) : 8000.0f, 8000.0f );
			const float tauBounded = ( du > 1e-4f ) ? min( tau, sigma * du ) : tau;

			totalTau += tauBounded;
			a0 += 2.0f * tauBounded;
			if ( fomHarmonics >= 1u ) {
				a1 += 2.0f * tauBounded * cos( 1.0f * kShadowPi * uMid ) *
					  shadow_detail::fomSinc( 1.0f * kShadowPi * halfDu );
			}
			if ( fomHarmonics >= 2u ) {
				a2 += 2.0f * tauBounded * cos( 2.0f * kShadowPi * uMid ) *
					  shadow_detail::fomSinc( 2.0f * kShadowPi * halfDu );
			}
			if ( fomHarmonics >= 3u ) {
				a3 += 2.0f * tauBounded * cos( 3.0f * kShadowPi * uMid ) *
					  shadow_detail::fomSinc( 3.0f * kShadowPi * halfDu );
			}
			if ( fomHarmonics >= 4u ) {
				a4 += 2.0f * tauBounded * cos( 4.0f * kShadowPi * uMid ) *
					  shadow_detail::fomSinc( 4.0f * kShadowPi * halfDu );
			}
		}
	}

	// Uniform finite clamp well inside FP16 range (<= 8000 << 65504) preserves exact Fejer ratios & monotonicity.
	const float maxCoeff = max( max( max( fabs( a0 ), fabs( a1 ) ), max( fabs( a2 ), fabs( a3 ) ) ),
								max( fabs( a4 ), fabs( totalTau ) ) );
	const float coeffScale = ( maxCoeff > 8000.0f ) ? ( 8000.0f / maxCoeff ) : 1.0f;
	const float4 packed0 = clamp( float4( a0, a1, a2, a3 ) * coeffScale, float4( -8000.0f ), float4( 8000.0f ) );
	const float4 packed1 = float4( clamp( a4 * coeffScale, -8000.0f, 8000.0f ), clamp( zMin, 0.0f, 1.0f ),
								   clamp( zMax, 0.0f, 1.0f ), clamp( totalTau * coeffScale, 0.0f, 8000.0f ) );
	fomTex0.write( half4( packed0 ), gid );
	fomTex1.write( half4( packed1 ), gid );
}

// ============================================================================
// Kernel 4: PCSS Contact-Hardening Soft Shadows + Colored Transmissive + FOM
// ============================================================================
kernel void pcssShadowKernel( constant ShadowUniforms& u [[buffer( 0 )]],
							  device const VsmPageTableEntry* pageTable [[buffer( 1 )]],
							  device const ShadowReceiverQuery* queries [[buffer( 2 )]],
							  device ShadowEvalResult* results [[buffer( 3 )]],
							  device const ShadowCasterGpu* casters [[buffer( 4 )]],
							  device const ShadowLiquidSpeciesRecord* liquidSpecies [[buffer( 5 )]],
							  constant ShadowGridHeader& gridHdr [[buffer( 6 )]],
							  device const ShadowGridCell* gridCells [[buffer( 7 )]],
							  device const uint32_t* gridIndices [[buffer( 8 )]],
							  texture2d_array<float, access::read> vsmPool [[texture( 0 )]],
							  texture2d<half, access::read> transTex [[texture( 1 )]],
							  texture2d<half, access::read> fomTex0 [[texture( 2 )]],
							  texture2d<half, access::read> fomTex1 [[texture( 3 )]],
							  texture2d<half, access::read> decayBrdfAtlas [[texture( 4 )]],
							  texture2d<float, access::read> vsmCoarseTex [[texture( 5 )]],
							  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.mapAndCounts.w ) {
		return;
	}

	const ShadowReceiverQuery q = queries[gid];
	const float2 uv = q.uvDepthBias.xy;
	const float dRecv = q.uvDepthBias.z;
	const float bias = ( q.uvDepthBias.w > 0.0f ) ? q.uvDepthBias.w : u.pcssParams.y;
	const uint2 recvMask = q.meta.xy;
	const uint32_t qFlags = q.meta.z;
	const uint32_t modeFlags = uint32_t( max( u.modeParams.w, 0.0f ) + 0.5f );
	const uint32_t fomHarmonics = clamp( uint32_t( u.modeParams.z + 0.5f ), 1u, 4u );
	const bool doPcss = ( qFlags & 1u ) != 0u;
	const bool doTrans = ( qFlags & 2u ) != 0u && ( ( modeFlags & 2u ) != 0u );
	const bool doFom = ( qFlags & 4u ) != 0u && ( ( modeFlags & 1u ) != 0u );

	const uint32_t casterCount = u.mapAndCounts.z;
	// O(1) light-linking exclusion test via precomputed per-kind OR-masks (mathematically identical to O(N) scan!).
	const bool hasExcludedOpaque =
		( ( gridHdr.excludedOpaqueTransMask.x & recvMask.x ) |
		  ( gridHdr.excludedOpaqueTransMask.y & recvMask.y ) ) != 0u;
	const bool hasExcludedTrans =
		( ( gridHdr.excludedOpaqueTransMask.z & recvMask.x ) |
		  ( gridHdr.excludedOpaqueTransMask.w & recvMask.y ) ) != 0u;
	const bool hasExcludedFom =
		( ( gridHdr.excludedFomAndMeta.x & recvMask.x ) |
		  ( gridHdr.excludedFomAndMeta.y & recvMask.y ) ) != 0u;

	float opaqueVis = 1.0f;
	float penumbraUv = 0.0f;
	float avgBlocker = dRecv;
	float blockerRatio = 0.0f;

	if ( doPcss ) {
		const float lightSizeUv = u.pcssParams.x;
		const uint32_t blockerSamples = max( uint32_t( u.pcssParams.z + 0.5f ), 4u );
		const uint32_t pcfSamples = max( uint32_t( u.pcssParams.w + 0.5f ), 4u );
		const bool isPersp = ( u.modeParams.x > 0.5f );
		const float nearD = max( u.modeParams.y, 1e-3f );
		const float phi = shadow_detail::ignAngle( q.meta.w ^ gid );

		// Step 1: Vogel-disk Blocker Search
		const float searchRadius =
			isPersp ? ( lightSizeUv * clamp( ( dRecv - nearD ) / max( dRecv, 1e-3f ), 0.05f, 1.0f ) )
					: lightSizeUv;
		float blockerSum = 0.0f;
		uint32_t blockerCount = 0u;
		for ( uint32_t i = 0u; i < blockerSamples; ++i ) {
			const float2 off = shadowVogelDiskSample( i, blockerSamples, phi ) * searchRadius;
			const float dMap =
				hasExcludedOpaque
					? shadow_detail::evalFilteredOpaqueDepth( uv + off, recvMask, casterCount, casters,
															  gridHdr, gridCells, gridIndices )
					: shadow_detail::sampleVsmDepth( uv + off, u, pageTable, gridHdr, vsmPool, vsmCoarseTex );
			if ( dMap < dRecv - bias ) {
				blockerSum += dMap;
				++blockerCount;
			}
		}

		if ( blockerCount > 0u ) {
			avgBlocker = blockerSum / float( blockerCount );
			blockerRatio = float( blockerCount ) / float( blockerSamples );

			// Step 2: Exact Proportional Contact-Hardening Penumbra Estimation
			//   w_penumbra = ((d_recv - d_blocker) / d_blocker) * w_light
			const float receiverGap = max( dRecv - avgBlocker, 0.0f );
			penumbraUv = isPersp ? ( ( receiverGap / max( avgBlocker, 0.02f ) ) * lightSizeUv )
								 : ( receiverGap * lightSizeUv * 2.0f );
			penumbraUv = clamp( penumbraUv, 0.00025f, lightSizeUv * 2.5f );

			// Step 3: Variable-Radius Vogel-Disk 2x2 Bilinear PCF
			float litSum = 0.0f;
			const float cmpDepth = dRecv - bias;
			for ( uint32_t i = 0u; i < pcfSamples; ++i ) {
				const float2 off = shadowVogelDiskSample( i, pcfSamples, phi + 1.13f ) * penumbraUv;
				if ( hasExcludedOpaque ) {
					const float dMap = shadow_detail::evalFilteredOpaqueDepth(
						uv + off, recvMask, casterCount, casters, gridHdr, gridCells, gridIndices );
					litSum += ( cmpDepth <= dMap ) ? 1.0f : 0.0f;
				} else {
					litSum += shadow_detail::sampleVsmPcf( uv + off, cmpDepth, u, pageTable, gridHdr, vsmPool,
														   vsmCoarseTex );
				}
			}
			opaqueVis = litSum / float( pcfSamples );
		}
	}

	// Colored Beer-Lambert transmissive shadow attenuation (stained glass / colored foliage / liquid / decay).
	// Depth-test each texel in the 2x2 footprint independently BEFORE bilinearly blending transmittance so
	// empty 1.0f sentinel texels never corrupt caster front depth!
	float3 transAtten = float3( 1.0f );
	if ( doTrans ) {
		if ( hasExcludedTrans ) {
			transAtten = shadow_detail::evalFilteredTransmissive( uv, dRecv, bias, recvMask, casterCount, casters,
																  liquidSpecies, decayBrdfAtlas, gridHdr,
																  gridCells, gridIndices );
		} else {
			const float2 clampedUv = clamp( uv, float2( 0.0f ), float2( 1.0f ) );
			const uint32_t transDim = max( u.mapAndCounts.x, 1u );
			const float2 tPos = clampedUv * float( transDim ) - 0.5f;
			const int2 tp0 = int2( floor( tPos ) );
			const float2 tFrac = clamp( tPos - float2( tp0 ), float2( 0.0f ), float2( 1.0f ) );
			const int2 tMaxCoord = int2( int32_t( transDim ) - 1 );
			const uint2 tc00 = uint2( clamp( tp0 + int2( 0, 0 ), int2( 0 ), tMaxCoord ) );
			const uint2 tc10 = uint2( clamp( tp0 + int2( 1, 0 ), int2( 0 ), tMaxCoord ) );
			const uint2 tc01 = uint2( clamp( tp0 + int2( 0, 1 ), int2( 0 ), tMaxCoord ) );
			const uint2 tc11 = uint2( clamp( tp0 + int2( 1, 1 ), int2( 0 ), tMaxCoord ) );
			const float4 tr00 = float4( transTex.read( tc00 ) );
			const float4 tr10 = float4( transTex.read( tc10 ) );
			const float4 tr01 = float4( transTex.read( tc01 ) );
			const float4 tr11 = float4( transTex.read( tc11 ) );
			const float depthCut = dRecv - bias * 0.5f;
			const float3 att00 = ( depthCut > tr00.a ) ? clamp( tr00.rgb, float3( 0.0f ), float3( 1.0f ) ) : float3( 1.0f );
			const float3 att10 = ( depthCut > tr10.a ) ? clamp( tr10.rgb, float3( 0.0f ), float3( 1.0f ) ) : float3( 1.0f );
			const float3 att01 = ( depthCut > tr01.a ) ? clamp( tr01.rgb, float3( 0.0f ), float3( 1.0f ) ) : float3( 1.0f );
			const float3 att11 = ( depthCut > tr11.a ) ? clamp( tr11.rgb, float3( 0.0f ), float3( 1.0f ) ) : float3( 1.0f );
			transAtten = mix( mix( att00, att10, tFrac.x ), mix( att01, att11, tFrac.x ), tFrac.y );
		}
	}

	// 1..4-Harmonic Fejer-Monotonic Fourier Opacity Map transmittance (hair / smoke / textiles).
	// Evaluate each texel in its own native [zMin, zMax] domain before bilinearly blending transmittance,
	// avoiding zMin > zMax corruption when filtering across empty sentinel texels (zMin=1, zMax=0).
	float fomTrans = 1.0f;
	if ( doFom ) {
		if ( hasExcludedFom ) {
			fomTrans = shadow_detail::evalFilteredFom( uv, dRecv, fomHarmonics, recvMask, casterCount, casters,
													   gridHdr, gridCells, gridIndices );
		} else {
			const float2 clampedUv = clamp( uv, float2( 0.0f ), float2( 1.0f ) );
			const uint32_t fomDim = max( u.mapAndCounts.y, 1u );
			const float2 fPos = clampedUv * float( fomDim ) - 0.5f;
			const int2 p0 = int2( floor( fPos ) );
			const float2 frac = clamp( fPos - float2( p0 ), float2( 0.0f ), float2( 1.0f ) );
			const int2 maxCoord = int2( int32_t( fomDim ) - 1 );
			const uint2 c00 = uint2( clamp( p0 + int2( 0, 0 ), int2( 0 ), maxCoord ) );
			const uint2 c10 = uint2( clamp( p0 + int2( 1, 0 ), int2( 0 ), maxCoord ) );
			const uint2 c01 = uint2( clamp( p0 + int2( 0, 1 ), int2( 0 ), maxCoord ) );
			const uint2 c11 = uint2( clamp( p0 + int2( 1, 1 ), int2( 0 ), maxCoord ) );
			const float t00 = shadowEvaluateFejerFomTransmittance(
				float4( fomTex0.read( c00 ) ), float4( fomTex1.read( c00 ) ), dRecv, fomHarmonics );
			const float t10 = shadowEvaluateFejerFomTransmittance(
				float4( fomTex0.read( c10 ) ), float4( fomTex1.read( c10 ) ), dRecv, fomHarmonics );
			const float t01 = shadowEvaluateFejerFomTransmittance(
				float4( fomTex0.read( c01 ) ), float4( fomTex1.read( c01 ) ), dRecv, fomHarmonics );
			const float t11 = shadowEvaluateFejerFomTransmittance(
				float4( fomTex0.read( c11 ) ), float4( fomTex1.read( c11 ) ), dRecv, fomHarmonics );
			fomTrans = mix( mix( t00, t10, frac.x ), mix( t01, t11, frac.x ), frac.y );
		}
	}

	const float3 combined = float3( opaqueVis ) * transAtten * fomTrans;
	ShadowEvalResult out;
	out.rgbVisibility = float4( combined, opaqueVis );
	out.diagnostics = float4( penumbraUv, avgBlocker, fomTrans, blockerRatio );
	results[gid] = out;
}

// ============================================================================
// Kernel 5: Zero-Loss Dynamic Multi-Slice VSM Pool Expansion Copy
// ============================================================================
kernel void shadowCopyVsmPoolSlicesKernel( constant VsmPoolCopyUniforms& u [[buffer( 0 )]],
										   texture2d_array<float, access::read> srcPool [[texture( 0 )]],
										   texture2d_array<float, access::write> dstPool [[texture( 1 )]],
										   uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= u.sliceWidth || gid.y >= u.sliceHeight || gid.z >= u.sliceCount ) {
		return;
	}
	if ( gid.z >= srcPool.get_array_size() || gid.z >= dstPool.get_array_size() ) {
		return;
	}
	const float d = srcPool.read( gid.xy, gid.z ).r;
	dstPool.write( float4( d, 0.0f, 0.0f, 1.0f ), gid.xy, gid.z );
}

// ============================================================================
// Kernel 6: GPU Screen-Depth -> Virtual Page Request Bitmap + Priority Feedback
//
// Reads screen-space depth, reconstructs world position via invCameraViewProj,
// projects into light space via lightViewProj, and emits SIMD-coalesced
// virtual page request bits & distance-weighted residency priorities!
// ============================================================================
kernel void shadowAnalyzeDepthPageRequestsKernel( constant VsmPageFeedbackUniforms& u [[buffer( 0 )]],
												  device atomic_uint* pageRequestBitmap [[buffer( 1 )]],
												  device atomic_uint* pageRequestPriority [[buffer( 2 )]],
												  texture2d<float, access::read> screenDepthTex [[texture( 0 )]],
												  uint2 gid [[thread_position_in_grid]],
												  uint32_t simdLane [[thread_index_in_simdgroup]] ) {
	const uint32_t screenW = u.dimsAndFlags.x;
	const uint32_t screenH = u.dimsAndFlags.y;
	const uint32_t vDim = max( u.dimsAndFlags.z, 1u );
	const bool depthReversed = ( u.dimsAndFlags.w & kVsmFeedbackDepthReversed ) != 0u;
	const uint32_t totalVPages = vDim * vDim;

	bool hasReq = false;
	uint32_t reqVIdx = 0u;
	uint32_t reqPrio = 0u;

	if ( gid.x < screenW && gid.y < screenH ) {
		const float depth = screenDepthTex.read( gid ).r;
		const bool validSurface = depthReversed ? ( depth > 1e-6f && depth <= 1.0f )
												: ( depth >= 0.0f && depth < 0.99999f );
		if ( validSurface ) {
			const float2 screenUv = ( float2( gid ) + 0.5f ) / float2( float( screenW ), float( screenH ) );
			const float4 clipPos = float4( screenUv.x * 2.0f - 1.0f, 1.0f - screenUv.y * 2.0f, depth, 1.0f );
			const float4 worldH = u.invCameraViewProj * clipPos;
			if ( fabs( worldH.w ) > 1e-6f ) {
				const float3 worldPos = worldH.xyz / worldH.w;
				const float4 lightClip = u.lightViewProj * float4( worldPos, 1.0f );
				if ( fabs( lightClip.w ) > 1e-6f ) {
					const float3 lightNdc = lightClip.xyz / lightClip.w;
					const float2 lightUv = float2( 0.5f + 0.5f * lightNdc.x, 0.5f - 0.5f * lightNdc.y );
					if ( lightUv.x >= 0.0f && lightUv.x < 1.0f && lightUv.y >= 0.0f && lightUv.y < 1.0f &&
						 lightNdc.z >= 0.0f && lightNdc.z <= 1.0f ) {
						const uint32_t vx = min( uint32_t( lightUv.x * float( vDim ) ), vDim - 1u );
						const uint32_t vy = min( uint32_t( lightUv.y * float( vDim ) ), vDim - 1u );
						reqVIdx = vy * vDim + vx;
						const float distCm = max( length( worldPos - u.cameraPosAndPriority.xyz ), 1.0f );
						const float prioScale = max( u.cameraPosAndPriority.w, 100.0f );
						reqPrio = clamp( uint32_t( prioScale / distCm ), 1u, 65535u );
						hasReq = ( reqVIdx < totalVPages );
					}
				}
			}
		}
	}

	// 32-wide Apple Silicon SIMD-group coalescing: deduplicate sibling pixel requests targeting the same VSM page!
	uint32_t pendingMask = static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( hasReq ) ) );
	while ( pendingMask != 0u ) {
		const uint32_t leader = ctz( pendingMask );
		const uint32_t leaderPage = simd_broadcast( reqVIdx, ushort( leader ) );
		const bool matchesLeader = hasReq && ( reqVIdx == leaderPage );
		const uint32_t sameMask =
			static_cast<uint32_t>( static_cast<simd_vote::vote_t>( simd_ballot( matchesLeader ) ) );
		const uint32_t maxPrio = simd_max( matchesLeader ? reqPrio : 0u );
		if ( simdLane == leader && leaderPage < totalVPages ) {
			const uint32_t wordIdx = leaderPage >> 5u;
			const uint32_t bitMask = 1u << ( leaderPage & 31u );
			atomic_fetch_or_explicit( &pageRequestBitmap[wordIdx], bitMask, memory_order_relaxed );
			if ( maxPrio > 0u ) {
				atomic_fetch_max_explicit( &pageRequestPriority[leaderPage], maxPrio, memory_order_relaxed );
			}
		}
		pendingMask &= ~sameMask;
	}
}
