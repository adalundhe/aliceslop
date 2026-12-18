#include <metal_stdlib>
using namespace metal;

#ifndef ORRA_PHYSICS_DEFORMATION_NESTED_CLIPMAP_H
#include "NestedDeformationClipmap.h"
#endif

using namespace engine::physics::deformation::multiscale;

inline void markNestedTileBit( device atomic_uint* mask, uint tx, uint ty ) {
	const uint tileIdx = ty * kNestedTilesPerAxis + tx;
	atomic_fetch_or_explicit( &mask[tileIdx >> 5u], 1u << ( tileIdx & 31u ), memory_order_relaxed );
}

// ============================================================================
// 1. Multi-Scale Toroidal Poroelastic Stamp Kernel (1.5 cm / 6.0 cm / 24.0 cm)
// Supports BootSole (heel/arch/toe + lugs), BladeGouge, Capsule, and Ellipse
// with 4x supersampled analytical mass-conserving perimeter rim heave and
// threadgroup SRAM stamp culling (0 texture traffic on untouched tiles!).
// ============================================================================
kernel void nestedDeformStampKernel( texture2d<float, access::read_write> stateTex [[texture( 0 )]],
									 texture2d<float, access::read_write> auxTex [[texture( 1 )]],
									 constant NestedCascadeParams& params [[buffer( 0 )]],
									 const device NestedDeformStamp* stamps [[buffer( 1 )]],
									 device atomic_uint* activeTileMask [[buffer( 2 )]],
									 device atomic_uint* syncTileMask [[buffer( 3 )]],
									 uint2 gid [[thread_position_in_grid]],
									 uint2 tgId [[threadgroup_position_in_grid]],
									 uint2 lid [[thread_position_in_threadgroup]] ) {
	if ( params.stampCount == 0u || tgId.x >= kNestedTilesPerAxis || tgId.y >= kNestedTilesPerAxis )
		return;

	threadgroup NestedDeformStamp tgStamps[kNestedMaxStampsPerDispatch];
	threadgroup atomic_uint tgHitMask[2];

	const uint linearTid = lid.y * kNestedTileSize + lid.x;
	const float pitchCm = params.pitchCm;
	const float2 tileMinCm = float2( float( params.originCellX + int32_t( tgId.x * kNestedTileSize ) ),
									 float( params.originCellY + int32_t( tgId.y * kNestedTileSize ) ) ) *
							 pitchCm;
	const float2 tileMaxCm = tileMinCm + float2( float( kNestedTileSize ) * pitchCm );

	const bool inBounds = ( gid.x < kNestedGridSize && gid.y < kNestedGridSize );
	const float2 cellCenterCm = float2( float( params.originCellX + int32_t( gid.x ) ) + 0.5f,
										float( params.originCellY + int32_t( gid.y ) ) + 0.5f ) *
								pitchCm;
	const uint2 phys = uint2( ( gid.x + uint( params.originCellX ) ) & kNestedGridMask,
							  ( gid.y + uint( params.originCellY ) ) & kNestedGridMask );
	float4 state = float4( 0.0f );
	float4 aux = float4( 0.0f );
	bool cellLoaded = false;
	bool tileMarked = false;
	bool modified = false;

	const float2 subOffsets[4] = { float2( -0.25f, -0.25f ), float2( 0.25f, -0.25f ), float2( -0.25f, 0.25f ),
								   float2( 0.25f, 0.25f ) };

	for ( uint batchBase = 0u; batchBase < params.stampCount; batchBase += kNestedMaxStampsPerDispatch ) {
		const uint batchCount = min( params.stampCount - batchBase, kNestedMaxStampsPerDispatch );
		if ( linearTid < 2u )
			atomic_store_explicit( &tgHitMask[linearTid], 0u, memory_order_relaxed );
		if ( linearTid < batchCount )
			tgStamps[linearTid] = stamps[batchBase + linearTid];
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( linearTid < batchCount ) {
			const NestedDeformStamp st = tgStamps[linearTid];
			const float halfL = max( 1.0f, st.centerAndRadius.z );
			const float halfW = max( 1.0f, st.centerAndRadius.w );
			const float rimW = max( 1.0f, st.loadAndSuction.w );
			const float maxReach = max( halfL, halfW ) + rimW + pitchCm * 1.5f;
			const float2 c = st.centerAndRadius.xy;
			if ( c.x + maxReach >= tileMinCm.x && c.x - maxReach <= tileMaxCm.x &&
				 c.y + maxReach >= tileMinCm.y && c.y - maxReach <= tileMaxCm.y ) {
				atomic_fetch_or_explicit( &tgHitMask[linearTid >> 5u], 1u << ( linearTid & 31u ),
										  memory_order_relaxed );
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		const uint hitWords[2] = { atomic_load_explicit( &tgHitMask[0], memory_order_relaxed ),
								   atomic_load_explicit( &tgHitMask[1], memory_order_relaxed ) };
		if ( ( hitWords[0] | hitWords[1] ) == 0u )
			continue;

		if ( !tileMarked ) {
			tileMarked = true;
			if ( linearTid == 0u ) {
				markNestedTileBit( syncTileMask, tgId.x, tgId.y );
				const int txMin = max( 0, int( tgId.x ) - 1 );
				const int txMax = min( int( kNestedTilesPerAxis ) - 1, int( tgId.x ) + 1 );
				const int tyMin = max( 0, int( tgId.y ) - 1 );
				const int tyMax = min( int( kNestedTilesPerAxis ) - 1, int( tgId.y ) + 1 );
				for ( int ty = tyMin; ty <= tyMax; ++ty ) {
					for ( int tx = txMin; tx <= txMax; ++tx )
						markNestedTileBit( activeTileMask, uint( tx ), uint( ty ) );
				}
			}
		}

		if ( inBounds ) {
			if ( !cellLoaded ) {
				state = stateTex.read( phys );
				aux = auxTex.read( phys );
				cellLoaded = true;
			}

			// Deterministic ascending input-order stamp evaluation (independent of warp/atomic arrival order).
			for ( uint wordIdx = 0u; wordIdx < 2u; ++wordIdx ) {
				uint mask = hitWords[wordIdx];
				while ( mask != 0u ) {
					const uint bit = ctz( mask );
					mask &= ( mask - 1u );
					const NestedDeformStamp st = tgStamps[( wordIdx << 5u ) | bit];
					const float2 centerCm = st.centerAndRadius.xy;
					const float halfL = max( 1.0f, st.centerAndRadius.z );
					const float halfW = max( 1.0f, st.centerAndRadius.w );
					const float rimW = max( 1.0f, st.loadAndSuction.w );
					const float maxReach = max( halfL, halfW ) + rimW + pitchCm * 1.5f;
					const float2 coarse = abs( cellCenterCm - centerCm );
					if ( coarse.x > maxReach || coarse.y > maxReach )
						continue;

					const float2 fwd = st.dirAndShear.xy;
					const float2 right = float2( -fwd.y, fwd.x );
					const float2 shearN = st.dirAndShear.zw;
					const float shearMag = length( shearN );
					const float2 shearDir = ( shearMag > 1e-3f ) ? ( shearN / shearMag ) : fwd;

					const float normalN = max( 0.0f, st.loadAndSuction.x );
					const float durationS = max( 1e-4f, st.loadAndSuction.y );
					const float liftVelMps = max( 0.0f, st.loadAndSuction.z );

					const float yieldPa = max( 1e3f, st.mechanical.y );
					const float compliance = max( 1e-12f, st.mechanical.z );
					const float layerMm = max( 2.0f, st.mechanical.w );

					const float porosity = clamp( st.poroelastic.x, 0.0f, 0.92f );
					const float hydCondMps = max( 0.0f, st.poroelastic.y );
					const float sat01 = clamp( st.poroelastic.z, 0.0f, 1.0f );
					const float cohesionPa = max( 0.0f, st.poroelastic.w );

					const float minR = max( 1.0f, min( halfL, halfW ) );
					const float dr = max( 0.25f, rimW / minR );
					const float rOut = 1.0f + dr;

					const float areaM2 = ( st.shapeKind == NestedShapeBladeGouge )
											 ? max( 1e-4f, ( 2.0f * halfL * 0.01f ) * ( 2.0f * halfW * 0.01f ) )
											 : max( 1e-4f, kNestedPi * ( halfL * 0.01f ) * ( halfW * 0.01f ) );
					const float pAvgPa = normalN / areaM2;
					const float peakStressPa = 2.0f * pAvgPa;

					const float effYieldPa = yieldPa * ( 1.0f + 2.5f * state.z );
					const float availPlasticMm = max( 0.0f, layerMm - state.x );
					float peakPlasticMm = 0.0f;
					if ( peakStressPa > effYieldPa && availPlasticMm > 0.0f ) {
						const float excessRatio = ( peakStressPa - effYieldPa ) / effYieldPa;
						peakPlasticMm =
							min( availPlasticMm, layerMm * 0.65f * ( 1.0f - exp( -0.90f * excessRatio ) ) );
					}

					const float compactionShare = clamp( porosity * ( 1.0f - state.z ) * 0.80f, 0.0f, 0.80f );
					const float displacedPeakMm = peakPlasticMm * ( 1.0f - compactionShare );
					const float beta = min( 0.55f, shearMag / max( 100.0f, normalN ) );

					float accPlastic = 0.0f;
					float accElastic = 0.0f;
					float accCompact = 0.0f;
					float accPoreKPa = 0.0f;
					float accRim = 0.0f;
					float accWater = 0.0f;
					float2 accShear = float2( 0.0f );

					for ( uint q = 0u; q < 4u; ++q ) {
						const float2 sampleCm = cellCenterCm + subOffsets[q] * pitchCm;
						const float2 rel = sampleCm - centerCm;
						const float u = dot( rel, fwd );
						const float v = dot( rel, right );

						float r = 10.0f;
						float wMod = 1.0f;
						evalNestedStampProfile( st.shapeKind, u, v, halfL, halfW, st.treadLugAmp, r, wMod );

						if ( r <= 1.0f ) {
							const float wIn = ( 1.0f - r * r ) * wMod;
							const float localStressPa = peakStressPa * wIn;
							const float dPlastic = peakPlasticMm * wIn;
							const float dElastic = min( layerMm * 0.35f, 1000.0f * localStressPa * compliance *
																			 ( layerMm * 0.001f ) );
							const float dCompact = ( 1.0f - state.z ) * compactionShare *
												   clamp( dPlastic / max( 4.0f, layerMm * 0.35f ), 0.0f, 1.0f );

							const float skemptonB = saturate( sat01 * ( 0.35f + 0.65f * porosity ) );
							float dPoreKPa = 0.001f * skemptonB * localStressPa;

							const float drainDepthM = max( 0.02f, layerMm * 0.001f );
							const float totalPosPorePa = max( 0.0f, ( state.w + dPoreKPa ) * 1000.0f );
							const float dWaterMm = 1000.0f * ( hydCondMps / ( 9806.65f * drainDepthM ) ) *
												   totalPosPorePa * durationS * sat01;

							if ( liftVelMps > 0.0f && cohesionPa > 0.0f && sat01 > 0.25f ) {
								const float suctionKPa =
									-0.001f * cohesionPa * sat01 * min( 3.0f, liftVelMps * 2.5f ) * wIn;
								dPoreKPa += suctionKPa;
							}

							const float shearSlipScale =
								min( 12.0f, ( shearMag / max( 1.0f, effYieldPa * areaM2 ) ) * 8.0f ) * wIn;

							accPlastic += dPlastic;
							accElastic += dElastic;
							accCompact += dCompact;
							accPoreKPa += dPoreKPa;
							accWater += dWaterMm;
							accShear += shearDir * shearSlipScale;
							modified = true;
						} else if ( r < rOut && displacedPeakMm > 0.0f ) {
							const float sParam = ( r - 1.0f ) / dr;
							const float oneMinusS = 1.0f - sParam;
							const float wRim = 16.0f * sParam * sParam * oneMinusS * oneMinusS;
							const float relLen = length( rel );
							const float2 outDir = ( relLen > 1e-4f ) ? ( rel / relLen ) : fwd;
							const float anisoGain =
								1.0f + ( ( shearMag > 1e-3f ) ? ( beta * dot( outDir, shearDir ) ) : 0.0f );
							accRim += displacedPeakMm * st.rimAreaScale * wRim * anisoGain;
							modified = true;
						}
					}

					state.x = min( layerMm, state.x + 0.25f * accPlastic );
					state.y = max( state.y, 0.25f * accElastic );
					state.z = saturate( state.z + 0.25f * accCompact );
					state.w = clamp( state.w + 0.25f * accPoreKPa, -80.0f, 400.0f );

					aux.x = min( layerMm * 0.85f, aux.x + 0.25f * accRim );
					aux.y = min( 25.0f, aux.y + 0.25f * accWater );
					aux.z = clamp( aux.z + 0.25f * accShear.x, -12.7f, 12.7f );
					aux.w = clamp( aux.w + 0.25f * accShear.y, -12.7f, 12.7f );
				}
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( modified ) {
		stateTex.write( state, phys );
		auxTex.write( aux, phys );
	}
}

// ============================================================================
// 2. Single-SIMDgroup GPU Active-Tile Compaction into Indirect Dispatch Args
// ============================================================================
kernel void nestedDeformBuildIndirectKernel( const device uint* activeTileMask [[buffer( 0 )]],
											 const device uint* syncTileMask [[buffer( 1 )]],
											 device uint* nextActiveTileMask [[buffer( 2 )]],
											 device uint* nextSyncTileMask [[buffer( 3 )]],
											 device uint* activeTileList [[buffer( 4 )]],
											 device NestedDeformIndirectArgs* indirectArgs [[buffer( 5 )]],
											 uint lane [[thread_index_in_simdgroup]] ) {
	uint w = activeTileMask[lane] | syncTileMask[lane];
	nextActiveTileMask[lane] = 0u;
	nextSyncTileMask[lane] = 0u;

	const uint cnt = popcount( w );
	uint dst = simd_prefix_exclusive_sum( cnt );
	const uint total = simd_sum( cnt );

	while ( w != 0u ) {
		const uint bit = ctz( w );
		w &= ( w - 1u );
		const uint tileIdx = ( lane << 5u ) | bit;
		activeTileList[dst++] = ( ( tileIdx >> 5u ) << 16u ) | ( tileIdx & 31u );
	}

	if ( lane == 0u )
		*indirectArgs = NestedDeformIndirectArgs{ total, 1u, 1u, total };
}

// ============================================================================
// 3. Temporal Halo-Blocked Poroelastic Relaxation Kernel (Biot/Kelvin-Voigt/Darcy/Snow)
// ============================================================================
kernel void nestedDeformRelaxKernel( texture2d<float, access::read> stateIn [[texture( 0 )]],
									 texture2d<float, access::read> auxIn [[texture( 1 )]],
									 texture2d<float, access::write> stateOut [[texture( 2 )]],
									 texture2d<float, access::write> auxOut [[texture( 3 )]],
									 constant NestedCascadeParams& params [[buffer( 0 )]],
									 const device uint* activeTileList [[buffer( 1 )]],
									 device atomic_uint* nextActiveTileMask [[buffer( 2 )]],
									 device atomic_uint* nextSyncTileMask [[buffer( 3 )]],
									 uint2 tgId [[threadgroup_position_in_grid]],
									 uint2 lid [[thread_position_in_threadgroup]],
									 uint sgId [[simdgroup_index_in_threadgroup]],
									 uint laneId [[thread_index_in_simdgroup]] ) {
	uint2 tileCoord = tgId;
	if ( params.useActiveTiles != 0u ) {
		const uint packed = activeTileList[tgId.x];
		tileCoord = uint2( packed & 0xFFFFu, packed >> 16u );
	}
	if ( tileCoord.x >= kNestedTilesPerAxis || tileCoord.y >= kNestedTilesPerAxis )
		return;

	const uint K = clamp( params.substeps, 1u, kNestedMaxRelaxSubsteps );
	const uint haloW = kNestedTileSize + 2u * K;
	const uint linearTid = lid.y * kNestedTileSize + lid.x;

	const int tileOx = int( tileCoord.x * kNestedTileSize );
	const int tileOy = int( tileCoord.y * kNestedTileSize );
	const int baseOx = tileOx - int( K );
	const int baseOy = tileOy - int( K );
	const uint originX = uint( params.originCellX );
	const uint originY = uint( params.originCellY );

	threadgroup float sP[2][24][24];
	threadgroup uint tgFlags[8];

	const uint totalHalo = haloW * haloW;
	for ( uint idx = linearTid; idx < totalHalo; idx += 256u ) {
		const uint sy = idx / haloW;
		const uint sx = idx - sy * haloW;
		const uint lox = uint( clamp( baseOx + int( sx ), 0, int( kNestedGridSize ) - 1 ) );
		const uint loy = uint( clamp( baseOy + int( sy ), 0, int( kNestedGridSize ) - 1 ) );
		const uint2 phys = uint2( ( lox + originX ) & kNestedGridMask, ( loy + originY ) & kNestedGridMask );
		sP[0][sy][sx] = stateIn.read( phys ).w;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const int ownOx = tileOx + int( lid.x );
	const int ownOy = tileOy + int( lid.y );
	const uint2 ownPhys =
		uint2( ( uint( ownOx ) + originX ) & kNestedGridMask, ( uint( ownOy ) + originY ) & kNestedGridMask );
	float4 state = stateIn.read( ownPhys );
	float4 aux = auxIn.read( ownPhys );
	const half4 origStateH = half4( state );
	const half4 origAuxH = half4( aux );

	if ( params.dt > 0.0f ) {
		const float alpha = params.poreAlpha;
		const float drainDecay = params.drainDecay;
		const float oneMinusDrain = 1.0f - drainDecay;
		const float storage = max( 0.0f, params.storageMmPerKPa );
		const float elasticDecay = params.elasticDecay;
		const float sinterGain = params.sinterGain;
		const float washDecay = params.washDecay;
		const float snowFill = params.snowFillStep;

		const uint ownLx = lid.x + K;
		const uint ownLy = lid.y + K;
		const uint ownLxL = ( ownOx > 0 ) ? ( ownLx - 1u ) : ownLx;
		const uint ownLxR = ( ownOx + 1 < int( kNestedGridSize ) ) ? ( ownLx + 1u ) : ownLx;
		const uint ownLyD = ( ownOy > 0 ) ? ( ownLy - 1u ) : ownLy;
		const uint ownLyU = ( ownOy + 1 < int( kNestedGridSize ) ) ? ( ownLy + 1u ) : ownLy;

		for ( uint step = 0u; step < K; ++step ) {
			const uint src = step & 1u;
			const uint dst = src ^ 1u;

			const float pC = sP[src][ownLy][ownLx];
			const float pL = sP[src][ownLy][ownLxL];
			const float pR = sP[src][ownLy][ownLxR];
			const float pD = sP[src][ownLyD][ownLx];
			const float pU = sP[src][ownLyU][ownLx];
			const float diffusedP = pC + alpha * ( pL + pR + pD + pU - 4.0f * pC );
			if ( diffusedP > 0.0f )
				aux.y = min( 25.0f, aux.y + diffusedP * oneMinusDrain * storage );
			const float nextP = diffusedP * drainDecay;
			state.w = ( abs( nextP ) < 1e-5f ) ? 0.0f : nextP;

			state.y *= elasticDecay;
			if ( sinterGain > 0.0f && state.x > 0.05f )
				state.z = saturate( state.z + ( 0.95f - state.z ) * sinterGain );
			if ( washDecay < 1.0f ) {
				state.x *= washDecay;
				aux.x *= washDecay;
			}
			if ( snowFill > 0.0f ) {
				state.x = max( 0.0f, state.x - snowFill );
				aux.x = max( 0.0f, aux.x - snowFill * 0.5f );
			}

			if ( step + 1u < K ) {
				const uint lo = step + 1u;
				const uint boxDim = haloW - 2u * lo;
				const uint boxCount = boxDim * boxDim;
				for ( uint idx = linearTid; idx < boxCount; idx += 256u ) {
					const uint by = idx / boxDim;
					const uint bx = idx - by * boxDim;
					const uint sy = lo + by;
					const uint sx = lo + bx;
					const int oxCell = baseOx + int( sx );
					const int oyCell = baseOy + int( sy );
					const uint sxL = ( oxCell > 0 ) ? ( sx - 1u ) : sx;
					const uint sxR = ( oxCell + 1 < int( kNestedGridSize ) ) ? ( sx + 1u ) : sx;
					const uint syD = ( oyCell > 0 ) ? ( sy - 1u ) : sy;
					const uint syU = ( oyCell + 1 < int( kNestedGridSize ) ) ? ( sy + 1u ) : sy;
					const float hc = sP[src][sy][sx];
					const float hd = hc + alpha * ( sP[src][sy][sxL] + sP[src][sy][sxR] + sP[src][syD][sx] +
													sP[src][syU][sx] - 4.0f * hc );
					const float hn = hd * drainDecay;
					sP[dst][sy][sx] = ( abs( hn ) < 1e-5f ) ? 0.0f : hn;
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
		}
	}

	stateOut.write( state, ownPhys );
	auxOut.write( aux, ownPhys );

	if ( params.useActiveTiles != 0u ) {
		const bool hasPore = abs( state.w ) > 1e-5f;
		const bool stillDynamic = hasPore || ( state.y > 1e-5f ) ||
								  ( params.sinterGain > 0.0f && state.x > 0.05f && state.z < 0.945f ) ||
								  ( params.washDecay < 1.0f && ( state.x > 1e-5f || aux.x > 1e-5f ) ) ||
								  ( params.snowFillStep > 0.0f && ( state.x > 1e-5f || aux.x > 1e-5f ) );
		const bool changed = any( half4( state ) != origStateH ) || any( half4( aux ) != origAuxH );
		const bool wakeW = hasPore && ( lid.x < K );
		const bool wakeE = hasPore && ( lid.x + K >= kNestedTileSize );
		const bool wakeS = hasPore && ( lid.y < K );
		const bool wakeN = hasPore && ( lid.y + K >= kNestedTileSize );

		uint sgMask = 0u;
		if ( simd_any( stillDynamic ) )
			sgMask |= 1u;
		if ( simd_any( changed ) )
			sgMask |= 2u;
		if ( simd_any( wakeW ) )
			sgMask |= 4u;
		if ( simd_any( wakeE ) )
			sgMask |= 8u;
		if ( simd_any( wakeS ) )
			sgMask |= 16u;
		if ( simd_any( wakeN ) )
			sgMask |= 32u;

		if ( laneId == 0u )
			tgFlags[sgId] = sgMask;
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( linearTid == 0u ) {
			uint f = tgFlags[0] | tgFlags[1] | tgFlags[2] | tgFlags[3] | tgFlags[4] | tgFlags[5] | tgFlags[6] |
					 tgFlags[7];
			if ( f & 1u )
				markNestedTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y );
			if ( f & 2u )
				markNestedTileBit( nextSyncTileMask, tileCoord.x, tileCoord.y );
			if ( ( f & 4u ) && tileCoord.x > 0u )
				markNestedTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y );
			if ( ( f & 8u ) && tileCoord.x + 1u < kNestedTilesPerAxis )
				markNestedTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y );
			if ( ( f & 16u ) && tileCoord.y > 0u )
				markNestedTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y - 1u );
			if ( ( f & 32u ) && tileCoord.y + 1u < kNestedTilesPerAxis )
				markNestedTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y + 1u );
			if ( ( f & 4u ) && ( f & 16u ) && tileCoord.x > 0u && tileCoord.y > 0u )
				markNestedTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y - 1u );
			if ( ( f & 8u ) && ( f & 16u ) && tileCoord.x + 1u < kNestedTilesPerAxis && tileCoord.y > 0u )
				markNestedTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y - 1u );
			if ( ( f & 4u ) && ( f & 32u ) && tileCoord.x > 0u && tileCoord.y + 1u < kNestedTilesPerAxis )
				markNestedTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y + 1u );
			if ( ( f & 8u ) && ( f & 32u ) && tileCoord.x + 1u < kNestedTilesPerAxis &&
				 tileCoord.y + 1u < kNestedTilesPerAxis )
				markNestedTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y + 1u );
		}
	}
}

