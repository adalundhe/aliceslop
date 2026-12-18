#include <metal_stdlib>
#include "Engine/Combat/Ballistics/BallisticsAndFirearms.h"

using namespace metal;
using namespace engine::combat::ballistics;

// Batched 6-DOF RK2 external ballistics + continuous swept-segment CCD kernel.
// Zero tunneling at arbitrary Mach speeds; bit-consistent math with C++20 host.
kernel void stepBallisticsBatchGpu( device ProjectileStateGpu* projectiles [[buffer( 0 )]],
									const device BallisticColliderGpu* colliders [[buffer( 1 )]],
									device ProjectileHitGpu* hits [[buffer( 2 )]],
									constant BallisticStepParamsGpu& params [[buffer( 3 )]],
									const device ProjectileRocketBurnGpu* rocketBurns [[buffer( 4 )]],
									uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.projectileCount ) {
		return;
	}

	ProjectileStateGpu p = projectiles[gid];
	ProjectileHitGpu hitOut;
	hitOut.hitPosX = 0.0f;
	hitOut.hitPosY = 0.0f;
	hitOut.hitPosZ = 0.0f;
	hitOut.hitFractionT = 2.0f;
	hitOut.hitNormalX = 0.0f;
	hitOut.hitNormalY = 0.0f;
	hitOut.hitNormalZ = 1.0f;
	hitOut.impactSpeedMps = 0.0f;
	hitOut.obliquityRad = 0.0f;
	hitOut.colliderId = 0u;
	hitOut.materialKind = kMatAir;
	hitOut.hitFlag = 0u;

	const uint32_t flags = unpackProjFlags( p.packedMeta );
	if ( ( flags & kProjFlagActive ) == 0u ) {
		hits[gid] = hitOut;
		return;
	}

	const BallisticStepParamsGpu localParams = params;
	float prevX = p.posX;
	float prevY = p.posY;
	float prevZ = p.posZ;
	const float prevVx = p.velX;
	const float prevVy = p.velY;
	const float prevVz = p.velZ;
	const ProjectileRocketBurnGpu burn = rocketBurns[gid];
	const float thrustAccel = advanceRocketBurnState( p, localParams, burn );
	stepProjectileRk2( p, localParams, thrustAccel, prevX, prevY, prevZ );

	if ( ( localParams.stepFlags & kStepFlagEnableSweptCcd ) != 0u && localParams.colliderCount > 0u ) {
		float bestT = 2.0f;
		float bestNx = 0.0f;
		float bestNy = 0.0f;
		float bestNz = 1.0f;
		uint32_t bestColId = 0u;
		uint32_t bestMat = kMatAir;

		for ( uint32_t ci = 0u; ci < localParams.colliderCount; ++ci ) {
			const BallisticColliderGpu col = colliders[ci];
			float tHit = 2.0f;
			float nx = 0.0f;
			float ny = 0.0f;
			float nz = 1.0f;
			if ( intersectSweptSegmentCollider( prevX, prevY, prevZ, p.posX, p.posY, p.posZ, col, tHit, nx, ny,
												nz ) ) {
				if ( tHit < bestT ) {
					bestT = tHit;
					bestNx = nx;
					bestNy = ny;
					bestNz = nz;
					bestColId = col.colliderId;
					bestMat = col.materialKind;
				}
			}
		}

		if ( bestT <= 1.0f ) {
			const float segX = p.posX - prevX;
			const float segY = p.posY - prevY;
			const float segZ = p.posZ - prevZ;
			hitOut.hitPosX = prevX + segX * bestT;
			hitOut.hitPosY = prevY + segY * bestT;
			hitOut.hitPosZ = prevZ + segZ * bestT;
			hitOut.hitFractionT = bestT;
			hitOut.hitNormalX = bestNx;
			hitOut.hitNormalY = bestNy;
			hitOut.hitNormalZ = bestNz;

			const float impVx = prevVx + ( p.velX - prevVx ) * bestT;
			const float impVy = prevVy + ( p.velY - prevVy ) * bestT;
			const float impVz = prevVz + ( p.velZ - prevVz ) * bestT;
			const float speed = bal_detail::bSqrt( impVx * impVx + impVy * impVy + impVz * impVz );
			hitOut.impactSpeedMps = speed;
			if ( speed > 1.0e-4f ) {
				const float cosObl = bal_detail::bClamp(
					-( impVx * bestNx + impVy * bestNy + impVz * bestNz ) / speed, 0.0f, 1.0f );
				hitOut.obliquityRad = bal_detail::bAcos( cosObl );
			}
			hitOut.colliderId = bestColId;
			hitOut.materialKind = bestMat;
			hitOut.hitFlag = 1u;

			// Snap projectile to exact swept contact point & impact-time velocity for host terminal resolution.
			p.posX = hitOut.hitPosX;
			p.posY = hitOut.hitPosY;
			p.posZ = hitOut.hitPosZ;
			p.velX = impVx;
			p.velY = impVy;
			p.velZ = impVz;
			p.packedMeta = setProjFlags( p.packedMeta, unpackProjFlags( p.packedMeta ) & ~kProjFlagActive );
		}
	}

	projectiles[gid] = p;
	hits[gid] = hitOut;
}

// Batched supersonic Mach-cone N-wave crack vs muzzle-blast arrival evaluation kernel.
kernel void evaluateAcousticMachConeBatchGpu( const device ProjectileStateGpu* projectiles [[buffer( 0 )]],
											  const device AcousticListenerQueryGpu* queries [[buffer( 1 )]],
											  device AcousticArrivalResultGpu* results [[buffer( 2 )]],
											  constant uint32_t& count [[buffer( 3 )]],
											  uint gid [[thread_position_in_grid]] ) {
	if ( gid >= count ) {
		return;
	}
	const ProjectileStateGpu p = projectiles[gid];
	const AcousticListenerQueryGpu q = queries[gid];
	results[gid] = evalAcousticArrival( q, p.posX, p.posY, p.posZ, p.velX, p.velY, p.velZ, p.diameterM );
}
