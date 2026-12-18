#include <metal_stdlib>
#include "CompressibleBlastField.h"

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::blast_detail;

// ===========================================================================
// Obstacle-Aware 3D 2nd-Order MUSCL / Kurganov-Tadmor Compressible Blast
// & Acoustic Overpressure Solver — Apple Silicon Metal 3.1 Compute Kernels
// ===========================================================================

inline BlastCons blastLoadCons( BlastCellState s ) {
	return BlastCons{ s.rhoMom.x, s.rhoMom.y, s.rhoMom.z, s.rhoMom.w, s.energyMeta.x };
}

inline bool blastIsSolidMask( BlastCellState s ) {
	return s.energyMeta.w >= 0.5f;
}

inline BlastPrim blastFetchPrimOrBoundary( const device BlastCellState* state, int3 c, BlastPrim selfPrim,
										   uint32_t axis, constant BlastSimParams& p, thread bool& outSolid,
										   thread float& outReflectivity ) {
	const int3 dim = int3( int( p.dimX ), int( p.dimY ), int( p.dimZ ) );
	if ( c.x < 0 || c.y < 0 || c.z < 0 || c.x >= dim.x || c.y >= dim.y || c.z >= dim.z ) {
		const bool reflectiveFloor = ( p.boundaryMode == BlastBoundaryRigidFloor ) && ( c.z < 0 );
		const bool closedWall = ( p.boundaryMode == BlastBoundaryClosedChamber );
		if ( reflectiveFloor || closedWall ) {
			outSolid = true;
			outReflectivity = 1.0f;
			return blastReflectPrimAxis( selfPrim, axis, 1.0f );
		}
		outSolid = false;
		outReflectivity = 0.0f;
		return selfPrim;
	}
	const BlastCellState n =
		state[blastCellIdx( uint32_t( c.x ), uint32_t( c.y ), uint32_t( c.z ), p.dimX, p.dimY )];
	if ( blastIsSolidMask( n ) ) {
		outSolid = true;
		outReflectivity = blastSolidReflectivity( n );
		return blastReflectPrimAxis( selfPrim, axis, outReflectivity );
	}
	outSolid = false;
	outReflectivity = 0.0f;
	return blastConsToPrim( blastLoadCons( n ), p.gamma, p.minDensityKgM3, p.minPressurePa );
}