// ============================================================================
// 4. Sparse Persistent Delta Page Cache GPU Eviction & Restoration Kernels
// Packs evicted 16x16 tiles into lossless 8 B/cell quantized staging buffers
// and restores (or zero-clears) scrolled-in tiles in 1 threadgroup per tile!
// ============================================================================
kernel void nestedDeformEvictTilesKernel( texture2d<float, access::read> stateTex [[texture( 0 )]],
										  texture2d<float, access::read> auxTex [[texture( 1 )]],
										  const device DeformTileTransferDesc* descs [[buffer( 0 )]],
										  device PackedDeformCell* stagingCells [[buffer( 1 )]],
										  constant uint32_t& tileCount [[buffer( 2 )]],
										  uint2 tgId [[threadgroup_position_in_grid]],
										  uint2 lid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= tileCount )
		return;
	const DeformTileTransferDesc desc = descs[tgId.x];
	const uint2 phys =
		uint2( desc.physTileX * kNestedTileSize + lid.x, desc.physTileY * kNestedTileSize + lid.y );
	const float4 st = stateTex.read( phys );
	const float4 aux = auxTex.read( phys );
	const uint localIdx = lid.y * kNestedTileSize + lid.x;
	stagingCells[desc.stagingIndex * kNestedTileCells + localIdx] = packDeformCell( st, aux );
}

