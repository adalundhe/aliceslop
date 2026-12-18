#include <metal_stdlib>
#include "FluidGasCompute.hpp"

using namespace metal;
using namespace engine::physics::fluids;

// ===========================================================================
// Helper Math (SWE & 3D MAC Navier-Stokes)
// ===========================================================================
inline float minmod( float a, float b ) {
	if ( a * b <= 0.f )
		return 0.f;
	return ( abs( a ) < abs( b ) ) ? a : b;
}

inline bool isTileActiveBit( const device uint* mask, uint tileIdx ) {
	return ( ( mask[tileIdx >> 5u] >> ( tileIdx & 31u ) ) & 1u ) != 0u;
}

inline float4 sample3DLinear( texture3d<float, access::sample> tex, float3 p, float3 invDims ) {
	constexpr sampler lin( coord::normalized, address::clamp_to_edge, filter::linear );
	return tex.sample( lin, ( p + 0.5f ) * invDims );
}

// Hardware trilinear MAC face sampling at cell-index space position `p`.
inline float3 sampleMacVelocityHW( texture3d<float, access::sample> velTex, float3 p, float3 invDims ) {
	constexpr sampler lin( coord::normalized, address::clamp_to_edge, filter::linear );
	const float u = velTex.sample( lin, ( p + float3( 0.0f, 0.5f, 0.5f ) ) * invDims ).x;
	const float v = velTex.sample( lin, ( p + float3( 0.5f, 0.0f, 0.5f ) ) * invDims ).y;
	const float w = velTex.sample( lin, ( p + float3( 0.5f, 0.5f, 0.0f ) ) * invDims ).z;
	return float3( u, v, w );
}

// Manual FP32 bilinear sampling of an access::read SWE height texture (safe for R32Float on all Apple GPUs).
inline float sampleSweHeightBilinear( texture2d<float, access::read> sweHeightTex, float2 sweUv,
									  uint2 sweDims ) {
	const float2 maxCoord = float2( sweDims - 1u );
	const float2 fc = clamp( sweUv * float2( sweDims ) - 0.5f, float2( 0.f ), maxCoord );
	const uint2 c0 = uint2( floor( fc ) );
	const uint2 c1 = min( c0 + 1u, sweDims - 1u );
	const float2 f = fc - float2( c0 );
	const float h00 = sweHeightTex.read( c0 ).x;
	const float h10 = sweHeightTex.read( uint2( c1.x, c0.y ) ).x;
	const float h01 = sweHeightTex.read( uint2( c0.x, c1.y ) ).x;
	const float h11 = sweHeightTex.read( c1 ).x;
	return mix( mix( h00, h10, f.x ), mix( h01, h11, f.x ), f.y );
}

// Normal discharge is .y, tangential discharge is .z. Rotate into
// this frame before a Y face so both axes use one pressure law.
inline float4 computeKtFaceFlux( float4 cLL, float4 cL, float4 cR, float4 cRR, float g, float epsH,
								float donorCapFactor ) {
	// Reconstruct the bed and free surface in the same cell. Treating a
	// resolved ramp as a staircase closes both traces when the height
	// drop exceeds twice the film depth. Only the remaining step at the
	// face is a barrier. Minmod gives zero bed slope on either side of
	// an isolated ledge. The dry front keeps the first-order cut.
	const bool wet = cL.x > epsH && cR.x > epsH;
	const bool wetL = wet && cLL.x > epsH;
	const bool wetR = wet && cRR.x > epsH;
	const float dzL = cL.w - cLL.w, dz = cR.w - cL.w, dzR = cRR.w - cR.w;
	const float bedL = wetL ? minmod( dzL, dz ) : 0.f;
	const float bedR = wetR ? minmod( dz, dzR ) : 0.f;
	const float dh = ( cR.x - cL.x ) + dz;
	const float headL = wetL ? minmod( ( cL.x - cLL.x ) + dzL, dh ) : 0.f;
	const float headR = wetR ? minmod( dh, ( cRR.x - cR.x ) + dzR ) : 0.f;
	const float hLFace = cL.x + clamp( 0.5f * ( headL - bedL ), -cL.x, cL.x );
	const float hRFace = cR.x - clamp( 0.5f * ( headR - bedR ), -cR.x, cR.x );
	const float jump = dz - 0.5f * ( bedL + bedR );
	const float hLStar = max( 0.f, hLFace - max( 0.f, jump ) );
	const float hRStar = max( 0.f, hRFace - max( 0.f, -jump ) );

	const float invHL = ( cL.x > epsH ) ? ( 1.f / cL.x ) : ( cL.x / ( cL.x * cL.x + epsH * epsH ) );
	const float invHR = ( cR.x > epsH ) ? ( 1.f / cR.x ) : ( cR.x / ( cR.x * cR.x + epsH * epsH ) );
	const float uL = cL.y * invHL;
	const float vL = cL.z * invHL;
	const float uR = cR.y * invHR;
	const float vR = cR.z * invHR;

	const float waveL = sqrt( g * hLStar );
	const float waveR = sqrt( g * hRStar );
	const float aPlus = max( 0.f, max( uL + waveL, uR + waveR ) );
	const float aMinus = min( 0.f, min( uL - waveL, uR - waveR ) );
	const float denom = aPlus - aMinus;

	float fH = 0.f;
	float fQx = 0.f;
	float fQy = 0.f;
	if ( denom > 1.e-7f ) {
		const float invDenom = 1.f / denom;
		const float aProd = aPlus * aMinus;
		const float hLuL = hLStar * uL;
		const float hRuR = hRStar * uR;
		fH = ( aPlus * hLuL - aMinus * hRuR + aProd * ( hRStar - hLStar ) ) * invDenom;
		fH = clamp( fH, -donorCapFactor * cR.x, donorCapFactor * cL.x );

		const float pL = hLuL * uL + 0.5f * g * hLStar * hLStar;
		const float pR = hRuR * uR + 0.5f * g * hRStar * hRStar;
		fQx = ( aPlus * pL - aMinus * pR + aProd * ( hRuR - hLuL ) ) * invDenom;
		fQy = ( aPlus * ( hLuL * vL ) - aMinus * ( hRuR * vR ) + aProd * ( hRStar * vR - hLStar * vL ) ) *
			  invDenom;
	}

	// Split the integrated bed force -g*h*dz between the two faces
	// of each cell. At constant head it cancels the pressure gradient.
	// The common mass flux is unchanged by this momentum source.
	const float fluxL = fQx + 0.5f * g * ( ( hLFace - hLStar ) * ( hLFace + hLStar ) + cL.x * bedL );
	const float fluxR = fQx + 0.5f * g * ( ( hRFace - hRStar ) * ( hRFace + hRStar ) - cR.x * bedR );
	return float4( fH, fluxL, fluxR, fQy );
}

// ===========================================================================
// PART A: Tiled SoA GPU Shallow-Water + Pavement Film Solver + Spatial Grid
// ===========================================================================

// Zero-CPU-sync GPU reset of SWE active-tile bitmask and indirect dispatch header.
kernel void sweResetIndirectKernel( constant SweParams& params [[buffer( 0 )]],
									device uint* curActiveMask [[buffer( 1 )]],
									device SweActiveIndirect* indirect [[buffer( 2 )]],
									uint tid [[thread_position_in_grid]] ) {
	const uint maskWords = ( params.tilesX * params.tilesY + 31u ) >> 5u;
	if ( tid < maskWords )
		curActiveMask[tid] = 0u;
	if ( tid == 0u )
		*indirect = SweActiveIndirect{ 0u, 1u, 1u, 0u };
}

// 8x8 active-tile reduction with 1-barrier simd_any, short-circuit depth test,
// and 1-step ping-pong sync for newly sleeping tiles.
kernel void sweActiveTileReduce(
	constant SweParams& params [[buffer( 0 )]], const device float* heightM [[buffer( 1 )]],
	const device float* qxM2s [[buffer( 2 )]], const device float* qyM2s [[buffer( 3 )]],
	const device float4* poreAndSediment [[buffer( 4 )]], const device uint* prevActiveMask [[buffer( 5 )]],
	device atomic_uint* curActiveMask [[buffer( 6 )]], device uint* activeTileList [[buffer( 7 )]],
	device atomic_uint* indirectWords [[buffer( 8 )]], uint2 tgId [[threadgroup_position_in_grid]],
	uint2 lid [[thread_position_in_threadgroup]], uint sgId [[simdgroup_index_in_threadgroup]],
	uint laneId [[thread_index_in_simdgroup]] ) {
	if ( tgId.x >= params.tilesX || tgId.y >= params.tilesY )
		return;

	threadgroup uint tgSg[2];
	const uint linearTid = lid.y * SweTileSize + lid.x;
	const int baseX = int( tgId.x * SweTileSize ) - 1;
	const int baseY = int( tgId.y * SweTileSize ) - 1;
	const int maxX = int( params.width ) - 1;
	const int maxY = int( params.height ) - 1;
	const float wakeH = params.wakeDepthTolM;
	const float wakeSpeed = max( 0.f, params.wakeSpeedTolMps );

	bool active = ( params.rainRateMps > 0.f );
	if ( !active ) {
		for ( uint k = linearTid; k < 100u; k += 64u ) {
			const int gx = clamp( baseX + int( k % 10u ), 0, maxX );
			const int gy = clamp( baseY + int( k / 10u ), 0, maxY );
			const uint idx = uint( gy ) * params.width + uint( gx );
			// q is depth times velocity. Compare magnitudes in m²/s so a shallow
			// current has the same wake speed at every heading. A dry residual
			// discharge still runs once to let the fused step clear it.
			const float h = max( 0.f, heightM[idx] );
			const float2 q = float2( qxM2s[idx], qyM2s[idx] );
			const float limitQ = h * wakeSpeed;
			if ( h > wakeH || dot( q, q ) > limitQ * limitQ || poreAndSediment[idx].z > 1.e-4f ) {
				active = true;
				break;
			}
		}
	}

	const uint sgAny = simd_any( active ) ? 1u : 0u;
	if ( laneId == 0u )
		tgSg[sgId] = sgAny;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( linearTid == 0u ) {
		const uint tileIdx = tgId.y * params.tilesX + tgId.x;
		const bool isActive = ( tgSg[0] | tgSg[1] ) != 0u;
		const bool needsSleepSync = !isActive && isTileActiveBit( prevActiveMask, tileIdx );
		if ( isActive || needsSleepSync ) {
			if ( isActive ) {
				atomic_fetch_or_explicit( &curActiveMask[tileIdx >> 5u], 1u << ( tileIdx & 31u ),
										  memory_order_relaxed );
				atomic_fetch_add_explicit( &indirectWords[3], 1u, memory_order_relaxed );
			}
			const uint slot = atomic_fetch_add_explicit( &indirectWords[0], 1u, memory_order_relaxed );
			activeTileList[slot] = ( tgId.y << 16u ) | tgId.x;
		}
	}
}