inline BlastPrim blastComputeSlope( BlastPrim wM, bool solidM, BlastPrim wC, BlastPrim wP, bool solidP,
									constant BlastSimParams& p ) {
	(void)solidM;
	(void)solidP;
	if ( p.useSecondOrderMuscl == 0u ) {
		return BlastPrim{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	}
	const float beta = p.slopeLimiterBeta;
	return BlastPrim{
		blastMinmod( wC.rho - wM.rho, wP.rho - wC.rho, beta ),
		blastMinmod( wC.ux - wM.ux, wP.ux - wC.ux, beta ),
		blastMinmod( wC.uy - wM.uy, wP.uy - wC.uy, beta ),
		blastMinmod( wC.uz - wM.uz, wP.uz - wC.uz, beta ),
		blastMinmod( wC.p - wM.p, wP.p - wC.p, beta ),
	};
}

inline BlastPrim blastReconstructFace( BlastPrim w, BlastPrim slope, float signHalf,
									   constant BlastSimParams& p ) {
	return BlastPrim{
		max( p.minDensityKgM3, w.rho + signHalf * slope.rho ),
		w.ux + signHalf * slope.ux,
		w.uy + signHalf * slope.uy,
		w.uz + signHalf * slope.uz,
		max( p.minPressurePa, w.p + signHalf * slope.p ),
	};
}

inline BlastCons blastFaceFlux1D( const device BlastCellState* state, int3 cL, int3 cR, uint32_t axis,
								  int3 step, BlastPrim wL, bool solidL, float reflL, BlastPrim wR, bool solidR,
								  float reflR, constant BlastSimParams& p ) {
	if ( solidL && solidR ) {
		return BlastCons{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	}
	if ( solidR ) {
		const BlastPrim wGhost = blastReflectPrimAxis( wL, axis, reflR );
		return blastKtRusanovFlux( wL, wGhost, axis, p.gamma, p.minDensityKgM3, p.minPressurePa );
	}
	if ( solidL ) {
		const BlastPrim wGhost = blastReflectPrimAxis( wR, axis, reflL );
		return blastKtRusanovFlux( wGhost, wR, axis, p.gamma, p.minDensityKgM3, p.minPressurePa );
	}

	bool sLL = false;
	bool sRR = false;
	float rLL = 0.0f;
	float rRR = 0.0f;
	const BlastPrim wLL = blastFetchPrimOrBoundary( state, cL - step, wL, axis, p, sLL, rLL );
	const BlastPrim wRR = blastFetchPrimOrBoundary( state, cR + step, wR, axis, p, sRR, rRR );

	const BlastPrim slopeL = blastComputeSlope( wLL, sLL, wL, wR, solidR, p );
	const BlastPrim slopeR = blastComputeSlope( wL, solidL, wR, wRR, sRR, p );

	const BlastPrim faceL = blastReconstructFace( wL, slopeL, +0.5f, p );
	const BlastPrim faceR = blastReconstructFace( wR, slopeR, -0.5f, p );
	return blastKtRusanovFlux( faceL, faceR, axis, p.gamma, p.minDensityKgM3, p.minPressurePa );
}

// ===========================================================================
// Pass 0: Reset Grid to Ambient Air & Bake Solid Obstacle Masks
// ===========================================================================
kernel void blastResetGrid( device BlastCellState* stateA [[buffer( 0 )]],
							device BlastCellState* stateB [[buffer( 1 )]],
							const device BlastObstacleGpu* obstacles [[buffer( 2 )]],
							constant BlastSimParams& p [[buffer( 3 )]],
							uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.dimX || tid.y >= p.dimY || tid.z >= p.dimZ ) {
		return;
	}
	const float3 pos =
		float3( p.originX + ( float( tid.x ) + 0.5f ) * p.dxM, p.originY + ( float( tid.y ) + 0.5f ) * p.dxM,
				p.originZ + ( float( tid.z ) + 0.5f ) * p.dxM );
	float solidMask = 0.0f;
	for ( uint32_t i = 0u; i < p.obstacleCount; ++i ) {
		const BlastObstacleGpu ob = obstacles[i];
		if ( ob.flags.x <= 0.0f ) {
			continue;
		}
		if ( blastEvalObstacleSdf( ob, pos ) <= 0.0f ) {
			solidMask = blastEncodeSolidMask( ob.flags.y );
			break;
		}
	}

	const float eAmb = p.ambientPressurePa / max( 1.0e-4f, p.gamma - 1.0f );
	BlastCellState cell;
	cell.rhoMom = float4( p.ambientDensityKgM3, 0.0f, 0.0f, 0.0f );
	cell.energyMeta = float4( eAmb, 0.0f, 0.0f, solidMask );

	const uint32_t idx = blastCellIdx( tid.x, tid.y, tid.z, p.dimX, p.dimY );
	stateA[idx] = cell;
	stateB[idx] = cell;
}

// ===========================================================================
// Pass 1: Inject Detonation / Blast Overpressure Core
// ===========================================================================
kernel void blastInjectDetonation( device BlastCellState* state [[buffer( 0 )]],
								   constant BlastSourceGpu& src [[buffer( 1 )]],
								   constant BlastSimParams& p [[buffer( 2 )]],
								   uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.dimX || tid.y >= p.dimY || tid.z >= p.dimZ || src.flags.x <= 0.0f ) {
		return;
	}
	const uint32_t idx = blastCellIdx( tid.x, tid.y, tid.z, p.dimX, p.dimY );
	BlastCellState cell = state[idx];
	if ( blastIsSolidMask( cell ) ) {
		return;
	}

	const float3 pos =
		float3( p.originX + ( float( tid.x ) + 0.5f ) * p.dxM, p.originY + ( float( tid.y ) + 0.5f ) * p.dxM,
				p.originZ + ( float( tid.z ) + 0.5f ) * p.dxM );
	const float3 delta = pos - src.posAndRadiusM.xyz;
	const float r = length( delta );
	const float rad = max( 1.0e-4f, src.posAndRadiusM.w );
	const uint32_t profile = uint32_t( src.flags.y + 0.5f );

	float w = 0.0f;
	if ( profile == BlastProfileSedovTopHat ) {
		if ( r <= rad ) {
			const float edge = clamp( ( rad - r ) / max( 0.25f * p.dxM, 1.0e-4f ), 0.0f, 1.0f );
			w = edge;
		}
	} else {
		const float u = r / rad;
		if ( u < 3.5f ) {
			w = exp( -u * u );
		}
	}
	if ( w <= 1.0e-5f ) {
		return;
	}

	BlastPrim prim = blastConsToPrim( blastLoadCons( cell ), p.gamma, p.minDensityKgM3, p.minPressurePa );
	const float addDp = max( 0.0f, src.energyAndOverpressure.x ) * w;
	const float newP = prim.p + addDp;
	const float densScale = max( 0.25f, src.energyAndOverpressure.w );
	float newRho = prim.rho * mix( 1.0f, densScale, w );
	if ( src.energyAndOverpressure.y > 0.0f ) {
		const float tTarget = p.ambientTempK + src.energyAndOverpressure.y * w;
		const float rhoHot = newP / max( 1.0f, p.gasConstantR * tTarget );
		newRho = max( p.minDensityKgM3, min( newRho, rhoHot ) );
	}
	if ( src.energyAndOverpressure.z != 0.0f && r > 1.0e-5f ) {
		const float3 dir = delta / r;
		const float dv = src.energyAndOverpressure.z * w;
		prim.ux += dir.x * dv;
		prim.uy += dir.y * dv;
		prim.uz += dir.z * dv;
	}
	prim.rho = max( p.minDensityKgM3, newRho );
	prim.p = max( p.minPressurePa, newP );

	const BlastCons cons = blastPrimToCons( prim, p.gamma, p.minDensityKgM3, p.minPressurePa );
	cell.rhoMom = float4( cons.rho, cons.mx, cons.my, cons.mz );
	cell.energyMeta.x = cons.E;
	cell.energyMeta.y = max( cell.energyMeta.y, max( 0.0f, prim.p - p.ambientPressurePa ) );
	state[idx] = cell;
}