kernel void nestedDeformRestoreTilesKernel( texture2d<float, access::write> stateTex [[texture( 0 )]],
											texture2d<float, access::write> auxTex [[texture( 1 )]],
											const device DeformTileTransferDesc* descs [[buffer( 0 )]],
											const device PackedDeformCell* stagingCells [[buffer( 1 )]],
											constant uint32_t& tileCount [[buffer( 2 )]],
											device atomic_uint* activeTileMask [[buffer( 3 )]],
											uint2 tgId [[threadgroup_position_in_grid]],
											uint2 lid [[thread_position_in_threadgroup]] ) {
	if ( tgId.x >= tileCount )
		return;
	const DeformTileTransferDesc desc = descs[tgId.x];
	const uint2 phys =
		uint2( desc.physTileX * kNestedTileSize + lid.x, desc.physTileY * kNestedTileSize + lid.y );
	float4 st = float4( 0.0f );
	float4 aux = float4( 0.0f );
	if ( desc.stagingIndex != 0xFFFFFFFFu ) {
		const uint localIdx = lid.y * kNestedTileSize + lid.x;
		unpackDeformCell( stagingCells[desc.stagingIndex * kNestedTileCells + localIdx], st, aux );
	}
	stateTex.write( st, phys );
	auxTex.write( aux, phys );
	if ( lid.x == 0u && lid.y == 0u && ( desc.flags & kDeformTileFlagMarkActive ) != 0u &&
		 ( desc.flags & kDeformTileFlagHasLogicalTile ) != 0u ) {
		const uint tx = ( desc.flags >> 8u ) & 0xFFu;
		const uint ty = ( desc.flags >> 16u ) & 0xFFu;
		if ( tx < kNestedTilesPerAxis && ty < kNestedTilesPerAxis )
			markNestedTileBit( activeTileMask, tx, ty );
	}
}

