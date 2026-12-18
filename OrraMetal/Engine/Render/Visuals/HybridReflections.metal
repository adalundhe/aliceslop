#ifndef ORRA_RENDER_MICROFACET_H_INCLUDED
#include "Engine/Render/PBR/Microfacet.h"
#endif
#ifndef ORRA_ENGINE_RENDER_SCENE_RAY_INCLUDED
#include "Engine/Render/Rays/SceneRay.metal"
#endif
#ifndef ORRA_ENGINE_RENDER_HIZ_GRID_H
#include "Engine/Render/Reflections/HiZGrid.h"
#endif
using engine::render::reflections::HiZGrid;
using engine::render::reflections::hizGrid;
using engine::render::reflections::hizCell;
using engine::render::reflections::hizBoundary;

// ============================================================================
// Default Hybrid Hi-Z SSR + Apple M5 Max Hardware Ray-Traced Reflections
// + Energy-Conserving Two-Layer Water-Film Optics + Virtual-Hit Parallax SVGF
//
// Compiles cleanly under -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror
// ============================================================================

#ifndef ORRA_RENDER_VISUALS_HYBRID_REFLECTIONS_H
#include "Engine/Render/Visuals/HybridReflections.h"
#endif

#if __METAL_VERSION__ >= 230
#include <metal_raytracing>
#endif

using namespace metal;
using namespace engine::render::visuals;

namespace hybrid_refl_detail {

// Store ordinary distances in centimetres without changing their precision.
// Beyond the finite half range, use the same scale in every consumer.
inline float distanceUnit(constant HybridReflectionsUniforms& u) {
    return max(1.f,u.maxRayDistCm / 65504.f);
}
inline half packDistance(float cm, constant HybridReflectionsUniforms& u) {
    return half(min(65504.f,max(0.f,cm)/distanceUnit(u)));
}
inline float distanceCm(half encoded, constant HybridReflectionsUniforms& u) {
    return float(encoded)*distanceUnit(u);
}

struct HybridReflectionStatsAtomic {
	atomic_uint missedRayCount;
	atomic_uint ssrHitCount;
	atomic_uint rtHitCount;
	atomic_uint rtMissSkyCount;
	atomic_uint worklistOverflowCount;
	atomic_uint activeReflectivePixels;
	atomic_uint movingHitCount;
	atomic_uint paneHitCount;
};
static_assert( sizeof( HybridReflectionStatsAtomic ) == sizeof( HybridReflectionStats ),
			   "Atomic reflection stats size mismatch" );

struct HybridStripeCursorAtomic {
	atomic_uint stripeMissedCount;
	uint32_t pad0;
	uint32_t pad1;
	uint32_t pad2;
};
static_assert( sizeof( HybridStripeCursorAtomic ) == sizeof( HybridStripeCursor ),
			   "Atomic stripe cursor size mismatch" );

// Interleaves the low 4 bits of x into even bit positions (0, 2, 4, 6) for 16x16 2D Morton Z-order.
inline uint morton4( uint x ) {
	x &= 0xFu;
	x = ( x | ( x << 2u ) ) & 0x33u;
	x = ( x | ( x << 1u ) ) & 0x55u;
	return x;
}

inline float3 safeNormalize( float3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-12f ) );
}

inline half3 safeNormalizeHalf( half3 v ) {
	return v * rsqrt( max( dot( v, v ), 1e-4h ) );
}

inline float lumaFloat( float3 rgb ) {
	return dot( rgb, float3( 0.2126f, 0.7152f, 0.0722f ) );
}

inline float3 sanitizeHdr( float3 rgb ) {
	return all( isfinite( rgb ) ) ? clamp( rgb, float3( 0.0f ), float3( 65000.0f ) ) : float3( 0.0f );
}

inline float3 rgbToYCoCg( float3 rgb ) {
	const float co = rgb.r - rgb.b;
	const float tmp = rgb.b + 0.5f * co;
	const float cg = rgb.g - tmp;
	const float y = tmp + 0.5f * cg;
	return float3( y, co, cg );
}

inline float3 yCoCgToRgb( float3 ycocg ) {
	const float tmp = ycocg.x - 0.5f * ycocg.z;
	const float g = ycocg.z + tmp;
	const float b = tmp - 0.5f * ycocg.y;
	const float r = b + ycocg.y;
	return max( float3( 0.0f ), float3( r, g, b ) );
}

inline float3 karisCompress( float3 rgb ) {
	const float3 safeRgb = max( rgb, float3( 0.0f ) );
	return safeRgb / ( 1.0f + lumaFloat( safeRgb ) );
}

inline float3 karisDecompress( float3 c ) {
	float3 safeC = max( c, float3( 0.0f ) );
	const float l = lumaFloat( safeC );
	if ( l > 0.9995f ) {
		safeC *= ( 0.9995f / l );
	}
	const float3 outRgb = safeC / max( 1.0f - lumaFloat( safeC ), 1e-4f );
	return sanitizeHdr( outRgb );
}

inline float reversedZToLinearCm( float z, float nearCm, float farCm ) {
	const float denom = max( z * ( farCm - nearCm ) + nearCm, 1e-5f );
	return ( nearCm * farCm ) / denom;
}

// High-precision snorm16x2 octahedral unit-vector packing (~1e-5 rad accuracy in 4 bytes).
inline uint32_t packOct32( float3 n ) {
	const float l1 = abs( n.x ) + abs( n.y ) + abs( n.z );
	float2 p = n.xy / max( l1, 1e-7f );
	if ( n.z < 0.0f ) {
		const float2 signNotZero = select( float2( -1.0f ), float2( 1.0f ), p >= float2( 0.0f ) );
		p = ( 1.0f - abs( p.yx ) ) * signNotZero;
	}
	const float2 clamped = clamp( p, float2( -1.0f ), float2( 1.0f ) );
	const int2 q = int2( round( clamped * 32767.0f ) );
	return ( uint32_t( uint16_t( int16_t( q.y ) ) ) << 16u ) | uint32_t( uint16_t( int16_t( q.x ) ) );
}

inline float3 unpackOct32( uint32_t packed ) {
	const int16_t qx = int16_t( packed & 0xFFFFu );
	const int16_t qy = int16_t( ( packed >> 16u ) & 0xFFFFu );
	const float2 p = float2( float( qx ), float( qy ) ) * ( 1.0f / 32767.0f );
	float3 n = float3( p.x, p.y, 1.0f - abs( p.x ) - abs( p.y ) );
	if ( n.z < 0.0f ) {
		const float2 signNotZero = select( float2( -1.0f ), float2( 1.0f ), n.xy >= float2( 0.0f ) );
		n.xy = ( 1.0f - abs( n.yx ) ) * signNotZero;
	}
	return safeNormalize( n );
}

// Spatio-temporal R2 + IGN blue-noise pair in (0, 1)^2.
inline float2 blueNoise2( uint2 px, uint frameIndex ) {
	const float2 fpx = float2( px );
	const float t = float( frameIndex & 63u );
	const float n0 = fract( 52.9829189f * fract( dot( fpx + float2( t * 5.588238f, t * 3.171573f ),
													  float2( 0.06711056f, 0.00583715f ) ) ) );
	const float n1 =
		fract( n0 * 0.75487766f +
			   float( ( px.x * 1973u + px.y * 9277u + frameIndex * 26699u ) & 1023u ) * ( 1.0f / 1024.0f ) );
	return float2( n0, n1 );
}

// ============================================================================
// Stage 3: Physical Two-Layer Dielectric Water-Film Optics & Analytic Rain Ripples
//   - Exact unpolarized dielectric Fresnel (IOR = 1.333, F0 = 0.02037)
//   - Zero non-physical wetBoost; strict R + T_beer <= 1.0 for all angles [0..90 deg]
//   - Analytic multi-octave expanding concentric raindrop ripples perturbing N
// ============================================================================
inline float3 hashCell3( float2 cell ) {
	float3 p3 = fract( float3( cell.x, cell.y, cell.x ) * float3( 0.1031f, 0.1030f, 0.0973f ) );
	p3 += dot( p3, p3.yzx + 33.33f );
	return fract( ( p3.xxy + p3.yzz ) * p3.zyx );
}

inline float2 evalRainRippleLayerGradient( float2 worldXYCm, float timeSec, float cellSizeCm,
										   float waveSpeedCmS, float waveK, float amplitude ) {
	const float safeCell = max( cellSizeCm, 1e-4f );
	const float2 scaled = worldXYCm / safeCell;
	const float2 baseCell = floor( scaled );
	float2 gradSum = float2( 0.0f );

	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			const float2 cell = baseCell + float2( float( dx ), float( dy ) );
			const float3 rnd = hashCell3( cell );
			const float period = 1.1f + 0.7f * rnd.z;
			const float age = fract( ( timeSec / period ) + rnd.z ) * period;
			const float2 dropCenter = ( cell + float2( 0.2f ) + rnd.xy * 0.6f ) * safeCell;
			const float2 delta = worldXYCm - dropCenter;
			const float rSq = dot( delta, delta );
			const float r = sqrt( max( rSq, 1e-4f ) );

			const float frontR = waveSpeedCmS * age;
			const float distToFront = r - frontR;
			const float bandWidth = 2.8f + 1.4f * age;
			const float env = exp( -1.85f * age ) * exp( -( distToFront * distToFront ) / ( bandWidth * bandWidth ) );
			if ( env > 1e-4f ) {
				const float phase = waveK * distToFront;
				// Analytic radial slope d/dr [env * sin(phase)] dominated by carrier wave + Gaussian envelope.
				const float dHdr =
					amplitude * env *
					( waveK * cos( phase ) - ( 2.0f * distToFront / ( bandWidth * bandWidth ) ) * sin( phase ) );
				const float2 radialDir = delta / r;
				gradSum += radialDir * dHdr;
			}
		}
	}
	return gradSum;
}