// ===========================================================================
// Pass 2: 3D MUSCL / Kurganov-Tadmor SSP-RK2 Conservation Update
// ===========================================================================
kernel void blastStepMusclKt( const device BlastCellState* stateBase [[buffer( 0 )]],
							  const device BlastCellState* stateEval [[buffer( 1 )]],
							  device BlastCellState* stateOut [[buffer( 2 )]],
							  constant BlastSimParams& p [[buffer( 3 )]],
							  uint3 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.dimX || tid.y >= p.dimY || tid.z >= p.dimZ ) {
		return;
	}
	const uint32_t idx = blastCellIdx( tid.x, tid.y, tid.z, p.dimX, p.dimY );
	const BlastCellState evalCell = stateEval[idx];
	const BlastCellState baseCell = stateBase[idx];
	if ( blastIsSolidMask( evalCell ) ) {
		stateOut[idx] = baseCell;
		return;
	}

	const int3 c = int3( int( tid.x ), int( tid.y ), int( tid.z ) );
	const BlastCons uEval = blastLoadCons( evalCell );
	const BlastPrim wC = blastConsToPrim( uEval, p.gamma, p.minDensityKgM3, p.minPressurePa );

	bool sXm = false, sXp = false, sYm = false, sYp = false, sZm = false, sZp = false;
	float rXm = 0.0f, rXp = 0.0f, rYm = 0.0f, rYp = 0.0f, rZm = 0.0f, rZp = 0.0f;
	const BlastPrim wXm = blastFetchPrimOrBoundary( stateEval, c + int3( -1, 0, 0 ), wC, 0u, p, sXm, rXm );
	const BlastPrim wXp = blastFetchPrimOrBoundary( stateEval, c + int3( +1, 0, 0 ), wC, 0u, p, sXp, rXp );
	const BlastPrim wYm = blastFetchPrimOrBoundary( stateEval, c + int3( 0, -1, 0 ), wC, 1u, p, sYm, rYm );
	const BlastPrim wYp = blastFetchPrimOrBoundary( stateEval, c + int3( 0, +1, 0 ), wC, 1u, p, sYp, rYp );
	const BlastPrim wZm = blastFetchPrimOrBoundary( stateEval, c + int3( 0, 0, -1 ), wC, 2u, p, sZm, rZm );
	const BlastPrim wZp = blastFetchPrimOrBoundary( stateEval, c + int3( 0, 0, +1 ), wC, 2u, p, sZp, rZp );

	const BlastCons fxP = blastFaceFlux1D( stateEval, c, c + int3( 1, 0, 0 ), 0u, int3( 1, 0, 0 ), wC, false,
										   0.0f, wXp, sXp, rXp, p );
	const BlastCons fxM = blastFaceFlux1D( stateEval, c + int3( -1, 0, 0 ), c, 0u, int3( 1, 0, 0 ), wXm, sXm,
										   rXm, wC, false, 0.0f, p );
	const BlastCons fyP = blastFaceFlux1D( stateEval, c, c + int3( 0, 1, 0 ), 1u, int3( 0, 1, 0 ), wC, false,
										   0.0f, wYp, sYp, rYp, p );
	const BlastCons fyM = blastFaceFlux1D( stateEval, c + int3( 0, -1, 0 ), c, 1u, int3( 0, 1, 0 ), wYm, sYm,
										   rYm, wC, false, 0.0f, p );
	const BlastCons fzP = blastFaceFlux1D( stateEval, c, c + int3( 0, 0, 1 ), 2u, int3( 0, 0, 1 ), wC, false,
										   0.0f, wZp, sZp, rZp, p );
	const BlastCons fzM = blastFaceFlux1D( stateEval, c + int3( 0, 0, -1 ), c, 2u, int3( 0, 0, 1 ), wZm, sZm,
										   rZm, wC, false, 0.0f, p );

	const float dtOverDx = p.dtS * p.invDxM;
	BlastCons uStep;
	uStep.rho =
		uEval.rho - dtOverDx * ( ( fxP.rho - fxM.rho ) + ( fyP.rho - fyM.rho ) + ( fzP.rho - fzM.rho ) );
	uStep.mx = uEval.mx - dtOverDx * ( ( fxP.mx - fxM.mx ) + ( fyP.mx - fyM.mx ) + ( fzP.mx - fzM.mx ) );
	uStep.my = uEval.my - dtOverDx * ( ( fxP.my - fxM.my ) + ( fyP.my - fyM.my ) + ( fzP.my - fzM.my ) );
	uStep.mz = uEval.mz - dtOverDx * ( ( fxP.mz - fxM.mz ) + ( fyP.mz - fyM.mz ) + ( fzP.mz - fzM.mz ) );
	uStep.E = uEval.E - dtOverDx * ( ( fxP.E - fxM.E ) + ( fyP.E - fyM.E ) + ( fzP.E - fzM.E ) );

	BlastCons uNext = uStep;
	if ( p.rkStage > 0u ) {
		const BlastCons u0 = blastLoadCons( baseCell );
		uNext.rho = 0.5f * ( u0.rho + uStep.rho );
		uNext.mx = 0.5f * ( u0.mx + uStep.mx );
		uNext.my = 0.5f * ( u0.my + uStep.my );
		uNext.mz = 0.5f * ( u0.mz + uStep.mz );
		uNext.E = 0.5f * ( u0.E + uStep.E );
	}

	// Enforce thermodynamic positivity + optional physical acoustic attenuation.
	BlastPrim wNext = blastConsToPrim( uNext, p.gamma, p.minDensityKgM3, p.minPressurePa );
	if ( p.rkStage > 0u && p.acousticDampingPerS > 0.0f ) {
		const float damp = exp( -p.acousticDampingPerS * p.dtS );
		wNext.ux *= damp;
		wNext.uy *= damp;
		wNext.uz *= damp;
		wNext.p = p.ambientPressurePa + ( wNext.p - p.ambientPressurePa ) * damp;
		wNext.rho = max( p.minDensityKgM3, p.ambientDensityKgM3 + ( wNext.rho - p.ambientDensityKgM3 ) * damp );
	}
	uNext = blastPrimToCons( wNext, p.gamma, p.minDensityKgM3, p.minPressurePa );

	float peakDp = baseCell.energyMeta.y;
	float posImp = baseCell.energyMeta.z;
	if ( p.rkStage > 0u ) {
		const float dp = wNext.p - p.ambientPressurePa;
		peakDp = max( peakDp, dp );
		if ( dp > 0.0f ) {
			posImp += dp * p.dtS;
		}
	}

	BlastCellState out;
	out.rhoMom = float4( uNext.rho, uNext.mx, uNext.my, uNext.mz );
	out.energyMeta = float4( uNext.E, peakDp, posImp, 0.0f );
	stateOut[idx] = out;
}