// ============================================================================
// 5. Unified 3-Cascade Authoritative Sampling Kernel (Terrain + Physics + IK)
// Picks finest cascade covering worldXYCm (0: 1.5 cm -> 1: 6 cm -> 2: 24 cm)
// and smoothly blends across outer cascade borders over `cascade_blend_tiles`!
// ============================================================================
inline NestedDeformSample sampleSingleCascadeGpu( float2 worldXYCm, int32_t originCellX, int32_t originCellY,
												  float invPitchCm, uint32_t cascadeIdx,
												  texture2d<float, access::read> stateTex,
												  texture2d<float, access::read> auxTex,
												  thread float& outEdgeDistCells ) {
	NestedDeformSample s{};
	s.cascadeIndex = 3u;
	s.validWeight = 0.0f;
	outEdgeDistCells = 0.0f;

	const float maxCoord = float( kNestedGridSize - 1u );
	const float fx = worldXYCm.x * invPitchCm - float( originCellX ) - 0.5f;
	const float fy = worldXYCm.y * invPitchCm - float( originCellY ) - 0.5f;
	if ( fx < 0.0f || fy < 0.0f || fx >= maxCoord || fy >= maxCoord )
		return s;

	outEdgeDistCells = min( min( fx, maxCoord - fx ), min( fy, maxCoord - fy ) );

	const int32_t ix = int32_t( floor( fx ) );
	const int32_t iy = int32_t( floor( fy ) );
	const float tx = fx - float( ix );
	const float ty = fy - float( iy );

	const uint x0 = uint( originCellX + ix ) & kNestedGridMask;
	const uint y0 = uint( originCellY + iy ) & kNestedGridMask;
	const uint x1 = ( x0 + 1u ) & kNestedGridMask;
	const uint y1 = ( y0 + 1u ) & kNestedGridMask;

	const float4 st00 = stateTex.read( uint2( x0, y0 ) );
	const float4 st10 = stateTex.read( uint2( x1, y0 ) );
	const float4 st01 = stateTex.read( uint2( x0, y1 ) );
	const float4 st11 = stateTex.read( uint2( x1, y1 ) );
	const float4 st = mix( mix( st00, st10, tx ), mix( st01, st11, tx ), ty );

	const float4 ax00 = auxTex.read( uint2( x0, y0 ) );
	const float4 ax10 = auxTex.read( uint2( x1, y0 ) );
	const float4 ax01 = auxTex.read( uint2( x0, y1 ) );
	const float4 ax11 = auxTex.read( uint2( x1, y1 ) );
	const float4 ax = mix( mix( ax00, ax10, tx ), mix( ax01, ax11, tx ), ty );

	s.netDisplacementMm = nestedNetDisplacementMm( st, ax );
	s.plasticDepthMm = st.x;
	s.rimHeightMm = ax.x;
	s.squeezedWaterMm = ax.y;
	s.compaction01 = st.z;
	s.porePressureKPa = st.w;
	s.cascadeIndex = cascadeIdx;
	s.validWeight = 1.0f;
	return s;
}