// Single-dispatch fused Kurganov-Tadmor well-balanced flux + conservative SWE integration
// + Darcy infiltration + Manning drag + vorticity confinement + SIMD-compacted splash emission.
// Eliminates global fluxX/fluxY buffers completely via threadgroup SRAM.
kernel void sweFusedStepKernel(
	constant SweParams& params [[buffer( 0 )]], const device float* heightIn [[buffer( 1 )]],
	const device float* qxIn [[buffer( 2 )]], const device float* qyIn [[buffer( 3 )]],
	const device float4* bedAndPorosity [[buffer( 4 )]], device float* heightOut [[buffer( 5 )]],
	device float* qxOut [[buffer( 6 )]], device float* qyOut [[buffer( 7 )]],
	device float4* poreAndSediment [[buffer( 8 )]], const device uint* activeTileMask [[buffer( 9 )]],
	const device uint* activeTileList [[buffer( 10 )]], device FoamSplashEvent* splashEvents [[buffer( 11 )]],
	device atomic_uint* splashCount [[buffer( 12 )]], uint2 tgId [[threadgroup_position_in_grid]],
	uint2 lid [[thread_position_in_threadgroup]], uint laneId [[thread_index_in_simdgroup]] ) {
	uint2 tileCoord = tgId;
	if ( params.useSparseIndirection != 0u ) {
		const uint packed = activeTileList[tgId.x];
		tileCoord = uint2( packed & 0xFFFFu, packed >> 16u );
	}
	if ( tileCoord.x >= params.tilesX || tileCoord.y >= params.tilesY )
		return;
	const uint tileIdx = tileCoord.y * params.tilesX + tileCoord.x;
	if ( !isTileActiveBit( activeTileMask, tileIdx ) ) {
		// The indirect list includes a final synchronization of a retiring
		// tile. Copy its committed values into the other buffer once. Do not
		// run another infiltration, pressure update or splash on that tile.
		const uint2 at = tileCoord * SweTileSize + lid;
		if ( at.x < params.width && at.y < params.height ) {
			const uint i = at.y * params.width + at.x;
			heightOut[i] = heightIn[i];
			qxOut[i] = qxIn[i];
			qyOut[i] = qyIn[i];
		}
		return;
	}

	// A flux must update both adjacent volumes in this dispatch. Interior
	// faces are always paired. Treat an inactive neighbour as a closed face
	// until the depth/velocity halo or incoming rain wakes both sides.
	const bool west = tileCoord.x && isTileActiveBit( activeTileMask, tileIdx - 1u );
	const bool east = tileCoord.x + 1u < params.tilesX && isTileActiveBit( activeTileMask, tileIdx + 1u );
	const bool south = tileCoord.y && isTileActiveBit( activeTileMask, tileIdx - params.tilesX );
	const bool north =
		tileCoord.y + 1u < params.tilesY && isTileActiveBit( activeTileMask, tileIdx + params.tilesX );

	threadgroup float4 sTile[12][12];
	threadgroup float4 sFluxX[8][9];
	threadgroup float4 sFluxY[9][8];
	threadgroup float sCurl[10][10];

	const uint linearTid = lid.y * SweTileSize + lid.x;
	const int tileBaseX = int( tileCoord.x * SweTileSize );
	const int tileBaseY = int( tileCoord.y * SweTileSize );
	const int originX = tileBaseX - 2;
	const int originY = tileBaseY - 2;
	const int maxX = int( params.width ) - 1;
	const int maxY = int( params.height ) - 1;

	for ( uint k = linearTid; k < 144u; k += 64u ) {
		const uint sx = k % 12u;
		const uint sy = k / 12u;
		const int gx = clamp( originX + int( sx ), 0, maxX );
		const int gy = clamp( originY + int( sy ), 0, maxY );
		const uint idx = uint( gy ) * params.width + uint( gx );
		sTile[sy][sx] = float4( heightIn[idx], qxIn[idx], qyIn[idx], bedAndPorosity[idx].x );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const float g = abs( params.gravityMps2 );
	const float dx = params.dxM;
	const float dt = max( 1.e-6f, params.dtS );
	// A depth which holds momentum also transports it across a resolved ramp.
	// Only cells whose momentum is cleared at the end of the step are dry.
	const float epsH = 1.e-6f;
	const float donorCapFactor = 0.24f * dx / dt;

	// Compute all 72 X-faces (8 rows x 9 columns) and 72 Y-faces (9 rows x 8 columns) in SRAM.
	for ( uint k = linearTid; k < 72u; k += 64u ) {
		const uint row = k / 9u;
		const uint col = k - row * 9u;
		const uint ly = row + 2u;
		const int leftGx = tileBaseX + int( col ) - 1;
		const int rightGx = leftGx + 1;
		if ( leftGx < 0 || ( !col && !west ) ) {
			const float hR = sTile[ly][col + 2u].x;
			sFluxX[row][col] = float4( 0.f, 0.f, 0.5f * g * hR * hR, 0.f );
		} else if ( rightGx >= int( params.width ) || ( col == SweTileSize && !east ) ) {
			const float hL = sTile[ly][col + 1u].x;
			sFluxX[row][col] = float4( 0.f, 0.5f * g * hL * hL, 0.f, 0.f );
		} else {
			sFluxX[row][col] = computeKtFaceFlux( sTile[ly][col], sTile[ly][col + 1u], sTile[ly][col + 2u],
												   sTile[ly][col + 3u], g, epsH, donorCapFactor );
		}
	}

	for ( uint k = linearTid; k < 72u; k += 64u ) {
		const uint row = k / 8u;
		const uint col = k - row * 8u;
		const uint lx = col + 2u;
		const int botGy = tileBaseY + int( row ) - 1;
		const int topGy = botGy + 1;
		if ( botGy < 0 || ( !row && !south ) ) {
			const float hT = sTile[row + 2u][lx].x;
			sFluxY[row][col] = float4( 0.f, 0.f, 0.5f * g * hT * hT, 0.f );
		} else if ( topGy >= int( params.height ) || ( row == SweTileSize && !north ) ) {
			const float hB = sTile[row + 1u][lx].x;
			sFluxY[row][col] = float4( 0.f, 0.5f * g * hB * hB, 0.f, 0.f );
		} else {
			sFluxY[row][col] = computeKtFaceFlux( sTile[row][lx].xzyw, sTile[row + 1u][lx].xzyw, sTile[row + 2u][lx].xzyw,
												   sTile[row + 3u][lx].xzyw, g, epsH, donorCapFactor );
		}
	}

	// Precompute 10x10 vorticity scalar curlZ in SRAM from sTile's 2-cell halo before the single barrier.
	if ( params.vorticityEps > 0.f ) {
		const float halfInvDx = 0.5f / dx;
		for ( uint k = linearTid; k < 100u; k += 64u ) {
			const uint cy = k / 10u;
			const uint cx = k - cy * 10u;
			const uint sx = cx + 1u;
			const uint sy = cy + 1u;
			const float4 cD = sTile[sy - 1u][sx];
			const float4 cU = sTile[sy + 1u][sx];
			const float4 cL = sTile[sy][sx - 1u];
			const float4 cR = sTile[sy][sx + 1u];
			const float uD = ( cD.x > 1.e-6f ) ? ( cD.y / max( 1.e-3f, cD.x ) ) : 0.f;
			const float uU = ( cU.x > 1.e-6f ) ? ( cU.y / max( 1.e-3f, cU.x ) ) : 0.f;
			const float vL = ( cL.x > 1.e-6f ) ? ( cL.z / max( 1.e-3f, cL.x ) ) : 0.f;
			const float vR = ( cR.x > 1.e-6f ) ? ( cR.z / max( 1.e-3f, cR.x ) ) : 0.f;
			sCurl[cy][cx] = halfInvDx * ( ( vR - vL ) - ( uU - uD ) );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const uint gx = tileCoord.x * SweTileSize + lid.x;
	const uint gy = tileCoord.y * SweTileSize + lid.y;
	const bool inBounds = ( gx < params.width && gy < params.height );

	// Hoist constant exp() decays uniformly before cell branches.
	const float foamDecayWet = exp( -dt * params.foamDecayPerS );
	const float foamDecayDry = foamDecayWet * foamDecayWet;
	const float sedDecay = exp( -dt * 1.5f );
	const float invDx = 1.f / dx;
	const float dtOverDx = dt * invDx;
	const float rainAddM = max( 0.f, params.rainRateMps ) * dt;

	bool emitSplash = false;
	float splashEnergy = 0.f;
	float splashU = 0.f;
	float splashV = 0.f;
	float splashZ = 0.f;

	if ( inBounds ) {
		const uint idx = gy * params.width + gx;
		const uint lx = lid.x + 2u;
		const uint ly = lid.y + 2u;

		const float4 cC = sTile[ly][lx];
		const float hOld = cC.x;
		const float qxOld = cC.y;
		const float qyOld = cC.z;
		const float4 bedPor = bedAndPorosity[idx];
		float4 poreSed = poreAndSediment[idx];

		const float4 fWest = sFluxX[lid.y][lid.x];
		const float4 fEast = sFluxX[lid.y][lid.x + 1u];
		const float4 fSouth = sFluxY[lid.y][lid.x];
		const float4 fNorth = sFluxY[lid.y + 1u][lid.x];

		float hNew = hOld - dtOverDx * ( ( fEast.x - fWest.x ) + ( fNorth.x - fSouth.x ) ) + rainAddM;

		const float maxPoreStoreM = 0.015f * max( 0.f, bedPor.z );
		const float availPoreM = max( 0.f, maxPoreStoreM - poreSed.x );
		const float infilDemandM = max( 0.f, bedPor.w ) * dt;
		const float supplied = hNew;
		const float infilM = min( supplied, min( availPoreM, infilDemandM ) );
		hNew -= infilM;
		poreSed.x += infilM;

		float qxNew = qxOld - dtOverDx * ( ( fEast.y - fWest.z ) + ( fNorth.w - fSouth.w ) );
		float qyNew = qyOld - dtOverDx * ( ( fEast.w - fWest.w ) + ( fNorth.y - fSouth.z ) );

		if ( hNew > epsH ) {
			// The pore sink takes the momentum of its own water at the
			// post-flux velocity. Vertical rain contributes no lateral thrust.
			if ( infilM > 0.f ) {
				const float retained = hNew / supplied;
				qxNew *= retained;
				qyNew *= retained;
			}
			qxNew += dt * params.windShearX;
			qyNew += dt * params.windShearY;

			// Honour the supplied bed coefficient, including a smooth
			// boundary with purely viscous drag. sweResist handles n == 0.
			const float manningN = max( 0.f, bedPor.y );
			const float gN2 = g * manningN * manningN;
			const float2 discharge = float2( qxNew, qyNew );
			const float2 resisted =
				sweResist( discharge, length( discharge ), hNew, gN2, dt, params.viscosityM2S );
			qxNew = resisted.x;
			qyNew = resisted.y;

			// 2D vorticity confinement using exact grad(|omega_z|) from SRAM-cached sCurl (Fedkiw et al.).
			if ( params.vorticityEps > 0.f && gx > 0u && gx + 1u < params.width && gy > 0u &&
				 gy + 1u < params.height ) {
				const uint cx = lid.x + 1u;
				const uint cy = lid.y + 1u;
				const float curlZ = sCurl[cy][cx];
				const float2 gradOmega =
					0.5f * invDx * float2( abs( sCurl[cy][cx + 1u] ) - abs( sCurl[cy][cx - 1u] ),
										   abs( sCurl[cy + 1u][cx] ) - abs( sCurl[cy - 1u][cx] ) );
				const float gLen = length( gradOmega );
				if ( gLen > 1.e-5f ) {
					const float2 nDir = gradOmega / gLen;
					const float2 vortForce =
						params.vorticityEps * dx * float2( nDir.y * curlZ, -nDir.x * curlZ );
					qxNew += dt * hNew * vortForce.x;
					qyNew += dt * hNew * vortForce.y;
				}
			}

			const float invHNew = 1.f / hNew;
			splashU = qxNew * invHNew;
			splashV = qyNew * invHNew;
			const float speed2 = splashU * splashU + splashV * splashV;
			const float divFlux = invDx * ( ( fEast.x - fWest.x ) + ( fNorth.x - fSouth.x ) );
			const float converge = max( 0.f, -divFlux / max( 1.e-3f, hNew ) );
			splashEnergy = speed2 * ( 0.4f + converge ) + rainAddM * 180.f;
			poreSed.z = saturate( poreSed.z * foamDecayWet + dt * 0.35f * converge + rainAddM * 4.f );
			poreSed.w = saturate( poreSed.w * sedDecay + rainAddM * 12.f );
			splashZ = ( bedPor.x + hNew ) * 100.f;
			emitSplash = ( params.maxSplashEvents > 0u && splashEnergy > params.splashEmitThreshold );
		} else {
			qxNew = 0.f;
			qyNew = 0.f;
			poreSed.z *= foamDecayDry;
		}

		heightOut[idx] = hNew;
		qxOut[idx] = qxNew;
		qyOut[idx] = qyNew;
		poreAndSediment[idx] = poreSed;
	}

	// Uniform-control-flow SIMD-compacted splash emission (1 atomic per simdgroup instead of 32).
	const uint emitFlag = emitSplash ? 1u : 0u;
	const uint sgCount = simd_sum( emitFlag );
	if ( sgCount > 0u ) {
		const uint localOff = simd_prefix_exclusive_sum( emitFlag );
		uint sgBase = 0u;
		if ( laneId == 0u )
			sgBase = atomic_fetch_add_explicit( splashCount, sgCount, memory_order_relaxed );
		sgBase = simd_broadcast( sgBase, ushort( 0 ) );
		if ( emitSplash ) {
			const uint slot = sgBase + localOff;
			if ( slot < params.maxSplashEvents ) {
				const float worldX = params.originWorldCmX + ( float( gx ) + 0.5f ) * dx * 100.f;
				const float worldY = params.originWorldCmY + ( float( gy ) + 0.5f ) * dx * 100.f;
				const float upSpeed = min( 4.5f, 0.45f * sqrt( splashEnergy ) );
				splashEvents[slot] = {
					float4( worldX, worldY, splashZ, clamp( 0.25f + 0.1f * upSpeed, 0.15f, 0.8f ) ),
					float4( splashU * 0.65f, splashV * 0.65f, upSpeed, saturate( splashEnergy * 0.25f ) ) };
			}
		}
	}
}

// GPU spatial acceleration grid builder: bins active fluid reaches into O(1) FluidSpatialCell grid.
kernel void fluidBuildSpatialGridKernel( constant FluidSpatialGridParams& params [[buffer( 0 )]],
										 const device FluidReachBounds* reaches [[buffer( 1 )]],
										 device FluidSpatialCell* cells [[buffer( 2 )]],
										 uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.gridW || gid.y >= params.gridH )
		return;

	const float cellSize = 1.f / max( 1.e-6f, params.invCellSizeCm );
	const float cMinX = params.originXCm + float( gid.x ) * cellSize;
	const float cMinY = params.originYCm + float( gid.y ) * cellSize;
	const float cMaxX = cMinX + cellSize;
	const float cMaxY = cMinY + cellSize;

	uint mask = 0u;
	uint first = 0xFFFFu;
	uint count = 0u;
	float minZ = 1.e30f;
	float maxZ = -1.e30f;

	const uint n = min( params.reachCount, MaxSpatialReaches );
	for ( uint i = 0u; i < n; ++i ) {
		const FluidReachBounds r = reaches[i];
		if ( r.surfaceZAndFlags.w <= 0.f )
			continue;
		if ( r.minMaxXyCm.z < cMinX || r.minMaxXyCm.x > cMaxX || r.minMaxXyCm.w < cMinY ||
			 r.minMaxXyCm.y > cMaxY )
			continue;
		mask |= ( 1u << i );
		if ( first == 0xFFFFu )
			first = i;
		++count;
		minZ = min( minZ, r.surfaceZAndFlags.x );
		maxZ = max( maxZ, r.surfaceZAndFlags.y );
	}

	cells[gid.y * params.gridW + gid.x] = { mask, ushort( first ), ushort( count ), count > 0u ? minZ : 0.f,
											count > 0u ? maxZ : 0.f };
}

// ===========================================================================
// PART B: 3D Coarse Eulerian Navier-Stokes Air/Gas/Steam/Smoke Solver (64x64x16)
// ===========================================================================

// 1-time obstacle mask bake: bit 0 = self solid, bits 1..6 = open faces (+x, -x, +y, -y, +z, -z).
kernel void airBakeObstacleMaskKernel( constant AirMgParams& mg [[buffer( 0 )]],
									   texture3d<uint, access::read> obsRawTex [[texture( 0 )]],
									   texture3d<uint, access::write> obsMaskTex [[texture( 1 )]],
									   uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= mg.dimX || gid.y >= mg.dimY || gid.z >= mg.dimZ )
		return;
	if ( obsRawTex.read( gid ).x != 0u ) {
		obsMaskTex.write( uint4( 1u, 0u, 0u, 0u ), gid );
		return;
	}
	uint m = 0u;
	if ( gid.x + 1u < mg.dimX && obsRawTex.read( uint3( gid.x + 1u, gid.y, gid.z ) ).x == 0u )
		m |= 0x02u;
	if ( gid.x > 0u && obsRawTex.read( uint3( gid.x - 1u, gid.y, gid.z ) ).x == 0u )
		m |= 0x04u;
	if ( gid.y + 1u < mg.dimY && obsRawTex.read( uint3( gid.x, gid.y + 1u, gid.z ) ).x == 0u )
		m |= 0x08u;
	if ( gid.y > 0u && obsRawTex.read( uint3( gid.x, gid.y - 1u, gid.z ) ).x == 0u )
		m |= 0x10u;
	if ( gid.z + 1u < mg.dimZ && obsRawTex.read( uint3( gid.x, gid.y, gid.z + 1u ) ).x == 0u )
		m |= 0x20u;
	if ( gid.z > 0u && obsRawTex.read( uint3( gid.x, gid.y, gid.z - 1u ) ).x == 0u )
		m |= 0x40u;
	obsMaskTex.write( uint4( m, 0u, 0u, 0u ), gid );
}

// 1-time conservative 2x2x2 obstacle coarsening for multigrid levels (solid if any child is solid so
// 1-cell-thick walls never vanish at MG Level 1/2 and leak pressure across boundaries).
kernel void airCoarsenObstacleKernel( constant AirMgParams& mg [[buffer( 0 )]],
									  texture3d<uint, access::read> obsMaskFine [[texture( 0 )]],
									  texture3d<uint, access::write> obsRawCoarse [[texture( 1 )]],
									  uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= mg.dimX || gid.y >= mg.dimY || gid.z >= mg.dimZ )
		return;
	const uint3 fineMax = uint3( obsMaskFine.get_width(), obsMaskFine.get_height(),
								 obsMaskFine.get_depth() ) - 1u;
	const uint3 fBase = gid * 2u;
	uint anySolid = 0u;
	for ( uint dz = 0u; dz < 2u; ++dz ) {
		for ( uint dy = 0u; dy < 2u; ++dy ) {
			for ( uint dx = 0u; dx < 2u; ++dx ) {
				anySolid |= ( obsMaskFine.read( min( fBase + uint3( dx, dy, dz ), fineMax ) ).x & 1u );
			}
		}
	}
	obsRawCoarse.write( uint4( anySolid, 0u, 0u, 0u ), gid );
}