// ===========================================================================
// Pass 3: Sample World-Space Probes (Overpressure, Peak, Impulse, SPL dB)
// ===========================================================================
kernel void blastSampleProbes( const device BlastCellState* state [[buffer( 0 )]],
							   const device BlastProbeGpu* probes [[buffer( 1 )]],
							   device BlastProbeSample* outSamples [[buffer( 2 )]],
							   constant BlastSimParams& p [[buffer( 3 )]],
							   uint pid [[thread_position_in_grid]] ) {
	if ( pid >= p.probeCount ) {
		return;
	}
	const BlastProbeGpu pr = probes[pid];
	BlastProbeSample res;
	res.overpressurePa = 0.0f;
	res.peakOverpressurePa = 0.0f;
	res.positiveImpulsePaS = 0.0f;
	res.acousticSplDb = 0.0f;
	res.velX = 0.0f;
	res.velY = 0.0f;
	res.velZ = 0.0f;
	res.temperatureK = p.ambientTempK;

	if ( pr.normalAndActive.w <= 0.0f ) {
		outSamples[pid] = res;
		return;
	}

	const float3 fCoord =
		( pr.posAndThresholdPa.xyz - float3( p.originX, p.originY, p.originZ ) ) * p.invDxM - 0.5f;
	const float3 maxC = float3( float( p.dimX - 1u ), float( p.dimY - 1u ), float( p.dimZ - 1u ) );
	if ( fCoord.x < -0.5f || fCoord.y < -0.5f || fCoord.z < -0.5f || fCoord.x > maxC.x + 0.5f ||
		 fCoord.y > maxC.y + 0.5f || fCoord.z > maxC.z + 0.5f ) {
		outSamples[pid] = res;
		return;
	}

	const float3 clamped = clamp( fCoord, float3( 0.0f ), maxC );
	const int3 b0 = int3( floor( clamped ) );
	const float3 t = clamped - float3( b0 );

	float wSum = 0.0f;
	float dpAcc = 0.0f;
	float peakAcc = 0.0f;
	float impAcc = 0.0f;
	float3 velAcc = float3( 0.0f );
	float tempAcc = 0.0f;

	for ( int dz = 0; dz <= 1; ++dz ) {
		const int cz = clamp( b0.z + dz, 0, int( p.dimZ ) - 1 );
		const float wz = ( dz == 0 ) ? ( 1.0f - t.z ) : t.z;
		for ( int dy = 0; dy <= 1; ++dy ) {
			const int cy = clamp( b0.y + dy, 0, int( p.dimY ) - 1 );
			const float wyz = wz * ( ( dy == 0 ) ? ( 1.0f - t.y ) : t.y );
			for ( int dx = 0; dx <= 1; ++dx ) {
				const int cx = clamp( b0.x + dx, 0, int( p.dimX ) - 1 );
				const float w = wyz * ( ( dx == 0 ) ? ( 1.0f - t.x ) : t.x );
				if ( w <= 1.0e-6f ) {
					continue;
				}
				const BlastCellState cell =
					state[blastCellIdx( uint32_t( cx ), uint32_t( cy ), uint32_t( cz ), p.dimX, p.dimY )];
				if ( blastIsSolidMask( cell ) ) {
					continue;
				}
				const BlastPrim prim =
					blastConsToPrim( blastLoadCons( cell ), p.gamma, p.minDensityKgM3, p.minPressurePa );
				wSum += w;
				dpAcc += w * ( prim.p - p.ambientPressurePa );
				peakAcc += w * cell.energyMeta.y;
				impAcc += w * cell.energyMeta.z;
				velAcc += w * float3( prim.ux, prim.uy, prim.uz );
				tempAcc += w * ( prim.p / max( 1.0f, prim.rho * p.gasConstantR ) );
			}
		}
	}

	if ( wSum > 1.0e-6f ) {
		const float invW = 1.0f / wSum;
		res.overpressurePa = dpAcc * invW;
		res.peakOverpressurePa = peakAcc * invW;
		res.positiveImpulsePaS = impAcc * invW;
		res.acousticSplDb =
			blastOverpressureToSplDb( max( fabs( res.overpressurePa ), res.peakOverpressurePa ) );
		res.velX = velAcc.x * invW;
		res.velY = velAcc.y * invW;
		res.velZ = velAcc.z * invW;
		res.temperatureK = tempAcc * invW;
	}
	outSamples[pid] = res;
}