inline float3 perturbLiquidRippleAndMeniscusNormal( float3 baseN, float3 worldPosCm, float wetness,
													float rainIntensity, float timeSec, float capillaryDamping,
													float2 meniscusGradXY, float meniscusTiltGain ) {
	const float puddleMask = saturate( ( wetness - 0.15f ) / 0.85f );
	// Standing liquid flattens toward world +Z normal proportional to puddle depth/coverage.
	const float upAlign = saturate( baseN.z );
	float3 nLiquid = safeNormalize( mix( baseN, float3( 0.0f, 0.0f, 1.0f ), puddleMask * upAlign * 0.85f ) );
	float2 totalGrad = float2( 0.0f );

	const float damp = clamp( capillaryDamping, 0.01f, 1.0f );
	if ( rainIntensity > 1e-4f && puddleMask > 1e-4f && upAlign > 0.25f ) {
		const float2 g0 = evalRainRippleLayerGradient( worldPosCm.xy, timeSec, 22.0f, 18.0f, 1.35f, 0.055f );
		const float2 g1 = evalRainRippleLayerGradient( worldPosCm.xy + float2( 7.3f, 11.9f ),
													   timeSec * 1.23f + 0.41f, 14.0f, 14.5f, 1.85f, 0.035f );
		totalGrad += ( g0 + g1 ) * ( rainIntensity * puddleMask * upAlign * damp );
	}

	if ( dot( meniscusGradXY, meniscusGradXY ) > 1e-6f && wetness > 1e-4f ) {
		totalGrad += meniscusGradXY * ( meniscusTiltGain * saturate( wetness ) );
	}

	return safeNormalize( nLiquid - float3( totalGrad.x, totalGrad.y, 0.0f ) );
}

// One boundary for the ray, the history metadata and the final interface.
// Explicit per-pixel depth (including zero) is in mm. The optional G-buffer
// channel and the configured default for unmeasured coverage are in cm.
inline bool filmBoundary( uint2 p, half4 wm, float3 worldPos, constant HybridReflectionsUniforms& u,
                           device const engine::physics::thermo::LiquidSpeciesGpu* liquids,
                           texture2d<half, access::read> state, texture2d<half, access::read> contact,
                           thread engine::physics::thermo::LiquidSpeciesGpu& sp,
                           thread engine::physics::thermo::SpeciesAgeOptics& age,
                           thread float& depthCm, thread float3& normal, thread half4& substrate ) {
	const half4 s = state.read( state.get_width() == 1 && state.get_height() == 1 ? uint2( 0 ) : p );
	const bool measured = s.a > 0.5h;
	const bool classified = measured || ( u.flags & kHybridReflFlagSpeciesOptics ) != 0u;
	const float code = classified ? float( s.r ) : 0.f;
	if ( !( code >= 0.f && code < float( u.speciesCount ) && floor( code ) == code ) )
		return false;
	depthCm = measured ? float( s.b ) * 0.1f : ( wm.w > 0.h ? float( wm.w ) : u.waterAbsorptionDepth.w );
	if ( !( depthCm > 0.f && isfinite( depthCm ) ) )
		return false;
	sp = liquids[uint( code )];
	if ( !classified ) {
		sp.absorptionFreshRgbLoad.rgb = u.waterAbsorptionDepth.rgb;
		sp.absorptionAgedRgbIor.rgb = u.waterAbsorptionDepth.rgb;
	}
	const float wetness = saturate( float( wm.x ) );
	const float seconds = max( float( s.g ), 0.f );
	age = engine::physics::thermo::evalSpeciesAgeOptics( sp, seconds, u.temperatureC, u.relativeHumidity, wetness );
	substrate = contact.read( contact.get_width() == 1 && contact.get_height() == 1 ? uint2( 0 ) : p );
	const bool tilt = ( u.flags & kHybridReflFlagMeniscusTilt ) != 0u;
	const float2 grad = tilt ? float2( substrate.rg ) : float2( 0.f );
	const float damping = hybridReflCapillaryDamping( sp, age.gelFrac01, u.temperatureC );
	const float gain = tilt ? hybridReflMeniscusTiltGain( sp ) : 0.f;
	normal = perturbLiquidRippleAndMeniscusNormal( normal, worldPos, wetness, u.skyZenithRain.w,
												u.cameraPosTime.w, damping, grad, gain );
	return true;
}


// HDR-safe Lekner-Dorf + Twomey porous substrate darkening delegated to Engine/Color/SpectralOptics.h.
inline float3 darkenPorousSubstrate( float3 dryRadiance, float wetness, float porosity, float nLiquid,
									 float substrateSolidIor ) {
	const float3 safeRad = max( dryRadiance, float3( 0.0f ) );
	const float maxLum = max( 1.0f, max( safeRad.x, max( safeRad.y, safeRad.z ) ) );
	const float3 normAlb = safeRad / maxLum;
	const float3 wetAlb = engine::color::optics::evalLeknerDorfWetAlbedo(
		normAlb, saturate( wetness ), saturate( porosity ), max( nLiquid, 1.0f ),
		max( substrateSolidIor, 1.05f ) );
	return wetAlb * maxLum;
}

// 3D Irradiance Volume + Analytic Sky Gradient Glossy Fallback (Z-up world).
inline half3 sampleIrradianceAndSky( float3 worldPos, float3 reflDir, float effRoughness,
									 constant HybridReflectionsUniforms& u, texture3d<half> irradianceVol ) {
	constexpr sampler volSampler( filter::linear, address::clamp_to_edge );
	const float3 probePos = worldPos + reflDir * mix( 45.0f, 160.0f, saturate( effRoughness ) );
	const float3 uvw = saturate( ( probePos - u.irradianceOriginInvSpan.xyz ) * u.irradianceOriginInvSpan.w );
	const half3 voxelGi = irradianceVol.sample( volSampler, uvw ).rgb * half( u.skyHorizonExp.w );

	const half upFactor = saturate( half( reflDir.z ) * 0.5h + 0.5h );
	const half upCurve = sqrt( upFactor * sqrt( upFactor ) );
	const half3 skyGrad = mix( half3( u.skyHorizonExp.rgb ), half3( u.skyZenithRain.rgb ), upCurve );
	const half skyVis = smoothstep( -0.05h, 0.45h, half( reflDir.z ) );
	return max( half3( 0.0h ),
				mix( voxelGi, voxelGi * 0.35h + skyGrad, skyVis * ( 1.0h - 0.5h * half( effRoughness ) ) ) );
}

} // namespace hybrid_refl_detail

// ============================================================================
// Stage 0b: Reset Atomic Counters & Stripe Cursor (1 Thread, Same Encoder)
// ============================================================================
kernel void hybridReflResetStatsKernel( uint gid [[thread_position_in_grid]],
										device hybrid_refl_detail::HybridReflectionStatsAtomic* stats [[buffer( 0 )]],
										device HybridRtIndirectArgs* indirectArgs [[buffer( 1 )]],
										device hybrid_refl_detail::HybridStripeCursorAtomic* stripeCursor
										[[buffer( 2 )]] ) {
	if ( gid != 0u ) {
		return;
	}
	atomic_store_explicit( &stats->missedRayCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->ssrHitCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->rtHitCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->rtMissSkyCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->worklistOverflowCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->activeReflectivePixels, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->movingHitCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stats->paneHitCount, 0u, memory_order_relaxed );
	atomic_store_explicit( &stripeCursor->stripeMissedCount, 0u, memory_order_relaxed );
	indirectArgs->threadgroupsPerGridX = 0u;
	indirectArgs->threadgroupsPerGridY = 1u;
	indirectArgs->threadgroupsPerGridZ = 1u;
	indirectArgs->activeRayCount = 0u;
}

// ============================================================================
// Stage 0c: Reset Per-Stripe Cursor Between Stripes (Multi-Stripe Drain Only)
// ============================================================================
kernel void hybridReflResetStripeCursorKernel( uint gid [[thread_position_in_grid]],
											   device hybrid_refl_detail::HybridStripeCursorAtomic* stripeCursor
											   [[buffer( 0 )]] ) {
	if ( gid != 0u ) {
		return;
	}
	atomic_store_explicit( &stripeCursor->stripeMissedCount, 0u, memory_order_relaxed );
}