// Hardware-trilinear MacCormack/RK2 MAC advection + thermal buoyancy + source +
// SIMD-reduced two-way wake coupling (8x8x4 TG, threadgroup-cached MAC cell centers).
kernel void airAdvectKernel( constant AirParams& params [[buffer( 0 )]],
							 constant AirSource& source [[buffer( 1 )]],
							 const device WakeBody* wakeBodies [[buffer( 2 )]],
							 device atomic_int* wakeFeedback [[buffer( 3 )]],
							 texture3d<float, access::sample> velIn [[texture( 0 )]],
							 texture3d<float, access::sample> densIn [[texture( 1 )]],
							 texture3d<uint, access::read> obsMaskTex [[texture( 2 )]],
							 texture3d<float, access::write> velOut [[texture( 3 )]],
							 texture3d<float, access::write> densOut [[texture( 4 )]],
							 uint3 gid [[thread_position_in_grid]], uint3 tgId [[threadgroup_position_in_grid]],
							 uint3 lid [[thread_position_in_threadgroup]],
							 uint laneId [[thread_index_in_simdgroup]] ) {
	const uint3 dims = uint3( params.dimX, params.dimY, params.dimZ );
	const float3 invDims = 1.f / float3( dims );

	// Cooperative cache of 9x9x5 MAC velocities ([-1..7] x [-1..7] x [-1..3]) for zero-read vCell.
	threadgroup half4 sVel[5][9][9];
	const uint linearTid = lid.z * 64u + lid.y * 8u + lid.x;
	const int3 base = int3( tgId.x * 8u, tgId.y * 8u, tgId.z * 4u ) - int3( 1, 1, 1 );
	for ( uint k = linearTid; k < 405u; k += 256u ) {
		const uint sz = k / 81u;
		const uint rem = k - sz * 81u;
		const uint sy = rem / 9u;
		const uint sx = rem - sy * 9u;
		const int3 g = base + int3( int( sx ), int( sy ), int( sz ) );
		if ( g.x >= 0 && g.y >= 0 && g.z >= 0 && g.x < int( dims.x ) && g.y < int( dims.y ) &&
			 g.z < int( dims.z ) ) {
			sVel[sz][sy][sx] = half4( velIn.read( uint3( g ) ) );
		} else {
			sVel[sz][sy][sx] = half4( 0.h );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const bool inBounds = ( gid.x < dims.x && gid.y < dims.y && gid.z < dims.z );
	const uint obsMask = inBounds ? obsMaskTex.read( gid ).x : 1u;
	const bool isSolid = !inBounds || ( ( obsMask & 1u ) != 0u );

	const float dt = params.dtS;
	const float dx = max( 1.e-3f, params.dxM );
	const float dtOverDx = dt / dx;
	const float3 pos = float3( gid );
	const float3 worldM = ( pos + 0.5f ) * dx;
	const float scalarDamp = exp( -dt * max( 0.f, params.scalarDamping ) );
	const float velDamp = exp( -dt * max( 0.f, params.velocityDamping ) );

	float3 velNew = float3( 0.f );
	float4 densNew = float4( 0.f );

	if ( !isSolid ) {
		constexpr sampler lin( coord::normalized, address::clamp_to_edge, filter::linear );
		const float3 vHere = float3( sVel[lid.z + 1u][lid.y + 1u][lid.x + 1u].xyz );
		const float uPrev = float( sVel[lid.z + 1u][lid.y + 1u][lid.x].x );
		const float vPrev = float( sVel[lid.z + 1u][lid.y][lid.x + 1u].y );
		const float wPrev = float( sVel[lid.z][lid.y + 1u][lid.x + 1u].z );
		const float uNext = ( gid.x + 1u < dims.x ) ? vHere.x : 0.f;
		const float vNext = ( gid.y + 1u < dims.y ) ? vHere.y : 0.f;
		const float wNext = ( gid.z + 1u < dims.z ) ? vHere.z : 0.f;
		const float3 vCell = 0.5f * float3( uPrev + uNext, vPrev + vNext, wPrev + wNext );

		// RK2 backtrace + monotonic MacCormack error compensation for scalar density/temperature.
		const float3 pMid = pos - 0.5f * dtOverDx * vCell;
		const float3 vMid = sampleMacVelocityHW( velIn, pMid, invDims );
		const float3 pBack = pos - dtOverDx * vMid;

		const float4 densHere = densIn.read( gid );
		const float4 densStar = sample3DLinear( densIn, pBack, invDims );
		densNew = densStar;
		if ( any( densHere.xyz > 1.e-5f ) || any( densStar.xyz > 1.e-5f ) ) {
			const float3 vBack = sampleMacVelocityHW( velIn, pBack, invDims );
			const float3 pFwd = pBack + dtOverDx * vBack;
			const float4 densRewind = sample3DLinear( densIn, pFwd, invDims );
			const float4 dLo = min( densHere, densStar );
			const float4 dHi = max( densHere, densStar );
			densNew = clamp( densStar + 0.5f * ( densHere - densRewind ), dLo, dHi );
		}
		densNew.xyz *= scalarDamp;

		// Staggered MAC face advection using hardware 3D trilinear sampling (3 HW samples per face).
		const float3 vFaceX =
			float3( vHere.x, velIn.sample( lin, ( pos + float3( 1.0f, 0.0f, 0.5f ) ) * invDims ).y,
					velIn.sample( lin, ( pos + float3( 1.0f, 0.5f, 0.0f ) ) * invDims ).z );
		const float3 vFaceY =
			float3( velIn.sample( lin, ( pos + float3( 0.0f, 1.0f, 0.5f ) ) * invDims ).x, vHere.y,
					velIn.sample( lin, ( pos + float3( 0.5f, 1.0f, 0.0f ) ) * invDims ).z );
		const float3 vFaceZ =
			float3( velIn.sample( lin, ( pos + float3( 0.0f, 0.5f, 1.0f ) ) * invDims ).x,
					velIn.sample( lin, ( pos + float3( 0.5f, 0.0f, 1.0f ) ) * invDims ).y, vHere.z );
		const float3 pBackX = pos - dtOverDx * vFaceX;
		const float3 pBackY = pos - dtOverDx * vFaceY;
		const float3 pBackZ = pos - dtOverDx * vFaceZ;
		velNew = float3( velIn.sample( lin, ( pBackX + 0.5f ) * invDims ).x,
						 velIn.sample( lin, ( pBackY + 0.5f ) * invDims ).y,
						 velIn.sample( lin, ( pBackZ + 0.5f ) * invDims ).z );

		const float3 ambientWind = float3( params.ambientWindX, params.ambientWindY, params.ambientWindZ );
		velNew = mix( ambientWind, velNew, velDamp );

		if ( source.densityAndFlags.z > 0.f && source.posAndRadiusM.w > 0.f ) {
			const float dist = length( worldM - source.posAndRadiusM.xyz );
			if ( dist < source.posAndRadiusM.w ) {
				const float w = 1.f - ( dist / source.posAndRadiusM.w );
				const float smoothW = w * w * ( 3.f - 2.f * w );
				densNew.x += dt * source.densityAndFlags.x * smoothW;
				densNew.y = max( densNew.y, source.velAndTempK.w * smoothW );
				densNew.z += dt * source.densityAndFlags.y * smoothW;
				velNew = mix( velNew, source.velAndTempK.xyz, clamp( dt * 6.f * smoothW, 0.f, 0.85f ) );
			}
		}

		velNew.z += dt * ( params.buoyancyBeta * densNew.y - params.smokeWeight * densNew.x );
	}

	// Uniform-control-flow SIMD-reduced two-way wake coupling (32x fewer global atomics).
	const float forceScale = -1000.f * ( 1.225f * dx * dx * dx / max( 1.e-4f, dt ) );
	for ( uint b = 0u; b < params.wakeBodyCount; ++b ) {
		const WakeBody body = wakeBodies[b];
		const float r = max( 0.05f, body.posAndRadiusM.w );
		int3 fLocal = int3( 0 );
		int hitLocal = 0;
		if ( !isSolid ) {
			const float dist = length( worldM - body.posAndRadiusM.xyz );
			if ( dist < r ) {
				const float w = ( 1.f - dist / r ) * clamp( body.velAndDrag.w, 0.f, 1.f );
				const float3 dv = ( body.velAndDrag.xyz - velNew ) * w;
				velNew += dv;
				fLocal = int3( round( forceScale * dv ) );
				hitLocal = 1;
			}
		}
		const int hitSum = simd_sum( hitLocal );
		if ( hitSum > 0 ) {
			const int fx = simd_sum( fLocal.x );
			const int fy = simd_sum( fLocal.y );
			const int fz = simd_sum( fLocal.z );
			if ( laneId == 0u ) {
				const uint baseIdx = b * 4u;
				atomic_fetch_add_explicit( &wakeFeedback[baseIdx + 0u], fx, memory_order_relaxed );
				atomic_fetch_add_explicit( &wakeFeedback[baseIdx + 1u], fy, memory_order_relaxed );
				atomic_fetch_add_explicit( &wakeFeedback[baseIdx + 2u], fz, memory_order_relaxed );
				atomic_fetch_add_explicit( &wakeFeedback[baseIdx + 3u], hitSum, memory_order_relaxed );
			}
		}
	}

	if ( !inBounds )
		return;
	if ( isSolid ) {
		velOut.write( float4( 0.f ), gid );
		densOut.write( float4( 0.f ), gid );
		return;
	}

	if ( ( obsMask & 0x02u ) == 0u )
		velNew.x = 0.f;
	if ( ( obsMask & 0x08u ) == 0u )
		velNew.y = 0.f;
	if ( ( obsMask & 0x20u ) == 0u )
		velNew.z = 0.f;

	velOut.write( float4( velNew, 0.f ), gid );
	densOut.write( max( float4( 0.f ), densNew ), gid );
}

inline float3 cachedMacCellVel( const threadgroup half4* sVelIn, int3 g, int3 tileBase, int3 dims ) {
	const int3 c = clamp( g, int3( 0 ), dims - 1 );
	const int3 s = c - tileBase + 4;
	const int idx = ( s.z * 14 + s.y ) * 14 + s.x;
	const float3 vHere = float3( sVelIn[idx].xyz );
	const float uPrev = ( c.x > 0 ) ? float( sVelIn[idx - 1].x ) : 0.f;
	const float vPrev = ( c.y > 0 ) ? float( sVelIn[idx - 14].y ) : 0.f;
	const float wPrev = ( c.z > 0 ) ? float( sVelIn[idx - 196].z ) : 0.f;
	const float uNext = ( c.x + 1 < dims.x ) ? vHere.x : 0.f;
	const float vNext = ( c.y + 1 < dims.y ) ? vHere.y : 0.f;
	const float wNext = ( c.z + 1 < dims.z ) ? vHere.z : 0.f;
	return 0.5f * float3( uPrev + uNext, vPrev + vNext, wPrev + wNext );
}

// Fused 3D Vorticity Confinement + Baroclinic Torque + Exact Post-Vorticity MAC Divergence.
// Caches 14x14x10 velIn, 11x11x7 |omega| and 9x9x5 velOut in threadgroup SRAM (21.8 KiB) to evaluate
// true grad(|omega|) and exact divergence across tile seams with zero redundant global reads.
kernel void airVorticityAndDivergenceKernel( constant AirParams& params [[buffer( 0 )]],
											 texture3d<float, access::read> velIn [[texture( 0 )]],
											 texture3d<float, access::read> densIn [[texture( 1 )]],
											 texture3d<float, access::read> pressureIn [[texture( 2 )]],
											 texture3d<uint, access::read> obsMaskTex [[texture( 3 )]],
											 texture3d<float, access::write> velOut [[texture( 4 )]],
											 texture3d<float, access::write> densOut [[texture( 5 )]],
											 texture3d<float, access::write> divOut [[texture( 6 )]],
											 uint3 gid [[thread_position_in_grid]],
											 uint3 tgId [[threadgroup_position_in_grid]],
											 uint3 lid [[thread_position_in_threadgroup]] ) {
	const int3 dims = int3( params.dimX, params.dimY, params.dimZ );
	const int3 tileBase = int3( tgId.x * 8u, tgId.y * 8u, tgId.z * 4u );
	const uint linearTid = lid.z * 64u + lid.y * 8u + lid.x;

	threadgroup half4 sVelIn[1960];
	threadgroup float sOmegaMag[7][11][11];
	threadgroup half4 sVelOut[5][9][9];

	for ( uint k = linearTid; k < 1960u; k += 256u ) {
		const uint sz = k / 196u;
		const uint rem = k - sz * 196u;
		const uint sy = rem / 14u;
		const uint sx = rem - sy * 14u;
		const int3 g = tileBase + int3( int( sx ) - 4, int( sy ) - 4, int( sz ) - 4 );
		if ( g.x >= 0 && g.y >= 0 && g.z >= 0 && g.x < dims.x && g.y < dims.y && g.z < dims.z )
			sVelIn[k] = half4( velIn.read( uint3( g ) ) );
		else
			sVelIn[k] = half4( 0.h );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const float inv2Dx = 0.5f / max( 1.e-3f, params.dxM );

	// Precompute 11x11x7 vorticity magnitude |omega| in SRAM ([-2..8] x [-2..8] x [-2..4])
	// so every cell in the 9x9x5 box evaluates true grad(|omega|) instead of velocity speed gradient.
	for ( uint k = linearTid; k < 847u; k += 256u ) {
		const uint wz = k / 121u;
		const uint rem = k - wz * 121u;
		const uint wy = rem / 11u;
		const uint wx = rem - wy * 11u;
		const int3 w = tileBase + int3( int( wx ) - 2, int( wy ) - 2, int( wz ) - 2 );
		if ( w.x >= 0 && w.y >= 0 && w.z >= 0 && w.x < dims.x && w.y < dims.y && w.z < dims.z ) {
			const float3 vL = cachedMacCellVel( sVelIn, w + int3( -1, 0, 0 ), tileBase, dims );
			const float3 vR = cachedMacCellVel( sVelIn, w + int3( 1, 0, 0 ), tileBase, dims );
			const float3 vB = cachedMacCellVel( sVelIn, w + int3( 0, -1, 0 ), tileBase, dims );
			const float3 vF = cachedMacCellVel( sVelIn, w + int3( 0, 1, 0 ), tileBase, dims );
			const float3 vD = cachedMacCellVel( sVelIn, w + int3( 0, 0, -1 ), tileBase, dims );
			const float3 vU = cachedMacCellVel( sVelIn, w + int3( 0, 0, 1 ), tileBase, dims );
			const float3 om = inv2Dx * float3( ( vF.z - vB.z ) - ( vU.y - vD.y ),
											   ( vU.x - vD.x ) - ( vR.z - vL.z ),
											   ( vR.y - vL.y ) - ( vF.x - vB.x ) );
			sOmegaMag[wz][wy][wx] = length( om );
		} else {
			sOmegaMag[wz][wy][wx] = 0.f;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Evaluate vorticity confinement across 9x9x5 overlapping box ([-1..7] x [-1..7] x [-1..3]).
	for ( uint k = linearTid; k < 405u; k += 256u ) {
		const uint oz = k / 81u;
		const uint rem = k - oz * 81u;
		const uint oy = rem / 9u;
		const uint ox = rem - oy * 9u;
		const int3 g = tileBase + int3( int( ox ) - 1, int( oy ) - 1, int( oz ) - 1 );
		const bool isInterior = ( ox >= 1u && oy >= 1u && oz >= 1u );

		if ( g.x < 0 || g.y < 0 || g.z < 0 || g.x >= dims.x || g.y >= dims.y || g.z >= dims.z ) {
			sVelOut[oz][oy][ox] = half4( 0.h );
			continue;
		}
		const uint3 ug = uint3( g );
		const uint obsMask = obsMaskTex.read( ug ).x;
		if ( ( obsMask & 1u ) != 0u ) {
			sVelOut[oz][oy][ox] = half4( 0.h );
			if ( isInterior ) {
				velOut.write( float4( 0.f ), ug );
				densOut.write( float4( 0.f ), ug );
			}
			continue;
		}

		float4 vel = float4( sVelIn[( ( oz + 3u ) * 14u + ( oy + 3u ) ) * 14u + ( ox + 3u )] );
		const float3 vL = cachedMacCellVel( sVelIn, g + int3( -1, 0, 0 ), tileBase, dims );
		const float3 vR = cachedMacCellVel( sVelIn, g + int3( 1, 0, 0 ), tileBase, dims );
		const float3 vB = cachedMacCellVel( sVelIn, g + int3( 0, -1, 0 ), tileBase, dims );
		const float3 vF = cachedMacCellVel( sVelIn, g + int3( 0, 1, 0 ), tileBase, dims );
		const float3 vD = cachedMacCellVel( sVelIn, g + int3( 0, 0, -1 ), tileBase, dims );
		const float3 vU = cachedMacCellVel( sVelIn, g + int3( 0, 0, 1 ), tileBase, dims );

		const float3 omega =
			inv2Dx * float3( ( vF.z - vB.z ) - ( vU.y - vD.y ), ( vU.x - vD.x ) - ( vR.z - vL.z ),
							 ( vR.y - vL.y ) - ( vF.x - vB.x ) );
		const float3 gradMag =
			inv2Dx * float3( sOmegaMag[oz + 1u][oy + 1u][ox + 2u] - sOmegaMag[oz + 1u][oy + 1u][ox],
							 sOmegaMag[oz + 1u][oy + 2u][ox + 1u] - sOmegaMag[oz + 1u][oy][ox + 1u],
							 sOmegaMag[oz + 2u][oy + 1u][ox + 1u] - sOmegaMag[oz][oy + 1u][ox + 1u] );
		const float gLen = length( gradMag );
		float3 force = float3( 0.f );
		if ( gLen > 1.e-5f )
			force += params.vorticityEps * params.dxM * cross( gradMag / gLen, omega );

		if ( params.baroclinicScale > 0.f ) {
			const uint3 xm = uint3( max( 0, g.x - 1 ), ug.y, ug.z );
			const uint3 xp = uint3( min( dims.x - 1, g.x + 1 ), ug.y, ug.z );
			const uint3 ym = uint3( ug.x, max( 0, g.y - 1 ), ug.z );
			const uint3 yp = uint3( ug.x, min( dims.y - 1, g.y + 1 ), ug.z );
			const uint3 zm = uint3( ug.x, ug.y, max( 0, g.z - 1 ) );
			const uint3 zp = uint3( ug.x, ug.y, min( dims.z - 1, g.z + 1 ) );
			const float4 dL = densIn.read( xm ), dR = densIn.read( xp );
			const float4 dB = densIn.read( ym ), dF = densIn.read( yp );
			const float4 dD = densIn.read( zm ), dU = densIn.read( zp );
			const float3 gradRho = inv2Dx * float3( ( dR.x - 0.02f * dR.y ) - ( dL.x - 0.02f * dL.y ),
													( dF.x - 0.02f * dF.y ) - ( dB.x - 0.02f * dB.y ),
													( dU.x - 0.02f * dU.y ) - ( dD.x - 0.02f * dD.y ) );
			const float3 gradP = inv2Dx * float3( pressureIn.read( xp ).x - pressureIn.read( xm ).x,
												  pressureIn.read( yp ).x - pressureIn.read( ym ).x,
												  pressureIn.read( zp ).x - pressureIn.read( zm ).x );
			force += params.baroclinicScale * cross( gradRho, gradP );
		}

		vel.xyz += params.dtS * force;
		if ( ( obsMask & 0x02u ) == 0u )
			vel.x = 0.f;
		if ( ( obsMask & 0x08u ) == 0u )
			vel.y = 0.f;
		if ( ( obsMask & 0x20u ) == 0u )
			vel.z = 0.f;

		sVelOut[oz][oy][ox] = half4( vel );
		if ( isInterior ) {
			float4 dens = densIn.read( ug );
			dens.w = length( omega );
			velOut.write( vel, ug );
			densOut.write( dens, ug );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( gid.x >= params.dimX || gid.y >= params.dimY || gid.z >= params.dimZ )
		return;
	const uint m = obsMaskTex.read( gid ).x;
	if ( ( m & 1u ) != 0u ) {
		divOut.write( float4( 0.f ), gid );
		return;
	}
	const float3 vHere = float3( sVelOut[lid.z + 1u][lid.y + 1u][lid.x + 1u].xyz );
	const float uR = ( ( m & 0x02u ) != 0u ) ? vHere.x : 0.f;
	const float uL = ( ( m & 0x04u ) != 0u ) ? float( sVelOut[lid.z + 1u][lid.y + 1u][lid.x].x ) : 0.f;
	const float vF = ( ( m & 0x08u ) != 0u ) ? vHere.y : 0.f;
	const float vB = ( ( m & 0x10u ) != 0u ) ? float( sVelOut[lid.z + 1u][lid.y][lid.x + 1u].y ) : 0.f;
	const float wU = ( ( m & 0x20u ) != 0u ) ? vHere.z : 0.f;
	const float wD = ( ( m & 0x40u ) != 0u ) ? float( sVelOut[lid.z][lid.y + 1u][lid.x + 1u].z ) : 0.f;
	divOut.write( float4( ( uR - uL ) + ( vF - vB ) + ( wU - wD ), 0.f, 0.f, 0.f ), gid );
}

// Standalone MAC divergence kernel (1-read pre-baked obstacle mask, used for post-projection check).
kernel void airDivergenceKernel( constant AirParams& params [[buffer( 0 )]],
								 texture3d<float, access::read> velTex [[texture( 0 )]],
								 texture3d<uint, access::read> obsMaskTex [[texture( 1 )]],
								 texture3d<float, access::write> divTex [[texture( 2 )]],
								 uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.dimX || gid.y >= params.dimY || gid.z >= params.dimZ )
		return;
	const uint m = obsMaskTex.read( gid ).x;
	if ( ( m & 1u ) != 0u ) {
		divTex.write( float4( 0.f ), gid );
		return;
	}
	const float3 vHere = velTex.read( gid ).xyz;
	const float uR = ( ( m & 0x02u ) != 0u ) ? vHere.x : 0.f;
	const float uL = ( ( m & 0x04u ) != 0u ) ? velTex.read( uint3( gid.x - 1u, gid.y, gid.z ) ).x : 0.f;
	const float vF = ( ( m & 0x08u ) != 0u ) ? vHere.y : 0.f;
	const float vB = ( ( m & 0x10u ) != 0u ) ? velTex.read( uint3( gid.x, gid.y - 1u, gid.z ) ).y : 0.f;
	const float wU = ( ( m & 0x20u ) != 0u ) ? vHere.z : 0.f;
	const float wD = ( ( m & 0x40u ) != 0u ) ? velTex.read( uint3( gid.x, gid.y, gid.z - 1u ) ).z : 0.f;
	divTex.write( float4( ( uR - uL ) + ( vF - vB ) + ( wU - wD ), 0.f, 0.f, 0.f ), gid );
}

// 3-Level Geometric Multigrid: Flux-conserving residual restriction (0.5 * sum of 2x2x2 fluid residuals).
kernel void airMgRestrictKernel( constant AirMgParams& mg [[buffer( 0 )]],
								 texture3d<float, access::read> pFine [[texture( 0 )]],
								 texture3d<float, access::read> divFine [[texture( 1 )]],
								 texture3d<uint, access::read> obsMaskFine [[texture( 2 )]],
								 texture3d<float, access::write> divCoarse [[texture( 3 )]],
								 uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= mg.dimX || gid.y >= mg.dimY || gid.z >= mg.dimZ )
		return;
	const uint3 fBase = gid * 2u;
	float sumR = 0.f;
	for ( uint dz = 0u; dz < 2u; ++dz ) {
		for ( uint dy = 0u; dy < 2u; ++dy ) {
			for ( uint dx = 0u; dx < 2u; ++dx ) {
				const uint3 fc = fBase + uint3( dx, dy, dz );
				const uint m = obsMaskFine.read( fc ).x;
				if ( ( m & 1u ) != 0u )
					continue;
				float r = divFine.read( fc ).x;
				if ( mg.mode != 0u ) {
					float sumP = 0.f;
					if ( m & 0x02u )
						sumP += pFine.read( uint3( fc.x + 1u, fc.y, fc.z ) ).x;
					if ( m & 0x04u )
						sumP += pFine.read( uint3( fc.x - 1u, fc.y, fc.z ) ).x;
					if ( m & 0x08u )
						sumP += pFine.read( uint3( fc.x, fc.y + 1u, fc.z ) ).x;
					if ( m & 0x10u )
						sumP += pFine.read( uint3( fc.x, fc.y - 1u, fc.z ) ).x;
					if ( m & 0x20u )
						sumP += pFine.read( uint3( fc.x, fc.y, fc.z + 1u ) ).x;
					if ( m & 0x40u )
						sumP += pFine.read( uint3( fc.x, fc.y, fc.z - 1u ) ).x;
					const float openCnt = float( popcount( m >> 1u ) );
					r -= ( sumP - openCnt * pFine.read( fc ).x );
				}
				sumR += r;
			}
		}
	}
	divCoarse.write( float4( 0.5f * sumR, 0.f, 0.f, 0.f ), gid );
}

// Coarsest Level-2 (<= 16x16x4) exact RB-SOR solve completely inside ONE TG's 4 KiB SRAM.
kernel void airMgCoarseSolveKernel( constant AirMgParams& mg [[buffer( 0 )]],
									texture3d<float, access::read> divTex [[texture( 0 )]],
									texture3d<uint, access::read> obsMaskTex [[texture( 1 )]],
									texture3d<float, access::write> pOut [[texture( 2 )]],
									uint2 lid [[thread_position_in_threadgroup]] ) {
	const uint nx = mg.dimX;
	const uint ny = mg.dimY;
	const uint nz = mg.dimZ;
	if ( nx == 0u || ny == 0u || nz == 0u || nx > 16u || ny > 16u || nz > 4u )
		return;
	const bool inXY = ( lid.x < nx && lid.y < ny );

	threadgroup float sP[4][16][16];
	float rhs[4];
	uint mask[4];
	float invOpen[4];
	for ( uint z = 0u; z < nz; ++z ) {
		if ( inXY ) {
			const uint3 c = uint3( lid.x, lid.y, z );
			rhs[z] = divTex.read( c ).x;
			mask[z] = obsMaskTex.read( c ).x;
			const uint openCnt = popcount( mask[z] >> 1u );
			invOpen[z] = ( openCnt > 0u ) ? ( 1.f / float( openCnt ) ) : 0.f;
			sP[z][lid.y][lid.x] = 0.f;
		} else {
			rhs[z] = 0.f;
			mask[z] = 1u;
			invOpen[z] = 0.f;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const float omega = mg.omega;
	for ( uint sw = 0u; sw < mg.sweeps; ++sw ) {
		for ( uint par = 0u; par < 2u; ++par ) {
			if ( inXY ) {
				for ( uint z = 0u; z < nz; ++z ) {
					const uint m = mask[z];
					if ( ( ( lid.x + lid.y + z ) & 1u ) == par && ( m & 1u ) == 0u ) {
						float sumP = 0.f;
						if ( ( m & 0x02u ) && lid.x + 1u < nx )
							sumP += sP[z][lid.y][lid.x + 1u];
						if ( ( m & 0x04u ) && lid.x > 0u )
							sumP += sP[z][lid.y][lid.x - 1u];
						if ( ( m & 0x08u ) && lid.y + 1u < ny )
							sumP += sP[z][lid.y + 1u][lid.x];
						if ( ( m & 0x10u ) && lid.y > 0u )
							sumP += sP[z][lid.y - 1u][lid.x];
						if ( ( m & 0x20u ) && z + 1u < nz )
							sumP += sP[z + 1u][lid.y][lid.x];
						if ( ( m & 0x40u ) && z > 0u )
							sumP += sP[z - 1u][lid.y][lid.x];
						const float pOld = sP[z][lid.y][lid.x];
						const float gs = ( sumP - rhs[z] ) * invOpen[z];
						sP[z][lid.y][lid.x] = fma( omega, gs - pOld, pOld );
					}
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	if ( inXY ) {
		for ( uint z = 0u; z < nz; ++z )
			pOut.write( float4( sP[z][lid.y][lid.x], 0.f, 0.f, 0.f ), uint3( lid.x, lid.y, z ) );
	}
}

inline float prolongObstacleAware( texture3d<float, access::read> pCoarse,
								   texture3d<uint, access::read> obsMaskCoarse, uint3 fineCoord, uint fineMask,
								   uint3 coarseDims ) {
	if ( ( fineMask & 1u ) != 0u )
		return 0.f;
	const float3 cf = ( float3( fineCoord ) + 0.5f ) * 0.5f - 0.5f;
	const int3 cMax = int3( coarseDims ) - 1;
	const int3 c0 = clamp( int3( floor( cf ) ), int3( 0 ), cMax );
	const int3 c1 = min( c0 + 1, cMax );
	const float3 w1 = saturate( cf - float3( c0 ) );
	const float3 w0 = 1.f - w1;

	const uint xs[2] = { uint( c0.x ), uint( c1.x ) };
	const uint ys[2] = { uint( c0.y ), uint( c1.y ) };
	const uint zs[2] = { uint( c0.z ), uint( c1.z ) };
	const float wx[2] = { w0.x, w1.x };
	const float wy[2] = { w0.y, w1.y };
	const float wz[2] = { w0.z, w1.z };

	float sum = 0.f;
	float wSum = 0.f;
	for ( uint iz = 0u; iz < 2u; ++iz ) {
		for ( uint iy = 0u; iy < 2u; ++iy ) {
			const float wyz = wy[iy] * wz[iz];
			for ( uint ix = 0u; ix < 2u; ++ix ) {
				const uint3 cc = uint3( xs[ix], ys[iy], zs[iz] );
				if ( ( obsMaskCoarse.read( cc ).x & 1u ) == 0u ) {
					const float w = wx[ix] * wyz;
					sum += w * pCoarse.read( cc ).x;
					wSum += w;
				}
			}
		}
	}
	return ( wSum > 0.f ) ? ( sum / wSum ) : 0.f;
}

// Fused Obstacle-Aware Prolongation + Full-Z-Column 2-Voxel Schwarz Overlap SRAM RB-SOR Smoother.
// Handles both Level 1 (32x32x8) and Level 0 (64x64x16) with TG = (8, 8, 4) = 256 threads.
kernel void airMgProlongSmoothKernel( constant AirMgParams& mg [[buffer( 0 )]],
									  texture3d<float, access::read> pFineIn [[texture( 0 )]],
									  texture3d<float, access::read> pCoarse [[texture( 1 )]],
									  texture3d<float, access::read> divFine [[texture( 2 )]],
									  texture3d<uint, access::read> obsMaskFine [[texture( 3 )]],
									  texture3d<uint, access::read> obsMaskCoarse [[texture( 4 )]],
									  texture3d<float, access::write> pFineOut [[texture( 5 )]],
									  uint3 tgId [[threadgroup_position_in_grid]],
									  uint3 lid [[thread_position_in_threadgroup]] ) {
	const uint nx = mg.dimX;
	const uint ny = mg.dimY;
	const uint nz = mg.dimZ;
	if ( nx == 0u || ny == 0u || nz == 0u || nz > 16u )
		return;
	const uint3 coarseDims =
		uint3( max( 1u, mg.coarseDimX ), max( 1u, mg.coarseDimY ), max( 1u, mg.coarseDimZ ) );
	const int tx = int( tgId.x * 8u );
	const int ty = int( tgId.y * 8u );
	const uint linearTid = lid.z * 64u + lid.y * 8u + lid.x;

	threadgroup float sP[16][12][12];
	threadgroup float sDiv[16][10][10];
	threadgroup uchar sMask[16][10][10];

	// 1. Load 12x12xnz pressure column (with optional obstacle-aware trilinear prolongation).
	const uint totalP = 144u * nz;
	for ( uint k = linearTid; k < totalP; k += 256u ) {
		const uint z = k / 144u;
		const uint rem = k - z * 144u;
		const uint ly = rem / 12u;
		const uint lx = rem - ly * 12u;
		const int gx = clamp( tx + int( lx ) - 2, 0, int( nx ) - 1 );
		const int gy = clamp( ty + int( ly ) - 2, 0, int( ny ) - 1 );
		const uint3 fc = uint3( uint( gx ), uint( gy ), z );
		float v = 0.f;
		if ( mg.mode == 1u ) {
			const uint fm = obsMaskFine.read( fc ).x;
			v = prolongObstacleAware( pCoarse, obsMaskCoarse, fc, fm, coarseDims );
		} else if ( mg.mode == 2u ) {
			const uint fm = obsMaskFine.read( fc ).x;
			v = ( ( fm & 1u ) == 0u ) ? ( pFineIn.read( fc ).x +
										  prolongObstacleAware( pCoarse, obsMaskCoarse, fc, fm, coarseDims ) )
									  : 0.f;
		}
		sP[z][ly][lx] = v;
	}

	// 2. Cache 10x10xnz divergence and baked obstacle mask for overlap-2 RB-SOR sweeps.
	const uint totalD = 100u * nz;
	for ( uint k = linearTid; k < totalD; k += 256u ) {
		const uint z = k / 100u;
		const uint rem = k - z * 100u;
		const uint iy = rem / 10u;
		const uint ix = rem - iy * 10u;
		const int gx = tx + int( ix ) - 1;
		const int gy = ty + int( iy ) - 1;
		if ( gx >= 0 && gx < int( nx ) && gy >= 0 && gy < int( ny ) ) {
			const uint3 fc = uint3( uint( gx ), uint( gy ), z );
			sDiv[z][iy][ix] = divFine.read( fc ).x;
			sMask[z][iy][ix] = uchar( obsMaskFine.read( fc ).x );
		} else {
			sDiv[z][iy][ix] = 0.f;
			sMask[z][iy][ix] = uchar( 1u );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// 3. Parity-packed Red-Black SOR sweeps completely inside threadgroup SRAM.
	const float omega = mg.omega;
	const uint halfCount = 50u * nz;
	for ( uint sw = 0u; sw < mg.sweeps; ++sw ) {
		for ( uint par = 0u; par < 2u; ++par ) {
			for ( uint k = linearTid; k < halfCount; k += 256u ) {
				const uint z = k / 50u;
				const uint rem = k - z * 50u;
				const uint iy = rem / 5u;
				const uint ix2 = rem - iy * 5u;
				const uint ix = ix2 * 2u + ( ( iy + z + par ) & 1u );
				const uint m = uint( sMask[z][iy][ix] );
				if ( ( m & 1u ) == 0u ) {
					const uint lx = ix + 1u;
					const uint ly = iy + 1u;
					float sumP = 0.f;
					if ( m & 0x02u )
						sumP += sP[z][ly][lx + 1u];
					if ( m & 0x04u )
						sumP += sP[z][ly][lx - 1u];
					if ( m & 0x08u )
						sumP += sP[z][ly + 1u][lx];
					if ( m & 0x10u )
						sumP += sP[z][ly - 1u][lx];
					if ( ( m & 0x20u ) && z + 1u < nz )
						sumP += sP[z + 1u][ly][lx];
					if ( ( m & 0x40u ) && z > 0u )
						sumP += sP[z - 1u][ly][lx];
					const float openCnt = float( popcount( m >> 1u ) );
					const float pOld = sP[z][ly][lx];
					const float gs = ( openCnt > 0.f ) ? ( ( sumP - sDiv[z][iy][ix] ) / openCnt ) : 0.f;
					sP[z][ly][lx] = fma( omega, gs - pOld, pOld );
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	// 4. Write interior 8x8xnz pressure column once.
	const uint gx = tgId.x * 8u + lid.x;
	const uint gy = tgId.y * 8u + lid.y;
	if ( gx < nx && gy < ny ) {
		for ( uint z = lid.z; z < nz; z += 4u ) {
			const float outP = ( ( sMask[z][lid.y + 1u][lid.x + 1u] & uchar( 1u ) ) != uchar( 0u ) )
								   ? 0.f
								   : sP[z][lid.y + 2u][lid.x + 2u];
			pFineOut.write( float4( outP, 0.f, 0.f, 0.f ), uint3( gx, gy, z ) );
		}
	}
}

// Exact MAC pressure-gradient subtraction projecting velocity onto divergence-free subspace.
kernel void airProjectKernel( constant AirParams& params [[buffer( 0 )]],
							  texture3d<float, access::read> velIn [[texture( 0 )]],
							  texture3d<float, access::read> pTex [[texture( 1 )]],
							  texture3d<uint, access::read> obsMaskTex [[texture( 2 )]],
							  texture3d<float, access::write> velOut [[texture( 3 )]],
							  uint3 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.dimX || gid.y >= params.dimY || gid.z >= params.dimZ )
		return;
	const uint m = obsMaskTex.read( gid ).x;
	if ( ( m & 1u ) != 0u ) {
		velOut.write( float4( 0.f ), gid );
		return;
	}
	float3 v = velIn.read( gid ).xyz;
	const float pC = pTex.read( gid ).x;
	v.x = ( ( m & 0x02u ) != 0u ) ? ( v.x - ( pTex.read( uint3( gid.x + 1u, gid.y, gid.z ) ).x - pC ) ) : 0.f;
	v.y = ( ( m & 0x08u ) != 0u ) ? ( v.y - ( pTex.read( uint3( gid.x, gid.y + 1u, gid.z ) ).x - pC ) ) : 0.f;
	v.z = ( ( m & 0x20u ) != 0u ) ? ( v.z - ( pTex.read( uint3( gid.x, gid.y, gid.z + 1u ) ).x - pC ) ) : 0.f;
	velOut.write( float4( v, 0.f ), gid );
}

// ===========================================================================
// PART C: GPU Compute Lagrangian Particles & Threadgroup-Resident XPBD Cloth
// ===========================================================================

kernel void particleResetIndirectKernel( constant ParticleParams& params [[buffer( 0 )]],
										 device DrawPrimitivesIndirectArgs* drawArgs [[buffer( 1 )]],
										 uint tid [[thread_position_in_grid]] ) {
	if ( tid == 0u )
		*drawArgs = DrawPrimitivesIndirectArgs{ params.vertexCountPerParticle, 0u, 0u, 0u };
}

// Fused particle integration + hardware 3D air sampling + 2-barrier SIMD stream compaction.
// Dead particles exit without touching velRadius/colorMat/textures or writing memory.
kernel void particleStepAndCompactKernel(
	constant ParticleParams& params [[buffer( 0 )]], const device float4* posLifeIn [[buffer( 1 )]],
	const device float4* velRadiusIn [[buffer( 2 )]], const device float4* colorMatIn [[buffer( 3 )]],
	device float4* posLifeOut [[buffer( 4 )]], device float4* velRadiusOut [[buffer( 5 )]],
	device float4* colorMatOut [[buffer( 6 )]], device atomic_uint* indirectDrawArgs [[buffer( 7 )]],
	texture3d<float, access::sample> airVelocityTex [[texture( 0 )]],
	texture2d<float, access::read> sweHeightTex [[texture( 1 )]], uint gid [[thread_position_in_grid]],
	uint tgId [[threadgroup_position_in_grid]], uint sgId [[simdgroup_index_in_threadgroup]],
	uint laneId [[thread_index_in_simdgroup]], uint simdgroupsPerTg [[simdgroups_per_threadgroup]] ) {
	threadgroup uint sgTotals[8];
	threadgroup uint tgBase;

	float4 pl = float4( 0.f );
	float4 vr = float4( 0.f );
	bool alive = false;

	if ( gid < params.count ) {
		pl = posLifeIn[gid];
		pl.w -= params.dtS;
		alive = ( pl.w > 0.f );
	}

	if ( alive ) {
		vr = velRadiusIn[gid];
		float3 vel = vr.xyz;
		const float dt = params.dtS;

		// Staggered hardware trilinear MAC velocity lookup (zero half-voxel face shift).
		const float3 airDimsF =
			float3( float( airVelocityTex.get_width() ), float( airVelocityTex.get_height() ),
					float( airVelocityTex.get_depth() ) );
		const float3 airUv = float3( ( pl.x - params.airOriginXCm ) * params.airInvExtentXYCm,
									 ( pl.y - params.airOriginYCm ) * params.airInvExtentXYCm,
									 ( pl.z - params.airOriginZCm ) * params.airInvExtentZCm );
		float3 airVel = float3( 0.f );
		if ( all( airUv >= 0.f ) && all( airUv <= 1.f ) ) {
			const float3 airCellPos = airUv * airDimsF - 0.5f;
			airVel = sampleMacVelocityHW( airVelocityTex, airCellPos, 1.f / airDimsF );
		}

		vel += dt * ( params.dragCoeff * ( airVel - vel ) + float3( 0.f, 0.f, params.gravityMps2 ) );
		pl.xyz += vel * ( 100.f * dt );

		const uint2 sweDims = uint2( sweHeightTex.get_width(), sweHeightTex.get_height() );
		const float2 sweUv = float2( ( pl.x - params.sweOriginXCm ) * params.sweInvExtentCm,
									 ( pl.y - params.sweOriginYCm ) * params.sweInvExtentCm );
		float surfaceZCm = params.floorZCm;
		float waterDepthCm = 0.f;
		if ( all( sweUv >= 0.f ) && all( sweUv <= 1.f ) && sweDims.x > 0u && sweDims.y > 0u ) {
			waterDepthCm = sampleSweHeightBilinear( sweHeightTex, sweUv, sweDims ) * 100.f;
			surfaceZCm += waterDepthCm;
		}

		if ( pl.z < surfaceZCm ) {
			pl.z = surfaceZCm;
			if ( vel.z < 0.f ) {
				const float wetFrac = smoothstep( 0.05f, 0.4f, waterDepthCm );
				const float bounce = mix( params.restitution, params.restitution * 0.35f, wetFrac );
				vel.z = -vel.z * bounce;
				vel.xy *= mix( 0.82f, 0.55f, wetFrac );
			}
		}
		vr = float4( vel, vr.w );
	}

	// 2-level SIMD compaction (2 barriers total instead of 18).
	const uint flag = alive ? 1u : 0u;
	const uint laneOff = simd_prefix_exclusive_sum( flag );
	const uint sgCount = simd_sum( flag );
	if ( laneId == 0u )
		sgTotals[sgId] = sgCount;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( sgId == 0u ) {
		const uint v = ( laneId < simdgroupsPerTg ) ? sgTotals[laneId] : 0u;
		const uint sgOff = simd_prefix_exclusive_sum( v );
		const uint tgTotal = simd_sum( v );
		if ( laneId < simdgroupsPerTg )
			sgTotals[laneId] = sgOff;
		if ( laneId == 0u ) {
			uint base = 0u;
			if ( tgTotal > 0u ) {
				uint cur = atomic_load_explicit( &indirectDrawArgs[1], memory_order_relaxed );
				for ( ;; ) {
					if ( cur >= params.maxCount ) {
						base = params.maxCount;
						break;
					}
					const uint take = min( tgTotal, params.maxCount - cur );
					if ( atomic_compare_exchange_weak_explicit( &indirectDrawArgs[1], &cur, cur + take,
																memory_order_relaxed, memory_order_relaxed ) ) {
						base = cur;
						break;
					}
				}
			}
			tgBase = base;
			if ( tgId == 0u )
				atomic_store_explicit( &indirectDrawArgs[0], params.vertexCountPerParticle,
									   memory_order_relaxed );
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( alive ) {
		const uint dst = tgBase + sgTotals[sgId] + laneOff;
		if ( dst < params.maxCount ) {
			posLifeOut[dst] = pl;
			velRadiusOut[dst] = vr;
			colorMatOut[dst] = colorMatIn[gid];
		}
	}
}

// Single-dispatch threadgroup-resident graph-colored XPBD cloth/hair solver (<=1024 nodes/garment).
// Keeps all 1024 node positions in 16 KiB threadgroup SRAM, prevPos[4] & lam[16] in registers:
// zero global prevBuf, zero global lamBuf, zero CPU memset, 1 dispatch instead of 50!
kernel void xpbdSolveGarmentKernel( constant XpbdGarmentParams& params [[buffer( 0 )]],
									device float4* posInvMass [[buffer( 1 )]],
									device float4* velDrag [[buffer( 2 )]],
									const device XpbdConstraint* constraints [[buffer( 3 )]],
									const device XpbdColliderSphere* colliders [[buffer( 4 )]],
									texture3d<float, access::sample> airVelocityTex [[texture( 0 )]],
									texture2d<float, access::read> sweHeightTex [[texture( 1 )]],
									uint lid [[thread_position_in_threadgroup]] ) {
	threadgroup float4 sPos[1024];

	const uint nodeCount = min( params.base.nodeCount, 1024u );
	const float dt = params.base.dtS;
	const float3 airDimsF = float3( float( airVelocityTex.get_width() ), float( airVelocityTex.get_height() ),
									float( airVelocityTex.get_depth() ) );
	const float3 invAirDims = 1.f / airDimsF;
	const uint2 sweDims = uint2( sweHeightTex.get_width(), sweHeightTex.get_height() );

	float3 prevP[4];
	float4 vdReg[4];

	// 1. Prediction + staggered MAC air sampling + smooth bilinear SWE wet hem drag into SRAM.
	for ( uint k = 0u; k < 4u; ++k ) {
		const uint n = lid + k * 256u;
		if ( n < nodeCount ) {
			float4 pm = posInvMass[n];
			prevP[k] = pm.xyz;
			float4 vd = velDrag[n];
			if ( pm.w > 0.f ) {
				const float3 airUv = float3( ( pm.x - params.base.airOriginXM ) * params.base.airInvExtentXYM,
											 ( pm.y - params.base.airOriginYM ) * params.base.airInvExtentXYM,
											 ( pm.z - params.base.airOriginZM ) * params.base.airInvExtentZM );
				float3 airVel = float3( 0.f );
				if ( all( airUv >= 0.f ) && all( airUv <= 1.f ) ) {
					const float3 airCellPos = airUv * airDimsF - 0.5f;
					airVel = sampleMacVelocityHW( airVelocityTex, airCellPos, invAirDims );
				}

				const float2 sweUv = float2( ( pm.x - params.base.sweOriginXM ) * params.sweInvExtentXYM,
											 ( pm.y - params.base.sweOriginYM ) * params.sweInvExtentXYM );
				float wetDragBoost = 1.f;
				if ( all( sweUv >= 0.f ) && all( sweUv <= 1.f ) && sweDims.x > 0u && sweDims.y > 0u ) {
					const float waterH = sampleSweHeightBilinear( sweHeightTex, sweUv, sweDims );
					const float submergeM = ( params.base.floorZM + waterH ) - pm.z;
					if ( submergeM > 0.f && waterH > 1.e-4f ) {
						const float bandM = clamp( waterH, 0.005f, 0.03f );
						wetDragBoost = mix( 1.f, 4.f, smoothstep( 0.f, bandM, submergeM ) );
					}
				}

				const float drag = max( 0.f, vd.w ) * params.base.airDragCoeff * wetDragBoost;
				vd.xyz += dt * ( float3( 0.f, 0.f, params.base.gravityMps2 ) + drag * ( airVel - vd.xyz ) );
				pm.xyz += dt * vd.xyz;
			}
			vdReg[k] = vd;
			sPos[n] = pm;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// 2. Register-resident graph-colored XPBD iterations completely inside SRAM.
	// Pack Lagrange multipliers contiguously across color stripes (up to 64 stripes = 16,384 constraints,
	// with zero per-color 1024-constraint truncation!).
	constexpr uint kMaxLamStripes = 64u;
	float lam[kMaxLamStripes];
	const uint nColors = min( params.colorCount, 8u );
	uint totalStripes = 0u;
	for ( uint col = 0u; col < nColors; ++col )
		totalStripes += ( params.batchCounts[col] + 255u ) >> 8u;
	const uint initStripes = min( totalStripes, kMaxLamStripes );
	for ( uint i = 0u; i < initStripes; ++i )
		lam[i] = 0.f;

	const float invDt2 = params.invDt2;
	for ( uint iter = 0u; iter < params.iterations; ++iter ) {
		uint lamBase = 0u;
		for ( uint col = 0u; col < nColors; ++col ) {
			const uint bOff = params.batchOffsets[col];
			const uint bCnt = params.batchCounts[col];
			const uint colStripes = ( bCnt + 255u ) >> 8u;
			for ( uint s = 0u; s < colStripes; ++s ) {
				const uint localIdx = lid + s * 256u;
				if ( localIdx >= bCnt )
					continue;
				const XpbdConstraint c = constraints[bOff + localIdx];
				if ( c.i0 >= nodeCount || c.i1 >= nodeCount )
					continue;
				const float4 p0 = sPos[c.i0];
				const float4 p1 = sPos[c.i1];
				const float w0 = p0.w;
				const float w1 = p1.w;
				const float wSum = w0 + w1;
				if ( wSum > 0.f ) {
					const float3 delta = p1.xyz - p0.xyz;
					const float dist = length( delta );
					if ( dist >= 1.e-7f ) {
						const float C = dist - c.restLengthM;
						const float tildeAlpha = c.compliance * invDt2;
						const uint slot = lamBase + s;
						const bool trackLam = ( slot < kMaxLamStripes );
						const float prevL = trackLam ? lam[slot] : 0.f;
						const float dLambda = ( -C - tildeAlpha * prevL ) / ( wSum + tildeAlpha );
						if ( trackLam )
							lam[slot] = prevL + dLambda;
						const float3 corr = ( dLambda / dist ) * delta;
						if ( w0 > 0.f )
							sPos[c.i0] = float4( p0.xyz - w0 * corr, w0 );
						if ( w1 > 0.f )
							sPos[c.i1] = float4( p1.xyz + w1 * corr, w1 );
					}
				}
			}
			lamBase += colStripes;
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	}

	// 3. Body sphere & floor collision + velocity finalize + single global store.
	const float velScale = params.invDt * params.base.damping;
	for ( uint k = 0u; k < 4u; ++k ) {
		const uint n = lid + k * 256u;
		if ( n < nodeCount ) {
			float4 pm = sPos[n];
			if ( pm.w <= 0.f ) {
				posInvMass[n] = pm;
				velDrag[n] = float4( 0.f, 0.f, 0.f, vdReg[k].w );
			} else {
				for ( uint c = 0u; c < params.base.colliderCount; ++c ) {
					const float4 sph = colliders[c].centerRadiusM;
					const float3 diff = pm.xyz - sph.xyz;
					const float dist = length( diff );
					if ( dist < sph.w ) {
						const float3 nDir = dist > 1.e-5f ? ( diff / dist ) : float3( 0.f, 0.f, 1.f );
						pm.xyz = sph.xyz + nDir * sph.w;
					}
				}
				if ( pm.z < params.base.floorZM )
					pm.z = params.base.floorZM;
				posInvMass[n] = pm;
				velDrag[n] = float4( ( pm.xyz - prevP[k] ) * velScale, vdReg[k].w );
			}
		}
	}
}
