#include <metal_stdlib>
#include "DeformationField.hpp"

using namespace metal;
using namespace engine::physics::deformation;

inline void markTileBit( device atomic_uint* mask, uint tx, uint ty ) {
	const uint tileIdx = ty * TilesPerAxis + tx;
	atomic_fetch_or_explicit( &mask[tileIdx >> 5u], 1u << ( tileIdx & 31u ), memory_order_relaxed );
}

// Logical-window (16x16 tiled) stamp pass: caches stamps in threadgroup SRAM once,
// early-outs entire tiles outside stamp AABBs, and marks touched tiles + 1-ring halo active.
kernel void stampDeformation( texture2d<float, access::read_write> stateTex [[texture( 0 )]],
							  texture2d<float, access::read_write> auxTex [[texture( 1 )]],
							  constant DeformationParams& params [[buffer( 0 )]],
							  const device DeformationStamp* stamps [[buffer( 1 )]],
							  device atomic_uint* activeTileMask [[buffer( 2 )]],
							  device atomic_uint* syncTileMask [[buffer( 3 )]],
							  uint2 gid [[thread_position_in_grid]],
							  uint2 tgId [[threadgroup_position_in_grid]],
							  uint2 lid [[thread_position_in_threadgroup]] ) {
	if ( params.stampCount == 0u || tgId.x >= TilesPerAxis || tgId.y >= TilesPerAxis )
		return;

	threadgroup DeformationStamp tgStamps[MaxStampsPerDispatch];
	threadgroup atomic_uint tgHitMask[2];

	const uint linearTid = lid.y * TileSize + lid.x;
	const float pitchCm = params.pitchCm;
	const float2 tileMinCm = float2( float( params.originCellX + int32_t( tgId.x * TileSize ) ),
									 float( params.originCellY + int32_t( tgId.y * TileSize ) ) ) *
							 pitchCm;
	const float2 tileMaxCm = tileMinCm + float2( float( TileSize ) * pitchCm );

	const bool inBounds = ( gid.x < GridSize && gid.y < GridSize );
	const float2 cellCenterCm = float2( float( params.originCellX + int32_t( gid.x ) ) + 0.5f,
										float( params.originCellY + int32_t( gid.y ) ) + 0.5f ) *
								pitchCm;
	const uint2 phys = uint2( ( gid.x + uint( params.originCellX ) ) & GridMask,
							  ( gid.y + uint( params.originCellY ) ) & GridMask );
	float4 state = float4( 0.f );
	float4 aux = float4( 0.f );
	bool cellLoaded = false;
	bool tileMarked = false;
	bool modified = false;

	const float2 subOffsets[4] = { float2( -0.25f, -0.25f ), float2( 0.25f, -0.25f ), float2( -0.25f, 0.25f ),
								   float2( 0.25f, 0.25f ) };

	for ( uint batchBase = 0u; batchBase < params.stampCount; batchBase += MaxStampsPerDispatch ) {
		const uint batchCount = min( params.stampCount - batchBase, MaxStampsPerDispatch );
		if ( linearTid < 2u )
			atomic_store_explicit( &tgHitMask[linearTid], 0u, memory_order_relaxed );
		if ( linearTid < batchCount )
			tgStamps[linearTid] = stamps[batchBase + linearTid];
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( linearTid < batchCount ) {
			const DeformationStamp st = tgStamps[linearTid];
			const float halfL = max( 4.f, st.centerAndRadius.z );
			const float halfW = max( 4.f, st.centerAndRadius.w );
			const float rimW = max( 2.f, st.loadAndSuction.w );
			const float maxReach = max( halfL, halfW ) + rimW + pitchCm;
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
				markTileBit( syncTileMask, tgId.x, tgId.y );
				const int txMin = max( 0, int( tgId.x ) - 1 );
				const int txMax = min( int( TilesPerAxis ) - 1, int( tgId.x ) + 1 );
				const int tyMin = max( 0, int( tgId.y ) - 1 );
				const int tyMax = min( int( TilesPerAxis ) - 1, int( tgId.y ) + 1 );
				for ( int ty = tyMin; ty <= tyMax; ++ty ) {
					for ( int tx = txMin; tx <= txMax; ++tx )
						markTileBit( activeTileMask, uint( tx ), uint( ty ) );
				}
			}
		}

		if ( inBounds ) {
			// Deterministic ascending input-order stamp evaluation (independent of warp/atomic arrival order).
			for ( uint wordIdx = 0u; wordIdx < 2u; ++wordIdx ) {
				uint mask = hitWords[wordIdx];
				while ( mask != 0u ) {
					const uint bit = ctz( mask );
					mask &= ( mask - 1u );
					const DeformationStamp st = tgStamps[( wordIdx << 5u ) | bit];
					const float2 centerCm = st.centerAndRadius.xy;
					const float halfL = max( 4.f, st.centerAndRadius.z );
					const float halfW = max( 4.f, st.centerAndRadius.w );
					const float rimW = max( 2.f, st.loadAndSuction.w );
					const float maxReach = max( halfL, halfW ) + rimW + pitchCm;
					const float2 coarse = abs( cellCenterCm - centerCm );
					if ( coarse.x > maxReach || coarse.y > maxReach )
						continue;

					if ( !cellLoaded ) {
						state = stateTex.read( phys );
						aux = auxTex.read( phys );
						cellLoaded = true;
					}
					modified = true;

					const float2 fwd = st.dirAndShear.xy;
					const float2 right = float2( -fwd.y, fwd.x );
					const float2 shearN = st.dirAndShear.zw;
					const float shearMag = length( shearN );
					const float2 shearDir = shearMag > 1.e-3f ? ( shearN / shearMag ) : fwd;

					const float normalN = max( 0.f, st.loadAndSuction.x );
					const float durationS = max( 1.e-4f, st.loadAndSuction.y );
					const float liftVelMps = max( 0.f, st.loadAndSuction.z );

					const float yieldPa = max( 1.e3f, st.mechanical.y );
					const float compliance = max( 1.e-12f, st.mechanical.z );
					const float layerMm = max( 2.f, st.mechanical.w );

					const float porosity = clamp( st.poroelastic.x, 0.f, 0.92f );
					const float hydCondMps = max( 0.f, st.poroelastic.y );
					const float sat01 = clamp( st.poroelastic.z, 0.f, 1.f );
					const float cohesionPa = max( 0.f, st.poroelastic.w );

					const float minR = min( halfL, halfW );
					const float dr = max( 0.25f, rimW / minR );
					const float rOut = 1.f + dr;

					const float areaM2 = 3.14159265f * ( halfL * 0.01f ) * ( halfW * 0.01f );
					const float pAvgPa = normalN / max( 1.e-4f, areaM2 );
					const float peakStressPa = 2.f * pAvgPa;

					const float effYieldPa = yieldPa * ( 1.f + 2.5f * state.z );
					const float availPlasticMm = max( 0.f, layerMm - state.x );
					float peakPlasticMm = 0.f;
					if ( peakStressPa > effYieldPa && availPlasticMm > 0.f ) {
						const float excessRatio = ( peakStressPa - effYieldPa ) / effYieldPa;
						peakPlasticMm =
							min( availPlasticMm, layerMm * 0.65f * ( 1.f - exp( -0.90f * excessRatio ) ) );
					}

					const float compactionShare = clamp( porosity * ( 1.f - state.z ) * 0.80f, 0.f, 0.80f );
					const float displacedPeakMm = peakPlasticMm * ( 1.f - compactionShare );
					const float beta = min( 0.60f, shearMag / max( 100.f, normalN ) );

					float accPlastic = 0.f;
					float accElastic = 0.f;
					float accCompact = 0.f;
					float accPoreKPa = 0.f;
					float accRim = 0.f;
					float accWater = 0.f;
					float2 accShear = float2( 0.f );

					for ( uint q = 0u; q < 4u; ++q ) {
						const float2 sampleCm = cellCenterCm + subOffsets[q] * pitchCm;
						const float2 rel = sampleCm - centerCm;
						const float u = dot( rel, fwd );
						const float v = dot( rel, right );
						const float r = length( float2( u / halfL, v / halfW ) );

						if ( r <= 1.f ) {
							const float wIn = 1.f - r * r;
							const float localStressPa = peakStressPa * wIn;
							const float dPlastic = peakPlasticMm * wIn;
							const float dElastic = min( layerMm * 0.35f, 1000.f * localStressPa * compliance *
																			 ( layerMm * 0.001f ) );
							const float dCompact = ( 1.f - state.z ) * compactionShare *
												   clamp( dPlastic / max( 4.f, layerMm * 0.35f ), 0.f, 1.f );

							const float skemptonB = saturate( sat01 * ( 0.35f + 0.65f * porosity ) );
							float dPoreKPa = 0.001f * skemptonB * localStressPa;

							const float drainDepthM = max( 0.02f, layerMm * 0.001f );
							const float totalPosPorePa = max( 0.f, ( state.w + dPoreKPa ) * 1000.f );
							const float dWaterMm = 1000.f * ( hydCondMps / ( 9806.65f * drainDepthM ) ) *
												   totalPosPorePa * durationS * sat01;

							if ( liftVelMps > 0.f && cohesionPa > 0.f && sat01 > 0.25f ) {
								const float suctionKPa =
									-0.001f * cohesionPa * sat01 * min( 3.f, liftVelMps * 2.5f ) * wIn;
								dPoreKPa += suctionKPa;
							}

							const float shearSlipScale =
								min( 12.f, ( shearMag / max( 1.f, effYieldPa * areaM2 ) ) * 8.f ) * wIn;

							accPlastic += dPlastic;
							accElastic += dElastic;
							accCompact += dCompact;
							accPoreKPa += dPoreKPa;
							accWater += dWaterMm;
							accShear += shearDir * shearSlipScale;
						} else if ( r < rOut && displacedPeakMm > 0.f ) {
							const float sParam = ( r - 1.f ) / dr;
							const float oneMinusS = 1.f - sParam;
							const float wRim = 16.f * sParam * sParam * oneMinusS * oneMinusS;
							const float relLen = length( rel );
							const float2 outDir = relLen > 1.e-4f ? ( rel / relLen ) : fwd;
							const float anisoGain =
								1.f + ( shearMag > 1.e-3f ? beta * dot( outDir, shearDir ) : 0.f );
							accRim += displacedPeakMm * st.rimAreaScale * wRim * anisoGain;
						}
					}

					state.x = min( layerMm, state.x + 0.25f * accPlastic );
					state.y = max( state.y, 0.25f * accElastic );
					state.z = saturate( state.z + 0.25f * accCompact );
					state.w = clamp( state.w + 0.25f * accPoreKPa, -80.f, 400.f );

					aux.x = min( layerMm * 0.85f, aux.x + 0.25f * accRim );
					aux.y = min( 25.f, aux.y + 0.25f * accWater );
					aux.z += 0.25f * accShear.x;
					aux.w += 0.25f * accShear.y;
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

// Single-SIMDgroup (32-thread) GPU compaction of the 128-byte active|sync bitmask into
// activeTileList + MTLDispatchThreadgroupsIndirectArguments, resetting next masks in place.
kernel void deformationBuildIndirect( const device uint* activeTileMask [[buffer( 0 )]],
									  const device uint* syncTileMask [[buffer( 1 )]],
									  device uint* nextActiveTileMask [[buffer( 2 )]],
									  device uint* nextSyncTileMask [[buffer( 3 )]],
									  device uint* activeTileList [[buffer( 4 )]],
									  device DeformationIndirectArgs* indirectArgs [[buffer( 5 )]],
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
		*indirectArgs = DeformationIndirectArgs{ total, 1u, 1u, total };
}

// Temporal halo-blocked (K=1..4 fused substeps per dispatch) poroelastic relaxation kernel.
// Loads (16+2K)^2 pore pressures into threadgroup SRAM, runs K exact Neumann-BC substeps with
// CPU-precomputed decay scalars (zero GPU exp()), and propagates sparse active/sync masks.
kernel void relaxPoroelasticStep(
	texture2d<float, access::read> stateIn [[texture( 0 )]],
	texture2d<float, access::read> auxIn [[texture( 1 )]],
	texture2d<float, access::write> stateOut [[texture( 2 )]],
	texture2d<float, access::write> auxOut [[texture( 3 )]], constant DeformationParams& params [[buffer( 0 )]],
	const device uint* activeTileList [[buffer( 1 )]], device atomic_uint* nextActiveTileMask [[buffer( 2 )]],
	device atomic_uint* nextSyncTileMask [[buffer( 3 )]], uint2 tgId [[threadgroup_position_in_grid]],
	uint2 lid [[thread_position_in_threadgroup]], uint sgId [[simdgroup_index_in_threadgroup]],
	uint laneId [[thread_index_in_simdgroup]] ) {
	uint2 tileCoord = tgId;
	if ( params.useActiveTiles != 0u ) {
		const uint packed = activeTileList[tgId.x];
		tileCoord = uint2( packed & 0xFFFFu, packed >> 16u );
	}
	if ( tileCoord.x >= TilesPerAxis || tileCoord.y >= TilesPerAxis )
		return;

	const uint K = clamp( params.substeps, 1u, MaxRelaxSubsteps );
	const uint haloW = TileSize + 2u * K;
	const uint linearTid = lid.y * TileSize + lid.x;

	const int tileOx = int( tileCoord.x * TileSize );
	const int tileOy = int( tileCoord.y * TileSize );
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
		const uint lox = uint( clamp( baseOx + int( sx ), 0, int( GridSize ) - 1 ) );
		const uint loy = uint( clamp( baseOy + int( sy ), 0, int( GridSize ) - 1 ) );
		const uint2 phys = uint2( ( lox + originX ) & GridMask, ( loy + originY ) & GridMask );
		sP[0][sy][sx] = stateIn.read( phys ).w;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const int ownOx = tileOx + int( lid.x );
	const int ownOy = tileOy + int( lid.y );
	const uint2 ownPhys =
		uint2( ( uint( ownOx ) + originX ) & GridMask, ( uint( ownOy ) + originY ) & GridMask );
	float4 state = stateIn.read( ownPhys );
	float4 aux = auxIn.read( ownPhys );
	const half4 origStateH = half4( state );
	const half4 origAuxH = half4( aux );

	if ( params.dt > 0.f ) {
		const float alpha = params.poreAlpha;
		const float drainDecay = params.drainDecay;
		const float oneMinusDrain = 1.f - drainDecay;
		const float storage = max( 0.f, params.storageMmPerKPa );
		const float elasticDecay = params.elasticDecay;
		const float sinterGain = params.sinterGain;
		const float washDecay = params.washDecay;
		const float snowFill = params.snowFillStep;

		const uint ownLx = lid.x + K;
		const uint ownLy = lid.y + K;
		const uint ownLxL = ( ownOx > 0 ) ? ( ownLx - 1u ) : ownLx;
		const uint ownLxR = ( ownOx + 1 < int( GridSize ) ) ? ( ownLx + 1u ) : ownLx;
		const uint ownLyD = ( ownOy > 0 ) ? ( ownLy - 1u ) : ownLy;
		const uint ownLyU = ( ownOy + 1 < int( GridSize ) ) ? ( ownLy + 1u ) : ownLy;

		for ( uint step = 0u; step < K; ++step ) {
			const uint src = step & 1u;
			const uint dst = src ^ 1u;

			// Exact own-cell update for surface drainage & non-spatial channels.
			const float pC = sP[src][ownLy][ownLx];
			const float pL = sP[src][ownLy][ownLxL];
			const float pR = sP[src][ownLy][ownLxR];
			const float pD = sP[src][ownLyD][ownLx];
			const float pU = sP[src][ownLyU][ownLx];
			const float diffusedP = pC + alpha * ( pL + pR + pD + pU - 4.f * pC );
			if ( diffusedP > 0.f )
				aux.y = min( 25.f, aux.y + diffusedP * oneMinusDrain * storage );
			const float nextP = diffusedP * drainDecay;
			state.w = abs( nextP ) < 1.e-5f ? 0.f : nextP;

			state.y *= elasticDecay;
			if ( sinterGain > 0.f && state.x > 0.05f )
				state.z = saturate( state.z + ( 0.95f - state.z ) * sinterGain );
			if ( washDecay < 1.f ) {
				state.x *= washDecay;
				aux.x *= washDecay;
			}
			if ( snowFill > 0.f ) {
				state.x = max( 0.f, state.x - snowFill );
				aux.x = max( 0.f, aux.x - snowFill * 0.5f );
			}

			// Advance shrinking halo box in SRAM for the next substep.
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
					const uint sxR = ( oxCell + 1 < int( GridSize ) ) ? ( sx + 1u ) : sx;
					const uint syD = ( oyCell > 0 ) ? ( sy - 1u ) : sy;
					const uint syU = ( oyCell + 1 < int( GridSize ) ) ? ( sy + 1u ) : sy;
					const float hc = sP[src][sy][sx];
					const float hd = hc + alpha * ( sP[src][sy][sxL] + sP[src][sy][sxR] + sP[src][syD][sx] +
													sP[src][syU][sx] - 4.f * hc );
					const float hn = hd * drainDecay;
					sP[dst][sy][sx] = abs( hn ) < 1.e-5f ? 0.f : hn;
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
		}
	}

	stateOut.write( state, ownPhys );
	auxOut.write( aux, ownPhys );

	if ( params.useActiveTiles != 0u ) {
		const bool hasPore = abs( state.w ) > 1.e-5f;
		const bool stillDynamic = hasPore || ( state.y > 1.e-5f ) ||
								  ( params.sinterGain > 0.f && state.x > 0.05f && state.z < 0.945f ) ||
								  ( params.washDecay < 1.f && ( state.x > 1.e-5f || aux.x > 1.e-5f ) ) ||
								  ( params.snowFillStep > 0.f && ( state.x > 1.e-5f || aux.x > 1.e-5f ) );
		const bool changed = any( half4( state ) != origStateH ) || any( half4( aux ) != origAuxH );
		const bool wakeW = hasPore && ( lid.x < K );
		const bool wakeE = hasPore && ( lid.x + K >= TileSize );
		const bool wakeS = hasPore && ( lid.y < K );
		const bool wakeN = hasPore && ( lid.y + K >= TileSize );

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
				markTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y );
			if ( f & 2u )
				markTileBit( nextSyncTileMask, tileCoord.x, tileCoord.y );
			if ( ( f & 4u ) && tileCoord.x > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y );
			if ( ( f & 8u ) && tileCoord.x + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y );
			if ( ( f & 16u ) && tileCoord.y > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y - 1u );
			if ( ( f & 32u ) && tileCoord.y + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y + 1u );
			if ( ( f & 4u ) && ( f & 16u ) && tileCoord.x > 0u && tileCoord.y > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y - 1u );
			if ( ( f & 8u ) && ( f & 16u ) && tileCoord.x + 1u < TilesPerAxis && tileCoord.y > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y - 1u );
			if ( ( f & 4u ) && ( f & 32u ) && tileCoord.x > 0u && tileCoord.y + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y + 1u );
			if ( ( f & 8u ) && ( f & 32u ) && tileCoord.x + 1u < TilesPerAxis &&
				 tileCoord.y + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y + 1u );
		}
	}
}

kernel void scrollDeformationOrigin( texture2d<float, access::read_write> stateTex [[texture( 0 )]],
									 texture2d<float, access::read_write> auxTex [[texture( 1 )]],
									 constant DeformationParams& params [[buffer( 0 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= GridSize || gid.y >= GridSize )
		return;

	const int32_t cx = texelToCell( gid.x, params.originCellX );
	const int32_t cy = texelToCell( gid.y, params.originCellY );
	const bool wasInOldWindow =
		( cx >= params.oldOriginCellX ) && ( cx < params.oldOriginCellX + int32_t( GridSize ) ) &&
		( cy >= params.oldOriginCellY ) && ( cy < params.oldOriginCellY + int32_t( GridSize ) );
	if ( !wasInOldWindow ) {
		stateTex.write( float4( 0.f ), gid );
		auxTex.write( float4( 0.f ), gid );
	}
}

// Shifts logical activeTileMask / syncTileMask bitmasks to follow a toroidal originCellX/Y scroll
// (handles both tile-aligned and arbitrary cell-granular origin shifts, clearing scrolled-in tiles).
// Dispatch: 32 threads (1 thread per logical tile row in [0..TilesPerAxis-1]).
kernel void scrollDeformationTileMasks( const device uint* oldActiveMask [[buffer( 0 )]],
										const device uint* oldSyncMask [[buffer( 1 )]],
										device uint* newActiveMask [[buffer( 2 )]],
										device uint* newSyncMask [[buffer( 3 )]],
										constant DeformationParams& params [[buffer( 4 )]],
										uint row [[thread_position_in_grid]] ) {
	if ( row >= TilesPerAxis )
		return;
	const int32_t dX = params.originCellX - params.oldOriginCellX;
	const int32_t dY = params.originCellY - params.oldOriginCellY;
	const int32_t minOldCellY = int32_t( row * TileSize ) + dY;
	const int32_t maxOldCellY = minOldCellY + int32_t( TileSize ) - 1;
	const int32_t oty0 = minOldCellY >= 0 ? ( minOldCellY / int32_t( TileSize ) )
										  : ( ( minOldCellY - int32_t( TileSize ) + 1 ) / int32_t( TileSize ) );
	const int32_t oty1 = maxOldCellY >= 0 ? ( maxOldCellY / int32_t( TileSize ) )
										  : ( ( maxOldCellY - int32_t( TileSize ) + 1 ) / int32_t( TileSize ) );

	uint outActive = 0u;
	uint outSync = 0u;
	for ( uint ntx = 0u; ntx < TilesPerAxis; ++ntx ) {
		const int32_t minOldCellX = int32_t( ntx * TileSize ) + dX;
		const int32_t maxOldCellX = minOldCellX + int32_t( TileSize ) - 1;
		const int32_t otx0 = minOldCellX >= 0
								 ? ( minOldCellX / int32_t( TileSize ) )
								 : ( ( minOldCellX - int32_t( TileSize ) + 1 ) / int32_t( TileSize ) );
		const int32_t otx1 = maxOldCellX >= 0
								 ? ( maxOldCellX / int32_t( TileSize ) )
								 : ( ( maxOldCellX - int32_t( TileSize ) + 1 ) / int32_t( TileSize ) );
		bool hitAct = false;
		bool hitSync = false;
		for ( int32_t oty = oty0; oty <= oty1; ++oty ) {
			if ( oty < 0 || oty >= int32_t( TilesPerAxis ) )
				continue;
			const uint oldA = oldActiveMask[uint( oty )];
			const uint oldS = oldSyncMask[uint( oty )];
			for ( int32_t otx = otx0; otx <= otx1; ++otx ) {
				if ( otx < 0 || otx >= int32_t( TilesPerAxis ) )
					continue;
				const uint bit = 1u << uint( otx );
				if ( ( oldA & bit ) != 0u )
					hitAct = true;
				if ( ( oldS & bit ) != 0u )
					hitSync = true;
			}
		}
		if ( hitAct )
			outActive |= ( 1u << ntx );
		if ( hitSync )
			outSync |= ( 1u << ntx );
	}
	newActiveMask[row] = outActive;
	newSyncMask[row] = outSync;
}

// Memory-compact poroelastic relaxation path (5.0 MiB vs 8.0 MiB at 512x512 = 37.5% VRAM cut):
// Since only pore pressure (state.w) reads neighbor cells across tiles, stateTex and auxTex stay
// single-buffered (read_write RGBA16Float) while only poreIn/poreOut ping-pong in R16Float!
kernel void seedPoreFromState( texture2d<float, access::read> stateTex [[texture( 0 )]],
							   texture2d<float, access::write> poreOut [[texture( 1 )]],
							   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= GridSize || gid.y >= GridSize )
		return;
	poreOut.write( float4( stateTex.read( gid ).w, 0.f, 0.f, 0.f ), gid );
}

kernel void relaxPoroelasticStepCompact( texture2d<float, access::read_write> stateTex [[texture( 0 )]],
										 texture2d<float, access::read_write> auxTex [[texture( 1 )]],
										 texture2d<float, access::read> poreIn [[texture( 2 )]],
										 texture2d<float, access::write> poreOut [[texture( 3 )]],
										 constant DeformationParams& params [[buffer( 0 )]],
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
	if ( tileCoord.x >= TilesPerAxis || tileCoord.y >= TilesPerAxis )
		return;

	const uint K = clamp( params.substeps, 1u, MaxRelaxSubsteps );
	const uint haloW = TileSize + 2u * K;
	const uint linearTid = lid.y * TileSize + lid.x;

	const int tileOx = int( tileCoord.x * TileSize );
	const int tileOy = int( tileCoord.y * TileSize );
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
		const uint lox = uint( clamp( baseOx + int( sx ), 0, int( GridSize ) - 1 ) );
		const uint loy = uint( clamp( baseOy + int( sy ), 0, int( GridSize ) - 1 ) );
		const uint2 phys = uint2( ( lox + originX ) & GridMask, ( loy + originY ) & GridMask );
		sP[0][sy][sx] = poreIn.read( phys ).x;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const int ownOx = tileOx + int( lid.x );
	const int ownOy = tileOy + int( lid.y );
	const uint2 ownPhys =
		uint2( ( uint( ownOx ) + originX ) & GridMask, ( uint( ownOy ) + originY ) & GridMask );
	float4 state = stateTex.read( ownPhys );
	float4 aux = auxTex.read( ownPhys );
	state.w = sP[0][lid.y + K][lid.x + K];
	const half4 origStateH = half4( state );
	const half4 origAuxH = half4( aux );

	if ( params.dt > 0.f ) {
		const float alpha = params.poreAlpha;
		const float drainDecay = params.drainDecay;
		const float oneMinusDrain = 1.f - drainDecay;
		const float storage = max( 0.f, params.storageMmPerKPa );
		const float elasticDecay = params.elasticDecay;
		const float sinterGain = params.sinterGain;
		const float washDecay = params.washDecay;
		const float snowFill = params.snowFillStep;

		const uint ownLx = lid.x + K;
		const uint ownLy = lid.y + K;
		const uint ownLxL = ( ownOx > 0 ) ? ( ownLx - 1u ) : ownLx;
		const uint ownLxR = ( ownOx + 1 < int( GridSize ) ) ? ( ownLx + 1u ) : ownLx;
		const uint ownLyD = ( ownOy > 0 ) ? ( ownLy - 1u ) : ownLy;
		const uint ownLyU = ( ownOy + 1 < int( GridSize ) ) ? ( ownLy + 1u ) : ownLy;

		for ( uint step = 0u; step < K; ++step ) {
			const uint src = step & 1u;
			const uint dst = src ^ 1u;

			const float pC = sP[src][ownLy][ownLx];
			const float pL = sP[src][ownLy][ownLxL];
			const float pR = sP[src][ownLy][ownLxR];
			const float pD = sP[src][ownLyD][ownLx];
			const float pU = sP[src][ownLyU][ownLx];
			const float diffusedP = pC + alpha * ( pL + pR + pD + pU - 4.f * pC );
			if ( diffusedP > 0.f )
				aux.y = min( 25.f, aux.y + diffusedP * oneMinusDrain * storage );
			const float nextP = diffusedP * drainDecay;
			state.w = abs( nextP ) < 1.e-5f ? 0.f : nextP;

			state.y *= elasticDecay;
			if ( sinterGain > 0.f && state.x > 0.05f )
				state.z = saturate( state.z + ( 0.95f - state.z ) * sinterGain );
			if ( washDecay < 1.f ) {
				state.x *= washDecay;
				aux.x *= washDecay;
			}
			if ( snowFill > 0.f ) {
				state.x = max( 0.f, state.x - snowFill );
				aux.x = max( 0.f, aux.x - snowFill * 0.5f );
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
					const uint sxR = ( oxCell + 1 < int( GridSize ) ) ? ( sx + 1u ) : sx;
					const uint syD = ( oyCell > 0 ) ? ( sy - 1u ) : sy;
					const uint syU = ( oyCell + 1 < int( GridSize ) ) ? ( sy + 1u ) : sy;
					const float hc = sP[src][sy][sx];
					const float hd = hc + alpha * ( sP[src][sy][sxL] + sP[src][sy][sxR] + sP[src][syD][sx] +
													sP[src][syU][sx] - 4.f * hc );
					const float hn = hd * drainDecay;
					sP[dst][sy][sx] = abs( hn ) < 1.e-5f ? 0.f : hn;
				}
				threadgroup_barrier( mem_flags::mem_threadgroup );
			}
		}
	}

	stateTex.write( state, ownPhys );
	auxTex.write( aux, ownPhys );
	poreOut.write( float4( state.w, 0.f, 0.f, 0.f ), ownPhys );

	if ( params.useActiveTiles != 0u ) {
		const bool hasPore = abs( state.w ) > 1.e-5f;
		const bool stillDynamic = hasPore || ( state.y > 1.e-5f ) ||
								  ( params.sinterGain > 0.f && state.x > 0.05f && state.z < 0.945f ) ||
								  ( params.washDecay < 1.f && ( state.x > 1.e-5f || aux.x > 1.e-5f ) ) ||
								  ( params.snowFillStep > 0.f && ( state.x > 1.e-5f || aux.x > 1.e-5f ) );
		const bool changed = any( half4( state ) != origStateH ) || any( half4( aux ) != origAuxH );
		const bool wakeW = hasPore && ( lid.x < K );
		const bool wakeE = hasPore && ( lid.x + K >= TileSize );
		const bool wakeS = hasPore && ( lid.y < K );
		const bool wakeN = hasPore && ( lid.y + K >= TileSize );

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
				markTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y );
			if ( f & 2u )
				markTileBit( nextSyncTileMask, tileCoord.x, tileCoord.y );
			if ( ( f & 4u ) && tileCoord.x > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y );
			if ( ( f & 8u ) && tileCoord.x + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y );
			if ( ( f & 16u ) && tileCoord.y > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y - 1u );
			if ( ( f & 32u ) && tileCoord.y + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x, tileCoord.y + 1u );
			if ( ( f & 4u ) && ( f & 16u ) && tileCoord.x > 0u && tileCoord.y > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y - 1u );
			if ( ( f & 8u ) && ( f & 16u ) && tileCoord.x + 1u < TilesPerAxis && tileCoord.y > 0u )
				markTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y - 1u );
			if ( ( f & 4u ) && ( f & 32u ) && tileCoord.x > 0u && tileCoord.y + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x - 1u, tileCoord.y + 1u );
			if ( ( f & 8u ) && ( f & 32u ) && tileCoord.x + 1u < TilesPerAxis &&
				 tileCoord.y + 1u < TilesPerAxis )
				markTileBit( nextActiveTileMask, tileCoord.x + 1u, tileCoord.y + 1u );
		}
	}
}
