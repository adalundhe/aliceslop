#include <metal_stdlib>
#include "Engine/Combat/Ballistics/ExplosionsAndFragmentation.h"

using namespace metal;
using namespace engine::combat::ballistics;

// GPU Mott (1947) shrapnel dispersion kernel spawning physical irregular-drag fragments.
kernel void generateMottShrapnelGpu( device ProjectileStateGpu* outFragments [[buffer( 0 )]],
									 constant ShrapnelSpawnParamsGpu& params [[buffer( 1 )]],
									 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= params.fragmentCount ) {
		return;
	}
	const ShrapnelSpawnParamsGpu localParams = params;
	outFragments[gid] = buildMottShrapnelFragment( localParams, gid );
}

struct BlastBatchHeaderGpu {
	uint32_t queryCount;
	uint32_t explosionCount;
	float airSpeedOfSoundMps;
	uint32_t pad0;
};

// GPU multi-explosion Hopkinson-Cranz / Kingery-Bulmash / Friedlander + Cole underwater blast kernel.
kernel void evaluateBlastFieldBatchGpu( const device ExplosionEventGpu* explosions [[buffer( 0 )]],
										const device BlastQueryPointGpu* queries [[buffer( 1 )]],
										device BlastSampleGpu* outSamples [[buffer( 2 )]],
										constant BlastBatchHeaderGpu& header [[buffer( 3 )]],
										uint gid [[thread_position_in_grid]] ) {
	if ( gid >= header.queryCount ) {
		return;
	}

	const BlastQueryPointGpu q = queries[gid];
	BlastSampleGpu accum;
	accum.incidentOverpressurePa = 0.0f;
	accum.reflectedOverpressurePa = 0.0f;
	accum.dynamicPressurePa = 0.0f;
	accum.positivePhaseDurationSec = 0.0f;
	accum.arrivalTimeSec = 1.0e9f;
	accum.specificImpulsePaS = 0.0f;
	accum.instantaneousOverpressurePa = 0.0f;
	accum.thermalFluxWm2 = 0.0f;
	accum.soundSplDb = 0.0f;
	accum.vacuumSuctionPa = 0.0f;
	accum.bubblePeriodSec = 0.0f;
	accum.sampleFlags = 0u;

	for ( uint32_t ei = 0u; ei < header.explosionCount; ++ei ) {
		const ExplosionEventGpu ev = explosions[ei];
		const BlastSampleGpu s = evalExplosionBlastAtPoint( ev, q, header.airSpeedOfSoundMps );
		accum.incidentOverpressurePa += s.incidentOverpressurePa;
		accum.reflectedOverpressurePa += s.reflectedOverpressurePa;
		accum.dynamicPressurePa += s.dynamicPressurePa;
		accum.positivePhaseDurationSec =
			metal::precise::max( accum.positivePhaseDurationSec, s.positivePhaseDurationSec );
		accum.arrivalTimeSec = metal::precise::min( accum.arrivalTimeSec, s.arrivalTimeSec );
		accum.specificImpulsePaS += s.specificImpulsePaS;
		accum.instantaneousOverpressurePa += s.instantaneousOverpressurePa;
		accum.thermalFluxWm2 += s.thermalFluxWm2;
		accum.soundSplDb = metal::precise::max( accum.soundSplDb, s.soundSplDb );
		accum.vacuumSuctionPa = metal::precise::max( accum.vacuumSuctionPa, s.vacuumSuctionPa );
		accum.bubblePeriodSec = metal::precise::max( accum.bubblePeriodSec, s.bubblePeriodSec );
		accum.sampleFlags |= s.sampleFlags;
	}

	if ( header.explosionCount == 0u ) {
		accum.arrivalTimeSec = 0.0f;
	}
	outSamples[gid] = accum;
}