// ============================================================================
// Stage 1: Fast Screen-Space Hi-Z GGX VNDF Ray March
//          + Threadgroup 2D Morton Z-Order Missed-Ray Worklist Compaction
//          (8x fewer global atomics; spatially coherent 8x4 BVH waves!)
// ============================================================================
kernel void hybridReflSsrCompactKernel(
	uint2 localGridPos [[thread_position_in_grid]], uint2 tid [[thread_position_in_threadgroup]],
	uint simdLane [[thread_index_in_simdgroup]], uint simdGroupId [[simdgroup_index_in_threadgroup]],
	uint simdSize [[threads_per_simdgroup]], uint numSimdGroups [[simdgroups_per_threadgroup]],
	constant HybridReflectionsUniforms& u [[buffer( 0 )]], device MissedRayWorkItem* missedWorklist [[buffer( 1 )]],
	device hybrid_refl_detail::HybridReflectionStatsAtomic* stats [[buffer( 2 )]],
	texture2d<float> hiZDepth [[texture( 0 )]], texture2d<half> sceneColor [[texture( 1 )]],
	texture2d<half> gbufNormalRough [[texture( 2 )]], texture2d<half> gbufWetnessMotion [[texture( 3 )]],
	texture3d<half> irradianceVol [[texture( 4 )]], texture2d<half, access::write> outReflectRaw [[texture( 5 )]],
	texture2d<half, access::write> outReflectHitMeta [[texture( 6 )]],
	device const engine::physics::thermo::LiquidSpeciesGpu* liquidSpecies [[buffer( 3 )]],
	texture2d<half, access::read> texLiquidSpeciesState [[texture( 7 )]],
	texture2d<half, access::read> texMeniscusPorosity [[texture( 8 )]],
	constant HybridStripeWindow& stripe [[buffer( 4 )]],
	device hybrid_refl_detail::HybridStripeCursorAtomic* stripeCursor [[buffer( 5 )]] ) {
	const uint2 fullSizeU = uint2( u.viewportFullTrace.xy );
	const uint traceW = uint( u.viewportFullTrace.z );
	const uint traceH = uint( u.viewportFullTrace.w );
	const uint2 gid = uint2( stripe.originX, stripe.originY ) + localGridPos;

	threadgroup HiZGrid level[16];
	const uint linTid = tid.y * 16u + tid.x;
	if ( linTid < 16u )
		level[linTid] = hizGrid( fullSizeU, linTid );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	const bool inBounds = ( localGridPos.x < stripe.width ) && ( localGridPos.y < stripe.height ) &&
						  ( gid.x < traceW ) && ( gid.y < traceH );
	const uint traceScale = ( ( u.flags & kHybridReflFlagFullRes ) != 0u ) ? 1u : 2u;
	const uint2 fullMax = fullSizeU - 1u;
	const uint2 fullCoord = min( gid * traceScale, fullMax );

	const bool supplied=(u.flags & kHybridReflFlagSurfaceInput)!=0u;
    const bool sceneQuery=(u.flags & kHybridReflFlagSceneQuery)!=0u;
    bool activePixel = false;
	bool ssrConfidentHit = false;
	bool needsHardwareRt = false;
	bool hit = false;
	float3 worldPos = float3( 0.0f );
	float effRough = 1.0f;
	float3 rayDirR = float3( 0.0f, 0.0f, 1.0f );
	half3 reflColor = half3( 0.0h );
	half confidence = 0.0h;

	if ( inBounds ) {
		const float depth = hiZDepth.read( fullCoord, 0u ).r;
		if ( depth <= 1e-6f || (supplied && (gbufNormalRough.read(fullCoord).w<=0.h ||
                    gbufWetnessMotion.read(fullCoord).a<=0.h)) ) {
            outReflectRaw.write( half4( 0.0h ), gid );
			outReflectHitMeta.write( half4( hybrid_refl_detail::packDistance(u.maxRayDistCm,u), 1.0h, 0.0h, 0.0h ), gid );
		} else {
			const float2 fullSize = u.viewportFullTrace.xy;
			const float2 uv = ( float2( fullCoord ) + 0.5f ) / fullSize;
			const half4 nr = gbufNormalRough.read( fullCoord );
			const half4 wm = gbufWetnessMotion.read( fullCoord );
			const float3 baseN = hybrid_refl_detail::safeNormalize( float3( nr.xyz ) );
			// Resolve MSAA before decoding the associated film width.
			// The premultiplied source remains in scene units.
			const float baseRough =
				supplied ? filmWidthFromCode( float( nr.w ), float( wm.a ) ) : saturate( float( nr.w ) );
			const half3 incidentField =
				supplied ? half3( min( 65504.f, float3( wm.rgb ) / filmTransferWeight( float( wm.a ) ) ) )
						 : half3( 0.h );
			const float wetness = (supplied || !(u.flags&kHybridReflFlagWaterFilmOptics)) ? 0.f : saturate( float( wm.x ) );

			const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
			const float4 worldH = u.invViewProj * float4( ndc, depth, 1.0f );
			worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );
			const float3 V = hybrid_refl_detail::safeNormalize( u.cameraPosTime.xyz - worldPos );

			float3 N = baseN;
			effRough = baseRough;
			// The producer has already integrated pores, retained and mobile
			// water on supplied geometry. Recover its area for ray admission
			// without applying species optics to the same layer a second time.
			float cover = supplied ? filmAreaFromDirection( length( float3( nr.xyz ) ) ) : 0.f;
			if ( wetness > 0.f && ( u.flags & kHybridReflFlagWaterFilmOptics ) != 0u ) {
				engine::physics::thermo::LiquidSpeciesGpu sp;
				engine::physics::thermo::SpeciesAgeOptics age;
				float depthCm;
				half4 contact;
				if ( hybrid_refl_detail::filmBoundary( fullCoord, wm, worldPos, u, liquidSpecies, texLiquidSpeciesState,
													 texMeniscusPorosity, sp, age, depthCm, N, contact ) ) {
					effRough = hybridFilmRoughness( baseRough, wetness, depthCm, sp, age, u.liquidFilmRoughness );
					cover = wetness;
				}
			}
			if ( !traceFilmReturn( effRough, cover, u.roughnessCutoff, u.wetnessFloor ) ) {
				const float3 mirrorR = reflect( -V, N );
				const half3 fallback = supplied ? incidentField :
					hybrid_refl_detail::sampleIrradianceAndSky( worldPos, mirrorR, effRough, u, irradianceVol );
				outReflectRaw.write( half4( fallback, 0.0h ), gid );
				outReflectHitMeta.write( half4( hybrid_refl_detail::packDistance(u.maxRayDistCm,u), half( effRough ), 0.0h, 0.0h ), gid );
			} else {
				activePixel = true;
				const float2 xi = hybrid_refl_detail::blueNoise2( gid, u.frameIndex );
				// The producer integrates the water boundary and sky fallback only.
				// Hi-Z, geometry and moving silhouettes still sample one scene direction.
				float3 R = ::engine::render::microfacet::reflectionDirection( V, N, effRough, xi );
				if ( dot( R, N ) <= 0.f ) {
					R = reflect( -V, N );
				}
				rayDirR = hybrid_refl_detail::safeNormalize( R );

				// Project ray start and clip-plane-safe end into screen-space UVZ.
				// Measure both endpoints from the submitted interface, exactly as
                // the offscreen query does. The first cell also skips the origin.
                const float3 rayOrigin = worldPos + rayDirR * u.rtMinDistCm;
                const float3 rayEnd = worldPos + rayDirR * u.maxRayDistCm;

				const float4 clip0 = u.viewProj * float4( rayOrigin, 1.0f );
				float4 clip1 = u.viewProj * float4( rayEnd, 1.0f );
				const float minClipW = max( u.nearPlaneCm * 1.15f, 0.1f );
				bool rayLeavesBehindCamera = false;
				if ( clip1.w < minClipW && clip0.w > minClipW ) {
					const float alphaClip = saturate( ( clip0.w - minClipW ) / max( clip0.w - clip1.w, 1e-5f ) );
					clip1 = mix( clip0, clip1, alphaClip );
					rayLeavesBehindCamera = ( alphaClip < 0.99f );
				}

				const float invW0 = 1.0f / max( clip0.w, 1e-4f );
				const float invW1 = 1.0f / max( clip1.w, 1e-4f );
				const float3 ss0 =
					float3( 0.5f + 0.5f * clip0.x * invW0, 0.5f - 0.5f * clip0.y * invW0, clip0.z * invW0 );
				const float3 ss1 =
					float3( 0.5f + 0.5f * clip1.x * invW1, 0.5f - 0.5f * clip1.y * invW1, clip1.z * invW1 );
				const float3 rayDelta = ss1 - ss0;
				const float2 pixelDelta = rayDelta.xy * fullSize;
				const float rayPixelLen = max( length( pixelDelta ), 1e-4f );

				const int maxMip = min( max( int( u.hiZMipCount ) - 1, 0 ), 15 );
				const uint maxSteps = max( u.maxSsrSteps, 1u );
				const bool2 activeAxis = abs( rayDelta.xy ) > float2( 1e-7f );
				const float2 invSafeDelta =
					select( float2( 0.0f ), 1.0f / select( float2( 1.0f ), rayDelta.xy, activeAxis ), activeAxis );
				const float2 stepEdgeOffset = select( float2( 0.0f ), float2( 1.0f ), rayDelta.xy >= float2( 0.0f ) );
				const float minStepT = max( 1.0f / rayPixelLen, 1e-5f );

				float t = min( ( 1.5f + xi.x * 1.0f ) / rayPixelLen, 0.99f );
				int mip = 0;
				float2 hitUv = uv;
				float hitDistCm = u.maxRayDistCm;

				for ( uint step = 0u; step < maxSteps; ++step ) {
					if ( t >= 1.0f ) {
						break;
					}
					const float3 curr = ss0 + rayDelta * t;
					if ( any( curr.xy < float2( 0.0f ) ) || any( curr.xy > float2( 1.0f ) ) || curr.z <= 0.0f ) {
						break;
					}

					const uint m = uint( mip );
					const uint2 cellCoordU=hizCell(level[m],curr.xy);
                    const float hiZ = hiZDepth.read( cellCoordU, m ).r;

					const float2 nextBoundaryUv = hizBoundary(level[m],cellCoordU,stepEdgeOffset);
					const float2 dt =
						select( float2( 1.0f ), ( nextBoundaryUv - ss0.xy ) * invSafeDelta, activeAxis );
					const float tNext = min( 1.0f, max( min( dt.x, dt.y ) + 1e-5f, t + minStepT ) );
					const float zAtExit = ss0.z + rayDelta.z * tNext;

					if ( curr.z > hiZ && zAtExit > hiZ ) {
						t = tNext;
						mip = min( mip + 1, maxMip );
					} else if ( mip > 0 ) {
						mip -= 1;
					} else {
						if ( hiZ > 1e-6f ) {
							const float zSegMin = min( curr.z, zAtExit );
							const float zSegMax = max( curr.z, zAtExit );
							const float crossedZ = ( zSegMax >= hiZ && zSegMin <= hiZ ) ? hiZ : curr.z;
							const float rayLin =
								hybrid_refl_detail::reversedZToLinearCm( crossedZ, u.nearPlaneCm, u.farPlaneCm );
							const float surfLin =
								hybrid_refl_detail::reversedZToLinearCm( hiZ, u.nearPlaneCm, u.farPlaneCm );
							const float thickness = rayLin - surfLin;
							// Unrelated surfaces can be separated by millimetres near a wet edge.
                            const float tol = supplied ? min(u.thicknessCm,1.5f*surfLin/max(1.f,fullSize.y)) : u.thicknessCm;
                            if ( thickness >= (supplied ? -tol : -3.5f) && thickness <= tol &&
                                (!supplied || gbufNormalRough.read(cellCoordU).w<=0.h) ) {
								const float3 hitN =
									hybrid_refl_detail::safeNormalize( float3( gbufNormalRough.read( cellCoordU ).xyz ) );
								if ( dot( hitN, rayDirR ) < 0.25f ) {
									hit = true;
									hitUv = curr.xy;
									const float2 hitNdc =
										float2( curr.xy.x * 2.0f - 1.0f, 1.0f - curr.xy.y * 2.0f );
									const float4 hitWorldH = u.invViewProj * float4( hitNdc, hiZ, 1.0f );
									const float3 hitWorld = hitWorldH.xyz / max( abs( hitWorldH.w ), 1e-6f );
									hitDistCm = length( hitWorld - worldPos );
                                    if ( hitDistCm >= u.rtMinDistCm && hitDistCm <= u.maxRayDistCm ) break;
                                    hit = false;
                                    hitDistCm = u.maxRayDistCm;
								}
							}
						}
						t = tNext;
					}
				}

				constexpr sampler linearClamp( filter::linear, address::clamp_to_edge );

				if ( hit ) {
					const float2 edgeDist = min( hitUv, 1.0f - hitUv );
					const float screenFade = smoothstep( 0.0f, 0.08f, min( edgeDist.x, edgeDist.y ) );
					const float distFade = 1.0f - smoothstep( 0.80f * u.maxRayDistCm, u.maxRayDistCm, hitDistCm );
					confidence = half( saturate( screenFade * distFade ) );
					// Physical radiance directly from scene buffer (ZERO non-physical wetBoost!).
					reflColor = max( half3( 0.0h ), sceneColor.sample( linearClamp, hitUv ).rgb );
				}

				const bool rtEnabled = sceneQuery || ( ( u.flags & kHybridReflFlagHardwareRt ) != 0u );
				const bool confident = hit && ( float( confidence ) >= u.ssrConfidenceThreshold );
				ssrConfidentHit = confident;
				needsHardwareRt = rtEnabled && ( !confident || ( !hit && rayLeavesBehindCamera ) );

				if ( supplied && !confident ) {
                    // An exhausted worklist retains its incident field, never black.
                    reflColor = incidentField;
                    confidence = 0.h;
                    hitDistCm=u.maxRayDistCm;
                } else if ( !needsHardwareRt && !confident ) {
					const half3 fallback = hybrid_refl_detail::sampleIrradianceAndSky( worldPos, rayDirR, effRough, u,
																					   irradianceVol );
					reflColor = hit ? mix( fallback, reflColor, confidence ) : fallback;
				}

				outReflectRaw.write( half4( reflColor, confidence ), gid );
				outReflectHitMeta.write( half4( hybrid_refl_detail::packDistance(hitDistCm,u), half( effRough ), 0.0h, 0.0h ),
										 gid );
			}
		}
	}

	// Threadgroup 2D Morton Z-order missed-ray compaction:
	//   - 8x fewer global atomics (1 atomic/counter per 16x16 threadgroup instead of 8)
	//   - Exact 2D Morton Z-order packing (each 32-lane RT wave traces a coherent 8x4 micro-block!)
	//   - Strictly uniform control flow across all 256 threads (2 threadgroup barriers total)
	threadgroup uint tgMissFlag[256];
	threadgroup uint tgMortonRank[256];
	threadgroup uint tgGroupMissMorton[32];
	threadgroup uint tgGroupMissOrig[32];
	threadgroup uint tgGroupActive[32];
	threadgroup uint tgGroupSsrHit[32];
	threadgroup uint tgGlobalBase;

	const uint mortonIdx = hybrid_refl_detail::morton4( tid.x ) | ( hybrid_refl_detail::morton4( tid.y ) << 1u );
	const uint simdFlatIdx = simdGroupId * simdSize + simdLane;

	// Step 1: Stage per-pixel miss flag in 2D Morton Z-order and per-SIMD-group telemetry sums.
	tgMissFlag[mortonIdx] = needsHardwareRt ? 1u : 0u;
	const uint simdActive = simd_sum( activePixel ? 1u : 0u );
	const uint simdSsrHits = simd_sum( ssrConfidentHit ? 1u : 0u );
	const uint simdMissOrig = simd_sum( needsHardwareRt ? 1u : 0u );
	if ( simdLane == 0u && simdGroupId < 32u ) {
		tgGroupActive[simdGroupId] = simdActive;
		tgGroupSsrHit[simdGroupId] = simdSsrHits;
		tgGroupMissOrig[simdGroupId] = simdMissOrig;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Step 2: Parallel intra-SIMD-group prefix sum over contiguous Morton slices [g*simdSize..(g+1)*simdSize-1].
	// Simultaneously (latency-hidden), SIMD-group 0 reduces threadgroup totals and issues ONE global atomic/counter.
	const uint mortonFlag = ( simdFlatIdx < 256u ) ? tgMissFlag[simdFlatIdx] : 0u;
	const uint mortonIntraRank = simd_prefix_exclusive_sum( mortonFlag );
	const uint mortonGroupTotal = simd_sum( mortonFlag );
	if ( simdFlatIdx < 256u ) {
		tgMortonRank[simdFlatIdx] = mortonIntraRank;
	}
	if ( simdLane == 0u && simdGroupId < 32u ) {
		tgGroupMissMorton[simdGroupId] = mortonGroupTotal;
	}

	const uint grpCount = min( numSimdGroups, 32u );
	if ( simdGroupId == 0u ) {
		uint grpActive = 0u;
		uint grpSsrHit = 0u;
		uint grpMiss = 0u;
		for ( uint g = simdLane; g < grpCount; g += simdSize ) {
			grpActive += tgGroupActive[g];
			grpSsrHit += tgGroupSsrHit[g];
			grpMiss += tgGroupMissOrig[g];
		}
		const uint tgActiveTotal = simd_sum( grpActive );
		const uint tgSsrHitTotal = simd_sum( grpSsrHit );
		const uint tgMissTotal = simd_sum( grpMiss );
		if ( simdLane == 0u ) {
			if ( tgActiveTotal > 0u ) {
				atomic_fetch_add_explicit( &stats->activeReflectivePixels, tgActiveTotal, memory_order_relaxed );
			}
			if ( tgSsrHitTotal > 0u ) {
				atomic_fetch_add_explicit( &stats->ssrHitCount, tgSsrHitTotal, memory_order_relaxed );
			}
			uint base = 0u;
			if ( tgMissTotal > 0u ) {
				atomic_fetch_add_explicit( &stats->missedRayCount, tgMissTotal, memory_order_relaxed );
				base = atomic_fetch_add_explicit( &stripeCursor->stripeMissedCount, tgMissTotal,
												  memory_order_relaxed );
			}
			tgGlobalBase = base;
		}
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	// Step 3: Prefix-sum the per-Morton-group totals in registers (0 extra barriers) and scatter in Z-order.
	const uint mortonGroupIdx = min( mortonIdx / simdSize, max( grpCount, 1u ) - 1u );
	uint mortonGroupBase = 0u;
	if ( grpCount <= simdSize ) {
		const uint myGrpCount = ( simdLane < grpCount ) ? tgGroupMissMorton[simdLane] : 0u;
		const uint myGrpPrefix = simd_prefix_exclusive_sum( myGrpCount );
		mortonGroupBase = simd_shuffle( myGrpPrefix, ushort( mortonGroupIdx ) );
	} else {
		for ( uint g = 0u; g < mortonGroupIdx; ++g ) {
			mortonGroupBase += tgGroupMissMorton[g];
		}
	}
	const uint mortonRank = mortonGroupBase + tgMortonRank[mortonIdx];
	const uint globalMissBase = tgGlobalBase;

	if ( needsHardwareRt ) {
		const uint dstIdx = globalMissBase + mortonRank;
		if ( dstIdx < u.maxMissedRays ) {
			MissedRayWorkItem item;
			item.pixelCoordPacked = ( ( gid.y & 0xFFFFu ) << 16u ) | ( gid.x & 0xFFFFu );
			item.reflDirOct32 = hybrid_refl_detail::packOct32( rayDirR );
			missedWorklist[dstIdx] = item;
		} else {
			// Supplied surfaces already wrote their own incident field above.
			// Capacity pressure must not replace it with another scene's sky.
			if ( !supplied ) {
				const half3 fallback =
					hybrid_refl_detail::sampleIrradianceAndSky( worldPos, rayDirR, effRough, u, irradianceVol );
				const half3 overflowRgb = hit ? mix( fallback, reflColor, confidence ) : fallback;
				outReflectRaw.write( half4( overflowRgb, confidence ), gid );
			}
			atomic_fetch_add_explicit( &stats->worklistOverflowCount, 1u, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Stage 1.5: GPU-Driven Indirect Dispatch Preparation (Zero CPU Readback!)
// ============================================================================
kernel void hybridReflPrepIndirectKernel( uint gid [[thread_position_in_grid]],
										  constant HybridReflectionsUniforms& u [[buffer( 0 )]],
										  device const hybrid_refl_detail::HybridReflectionStatsAtomic* stats
										  [[buffer( 1 )]],
										  device HybridRtIndirectArgs* indirectArgs [[buffer( 2 )]],
										  device const hybrid_refl_detail::HybridStripeCursorAtomic* stripeCursor
										  [[buffer( 3 )]] ) {
	if ( gid != 0u ) {
		return;
	}
	(void)stats;
	const uint rawMissed = atomic_load_explicit( &stripeCursor->stripeMissedCount, memory_order_relaxed );
	const uint clamped = min( rawMissed, u.maxMissedRays );
	indirectArgs->threadgroupsPerGridX = ( clamped + 63u ) / 64u;
	indirectArgs->threadgroupsPerGridY = 1u;
	indirectArgs->threadgroupsPerGridZ = 1u;
	indirectArgs->activeRayCount = clamped;
}

// ============================================================================
// Stage 2: Apple M5 Max Hardware Ray-Traced Reflection Fallback
//   Dispatched INDIRECTLY ONLY on the compacted missed-ray worklist!
//   Traces true off-screen / behind-camera / behind-occluder reflections
//   against MTLAccelerationStructure with glossy 3D irradiance/sky sky-miss.
// ============================================================================
kernel void hybridReflHardwareRtKernel(
	uint gid [[thread_position_in_grid]], constant HybridReflectionsUniforms& u [[buffer( 0 )]],
	device const MissedRayWorkItem* missedWorklist [[buffer( 1 )]],
	device const HybridRtIndirectArgs* indirectArgs [[buffer( 2 )]],
	device const RtInstanceMaterial* rtMaterials [[buffer( 3 )]],
	device hybrid_refl_detail::HybridReflectionStatsAtomic* stats [[buffer( 4 )]],
#if __METAL_VERSION__ >= 230
	raytracing::instance_acceleration_structure rtScene [[buffer( 5 )]],
#endif
	texture2d<float> hiZDepth [[texture( 0 )]], texture2d<half> gbufNormalRough [[texture( 1 )]],
	texture3d<half> irradianceVol [[texture( 2 )]],
	texture2d<half, access::read_write> ioReflectRaw [[texture( 3 )]],
	texture2d<half, access::read_write> ioReflectHitMeta [[texture( 4 )]] ) {
	const uint activeCount = indirectArgs->activeRayCount;
	const bool validRay = ( gid < activeCount );

	bool hitTri = false;
	bool missedToSky = false;

	if ( validRay ) {
		const MissedRayWorkItem item = missedWorklist[gid];
		const uint2 traceCoord = uint2( item.pixelCoordPacked & 0xFFFFu, ( item.pixelCoordPacked >> 16u ) & 0xFFFFu );
		const float3 rayDirR = hybrid_refl_detail::unpackOct32( item.reflDirOct32 );

		const uint2 fullSizeU = uint2( u.viewportFullTrace.xy );
		const uint traceScale = ( ( u.flags & kHybridReflFlagFullRes ) != 0u ) ? 1u : 2u;
		const uint2 fullCoord = min( traceCoord * traceScale, fullSizeU - 1u );
		const float2 uv = ( float2( fullCoord ) + 0.5f ) / u.viewportFullTrace.xy;

		const float depth = hiZDepth.read( fullCoord, 0u ).r;
		const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
		const float4 worldH = u.invViewProj * float4( ndc, depth, 1.0f );
		const float3 worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );
		(void)gbufNormalRough;
        const half4 prevRaw = ioReflectRaw.read( traceCoord );
		const half4 prevMeta = ioReflectHitMeta.read( traceCoord );
		const float effRough = float( prevMeta.g );

		const float3 rayOrigin = worldPos;

		half3 rtColor = half3( 0.0h );
		float rtHitDistCm = u.maxRayDistCm;
		half rtConfidence = 0.0h;

#if __METAL_VERSION__ >= 230
		const auto res = engine::render::rays::closest( rtScene, rayOrigin, rayDirR,
													   u.rtMinDistCm, u.maxRayDistCm );
		if ( res.hit ) {
			hitTri = true;
			rtHitDistCm = res.distance;
			rtConfidence = 1.0h;

			RtInstanceMaterial mat;
			if ( u.rtMaterialCount > 0u ) {
				const uint matIdx = min( res.instance, u.rtMaterialCount - 1u );
				mat = rtMaterials[matIdx];
			} else {
				mat.albedoRoughness = float4( 0.5f, 0.5f, 0.5f, 0.5f );
				mat.emissiveMetal = float4( 0.0f, 0.0f, 0.0f, 0.0f );
				mat.normalHintFlags = float4( 0.0f, 0.0f, 0.0f, 0.0f );
				mat.reserved = float4( 0.0f );
			}
			const float3 hitNormal =
				( dot( mat.normalHintFlags.xyz, mat.normalHintFlags.xyz ) > 1e-4f )
					? hybrid_refl_detail::safeNormalize( mat.normalHintFlags.xyz )
					: -rayDirR;
			const float3 keyDir = hybrid_refl_detail::safeNormalize( u.keyLightDirIntensity.xyz );
			const float ndl = saturate( dot( hitNormal, keyDir ) );
			const float3 directDiff =
				mat.albedoRoughness.rgb * kVisualsInvPi * u.keyLightColorAmbient.rgb * ( u.keyLightDirIntensity.w * ndl );
			const float3 ambientDiff = mat.albedoRoughness.rgb * u.keyLightColorAmbient.w;
			const float3 shadedRgb = max( float3( 0.0f ), mat.emissiveMetal.rgb + directDiff + ambientDiff );
			rtColor = half3( min( shadedRgb, float3( 65000.0f ) ) );
		} else {
			missedToSky = true;
			rtColor = hybrid_refl_detail::sampleIrradianceAndSky( worldPos, rayDirR, effRough, u, irradianceVol );
		}
#else
		missedToSky = true;
		rtColor = hybrid_refl_detail::sampleIrradianceAndSky( worldPos, rayDirR, effRough, u, irradianceVol );
#endif

		// Blend seamlessly with any partial-confidence screen-edge SSR hit; pure miss takes 100% RT result.
		const half ssrConf = saturate( prevRaw.a );
		const half3 finalRgb = ( ssrConf > 0.01h ) ? mix( rtColor, prevRaw.rgb, ssrConf ) : rtColor;
		const float finalDistCm = ( ssrConf > 0.01h ) ? mix( rtHitDistCm, hybrid_refl_detail::distanceCm(prevMeta.r,u), float( ssrConf ) )
													  : rtHitDistCm;
		const half finalConf = max( ssrConf, rtConfidence );

		ioReflectRaw.write( half4( max( half3( 0.0h ), finalRgb ), finalConf ), traceCoord );
		ioReflectHitMeta.write( half4( hybrid_refl_detail::packDistance(finalDistCm,u), half( effRough ), 0.0h, 0.0h ),
								traceCoord );
	}

	const uint simdHits = simd_sum( hitTri ? 1u : 0u );
	const uint simdSky = simd_sum( missedToSky ? 1u : 0u );
	if ( simd_is_first() ) {
		if ( simdHits > 0u ) {
			atomic_fetch_add_explicit( &stats->rtHitCount, simdHits, memory_order_relaxed );
		}
		if ( simdSky > 0u ) {
			atomic_fetch_add_explicit( &stats->rtMissSkyCount, simdSky, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Stage 4a: Virtual-Hit-Point Parallax Reflection Reprojection + SVGF Moments
//   Reprojects specular history via P_virtual = P_surf + I * hitDist (the exact
//   mirror virtual image behind the reflector!) so camera translation produces
//   zero reflection swimming/ghosting, and tracks temporal variance moments!
// ============================================================================
kernel void hybridReflTemporalResolveKernel(
	uint2 gid [[thread_position_in_grid]], constant HybridReflectionsUniforms& u [[buffer( 0 )]],
	texture2d<half> reflectRaw [[texture( 0 )]], texture2d<half> reflectHitMeta [[texture( 1 )]],
	texture2d<half> prevHistory [[texture( 2 )]], texture2d<half> prevMoments [[texture( 3 )]],
	texture2d<float> hiZDepth [[texture( 4 )]], texture2d<half> gbufNormalRough [[texture( 5 )]],
	texture2d<half, access::write> outHistory [[texture( 6 )]],
	texture2d<half, access::write> outMoments [[texture( 7 )]],
	texture2d<float> prevHiZDepth [[texture( 8 )]],
	texture2d<half> prevGbufNormalRough [[texture( 9 )]] ) {
	const uint traceW = uint( u.viewportFullTrace.z );
	const uint traceH = uint( u.viewportFullTrace.w );
	if ( gid.x >= traceW || gid.y >= traceH ) {
		return;
	}

	const half4 rawSample = reflectRaw.read( gid );
	const half4 meta = reflectHitMeta.read( gid );
	const float hitDistCm = max( hybrid_refl_detail::distanceCm(meta.r,u), 0.0f );
	const float effRough = saturate( float( meta.g ) );

	const uint2 fullSizeU = uint2( u.viewportFullTrace.xy );
	const uint traceScale = ( ( u.flags & kHybridReflFlagFullRes ) != 0u ) ? 1u : 2u;
	const uint2 fullCoord = min( gid * traceScale, fullSizeU - 1u );
	const float depth = hiZDepth.read( fullCoord, 0u ).r;
	if ( depth <= 1e-6f || ((u.flags&kHybridReflFlagSurfaceInput)!=0u && gbufNormalRough.read(fullCoord).w<=0.h)) {
		outHistory.write( half4( 0.0h ), gid );
		outMoments.write( half4( 0.0h ), gid );
		return;
	}

	const float3 rawRgb = hybrid_refl_detail::sanitizeHdr( float3( rawSample.rgb ) );
	const float lumaCur = hybrid_refl_detail::lumaFloat( rawRgb );
	if ( u.historyValid == 0u || u.temporalWeight <= 1e-4f ) {
		outHistory.write( half4( half3( rawRgb ), 1.0h ), gid );
		outMoments.write( half4( half( lumaCur ), half( min( lumaCur * lumaCur, 65000.0f ) ), 0.0h, 0.0h ), gid );
		return;
	}

	// Reconstruct world surface position & exact optical virtual reflected hit point.
	const float2 uvFull = ( float2( fullCoord ) + 0.5f ) / u.viewportFullTrace.xy;
	const float2 ndc = float2( uvFull.x * 2.0f - 1.0f, 1.0f - uvFull.y * 2.0f );
	const float4 worldH = u.invViewProj * float4( ndc, depth, 1.0f );
	const float3 worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );

	// Incoming view ray I = normalize(P_surf - camPos):
	// For planar/smooth reflection of hit at P_hit = P_surf + R * hitDist, the virtual image
	// mirrored across the reflector plane lies at P_virtual = P_surf + I * hitDist!
	const float3 incidentI = hybrid_refl_detail::safeNormalize( worldPos - u.cameraPosTime.xyz );
	const float useVirtual = ( ( u.flags & kHybridReflFlagVirtualHitReproj ) != 0u ) ? 1.0f : 0.0f;
	const float parallaxWeight = useVirtual * saturate( 1.0f - effRough * 1.8f );
	const float3 reprojWorldPos = worldPos + incidentI * ( hitDistCm * parallaxWeight );

	const float4 prevClip = u.prevViewProj * float4( reprojWorldPos, 1.0f );
	float2 prevUv = float2( -1.0f );
	if ( prevClip.w > 1e-4f ) {
		const float invW = 1.0f / prevClip.w;
		prevUv = float2( 0.5f + 0.5f * prevClip.x * invW, 0.5f - 0.5f * prevClip.y * invW );
	}

	// 3x3 FP32 Karis-YCoCg neighborhood moments for firefly-free specular history clipping.
	const int2 maxTrace = int2( int( traceW ) - 1, int( traceH ) - 1 );
	float3 m1 = float3( 0.0f );
	float3 m2 = float3( 0.0f );
	float3 minY = float3( 1e30f );
	float3 maxY = float3( -1e30f );
	float maxNeighKarisLuma = 0.0f;
	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			const uint2 q = uint2( clamp( int2( gid ) + int2( dx, dy ), int2( 0 ), maxTrace ) );
			const float3 tapKaris =
				hybrid_refl_detail::karisCompress( hybrid_refl_detail::sanitizeHdr( float3( reflectRaw.read( q ).rgb ) ) );
			maxNeighKarisLuma = max( maxNeighKarisLuma, hybrid_refl_detail::lumaFloat( tapKaris ) );
			const float3 ycc = hybrid_refl_detail::rgbToYCoCg( tapKaris );
			m1 += ycc;
			m2 += ycc * ycc;
			minY = min( minY, ycc );
			maxY = max( maxY, ycc );
		}
	}
	const float3 muY = m1 * ( 1.0f / 9.0f );
	const float3 sigmaY = sqrt( max( float3( 0.0f ), m2 * ( 1.0f / 9.0f ) - muY * muY ) );
	const float gamma = mix( 1.35f, 2.25f, effRough );
	// The measured centre is always a valid history value. An isolated
	// emitter can sit beyond the neighbourhood variance on every frame.
	const float3 centreKaris = hybrid_refl_detail::karisCompress( rawRgb );
	maxNeighKarisLuma = max( maxNeighKarisLuma, hybrid_refl_detail::lumaFloat( centreKaris ) );
	const float3 centre = hybrid_refl_detail::rgbToYCoCg( centreKaris );
	const float3 aabbMin = min( centre, max( minY, muY - gamma * sigmaY ) );
	const float3 aabbMax = max( centre, min( maxY, muY + gamma * sigmaY ) );

	float3 accumRgb = rawRgb;
	float accumHistLen = 1.0f;
	float2 accumMoments = float2( lumaCur, lumaCur * lumaCur );

	if ( all( prevUv >= float2( 0.0f ) ) && all( prevUv <= float2( 1.0f ) ) ) {
		// Depth/normal surface disocclusion validation when previous-frame G-buffer is bound.
		bool disoccluded = false;
		if ( ( u.flags & kHybridReflFlagHasPrevGBuffer ) != 0u ) {
			const float4 prevSurfClip = u.prevViewProj * float4( worldPos, 1.0f );
			if ( prevSurfClip.w <= 1e-4f ) {
				disoccluded = true;
			} else {
				const float invSw = 1.0f / prevSurfClip.w;
				const float2 prevSurfUv =
					float2( 0.5f + 0.5f * prevSurfClip.x * invSw, 0.5f - 0.5f * prevSurfClip.y * invSw );
				if ( any( prevSurfUv < float2( 0.0f ) ) || any( prevSurfUv > float2( 1.0f ) ) ) {
					disoccluded = true;
				} else {
					const int2 prevMaxFull = int2( int( fullSizeU.x ) - 1, int( fullSizeU.y ) - 1 );
					const uint2 prevFullCoord =
						uint2( clamp( int2( prevSurfUv * u.viewportFullTrace.xy ), int2( 0 ), prevMaxFull ) );
					const float prevZ = prevHiZDepth.read( prevFullCoord, 0u ).r;
					if ( prevZ <= 1e-6f ) {
						disoccluded = true;
					} else {
						const float2 prevSurfNdc = float2( prevSurfUv.x * 2.0f - 1.0f, 1.0f - prevSurfUv.y * 2.0f );
						const float4 prevWorldH = u.invPrevViewProj * float4( prevSurfNdc, prevZ, 1.0f );
						const float3 prevWorldPos = prevWorldH.xyz / max( abs( prevWorldH.w ), 1e-6f );
						const float currLinZ =
							hybrid_refl_detail::reversedZToLinearCm( depth, u.nearPlaneCm, u.farPlaneCm );
						const float posTolCm = max( currLinZ * max( u.svgfSigmaDepth * 1.5f, 0.08f ), 10.0f );
						const float3 currN =
							hybrid_refl_detail::safeNormalize( float3( gbufNormalRough.read( fullCoord ).xyz ) );
						const float3 prevN = hybrid_refl_detail::safeNormalize(
							float3( prevGbufNormalRough.read( prevFullCoord ).xyz ) );
						if ( length( prevWorldPos - worldPos ) > posTolCm || dot( currN, prevN ) < 0.85f ) {
							disoccluded = true;
						}
					}
				}
			}
		}

		if ( !disoccluded ) {
			// Trace texel i samples the centre of full-resolution texel i * traceScale.
			// Manual 2x2 validity-masked & Karis-weighted resample rejects invalid dry/sky neighbors
			// and suppresses specular firefly bloat while staying bit-exact on integer stationary pixels.
			const float2 hPos = ( prevUv * u.viewportFullTrace.xy - 0.5f ) / float( traceScale );
			const int2 hBase = int2( floor( hPos ) );
			const float2 hFrac = saturate( hPos - float2( hBase ) );

			float3 kRgbSum = float3( 0.0f );
			float kWSum = 0.0f;
			float2 momSum = float2( 0.0f );
			float histLenSum = 0.0f;
			float validWSum = 0.0f;

			for ( int dy = 0; dy <= 1; ++dy ) {
				const float wy = ( dy == 0 ) ? ( 1.0f - hFrac.y ) : hFrac.y;
				for ( int dx = 0; dx <= 1; ++dx ) {
					const float wx = ( dx == 0 ) ? ( 1.0f - hFrac.x ) : hFrac.x;
					const float bw = wx * wy;
					if ( bw <= 1e-6f ) {
						continue;
					}
					const uint2 q = uint2( clamp( hBase + int2( dx, dy ), int2( 0 ), maxTrace ) );
					const half4 tapH = prevHistory.read( q );
					if ( float( tapH.a ) <= 0.0f ) {
						continue;
					}
					const float3 rawTapH = float3( tapH.rgb );
					if ( !all( isfinite( rawTapH ) ) ) {
						continue;
					}
					const float3 tapRgb = clamp( rawTapH, float3( 0.0f ), float3( 65000.0f ) );
					const float karisW = bw / ( 1.0f + hybrid_refl_detail::lumaFloat( tapRgb ) );
					kRgbSum += tapRgb * karisW;
					kWSum += karisW;
					momSum += float2( prevMoments.read( q ).rg ) * bw;
					histLenSum += float( tapH.a ) * bw;
					validWSum += bw;
				}
			}

			if ( validWSum > 1e-4f && kWSum > 1e-6f ) {
				const float3 prevRgb = hybrid_refl_detail::sanitizeHdr( kRgbSum / kWSum );
				const float prevHistLen = histLenSum / validWSum;
				const float2 prevMom = momSum / validWSum;

				const float3 prevYcc =
					hybrid_refl_detail::rgbToYCoCg( hybrid_refl_detail::karisCompress( prevRgb ) );
				const float3 clampedYcc = clamp( prevYcc, aabbMin, aabbMax );
				// Avoid an HDR round trip when no clipping is needed.
				float3 clampedPrevRgb = prevRgb;
				if ( any( clampedYcc != prevYcc ) ) {
					float3 clampedKaris = hybrid_refl_detail::yCoCgToRgb( clampedYcc );
					const float clampedL = hybrid_refl_detail::lumaFloat( clampedKaris );
					const float capL = min( maxNeighKarisLuma, 0.9995f );
					if ( clampedL > capL && clampedL > 1e-6f ) {
						clampedKaris *= ( capL / clampedL );
					}
					clampedPrevRgb = hybrid_refl_detail::karisDecompress( clampedKaris );
				}

				// Bootstrap with a running mean until the exponential filter
				// reaches the caller's requested weight. Preserve that weight for
				// long histories, including values above .96.
				const float retain = saturate( u.temporalWeight );
				const float alphaLimit = max( 1.f - retain, 1.f / 65504.f );
				accumHistLen = min( max( 0.f, prevHistLen ) + 1.f, ceil( 1.f / alphaLimit ) );
				const float alphaNew = max( 1.f / accumHistLen, alphaLimit );
				accumRgb = mix( clampedPrevRgb, rawRgb, alphaNew );
				accumMoments = mix( prevMom, float2( lumaCur, lumaCur * lumaCur ), alphaNew );
			}
		}
	}

	const float3 safeAccum = hybrid_refl_detail::sanitizeHdr( accumRgb );
	outHistory.write( half4( half3( safeAccum ), half( accumHistLen ) ), gid );
	outMoments.write(
		half4( half( clamp( isfinite( accumMoments.x ) ? accumMoments.x : 0.0f, 0.0f, 65000.0f ) ),
			   half( clamp( isfinite( accumMoments.y ) ? accumMoments.y : 0.0f, 0.0f, 65000.0f ) ), 0.0h, 0.0h ),
		gid );
}

// ============================================================================
// Stage 4b: SVGF Variance-Guided Edge-Stopping A-Trous Wavelet Denoiser
// ============================================================================
kernel void hybridReflAtrousKernel( uint2 gid [[thread_position_in_grid]],
									constant HybridReflectionsUniforms& u [[buffer( 0 )]],
									texture2d<half> srcReflect [[texture( 0 )]],
									texture2d<half> momentsTex [[texture( 1 )]],
									texture2d<half> hitMetaTex [[texture( 2 )]],
									texture2d<float> hiZDepth [[texture( 3 )]],
									texture2d<half> gbufNormalRough [[texture( 4 )]],
									texture2d<half, access::write> dstReflect [[texture( 5 )]] ) {
	const uint traceW = uint( u.viewportFullTrace.z );
	const uint traceH = uint( u.viewportFullTrace.w );
	if ( gid.x >= traceW || gid.y >= traceH ) {
		return;
	}

	const half4 centerVal = srcReflect.read( gid );
	if ( ( u.flags & kHybridReflFlagSvgfAtrous ) == 0u ) {
		dstReflect.write( centerVal, gid );
		return;
	}

	const uint2 fullSizeU = uint2( u.viewportFullTrace.xy );
	const uint traceScale = ( ( u.flags & kHybridReflFlagFullRes ) != 0u ) ? 1u : 2u;
	const uint2 fullCenter = min( gid * traceScale, fullSizeU - 1u );
	const float centerZ = hiZDepth.read( fullCenter, 0u ).r;
	if ( centerZ <= 1e-6f || ((u.flags&kHybridReflFlagSurfaceInput)!=0u && gbufNormalRough.read(fullCenter).w<=0.h)) {
		dstReflect.write( half4( 0.0h ), gid );
		return;
	}

	const float centerLin = hybrid_refl_detail::reversedZToLinearCm( centerZ, u.nearPlaneCm, u.farPlaneCm );
	const half3 centerN = hybrid_refl_detail::safeNormalizeHalf( gbufNormalRough.read( fullCenter ).xyz );
	const half2 centerMeta = hitMetaTex.read( gid ).rg;
	const float centerHitDist = hybrid_refl_detail::distanceCm(centerMeta.r,u);
	const float centerRough = float( centerMeta.g );

	// Compute spatial-temporal luminance variance from SVGF moments (m2 - m1^2).
	const float2 centerMom = float2( momentsTex.read( gid ).rg );
	const float variance = max( centerMom.y - centerMom.x * centerMom.x, 0.0f );
	const float stdDev = sqrt( variance );

	// Project the median GGX half-angle (tan theta = roughness^2) to a reflected
	// cone, tan(2 theta). In a flat mirror the aperture occupies only the
	// hit-distance fraction of the path to the virtual image. Operate on
	// numerator and denominator separately so the broad limit stays finite.
	// Derive focal length from the submitted projection in trace pixels.
	const float width = saturate( centerRough );
	if ( width == 0.f || centerHitDist <= 0.f ) {
		dstReflect.write( centerVal, gid );
		return;
	}
	const float alpha = width * width;
	const float3 vertical = float3( u.viewProj[0].y, u.viewProj[1].y, u.viewProj[2].y );
	const float3 forward = float3( u.viewProj[0].w, u.viewProj[1].w, u.viewProj[2].w );
	const float denom = max( dot( forward, forward ), 1.e-12f );
	const float3 scaleY = vertical - forward * ( dot( vertical, forward ) / denom );
	const float focal = .5f * u.viewportFullTrace.y / float( traceScale );
	const float projected = 2.f * alpha * focal * ( centerHitDist / ( centerHitDist + centerLin ) );
	const float cone2 = projected * projected * dot( scaleY, scaleY ) / denom;
	const float tangent = 1.f - alpha * alpha;
	// Once the stride spans the viewport, every noncentral tap is
    // clamped to a border. Bound it before signed offset arithmetic.
    const int stride = int(clamp(u.atrousStepPx,1u,max(traceW,traceH)));
	const float centerLuma = hybrid_refl_detail::lumaFloat( float3( centerVal.rgb ) );
	const float invDepthDenom = -1.0f / max( centerLin * u.svgfSigmaDepth, 1e-3f );
	const float invLumaDenom = -1.0f / max( u.svgfSigmaLuminance * max( stdDev, 0.02f ) + 1e-3f, 1e-3f );

	constexpr float kKernel1D[3] = { 0.25f, 0.5f, 0.25f };
	float3 colorSum = float3( centerVal.rgb );
	float weightSum = 1.0f;
	const int2 maxTrace = int2( int( traceW ) - 1, int( traceH ) - 1 );

	for ( int dy = -1; dy <= 1; ++dy ) {
		for ( int dx = -1; dx <= 1; ++dx ) {
			if ( dx == 0 && dy == 0 ) {
				continue;
			}
			const uint2 q = uint2( clamp( int2( gid ) + int2( dx * stride, dy * stride ), int2( 0 ), maxTrace ) );
			const uint2 fullQ = min( q * traceScale, fullSizeU - 1u );
			const float qZ = hiZDepth.read( fullQ, 0u ).r;
			if ( qZ <= 1e-6f || ((u.flags&kHybridReflFlagSurfaceInput)!=0u && gbufNormalRough.read(fullQ).w<=0.h)) {
				continue;
			}
			const float qLin = hybrid_refl_detail::reversedZToLinearCm( qZ, u.nearPlaneCm, u.farPlaneCm );
			const half3 qN = hybrid_refl_detail::safeNormalizeHalf( gbufNormalRough.read( fullQ ).xyz );
			const float qRough = float( hitMetaTex.read( q ).g );
			const half4 qVal = srcReflect.read( q );
			const float qLuma = hybrid_refl_detail::lumaFloat( float3( qVal.rgb ) );

			const float wDepth = exp( max( -24.0f, abs( centerLin - qLin ) * invDepthDenom ) );
			const float ndot = saturate( float( dot( centerN, qN ) ) );
			const float wNorm = powr( ndot, u.svgfSigmaNormal );
			const float wLuma = exp( max( -24.0f, abs( centerLuma - qLuma ) * invLumaDenom ) );
			const float wRough = exp( -abs( centerRough - qRough ) * 8.0f );
			// GGX slope density falls as the inverse square of (1 + d^2/r^2).
			const float d = float( stride ) * tangent;
			const float support = cone2 / max( cone2 + float( dx * dx + dy * dy ) * d * d, 1.e-20f );
			const float wKern = kKernel1D[dx + 1] * kKernel1D[dy + 1] * support * support;
			const float w = wKern * wDepth * wNorm * wLuma * wRough;

			colorSum += float3( qVal.rgb ) * w;
			weightSum += w;
		}
	}

	const half3 outRgb = half3( max( float3( 0.0f ), colorSum / max( weightSum, 1e-5f ) ) );
	dstReflect.write( half4( outRgb, centerVal.a ), gid );
}

// ============================================================================
// Stage 3 Composite Helper: Energy-Conserving Multi-Species Liquid-Film Composite
//   Per-pixel LiquidSpeciesGpu IOR, Fresnel F0(ior), Beer-Lambert sigma_a,
//   Airy thin-film oil sheen, viscosity-damped capillary ripples, meniscus
//   normal perturbation & per-pixel porosity Lekner-Dorf darkening.
//   Safe next bindings: buffer(1) liquidSpecies, texture(6..7) species & meniscus.
// ============================================================================
kernel void hybridReflCompositeWaterKernel(
	uint2 gid [[thread_position_in_grid]], constant HybridReflectionsUniforms& u [[buffer( 0 )]],
	device const engine::physics::thermo::LiquidSpeciesGpu* liquidSpecies [[buffer( 1 )]],
		texture2d<float> hiZDepth [[texture( 0 )]], texture2d<half> gbufNormalRough [[texture( 1 )]],
	texture2d<half> gbufWetnessMotion [[texture( 2 )]], texture2d<half> substrateColor [[texture( 3 )]],
	texture2d<half> filteredReflect [[texture( 4 )]],
	texture2d<half, access::write> outComposite [[texture( 5 )]],
	texture2d<half, access::read> texLiquidSpeciesState
	[[texture( 6 )]], // r=speciesId, g=ageSec, b=filmMm, a=active
	texture2d<half, access::read> texMeniscusPorosity
	[[texture( 7 )]] ) { // rg=meniscusGradXY, b=porosity, a=solidIor
	const uint fullW = uint( u.viewportFullTrace.x );
	const uint fullH = uint( u.viewportFullTrace.y );
	if ( gid.x >= fullW || gid.y >= fullH ) {
		return;
	}
	const float depth = hiZDepth.read( gid, 0u ).r;
	const half4 baseCol = substrateColor.read( gid );
	if ( depth <= 1e-6f ) {
		outComposite.write( baseCol, gid );
		return;
	}

	const float2 uv = ( float2( gid ) + 0.5f ) / u.viewportFullTrace.xy;
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 worldH = u.invViewProj * float4( ndc, depth, 1.0f );
	const float3 worldPos = worldH.xyz / max( abs( worldH.w ), 1e-6f );
	const float3 V = hybrid_refl_detail::safeNormalize( u.cameraPosTime.xyz - worldPos );

	const half4 nr = gbufNormalRough.read( gid );
	const half4 wm = gbufWetnessMotion.read( gid );
	if((u.flags & kHybridReflFlagSurfaceInput)!=0u){
        // The caller already evaluated coverage, Fresnel, transmitted bed,
        // light sources and camera transport. Replace only the incident field.
        if(nr.w<=0.h || wm.a<=0.h){outComposite.write(baseCol,gid);return;}
        const uint scale=(u.flags & kHybridReflFlagFullRes)!=0u ? 1u:2u;
        const uint2 last=uint2(u.viewportFullTrace.zw)-1u;
        const float3 center=hybrid_refl_detail::safeNormalize(float3(nr.xyz));
        float3 sum=0.f;
        float support=0.f;
        // Interpolate only across samples belonging to a continuous wet patch.
        const uint2 q=gid/scale;
        const uint nx=(gid.x%scale)+1u, ny=(gid.y%scale)+1u;
        const float z=hybrid_refl_detail::reversedZToLinearCm(depth,u.nearPlaneCm,u.farPlaneCm);
        for(uint j=0;j<ny;++j)for(uint i=0;i<nx;++i){
            uint2 at=min(q+uint2(i,j),last);
            const uint2 pixel=at*scale;
            const half4 other=gbufNormalRough.read(pixel);
            if(other.w<=0.h||gbufWetnessMotion.read(pixel).a<=0.h)continue;
            const float agree=saturate(dot(center,hybrid_refl_detail::safeNormalize(float3(other.xyz))));
            const float z2=hybrid_refl_detail::reversedZToLinearCm(hiZDepth.read(pixel,0u).r,u.nearPlaneCm,u.farPlaneCm);
            const float weight=powr(agree,u.svgfSigmaNormal)*
                (1.f-smoothstep(max(.01f,.2f*u.svgfSigmaDepth*z),max(.02f,u.svgfSigmaDepth*z),abs(z2-z)));
            const half4 field=filteredReflect.read(at);
            sum+=weight*( (u.flags & kHybridReflFlagInspectSupport) ? float3(field.a) : float3(field.rgb) );
            support+=weight;
        }
        if(support<1.e-4f){outComposite.write(baseCol,gid);return;}
        if((u.flags & kHybridReflFlagInspectSupport)!=0u){
            // baseCol.a contains only the resolved measured share. Preserve other
            // surfaces and the transmitted share at partially covered edges.
            const float fromScene=float(baseCol.a)*saturate(sum.x/support);
            const float3 rgb=float3(baseCol.rgb)+float3(fromScene,0.f,-fromScene);
            outComposite.write(half4(half3(saturate(rgb)),0.h),gid);
            return;
        }
		const float3 rgb = float3( baseCol.rgb ) +
						   ( filmTransferWeight( float( wm.a ) ) * ( sum / support ) - float3( wm.rgb ) );
		outComposite.write(half4(half3(clamp(rgb,0.f,65504.f)),baseCol.a),gid);
        return;
    }
	const float3 baseN = hybrid_refl_detail::safeNormalize( float3( nr.xyz ) );
	const float baseRough = saturate( float( nr.w ) );
	const float wetness = saturate( float( wm.x ) );

	float3 N = baseN;
	engine::physics::thermo::LiquidSpeciesGpu sp;
	engine::physics::thermo::SpeciesAgeOptics ageOpt;
	float filmDepthCm;
	half4 mpSample;
	if ( wetness <= 0.f || ( u.flags & kHybridReflFlagWaterFilmOptics ) == 0u ||
		 !hybrid_refl_detail::filmBoundary( gid, wm, worldPos, u, liquidSpecies, texLiquidSpeciesState,
											texMeniscusPorosity, sp, ageOpt, filmDepthCm, N, mpSample ) ) {
		outComposite.write( baseCol, gid );
		return;
	}
	const bool enablePorosityContrast = ( u.flags & kHybridReflFlagPorosityContrast ) != 0u;
	const float porosity01 = saturate( float( mpSample.b ) );
	const float substrateSolidIor = max( float( mpSample.a ), 1.05f );

	const float ndv = saturate( dot( N, V ) );
	const LiquidFilmOpticsResult optics =
		evaluateLiquidSpeciesFilmOpticsFromAgeOpt( ndv, baseRough, wetness, filmDepthCm, sp, ageOpt, u.temperatureC, u.liquidFilmRoughness );

	// Depth/normal-aware 2x2 bilateral upsample aligned to the half-res trace lattice (matching the
	// kHybridReflFlagSurfaceInput path) so wet-puddle edges never bleed across dry silhouettes or depth cliffs!
	const uint reflW = max( filteredReflect.get_width(), 1u );
	const uint reflH = max( filteredReflect.get_height(), 1u );
	float3 reflRgb = float3( 0.0f );
	if ( reflW == fullW && reflH == fullH ) {
		reflRgb = max( float3( filteredReflect.read( gid ).rgb ), float3( 0.0f ) );
	} else {
		const uint2 scale = uint2( max( 1u, ( fullW + reflW - 1u ) / reflW ),
								   max( 1u, ( fullH + reflH - 1u ) / reflH ) );
		const uint2 last = uint2( reflW - 1u, reflH - 1u );
		const uint2 fullMax = uint2( fullW - 1u, fullH - 1u );
		const uint2 q = gid / scale;
		const uint nx = ( ( gid.x % scale.x ) != 0u ) ? 2u : 1u;
		const uint ny = ( ( gid.y % scale.y ) != 0u ) ? 2u : 1u;
		const float z = hybrid_refl_detail::reversedZToLinearCm( depth, u.nearPlaneCm, u.farPlaneCm );
		float3 sum = float3( 0.0f );
		float support = 0.0f;
		for ( uint j = 0u; j < ny; ++j ) {
			for ( uint i = 0u; i < nx; ++i ) {
				const uint2 at = min( q + uint2( i, j ), last );
				const uint2 pixel = min( at * scale, fullMax );
				const float tapZRaw = hiZDepth.read( pixel, 0u ).r;
				if ( tapZRaw <= 1e-6f ) {
					continue;
				}
				const half4 otherNr = gbufNormalRough.read( pixel );
				const float agree = saturate( dot( baseN, hybrid_refl_detail::safeNormalize( float3( otherNr.xyz ) ) ) );
				const float z2 = hybrid_refl_detail::reversedZToLinearCm( tapZRaw, u.nearPlaneCm, u.farPlaneCm );
				const float wDepth =
					1.0f - smoothstep( max( 0.01f, 0.2f * u.svgfSigmaDepth * z ), max( 0.02f, u.svgfSigmaDepth * z ),
									   abs( z2 - z ) );
				const float weight = powr( agree, u.svgfSigmaNormal ) * wDepth;
				const float3 field = max( float3( filteredReflect.read( at ).rgb ), float3( 0.0f ) );
				sum += weight * field;
				support += weight;
			}
		}
		reflRgb = ( support > 1e-4f )
					  ? ( sum / support )
					  : max( float3( filteredReflect.read( min( q, last ) ).rgb ), float3( 0.0f ) );
	}
	const float3 safeSubRgb = max( float3( baseCol.rgb ), float3( 0.0f ) );
	const float3 darkenedSub =
		enablePorosityContrast ? hybrid_refl_detail::darkenPorousSubstrate(
									 safeSubRgb, wetness, porosity01, optics.effectiveIor, substrateSolidIor )
							   : safeSubRgb;

	// Exact energy-conserving multi-species two-layer sum: F_rgb * L_refl + (1 - F_rgb) * Tr_beer * L_sub.
	const float3 composited = optics.fresnelRgb * reflRgb + optics.totalTransmitRgb * darkenedSub;
	outComposite.write( half4( half3( max( float3( 0.0f ), composited ) ), baseCol.a ), gid );
}