inline NestedDeformSample blendNestedDeformSamples( NestedDeformSample fine, NestedDeformSample coarse,
													float wFine ) {
	NestedDeformSample out = fine;
	out.netDisplacementMm = mix( coarse.netDisplacementMm, fine.netDisplacementMm, wFine );
	out.plasticDepthMm = mix( coarse.plasticDepthMm, fine.plasticDepthMm, wFine );
	out.rimHeightMm = mix( coarse.rimHeightMm, fine.rimHeightMm, wFine );
	out.squeezedWaterMm = mix( coarse.squeezedWaterMm, fine.squeezedWaterMm, wFine );
	out.compaction01 = mix( coarse.compaction01, fine.compaction01, wFine );
	out.porePressureKPa = mix( coarse.porePressureKPa, fine.porePressureKPa, wFine );
	out.validWeight = mix( coarse.validWeight, fine.validWeight, wFine );
	return out;
}

kernel void sampleNestedDeformationBatchKernel( texture2d<float, access::read> state0 [[texture( 0 )]],
												texture2d<float, access::read> aux0 [[texture( 1 )]],
												texture2d<float, access::read> state1 [[texture( 2 )]],
												texture2d<float, access::read> aux1 [[texture( 3 )]],
												texture2d<float, access::read> state2 [[texture( 4 )]],
												texture2d<float, access::read> aux2 [[texture( 5 )]],
												constant NestedClipmapLookupUniforms& u [[buffer( 0 )]],
												const device float2* queryWorldXYCm [[buffer( 1 )]],
												device NestedDeformSample* outSamples [[buffer( 2 )]],
												constant uint32_t& queryCount [[buffer( 3 )]],
												uint gid [[thread_position_in_grid]] ) {
	if ( gid >= queryCount )
		return;
	const float2 xy = queryWorldXYCm[gid];
	const float blendCells =
		( u.invPitchCm[3] > 0.0f ) ? u.invPitchCm[3] : ( u.pitchCm[3] * float( kNestedTileSize ) );

	float edge0 = 0.0f;
	NestedDeformSample s = sampleSingleCascadeGpu( xy, u.originCellX[0], u.originCellY[0], u.invPitchCm[0], 0u,
												   state0, aux0, edge0 );
	if ( s.validWeight > 0.5f ) {
		if ( blendCells > 0.0f && edge0 < blendCells ) {
			float edge1 = 0.0f;
			const NestedDeformSample coarse = sampleSingleCascadeGpu(
				xy, u.originCellX[1], u.originCellY[1], u.invPitchCm[1], 1u, state1, aux1, edge1 );
			if ( coarse.validWeight > 0.5f )
				s = blendNestedDeformSamples( s, coarse, smoothstep( 0.0f, blendCells, edge0 ) );
		}
		outSamples[gid] = s;
		return;
	}

	float edge1 = 0.0f;
	s = sampleSingleCascadeGpu( xy, u.originCellX[1], u.originCellY[1], u.invPitchCm[1], 1u, state1, aux1,
								edge1 );
	if ( s.validWeight > 0.5f ) {
		if ( blendCells > 0.0f && edge1 < blendCells ) {
			float edge2 = 0.0f;
			const NestedDeformSample coarse = sampleSingleCascadeGpu(
				xy, u.originCellX[2], u.originCellY[2], u.invPitchCm[2], 2u, state2, aux2, edge2 );
			if ( coarse.validWeight > 0.5f )
				s = blendNestedDeformSamples( s, coarse, smoothstep( 0.0f, blendCells, edge1 ) );
		}
		outSamples[gid] = s;
		return;
	}

	float edge2 = 0.0f;
	NestedDeformSample s2 = sampleSingleCascadeGpu( xy, u.originCellX[2], u.originCellY[2], u.invPitchCm[2], 2u,
													state2, aux2, edge2 );
	if ( s2.validWeight > 0.5f && blendCells > 0.0f && edge2 < blendCells ) {
		const float outerFade = smoothstep( 0.0f, blendCells, edge2 );
		s2.netDisplacementMm *= outerFade;
		s2.plasticDepthMm *= outerFade;
		s2.rimHeightMm *= outerFade;
		s2.squeezedWaterMm *= outerFade;
		s2.compaction01 *= outerFade;
		s2.porePressureKPa *= outerFade;
		s2.validWeight *= outerFade;
	}
	outSamples[gid] = s2;
}
