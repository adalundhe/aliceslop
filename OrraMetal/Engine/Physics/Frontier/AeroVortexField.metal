#include <metal_stdlib>
#include "AeroVortexField.h"

using namespace metal;
using namespace engine::physics::frontier;
using namespace engine::physics::frontier::aero_detail;

// ===========================================================================
// Coupled Vortex-Particle Aerodynamics & Shockwave Solver (Apple M5 Max 40C GPU)
//
// Threadgroup-tiled (64 vortices/tile) Biot-Savart evaluation cuts DRAM reads
// by 64x while evaluating exact divergence-free swirl, analytic vortex stretching,
// Lamb-Oseen core expansion, Bridson curl-noise, Friedlander Mach-343 shockwaves,
// and full Drag + Lift + Magnus + Blast forces!
// ===========================================================================

constant uint32_t kAeroTileSize = 64u;

kernel void aeroEvaluateField( const device AeroVortexParticle* vortices [[buffer( 0 )]],
							   const device AeroShockwave* shockwaves [[buffer( 1 )]],
							   const device AeroQueryPoint* queries [[buffer( 2 )]],
							   device AeroSampleResult* results [[buffer( 3 )]],
							   constant AeroFieldParams& p [[buffer( 4 )]], uint gid [[thread_position_in_grid]],
							   uint lid [[thread_index_in_threadgroup]],
							   uint tpg [[threads_per_threadgroup]] ) {
	threadgroup AeroVortexParticle tile[kAeroTileSize];

	const bool valid = ( gid < p.queryCount );
	AeroQueryPoint q{};
	float3 qPos = float3( 0.f );
	if ( valid ) {
		q = queries[gid];
		qPos = q.posAndAreaM2.xyz;
	}

	// Tiled Biot-Savart accumulation in on-chip threadgroup memory (64x bandwidth amplification!).
	float3 uSwirl = float3( 0.f );
	for ( uint tileBase = 0u; tileBase < p.vortexCount; tileBase += kAeroTileSize ) {
		for ( uint idx = lid; idx < kAeroTileSize; idx += tpg ) {
			const uint vIdx = tileBase + idx;
			if ( vIdx < p.vortexCount ) {
				tile[idx] = vortices[vIdx];
			} else {
				tile[idx].velAndLifetimeS.w = 0.f;
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( valid ) {
			const uint tileCount = min( kAeroTileSize, p.vortexCount - tileBase );
			for ( uint j = 0u; j < tileCount; ++j ) {
				const AeroVortexParticle vp = tile[j];
				if ( vp.velAndLifetimeS.w <= 0.f )
					continue;
				uSwirl += biotSavartVelocity( qPos, vp.posAndCoreRadiusM.xyz, vp.strengthAndAgeS.xyz,
											  max( p.minCoreRadiusM, vp.posAndCoreRadiusM.w ) );
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !valid )
		return;

	uSwirl *= p.stylizeVortexGain;
	const float3 uCurl = bridsonCurlNoise( qPos, p.simTimeS, p.curlNoiseAmpMps * p.stylizeCurlScale,
										   p.curlNoiseFreqInvM, p.curlNoiseTimeScale );

	// Sum active compressible Friedlander radial shockwaves.
	float totalDpPa = 0.f;
	float3 uBlast = float3( 0.f );
	float3 blastForceN = float3( 0.f );
	const float area = max( 0.f, q.posAndAreaM2.w );
	for ( uint s = 0u; s < p.shockwaveCount; ++s ) {
		float3 sVel = float3( 0.f );
		float3 rDir = float3( 0.f );
		const float dp = evalFriedlanderShockwave( qPos, p.simTimeS, shockwaves[s], p.airDensityKgM3,
												   p.stylizeShockwaveExag, sVel, rDir );
		if ( dp != 0.f ) {
			totalDpPa += dp;
			uBlast += sVel;
			blastForceN += rDir * ( dp * area );
		}
	}

	const float3 totalAirVel = p.ambientWindAndPad.xyz + uSwirl + uCurl + uBlast;
	const float3 totalForce = computeAeroForces( q, totalAirVel, blastForceN, p.airDensityKgM3 );

	results[gid].airVelAndOverpressurePa = float4( totalAirVel, totalDpPa );
	results[gid].totalForceNAndSwirl = float4( totalForce, length( uSwirl ) );
}

// Advance Lagrangian vortex particles: mutual Biot-Savart advection, analytic vortex stretching
// (alpha . grad) u, Lamb-Oseen viscous core growth, and strength dissipation.
kernel void aeroStepVortices( const device AeroVortexParticle* srcVortices [[buffer( 0 )]],
							  device AeroVortexParticle* dstVortices [[buffer( 1 )]],
							  constant AeroFieldParams& p [[buffer( 2 )]], uint gid [[thread_position_in_grid]],
							  uint lid [[thread_index_in_threadgroup]],
							  uint tpg [[threads_per_threadgroup]] ) {
	threadgroup AeroVortexParticle tile[kAeroTileSize];

	const bool valid = ( gid < p.vortexCount );
	AeroVortexParticle self{};
	bool active = false;
	if ( valid ) {
		self = srcVortices[gid];
		active = ( self.velAndLifetimeS.w > 0.f );
	}

	float3 inducedVel = float3( 0.f );
	float3 stretchRate = float3( 0.f );
	const float3 selfPos = self.posAndCoreRadiusM.xyz;
	const float3 selfAlpha = self.strengthAndAgeS.xyz;

	for ( uint tileBase = 0u; tileBase < p.vortexCount; tileBase += kAeroTileSize ) {
		for ( uint idx = lid; idx < kAeroTileSize; idx += tpg ) {
			const uint vIdx = tileBase + idx;
			if ( vIdx < p.vortexCount ) {
				tile[idx] = srcVortices[vIdx];
			} else {
				tile[idx].velAndLifetimeS.w = 0.f;
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( active ) {
			const uint tileCount = min( kAeroTileSize, p.vortexCount - tileBase );
			for ( uint j = 0u; j < tileCount; ++j ) {
				const uint vIdx = tileBase + j;
				if ( vIdx == gid )
					continue;
				const AeroVortexParticle other = tile[j];
				if ( other.velAndLifetimeS.w <= 0.f )
					continue;
				const float sigma = max( p.minCoreRadiusM, other.posAndCoreRadiusM.w );
				const float3 r = selfPos - other.posAndCoreRadiusM.xyz;
				inducedVel += biotSavartVelocity( selfPos, other.posAndCoreRadiusM.xyz, other.strengthAndAgeS.xyz,
												  sigma );
				stretchRate += biotSavartStretch( r, selfAlpha, other.strengthAndAgeS.xyz, sigma );
			}
		}
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( !valid )
		return;
	if ( !active ) {
		dstVortices[gid] = self;
		return;
	}

	const float newAge = self.strengthAndAgeS.w + p.dtS;
	if ( newAge >= self.velAndLifetimeS.w ) {
		self.strengthAndAgeS = float4( 0.f, 0.f, 0.f, newAge );
		self.velAndLifetimeS = float4( 0.f, 0.f, 0.f, 0.f );
		dstVortices[gid] = self;
		return;
	}

	inducedVel *= p.stylizeVortexGain;
	stretchRate *= p.stylizeVortexGain;

	const float3 uCurl = bridsonCurlNoise( selfPos, p.simTimeS, p.curlNoiseAmpMps * p.stylizeCurlScale,
										   p.curlNoiseFreqInvM, p.curlNoiseTimeScale );
	const float3 vel = p.ambientWindAndPad.xyz + inducedVel + uCurl;

	// Lamb-Oseen viscous core spreading: sigma_new = sqrt(sigma^2 + 4 * nu_eff * dt).
	const float sigma = max( p.minCoreRadiusM, self.posAndCoreRadiusM.w );
	const float newSigma = min( p.maxCoreRadiusM, sqrt( sigma * sigma + 4.f * p.effectiveViscosityM2S * p.dtS ) );

	// Analytic vortex stretching + exponential viscous circulation decay (bounded to prevent blowup).
	const float decay = exp( -p.vortexDecayRatePerS * p.dtS );
	float3 newAlpha = ( selfAlpha + stretchRate * ( p.vortexStretchingScale * p.dtS ) ) * decay;
	const float oldMag = max( 1.e-5f, length( selfAlpha ) );
	const float newMag = length( newAlpha );
	if ( newMag > oldMag * 1.5f )
		newAlpha *= ( oldMag * 1.5f / newMag );

	self.posAndCoreRadiusM = float4( selfPos + vel * p.dtS, newSigma );
	self.strengthAndAgeS = float4( newAlpha, newAge );
	self.velAndLifetimeS = float4( vel, self.velAndLifetimeS.w );
	dstVortices[gid] = self;
}
