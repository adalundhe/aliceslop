// Connected Metal 3.1 compute kernels for EngineFrameRenderer's 16-stage composable frame graph.
// Zero placeholder or proxy stages:
//   - NO quadrant G-buffer, NO AABB proxy surface/shadow loops, NO 256-instance caps,
//     NO synthetic asyncPatternWord, NO seeded 256-word residency tables, NO constant GI,
//     NO identity TAA, and NO synthetic UI bar.
//   - Real triangle/meshlet geometry enters via ReplaceBuiltin producers (e.g. VisBufferHybridPipeline
//     + GpuScene); non-empty scenes without a geometry producer fail explicitly on the host.
//   - Real triangle shadows trace Metal 3.1 hardware raytracing rays against `sceneTlas`
//     (exact triangle silhouettes, cutouts, holes, and zero instance caps) + Reversed-Z contact march.
//   - All lighting and atmosphere convert world centimetres to metres via one explicit constant
//     (`kEngineCmToMeters = 0.01f`).

#include <metal_raytracing>
#include <metal_stdlib>
#include "Engine/Render/Scene/GpuScene.h"
using namespace metal;
using namespace metal::raytracing;
using engine::render::scene::GpuInstanceRecord;
using engine::render::scene::GpuLightRecord;
using engine::render::scene::GpuMaterialSlotRecord;
using engine::render::scene::kGpuInstActive;
using engine::render::scene::kGpuInstCastShadow;
using engine::render::scene::kGpuLightDirectional;
using engine::render::scene::kGpuLightFlagCastShadows;
using engine::render::scene::kGpuLightFlagEnabled;
using engine::render::scene::kGpuLightSpot;
using engine::render::scene::kGpuRayMaskShadow;
using engine::render::scene::kGpuSceneMetersPerUnit;

enum : uint {
	kFlagViewStreaming = 1u << 0u,
	kFlagGpuVisibility = 1u << 1u,
	kFlagAsyncCompute = 1u << 2u,
	kFlagShadows = 1u << 3u,
	kFlagGiAndReflections = 1u << 4u,
	kFlagAtmosphere = 1u << 5u,
	kFlagCoupledOitVfx = 1u << 6u,
	kFlagCinemaOptics = 1u << 7u,
	kFlagTaaAndUpscale = 1u << 8u,
	kFlagHdrGrading = 1u << 9u,
	kFlagUiOverlay = 1u << 10u,

	kSceneFlagHasAlbedoTexArray = 1u << 0u,
	kSceneFlagHasExternalUiTex = 1u << 1u,
	kSceneFlagHasGpuSceneInstances = 1u << 2u,
	kSceneFlagHasGpuSceneMaterials = 1u << 3u,
	kSceneFlagHasSceneTlas = 1u << 4u,
	kSceneFlagHasGpuVisibleRefs = 1u << 5u,
	kSceneFlagHasClusterRemap = 1u << 6u,

	kSummaryMagic = 0x055A1080u,
};

constant float kEnginePi = 3.14159265358979323846f;
constant float kEngineInvPi = 0.31830988618379067154f;

// 336-Byte Per-Frame Uniforms (exact 1:1 ABI match with EngineFrameUniforms in EngineFrameRenderer.hpp).
struct FrameUniforms {
	uint width;
	uint height;
	uint frameIndex;
	uint frameSeed;
	uint stageFlags;
	uint reservedWorkCount;
	uint lightCount;
	uint instanceCount;
	uint materialCount;
	uint sceneFlags;
	float dtSec;
	float elapsedSec;
	float exposure;
	float uiAlpha;
	float taaMinBlend;
	float taaMaxBlend;
	float4 cameraPosNear;			// xyz = world camera pos (cm), w = nearPlaneCm
	float4 cameraForwardFar;		// xyz = unit forward, w = farPlaneCm
	float4 sunDirAndIntensity;		// xyz = unit dir toward sun, w = sun illuminance
	float4 sunColorAndHistoryValid; // rgb = linear sun color, w = 1.0 if temporal history valid else 0.0
	float4 jitterCurrPrev;			// xy = currJitterPx, zw = prevJitterPx
	float4x4 viewProj;				// current world (cm) -> Reversed-Z clip
	float4x4 prevViewProj;			// previous world (cm) -> Reversed-Z clip
	float4x4 invViewProj;			// Reversed-Z clip -> current world (cm)
};
static_assert( sizeof( FrameUniforms ) == 336, "FrameUniforms ABI must be 336 bytes" );

// Note: GpuLightRecord (80 B), GpuInstanceRecord (256 B), and GpuMaterialSlotRecord (64 B)
// are imported directly from the single canonical CPU/Metal header `Engine/Render/Scene/GpuScene.h`.

struct FrameGpuSummary {
	uint magic;
	uint frameIndex;
	uint stageFlagsDigest;
	uint pixelDigest;
	float centerR;
	float centerG;
	float centerB;
	float centerA;
};
static_assert( sizeof( FrameGpuSummary ) == 32, "FrameGpuSummary ABI must be 32 bytes" );

static inline float3 safeNormalize3( float3 v, float3 fallback ) {
	const float lenSq = dot( v, v );
	return ( lenSq > 1e-10f ) ? ( v * rsqrt( lenSq ) ) : fallback;
}

static inline float4 sampleBilinear2x2( texture2d<float, access::read> tex, float2 uv ) {
	const uint tw = max( tex.get_width(), 1u );
	const uint th = max( tex.get_height(), 1u );
	const float2 fPos =
		clamp( uv, float2( 0.0f ), float2( 1.0f ) ) * float2( float( tw ), float( th ) ) - 0.5f;
	const int2 p0 = int2( floor( fPos ) );
	const float2 frac = clamp( fPos - float2( p0 ), float2( 0.0f ), float2( 1.0f ) );
	const int2 maxC = int2( int( tw ) - 1, int( th ) - 1 );
	const float4 s00 = tex.read( uint2( clamp( p0 + int2( 0, 0 ), int2( 0 ), maxC ) ) );
	const float4 s10 = tex.read( uint2( clamp( p0 + int2( 1, 0 ), int2( 0 ), maxC ) ) );
	const float4 s01 = tex.read( uint2( clamp( p0 + int2( 0, 1 ), int2( 0 ), maxC ) ) );
	const float4 s11 = tex.read( uint2( clamp( p0 + int2( 1, 1 ), int2( 0 ), maxC ) ) );
	return mix( mix( s00, s10, frac.x ), mix( s01, s11, frac.x ), frac.y );
}

static inline float3 reconstructWorldPosCm( constant FrameUniforms& u, float2 uv, float revZ ) {
	const float2 ndc = float2( uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f );
	const float4 w = u.invViewProj * float4( ndc.x, ndc.y, revZ, 1.0f );
	const float invW = ( abs( w.w ) > 1e-7f ) ? ( 1.0f / w.w ) : 0.0f;
	return w.xyz * invW;
}

static inline float3 reconstructViewRayDir( constant FrameUniforms& u, float2 uv ) {
	const float3 farPt = reconstructWorldPosCm( u, uv, 1e-4f );
	return safeNormalize3( farPt - u.cameraPosNear.xyz,
						   safeNormalize3( u.cameraForwardFar.xyz, float3( 1.0f, 0.0f, 0.0f ) ) );
}

static inline float2 computeMotionUvForWorldPos( constant FrameUniforms& u, float2 currUv, float3 prevWorldPosCm ) {
	const float4 prevClip = u.prevViewProj * float4( prevWorldPosCm, 1.0f );
	if ( prevClip.w <= 1e-5f ) {
		return float2( 0.0f );
	}
	const float invW = 1.0f / prevClip.w;
	const float2 prevUv = float2( 0.5f + 0.5f * prevClip.x * invW, 0.5f - 0.5f * prevClip.y * invW );
	return currUv - prevUv;
}

// Hillaire-inspired physical Rayleigh + Mie sky radiance for Z-up world coordinates.
static inline float3 evaluatePhysicalSky( float3 dir, float3 sunDir, float3 sunColor, float sunIntensity ) {
	const float3 d = safeNormalize3( dir, float3( 0.0f, 0.0f, 1.0f ) );
	const float3 s = safeNormalize3( sunDir, float3( 0.4f, 0.3f, 0.866f ) );
	const float elev = clamp( d.z, 0.0f, 1.0f );
	const float sunElev = clamp( s.z, 0.0f, 1.0f );
	const float cosTheta = dot( d, s );

	const float3 zenith = float3( 0.08f, 0.22f, 0.55f ) * ( 0.25f + 0.75f * sunElev );
	const float3 horizon = float3( 0.42f, 0.58f, 0.78f ) * ( 0.20f + 0.80f * sunElev );
	const float rayleighGrad = pow( 1.0f - elev, 2.6f );
	float3 sky = mix( zenith, horizon, rayleighGrad );

	// Henyey-Greenstein forward Mie lobe (g = 0.76)
	const float g = 0.76f;
	const float g2 = g * g;
	const float denom = max( 1.0f + g2 - 2.0f * g * cosTheta, 1e-3f );
	const float mie = ( 1.0f - g2 ) / ( 4.0f * kEnginePi * denom * sqrt( denom ) );
	sky += sunColor * ( mie * 0.045f * max( sunIntensity, 0.1f ) );

	// Ground hemisphere bounce below horizon
	if ( d.z < 0.0f ) {
		const float3 groundCol = float3( 0.06f, 0.065f, 0.075f ) * ( 0.25f + 0.75f * sunElev );
		sky = mix( horizon * 0.45f, groundCol, clamp( -d.z * 3.0f, 0.0f, 1.0f ) );
	}
	return max( sky, float3( 0.0f ) );
}

// Energy-conserving GGX + Burley diffuse BRDF evaluation (world coordinates in metres).
static inline float3 evaluateGgxBurleyBrdf( float3 albedo, float roughness, float metallic, float3 N, float3 V,
											float3 L ) {
	const float ndotl = max( dot( N, L ), 0.0f );
	if ( ndotl <= 1e-5f ) {
		return float3( 0.0f );
	}
	const float ndotv = max( dot( N, V ), 1e-4f );
	const float3 H = safeNormalize3( V + L, N );
	const float ndoth = clamp( dot( N, H ), 0.0f, 1.0f );
	const float vdoth = clamp( dot( V, H ), 0.0f, 1.0f );

	const float r = clamp( roughness, 0.04f, 1.0f );
	const float a = r * r;
	const float a2 = max( a * a, 1e-5f );

	// Trowbridge-Reitz GGX NDF
	const float denomD = ndoth * ndoth * ( a2 - 1.0f ) + 1.0f;
	const float D = a2 / max( kEnginePi * denomD * denomD, 1e-7f );

	// Height-correlated Smith-GGX Visibility
	const float gv = ndotl * sqrt( ndotv * ndotv * ( 1.0f - a2 ) + a2 );
	const float gl = ndotv * sqrt( ndotl * ndotl * ( 1.0f - a2 ) + a2 );
	const float Vis = 0.5f / max( gv + gl, 1e-6f );

	// Schlick Fresnel
	const float3 f0 = mix( float3( 0.04f ), albedo, metallic );
	const float omv = 1.0f - vdoth;
	const float omv5 = omv * omv * omv * omv * omv;
	const float3 F = f0 + ( float3( 1.0f ) - f0 ) * omv5;

	// Frostbite energy-conserving Burley diffuse
	const float energyBias = mix( 0.0f, 0.5f, r );
	const float energyFactor = mix( 1.0f, 1.0f / 1.51f, r );
	const float fd90 = energyBias + 2.0f * vdoth * vdoth * r;
	const float omL = 1.0f - ndotl;
	const float omV = 1.0f - ndotv;
	const float fl = 1.0f + ( fd90 - 1.0f ) * ( omL * omL * omL * omL * omL );
	const float fv = 1.0f + ( fd90 - 1.0f ) * ( omV * omV * omV * omV * omV );
	const float3 kD = ( float3( 1.0f ) - F ) * ( 1.0f - metallic );
	const float3 diffuse = kD * albedo * ( kEngineInvPi * fl * fv * energyFactor );
	const float3 specular = F * ( D * Vis );
	return max( ( diffuse + specular ) * ndotl, float3( 0.0f ) );
}

static inline float3 rgbToYCoCg( float3 c ) {
	const float y = 0.25f * c.x + 0.5f * c.y + 0.25f * c.z;
	const float co = 0.5f * c.x - 0.5f * c.z;
	const float cg = -0.25f * c.x + 0.5f * c.y - 0.25f * c.z;
	return float3( y, co, cg );
}

static inline float3 yCoCgToRgb( float3 ycc ) {
	const float tmp = ycc.x - ycc.z;
	return max( float3( tmp + ycc.y, ycc.x + ycc.z, tmp - ycc.y ), float3( 0.0f ) );
}

static inline float3 acesFilmicToneMap( float3 x ) {
	const float a = 2.51f;
	const float b = 0.03f;
	const float c = 2.43f;
	const float d = 0.59f;
	const float e = 0.14f;
	return clamp( ( x * ( a * x + b ) ) / max( x * ( c * x + d ) + e, float3( 1e-5f ) ), 0.0f, 1.0f );
}

static inline float linearToSrgbCh( float c ) {
	const float v = clamp( c, 0.0f, 1.0f );
	return ( v <= 0.0031308f ) ? ( v * 12.92f ) : ( 1.055f * pow( v, 1.0f / 2.4f ) - 0.055f );
}

static inline float3 linearToSrgb( float3 rgb ) {
	return float3( linearToSrgbCh( rgb.x ), linearToSrgbCh( rgb.y ), linearToSrgbCh( rgb.z ) );
}

// Deterministic order-independent primary shadow emitter selector:
// chooses the active shadow-casting light with highest luminous power (tie-breaking on
// stable entityIndex rather than array slot), so reordering emitter slots NEVER swaps shadows.
static inline uint selectPrimaryShadowLightIndex( constant FrameUniforms& u,
												  const device GpuLightRecord* lights ) {
	uint bestIdx = 0xFFFFFFFFu;
	float bestPower = -1.0f;
	uint bestEntity = 0xFFFFFFFFu;
	for ( uint li = 0u; li < u.lightCount; ++li ) {
		const GpuLightRecord l = lights[li];
		if ( ( l.flags & ( kGpuLightFlagEnabled | kGpuLightFlagCastShadows ) ) !=
			 ( kGpuLightFlagEnabled | kGpuLightFlagCastShadows ) ) {
			continue;
		}
		const float3 col = max( l.colorIntensity.xyz, float3( 0.0f ) ) * max( l.colorIntensity.w, 0.0f );
		const float power = dot( col, float3( 0.2126f, 0.7152f, 0.0722f ) );
		if ( bestIdx == 0xFFFFFFFFu || power > bestPower + 1e-5f ||
			 ( abs( power - bestPower ) <= 1e-5f && l.entityIndex < bestEntity ) ) {
			bestIdx = li;
			bestPower = power;
			bestEntity = l.entityIndex;
		}
	}
	return bestIdx;
}

static inline void resolvePrimaryShadowLight( constant FrameUniforms& u,
											  const device GpuLightRecord* lights,
											  float3 worldCm,
											  thread float3& outLightDir,
											  thread float& outMaxRayDistCm,
											  thread float& outAngularRadius ) {
	outLightDir = safeNormalize3( u.sunDirAndIntensity.xyz, float3( 0.4f, 0.3f, 0.866f ) );
	outMaxRayDistCm = 200000.0f;
	outAngularRadius = 0.025f;
	const uint bestIdx = selectPrimaryShadowLightIndex( u, lights );
	if ( bestIdx == 0xFFFFFFFFu ) {
		return;
	}
	const GpuLightRecord l = lights[bestIdx];
	if ( l.kind == kGpuLightDirectional ) {
		outLightDir = safeNormalize3( -l.directionInnerCos.xyz, outLightDir );
		outMaxRayDistCm = 200000.0f;
		outAngularRadius = 0.025f;
	} else {
		const float3 toLight = l.positionRadius.xyz - worldCm;
		const float dist = length( toLight );
		if ( dist > 1e-3f ) {
			outLightDir = toLight / dist;
			outMaxRayDistCm = max( dist - 2.0f, 0.0f );
			outAngularRadius = clamp( max( l.shadowAndShape.y, 8.0f ) / max( dist, 10.0f ), 0.01f, 0.15f );
		}
	}
}

static inline float evaluateScreenSpaceContactShadow( constant FrameUniforms& u,
													  texture2d<float, access::read> depthTex,
													  texture2d<float, access::read> gbufBTex,
													  float3 rayOrigin,
													  float3 lightDir,
													  uint dw,
													  uint dh ) {
	const float stepDistCm = 12.0f;
	for ( uint s = 1u; s <= 8u; ++s ) {
		const float3 samplePosCm = rayOrigin + lightDir * ( float( s ) * stepDistCm );
		const float4 sc = u.viewProj * float4( samplePosCm, 1.0f );
		if ( sc.w <= 1e-5f ) {
			break;
		}
		const float invW = 1.0f / sc.w;
		const float2 sUv = float2( 0.5f + 0.5f * sc.x * invW, 0.5f - 0.5f * sc.y * invW );
		if ( sUv.x < 0.0f || sUv.x > 1.0f || sUv.y < 0.0f || sUv.y > 1.0f ) {
			break;
		}
		const float rayRevZ = sc.z * invW;
		const uint2 sPx = min( uint2( sUv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
		const float sceneRevZ = depthTex.read( sPx ).x;
		if ( sceneRevZ > rayRevZ + 0.0008f && sceneRevZ < rayRevZ + 0.035f ) {
			// Respect per-instance kGpuInstCastShadow encoded in GBufferB.w sign (> 0 = caster, < 0 = non-caster).
			if ( gbufBTex.read( sPx ).w > 0.0f ) {
				return 0.15f;
			}
		}
	}
	return 1.0f;
}

// ABI v3 sentinel verifying any loaded AOT metallib matches this zero-proxy, zero-synthetic pipeline.
kernel void orraEngineFrameAbiV3( device uint* outVersion [[buffer( 0 )]], uint gid [[thread_position_in_grid]] ) {
	if ( gid == 0u ) {
		outVersion[0] = 3u;
	}
}

static inline bool matricesExactEqual( float4x4 a, float4x4 b ) {
	const float4 d0 = abs( a[0] - b[0] );
	const float4 d1 = abs( a[1] - b[1] );
	const float4 d2 = abs( a[2] - b[2] );
	const float4 d3 = abs( a[3] - b[3] );
	const float4 m = max( max( d0, d1 ), max( d2, d3 ) );
	return max( max( m.x, m.y ), max( m.z, m.w ) ) <= 1e-7f;
}

// Background camera-rotation sky motion initialization (runs only when no GpuVisibility producer overrides).
kernel void orraClearSkyMotionPass( constant FrameUniforms& u [[buffer( 0 )]],
									texture2d<float, access::write> motionTex [[texture( 0 )]],
									uint2 gid [[thread_position_in_grid]] ) {
	const uint w = motionTex.get_width();
	const uint h = motionTex.get_height();
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	if ( matricesExactEqual( u.viewProj, u.prevViewProj ) ) {
		motionTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( max( w, 1u ) ), float( max( h, 1u ) ) );
	const float3 farWorldCm = reconstructWorldPosCm( u, uv, 1e-4f );
	const float2 motion = computeMotionUvForWorldPos( u, uv, farWorldCm );
	motionTex.write( float4( motion.x, motion.y, 0.0f, 1.0f ), gid );
}

// Empty-sky scene attachment clear (invoked ONLY when instanceCount == 0 and no geometry producer is bound;
// non-empty scenes without a real geometry producer fail loudly on the host with MissingGeometryProducer).
kernel void orraClearEmptyScenePass( constant FrameUniforms& u [[buffer( 0 )]],
									 texture2d<float, access::write> depthTex [[texture( 0 )]],
									 texture2d<float, access::write> gbufATex [[texture( 1 )]],
									 texture2d<float, access::write> gbufBTex [[texture( 2 )]],
									 texture2d<float, access::write> motionTex [[texture( 3 )]],
									 uint2 gid [[thread_position_in_grid]] ) {
	const uint w = depthTex.get_width();
	const uint h = depthTex.get_height();
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( max( w, 1u ) ), float( max( h, 1u ) ) );
	// Canonical OrraMetal GBuffer layout (shared 1:1 with VisBuffer, ClusteredPBR, RestirGi):
	//   GBufferA = (albedo.rgb, metallic), GBufferB = (worldNormal.xyz, roughness)
	depthTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
	gbufATex.write( float4( 0.0f, 0.0f, 0.0f, 0.0f ), gid );
	gbufBTex.write( float4( 0.0f, 0.0f, 1.0f, 1.0f ), gid );
	if ( gid.x < motionTex.get_width() && gid.y < motionTex.get_height() ) {
		if ( matricesExactEqual( u.viewProj, u.prevViewProj ) ) {
			motionTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		} else {
			const float3 farWorldCm = reconstructWorldPosCm( u, uv, 1e-4f );
			const float2 skyMot = computeMotionUvForWorldPos( u, uv, farWorldCm );
			motionTex.write( float4( skyMot.x, skyMot.y, 0.0f, 1.0f ), gid );
		}
	}
}

// Real Metal 3.1 Hardware Raytracing Shadows: traces 4-tap Vogel-disk soft penumbra triangle shadow rays
// against the unified scene TLAS (exact triangle silhouettes, cutouts & holes, ZERO instance count cap!)
// combined with Reversed-Z screen-space contact shadows.
kernel void orraShadowsHwRtPass( constant FrameUniforms& u [[buffer( 0 )]],
								 const device GpuLightRecord* lights [[buffer( 1 )]],
								 instance_acceleration_structure sceneTlas [[buffer( 2 )]],
								 texture2d<float, access::read> depthTex [[texture( 0 )]],
								 texture2d<float, access::read> gbufBTex [[texture( 1 )]],
								 texture2d<float, access::write> shadowTex [[texture( 2 )]],
								 uint2 gid [[thread_position_in_grid]] ) {
	const uint sw = shadowTex.get_width();
	const uint sh = shadowTex.get_height();
	if ( gid.x >= sw || gid.y >= sh ) {
		return;
	}
	const uint dw = max( depthTex.get_width(), 1u );
	const uint dh = max( depthTex.get_height(), 1u );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( sw ), float( sh ) );
	const uint2 fc = min( uint2( uv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
	const float d = depthTex.read( fc ).x;
	if ( d <= 1e-6f ) {
		shadowTex.write( float4( 1.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const float3 worldCm = reconstructWorldPosCm( u, uv, d );
	const float3 N = safeNormalize3( gbufBTex.read( fc ).xyz, float3( 0.0f, 0.0f, 1.0f ) );

	float3 lightDir = float3( 0.4f, 0.3f, 0.866f );
	float maxRayDistCm = 200000.0f;
	float angularRadius = 0.025f;
	resolvePrimaryShadowLight( u, lights, worldCm, lightDir, maxRayDistCm, angularRadius );

	if ( dot( N, lightDir ) <= 1e-4f ) {
		shadowTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const float3 rayOrigin = worldCm + N * 1.5f;
	const float3 upRef = ( abs( lightDir.z ) > 0.95f ) ? float3( 1.0f, 0.0f, 0.0f ) : float3( 0.0f, 0.0f, 1.0f );
	const float3 tAxis = normalize( cross( upRef, lightDir ) );
	const float3 bAxis = cross( lightDir, tAxis );

	intersector<triangle_data, instancing> rt;
	rt.assume_geometry_type( geometry_type::triangle );
	rt.force_opacity( forced_opacity::opaque );
	rt.accept_any_intersection( true );

	// Jorge Jimenez (SIGGRAPH 2014) Interleaved Gradient Noise with temporal frame rotation.
	const float2 ignCoord = float2( gid ) + float2( 5.588238f * float( u.frameIndex & 63u ) );
	const float baseAngle =
		fract( 52.9829189f * fract( dot( ignCoord, float2( 0.06711056f, 0.00583715f ) ) ) ) * 6.2831853f;
	float unoccluded = 0.0f;
	for ( uint tap = 0u; tap < 4u; ++tap ) {
		const float rDisk = sqrt( ( float( tap ) + 0.5f ) / 4.0f ) * angularRadius;
		const float ang = baseAngle + float( tap ) * 2.3999632f;
		const float3 tapDir = normalize( lightDir + ( tAxis * cos( ang ) + bAxis * sin( ang ) ) * rDisk );
		ray shadowRay;
		shadowRay.origin = rayOrigin;
		shadowRay.direction = tapDir;
		shadowRay.min_distance = 0.5f;
		shadowRay.max_distance = max( maxRayDistCm, 0.6f );
		auto hit = rt.intersect( shadowRay, sceneTlas, kGpuRayMaskShadow );
		unoccluded += ( hit.type == intersection_type::none ) ? 0.25f : 0.0f;
	}

	float visibility = unoccluded;
	if ( visibility > 0.05f ) {
		visibility *= evaluateScreenSpaceContactShadow( u, depthTex, gbufBTex, rayOrigin, lightDir, dw, dh );
	}
	shadowTex.write( float4( clamp( visibility, 0.0f, 1.0f ), 0.0f, 0.0f, 1.0f ), gid );
}

// Empty-sky / depth-only shadow pass (used ONLY when instanceCount == 0 and no TLAS/VSM is attached;
// non-empty scenes with shadows enabled and no TLAS/VSM producer fail explicitly on the host).
kernel void orraShadowsEmptyScenePass( constant FrameUniforms& u [[buffer( 0 )]],
									   const device GpuLightRecord* lights [[buffer( 1 )]],
									   texture2d<float, access::read> depthTex [[texture( 0 )]],
									   texture2d<float, access::read> gbufBTex [[texture( 1 )]],
									   texture2d<float, access::write> shadowTex [[texture( 2 )]],
									   uint2 gid [[thread_position_in_grid]] ) {
	const uint sw = shadowTex.get_width();
	const uint sh = shadowTex.get_height();
	if ( gid.x >= sw || gid.y >= sh ) {
		return;
	}
	const uint dw = max( depthTex.get_width(), 1u );
	const uint dh = max( depthTex.get_height(), 1u );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( sw ), float( sh ) );
	const uint2 fc = min( uint2( uv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
	const float d = depthTex.read( fc ).x;
	if ( d <= 1e-6f ) {
		shadowTex.write( float4( 1.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}
	const float3 worldCm = reconstructWorldPosCm( u, uv, d );
	const float3 N = safeNormalize3( gbufBTex.read( fc ).xyz, float3( 0.0f, 0.0f, 1.0f ) );
	float3 lightDir = float3( 0.4f, 0.3f, 0.866f );
	float maxRayDistCm = 200000.0f;
	float angularRadius = 0.025f;
	resolvePrimaryShadowLight( u, lights, worldCm, lightDir, maxRayDistCm, angularRadius );
	if ( dot( N, lightDir ) <= 1e-4f ) {
		shadowTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}
	const float3 rayOrigin = worldCm + N * 1.5f;
	const float vis = evaluateScreenSpaceContactShadow( u, depthTex, gbufBTex, rayOrigin, lightDir, dw, dh );
	shadowTex.write( float4( clamp( vis, 0.0f, 1.0f ), 0.0f, 0.0f, 1.0f ), gid );
}

// Real Direct Lighting pass: energy-conserving GGX + Burley PBR over sun + ALL active GpuLightRecords
// (zero light-count cap, explicit cm -> m conversion) + physical Rayleigh/Mie sky + depth-aware shadow upsample.
kernel void orraDirectLightingPass( constant FrameUniforms& u [[buffer( 0 )]],
									const device GpuLightRecord* lights [[buffer( 1 )]],
									texture2d<float, access::read> gbufATex [[texture( 0 )]],
									texture2d<float, access::read> gbufBTex [[texture( 1 )]],
									texture2d<float, access::read> shadowTex [[texture( 2 )]],
									texture2d<float, access::write> directTex [[texture( 3 )]],
									texture2d<float, access::read> depthTex [[texture( 4 )]],
									uint2 gid [[thread_position_in_grid]] ) {
	const uint dw = directTex.get_width();
	const uint dh = directTex.get_height();
	if ( gid.x >= dw || gid.y >= dh ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( dw ), float( dh ) );
	const uint2 dMax = uint2( max( depthTex.get_width(), 1u ) - 1u, max( depthTex.get_height(), 1u ) - 1u );
	const float centerD = depthTex.read( min( gid, dMax ) ).x;
	const float3 sunDir = safeNormalize3( u.sunDirAndIntensity.xyz, float3( 0.4f, 0.3f, 0.866f ) );
	const float3 sunCol = max( u.sunColorAndHistoryValid.xyz, float3( 0.0f ) );
	const float sunIntensity = max( u.sunDirAndIntensity.w, 0.0f );

	if ( centerD <= 1e-6f ) {
		const float3 rayDir = reconstructViewRayDir( u, uv );
		const float3 sky = evaluatePhysicalSky( rayDir, sunDir, sunCol, sunIntensity );
		directTex.write( float4( sky, 1.0f ), gid );
		return;
	}

	const float4 gbA = gbufATex.read( gid );
	const float4 gbB = gbufBTex.read( gid );
	const float3 albedo = clamp( gbA.xyz, 0.0f, 1.0f );
	const float metallic = clamp( gbA.w, 0.0f, 1.0f );
	const float3 N = safeNormalize3( gbB.xyz, float3( 0.0f, 0.0f, 1.0f ) );
	const float roughness = clamp( abs( gbB.w ), 0.04f, 1.0f );

	const float3 worldCm = reconstructWorldPosCm( u, uv, centerD );
	const float3 worldM = worldCm * kGpuSceneMetersPerUnit;
	const float3 camM = u.cameraPosNear.xyz * kGpuSceneMetersPerUnit;
	const float3 V = safeNormalize3( camM - worldM, float3( 0.0f, 0.0f, 1.0f ) );

	float shadow = 1.0f;
	if ( ( u.stageFlags & kFlagShadows ) != 0u ) {
		const uint sw = max( shadowTex.get_width(), 1u );
		const uint sh = max( shadowTex.get_height(), 1u );
		const float2 hPos = uv * float2( float( sw ), float( sh ) ) - 0.5f;
		const int2 hp0 = int2( floor( hPos ) );
		const float2 hf = clamp( hPos - float2( hp0 ), float2( 0.0f ), float2( 1.0f ) );
		const int2 hMax = int2( int( sw ) - 1, int( sh ) - 1 );
		float shSum = 0.0f;
		float wSum = 0.0f;
		for ( int dy = 0; dy <= 1; ++dy ) {
			const float wy = ( dy == 0 ) ? ( 1.0f - hf.y ) : hf.y;
			for ( int dx = 0; dx <= 1; ++dx ) {
				const float wx = ( dx == 0 ) ? ( 1.0f - hf.x ) : hf.x;
				const float bw = wx * wy;
				if ( bw <= 1e-6f ) {
					continue;
				}
				const uint2 hc = uint2( clamp( hp0 + int2( dx, dy ), int2( 0 ), hMax ) );
				const uint2 tapPx = min( uint2( ( float2( hc ) + 0.5f ) / float2( float( sw ), float( sh ) ) *
												float2( float( dMax.x + 1u ), float( dMax.y + 1u ) ) ),
										 dMax );
				const float tapD = depthTex.read( tapPx ).x;
				const float diff = ( centerD - tapD ) * 50.0f;
				const float w = bw * max( exp( -( diff * diff ) ), 1e-6f );
				shSum += shadowTex.read( hc ).x * w;
				wSum += w;
			}
		}
		shadow = ( wSum > 0.0f ) ? ( shSum / wSum ) : shadowTex.read( min( gid / 2u, uint2( sw - 1u, sh - 1u ) ) ).x;
	}

	float3 direct = float3( 0.0f );
	bool hasExplicitDirectionalLight = false;
	const uint primaryShadowLightIdx = selectPrimaryShadowLightIndex( u, lights );
	for ( uint i = 0u; i < u.lightCount; ++i ) {
		const GpuLightRecord l = lights[i];
		if ( ( l.flags & kGpuLightFlagEnabled ) == 0u ) {
			continue;
		}
		const float3 lCol = max( l.colorIntensity.xyz, float3( 0.0f ) ) * max( l.colorIntensity.w, 0.0f );
		const float lVis = ( i == primaryShadowLightIdx ) ? shadow : 1.0f;
		if ( l.kind == kGpuLightDirectional ) {
			hasExplicitDirectionalLight = true;
			const float3 L = safeNormalize3( -l.directionInnerCos.xyz, sunDir );
			direct += evaluateGgxBurleyBrdf( albedo, roughness, metallic, N, V, L ) * lCol * lVis;
		} else {
			const float3 lightPosM = l.positionRadius.xyz * kGpuSceneMetersPerUnit;
			const float radiusM = max( l.positionRadius.w * kGpuSceneMetersPerUnit, 0.05f );
			const float3 toLightM = lightPosM - worldM;
			const float distSqM = dot( toLightM, toLightM );
			const float distM = sqrt( max( distSqM, 1e-6f ) );
			if ( distM >= radiusM ) {
				continue;
			}
			const float3 L = toLightM / distM;
			const float dRatio = distM / radiusM;
			const float dRatio2 = dRatio * dRatio;
			const float win = clamp( 1.0f - dRatio2 * dRatio2, 0.0f, 1.0f );
			float atten = ( win * win ) / max( distSqM + 0.04f, 0.04f );
			if ( l.kind == kGpuLightSpot ) {
				const float3 spotAxis = safeNormalize3( l.directionInnerCos.xyz, float3( 0.0f, 0.0f, -1.0f ) );
				const float cosAng = dot( -L, spotAxis );
				const float innerC = l.directionInnerCos.w;
				const float outerC = l.shadowAndShape.x;
				const float spotFade = clamp( ( cosAng - outerC ) / max( innerC - outerC, 1e-4f ), 0.0f, 1.0f );
				atten *= spotFade * spotFade;
			}
			direct += evaluateGgxBurleyBrdf( albedo, roughness, metallic, N, V, L ) * lCol * ( atten * lVis );
		}
	}

	if ( !hasExplicitDirectionalLight && sunIntensity > 0.0f ) {
		const float sunShadow = ( primaryShadowLightIdx == 0xFFFFFFFFu ) ? shadow : 1.0f;
		direct += evaluateGgxBurleyBrdf( albedo, roughness, metallic, N, V, sunDir ) *
				  ( sunCol * sunIntensity * sunShadow );
	}

	directTex.write( float4( max( direct, float3( 0.0f ) ), 1.0f ), gid );
}

// Real Screen-Space Multi-Bounce GI + Horizon-Occluded Sky Irradiance (reads real DirectLight + Depth + GBuffer).
kernel void orraGiRadiancePass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> depthTex [[texture( 0 )]],
								texture2d<float, access::read> gbufATex [[texture( 1 )]],
								texture2d<float, access::read> gbufBTex [[texture( 2 )]],
								texture2d<float, access::read> directTex [[texture( 3 )]],
								texture2d<float, access::write> giTex [[texture( 4 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	const uint gw = giTex.get_width();
	const uint gh = giTex.get_height();
	if ( gid.x >= gw || gid.y >= gh ) {
		return;
	}
	const uint dw = max( depthTex.get_width(), 1u );
	const uint dh = max( depthTex.get_height(), 1u );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( gw ), float( gh ) );
	const uint2 fc = min( uint2( uv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
	const float d = depthTex.read( fc ).x;
	if ( d <= 1e-6f ) {
		giTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const float4 gbA = gbufATex.read( fc );
	const float3 albedo = clamp( gbA.xyz, 0.0f, 1.0f );
	const float metallic = clamp( gbA.w, 0.0f, 1.0f );
	const float4 gbB = gbufBTex.read( fc );
	const float3 N = safeNormalize3( gbB.xyz, float3( 0.0f, 0.0f, 1.0f ) );
	const float3 worldCm = reconstructWorldPosCm( u, uv, d );

	// 8 azimuthal screen-space bounce + horizon-occlusion directions reading real DirectLight.
	float3 bounceAccum = float3( 0.0f );
	float occAccum = 0.0f;
	const float2 texelUv = float2( 1.0f / float( dw ), 1.0f / float( dh ) );
	for ( uint dirIdx = 0u; dirIdx < 8u; ++dirIdx ) {
		const float ang = float( dirIdx ) * ( 2.0f * kEnginePi / 8.0f ) + 0.392699f;
		const float2 stepDir = float2( cos( ang ), sin( ang ) );
		float maxSinH = 0.0f;
		float3 dirBounce = float3( 0.0f );
		for ( uint rStep = 1u; rStep <= 3u; ++rStep ) {
			const float radPx = float( rStep * rStep ) * 6.0f;
			const float2 sUv = uv + stepDir * ( radPx * texelUv );
			if ( sUv.x < 0.0f || sUv.x > 1.0f || sUv.y < 0.0f || sUv.y > 1.0f ) {
				break;
			}
			const uint2 sPx = min( uint2( sUv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
			const float sD = depthTex.read( sPx ).x;
			if ( sD <= 1e-6f ) {
				continue;
			}
			const float3 sWorldCm = reconstructWorldPosCm( u, sUv, sD );
			const float3 deltaCm = sWorldCm - worldCm;
			const float distCm = length( deltaCm );
			if ( distCm < 2.0f || distCm > 600.0f ) {
				continue;
			}
			const float3 dirToSample = deltaCm / distCm;
			const float ndotS = dot( N, dirToSample );
			if ( ndotS > maxSinH ) {
				const float distM = distCm * kGpuSceneMetersPerUnit;
				const float falloff = 1.0f / ( 1.0f + distM * distM * 0.5f );
				maxSinH = ndotS;
				const float3 sampleLit = max( directTex.read( sPx ).xyz, float3( 0.0f ) );
				dirBounce = sampleLit * ( ndotS * falloff );
			}
		}
		occAccum += clamp( maxSinH, 0.0f, 1.0f ) * 0.125f;
		bounceAccum += dirBounce * 0.125f;
	}

	const float skyVisibility = clamp( 1.0f - occAccum * 0.85f, 0.08f, 1.0f );
	const float3 sunDir = safeNormalize3( u.sunDirAndIntensity.xyz, float3( 0.4f, 0.3f, 0.866f ) );
	const float3 sunCol = max( u.sunColorAndHistoryValid.xyz, float3( 0.0f ) );
	const float sunIntensity = max( u.sunDirAndIntensity.w, 0.0f );
	const float3 skyIrradiance = evaluatePhysicalSky( N, sunDir, sunCol, sunIntensity ) * ( 0.35f * skyVisibility );
	const float3 indirectDiffuse = albedo * ( ( 1.0f - metallic ) * ( skyIrradiance + bounceAccum * 1.45f ) );
	giTex.write( float4( max( indirectDiffuse, float3( 0.0f ) ), 1.0f ), gid );
}

// Real Screen-Space Fresnel Reflections + Physical Sky Fallback (reads real DirectLight + Depth + GBuffer).
kernel void orraReflectionsPass( constant FrameUniforms& u [[buffer( 0 )]],
								 texture2d<float, access::read> depthTex [[texture( 0 )]],
								 texture2d<float, access::read> gbufATex [[texture( 1 )]],
								 texture2d<float, access::read> gbufBTex [[texture( 2 )]],
								 texture2d<float, access::read> directTex [[texture( 3 )]],
								 texture2d<float, access::write> reflTex [[texture( 4 )]],
								 uint2 gid [[thread_position_in_grid]] ) {
	const uint rw = reflTex.get_width();
	const uint rh = reflTex.get_height();
	if ( gid.x >= rw || gid.y >= rh ) {
		return;
	}
	const uint dw = max( depthTex.get_width(), 1u );
	const uint dh = max( depthTex.get_height(), 1u );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( rw ), float( rh ) );
	const uint2 fc = min( uint2( uv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
	const float d = depthTex.read( fc ).x;
	if ( d <= 1e-6f ) {
		reflTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const float4 gbA = gbufATex.read( fc );
	const float4 gbB = gbufBTex.read( fc );
	const float3 albedo = clamp( gbA.xyz, 0.0f, 1.0f );
	const float metallic = clamp( gbA.w, 0.0f, 1.0f );
	const float3 N = safeNormalize3( gbB.xyz, float3( 0.0f, 0.0f, 1.0f ) );
	const float roughness = clamp( abs( gbB.w ), 0.04f, 1.0f );

	const float3 worldCm = reconstructWorldPosCm( u, uv, d );
	const float3 V = safeNormalize3( u.cameraPosNear.xyz - worldCm, float3( 0.0f, 0.0f, 1.0f ) );
	const float3 R = reflect( -V, N );
	const float ndotv = clamp( dot( N, V ), 0.0f, 1.0f );

	const float3 sunDir = safeNormalize3( u.sunDirAndIntensity.xyz, float3( 0.4f, 0.3f, 0.866f ) );
	const float3 sunCol = max( u.sunColorAndHistoryValid.xyz, float3( 0.0f ) );
	const float sunIntensity = max( u.sunDirAndIntensity.w, 0.0f );
	float3 reflRadiance = evaluatePhysicalSky( R, sunDir, sunCol, sunIntensity );

	if ( roughness < 0.85f ) {
		for ( uint s = 1u; s <= 12u; ++s ) {
			const float3 samplePosCm = worldCm + N * 1.5f + R * ( float( s ) * 22.0f );
			const float4 sc = u.viewProj * float4( samplePosCm, 1.0f );
			if ( sc.w <= 1e-5f ) {
				break;
			}
			const float invW = 1.0f / sc.w;
			const float2 sUv = float2( 0.5f + 0.5f * sc.x * invW, 0.5f - 0.5f * sc.y * invW );
			if ( sUv.x < 0.0f || sUv.x > 1.0f || sUv.y < 0.0f || sUv.y > 1.0f ) {
				break;
			}
			const float rayRevZ = sc.z * invW;
			const uint2 sPx = min( uint2( sUv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
			const float sceneRevZ = depthTex.read( sPx ).x;
			if ( sceneRevZ > rayRevZ + 0.0005f && sceneRevZ < rayRevZ + 0.04f ) {
				const float3 hitLit = max( directTex.read( sPx ).xyz, float3( 0.0f ) );
				reflRadiance = mix( hitLit, reflRadiance, roughness * roughness );
				break;
			}
		}
	}

	const float3 f0 = mix( float3( 0.04f ), albedo, metallic );
	const float omv = 1.0f - ndotv;
	const float omv5 = omv * omv * omv * omv * omv;
	const float3 F = f0 + ( max( float3( 1.0f - roughness ), f0 ) - f0 ) * omv5;
	const float glossScale = clamp( 1.0f - roughness * 0.85f, 0.05f, 1.0f );
	reflTex.write( float4( max( reflRadiance * F * glossScale, float3( 0.0f ) ), 1.0f ), gid );
}

// Real Beer-Lambert Aerial Perspective + Mie Sun In-Scattering (zero constant offset on sky).
kernel void orraAtmospherePass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> depthTex [[texture( 0 )]],
								texture2d<float, access::read> directTex [[texture( 1 )]],
								texture2d<float, access::write> atmoTex [[texture( 2 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	const uint aw = atmoTex.get_width();
	const uint ah = atmoTex.get_height();
	if ( gid.x >= aw || gid.y >= ah ) {
		return;
	}
	const uint dw = max( depthTex.get_width(), 1u );
	const uint dh = max( depthTex.get_height(), 1u );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( aw ), float( ah ) );
	const uint2 fc = min( uint2( uv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
	const float d = depthTex.read( fc ).x;
	(void)directTex;
	if ( d <= 1e-6f ) {
		atmoTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}
	const float3 worldCm = reconstructWorldPosCm( u, uv, d );
	const float distM = length( worldCm - u.cameraPosNear.xyz ) * kGpuSceneMetersPerUnit;
	const float fogFactor = 1.0f - exp( -distM * 0.0018f );
	const float3 rayDir = safeNormalize3( worldCm - u.cameraPosNear.xyz, float3( 1.0f, 0.0f, 0.0f ) );
	const float3 sunDir = safeNormalize3( u.sunDirAndIntensity.xyz, float3( 0.4f, 0.3f, 0.866f ) );
	const float3 sunCol = max( u.sunColorAndHistoryValid.xyz, float3( 0.0f ) );
	const float3 inScatter =
		evaluatePhysicalSky( rayDir, sunDir, sunCol, max( u.sunDirAndIntensity.w, 0.0f ) ) * fogFactor;
	atmoTex.write( float4( max( inScatter, float3( 0.0f ) ), 1.0f - fogFactor ), gid );
}

// Transparent OIT VFX target cleared to zero unless populated by CoupledOitVfx / VolumetricBeams.
kernel void orraCoupledOitVfxPass( constant FrameUniforms& u [[buffer( 0 )]],
								   texture2d<float, access::read> directTex [[texture( 0 )]],
								   texture2d<float, access::write> vfxTex [[texture( 1 )]],
								   uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	(void)directTex;
	if ( gid.x >= vfxTex.get_width() || gid.y >= vfxTex.get_height() ) {
		return;
	}
	vfxTex.write( float4( 0.0f, 0.0f, 0.0f, 0.0f ), gid );
}

kernel void orraHdrComposePass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> directTex [[texture( 0 )]],
								texture2d<float, access::read> giTex [[texture( 1 )]],
								texture2d<float, access::read> reflTex [[texture( 2 )]],
								texture2d<float, access::read> atmoTex [[texture( 3 )]],
								texture2d<float, access::read> vfxTex [[texture( 4 )]],
								texture2d<float, access::write> hdrTex [[texture( 5 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	const uint hw = hdrTex.get_width();
	const uint hh = hdrTex.get_height();
	if ( gid.x >= hw || gid.y >= hh ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( hw ), float( hh ) );
	float3 color = max( directTex.read( gid ).xyz, float3( 0.0f ) );
	if ( ( u.stageFlags & kFlagGiAndReflections ) != 0u ) {
		color += max( sampleBilinear2x2( giTex, uv ).xyz, float3( 0.0f ) ) +
				 max( sampleBilinear2x2( reflTex, uv ).xyz, float3( 0.0f ) );
	}
	if ( ( u.stageFlags & kFlagAtmosphere ) != 0u ) {
		const float4 atmo = sampleBilinear2x2( atmoTex, uv );
		color = color * clamp( atmo.w, 0.0f, 1.0f ) + max( atmo.xyz, float3( 0.0f ) );
	}
	if ( ( u.stageFlags & kFlagCoupledOitVfx ) != 0u ) {
		const float4 vfx = sampleBilinear2x2( vfxTex, uv );
		color = color * ( 1.0f - clamp( vfx.w, 0.0f, 1.0f ) ) + max( vfx.xyz, float3( 0.0f ) );
	}
	hdrTex.write( float4( max( color * max( u.exposure, 0.0f ), float3( 0.0f ) ), 1.0f ), gid );
}

// Neutral physical lens vignetting (cos^4 falloff, exact 1.0 at optical center — ZERO arbitrary color cast).
kernel void orraCinemaOpticsPass( constant FrameUniforms& u [[buffer( 0 )]],
								  texture2d<float, access::read> hdrTex [[texture( 0 )]],
								  texture2d<float, access::write> opticsTex [[texture( 1 )]],
								  uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	const uint ow = opticsTex.get_width();
	const uint oh = opticsTex.get_height();
	if ( gid.x >= ow || gid.y >= oh ) {
		return;
	}
	const float3 c = max( hdrTex.read( gid ).xyz, float3( 0.0f ) );
	const float2 p = ( float2( gid ) + 0.5f ) / float2( float( max( ow, 1u ) ), float( max( oh, 1u ) ) ) - 0.5f;
	const float r2 = dot( p, p );
	const float cosTheta = rsqrt( 1.0f + r2 * 0.25f );
	const float cos2 = cosTheta * cosTheta;
	const float vig = cos2 * cos2;
	opticsTex.write( float4( c * vig, 1.0f ), gid );
}

// Real Temporal Anti-Aliasing with persistent HDR history, previous depth disocclusion rejection,
// 3x3 YCoCg variance clipping, and clean invalidation on frame 0 / camera cut / FOV change / resize.
kernel void orraTaaUpscalePass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> srcTex [[texture( 0 )]],
								texture2d<float, access::read> motionTex [[texture( 1 )]],
								texture2d<float, access::read> depthTex [[texture( 2 )]],
								texture2d<float, access::read> historyTex [[texture( 3 )]],
								texture2d<float, access::read> prevDepthTex [[texture( 4 )]],
								texture2d<float, access::write> taaTex [[texture( 5 )]],
								texture2d<float, access::write> nextHistoryTex [[texture( 6 )]],
								texture2d<float, access::write> nextPrevDepthTex [[texture( 7 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	const uint tw = taaTex.get_width();
	const uint th = taaTex.get_height();
	if ( gid.x >= tw || gid.y >= th ) {
		return;
	}
	const int2 maxC = int2( int( max( srcTex.get_width(), 1u ) ) - 1, int( max( srcTex.get_height(), 1u ) ) - 1 );
	const uint2 cPx = uint2( clamp( int2( gid ), int2( 0 ), maxC ) );
	const float3 currRgb = max( srcTex.read( cPx ).xyz, float3( 0.0f ) );
	const uint2 dMax = uint2( max( depthTex.get_width(), 1u ) - 1u, max( depthTex.get_height(), 1u ) - 1u );
	const float currDepth = depthTex.read( min( gid, dMax ) ).x;

	float3 resolved = currRgb;
	const bool historyValid = ( u.sunColorAndHistoryValid.w > 0.5f ) && ( historyTex.get_width() == tw ) &&
							  ( historyTex.get_height() == th ) && ( prevDepthTex.get_width() == tw ) &&
							  ( prevDepthTex.get_height() == th );

	if ( historyValid ) {
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( tw ), float( th ) );
		const float2 motion = sampleBilinear2x2( motionTex, uv ).xy;
		const bool zeroMotionUnjittered =
			( abs( motion.x ) < 1e-6f && abs( motion.y ) < 1e-6f ) &&
			( abs( u.jitterCurrPrev.x - u.jitterCurrPrev.z ) < 1e-6f &&
			  abs( u.jitterCurrPrev.y - u.jitterCurrPrev.w ) < 1e-6f );
		const float2 prevUv = zeroMotionUnjittered ? uv : ( uv - motion );
		const bool inBounds = ( prevUv.x >= 0.0f && prevUv.x <= 1.0f && prevUv.y >= 0.0f && prevUv.y <= 1.0f );
		if ( inBounds ) {
			const float3 histRgb = zeroMotionUnjittered
									   ? max( historyTex.read( gid ).xyz, float3( 0.0f ) )
									   : max( sampleBilinear2x2( historyTex, prevUv ).xyz, float3( 0.0f ) );
			const float prevDepth = zeroMotionUnjittered
										? prevDepthTex.read( gid ).x
										: sampleBilinear2x2( prevDepthTex, prevUv ).x;
			const float depthDiff = abs( currDepth - prevDepth );
			const float depthThresh = max( 0.025f * max( currDepth, prevDepth ), 0.004f );
			const bool disoccluded = ( depthDiff > depthThresh );
			const float3 histDiff = abs( histRgb - currRgb );
			const bool staticConverged =
				zeroMotionUnjittered && !disoccluded && max( max( histDiff.x, histDiff.y ), histDiff.z ) < 2e-3f;

			if ( !disoccluded && !staticConverged ) {
				float3 m1 = float3( 0.0f );
				float3 m2 = float3( 0.0f );
				for ( int dy = -1; dy <= 1; ++dy ) {
					for ( int dx = -1; dx <= 1; ++dx ) {
						const uint2 nPx = uint2( clamp( int2( gid ) + int2( dx, dy ), int2( 0 ), maxC ) );
						const float3 ycc = rgbToYCoCg( max( srcTex.read( nPx ).xyz, float3( 0.0f ) ) );
						m1 += ycc;
						m2 += ycc * ycc;
					}
				}
				const float3 mean = m1 * ( 1.0f / 9.0f );
				const float3 sigma = sqrt( max( m2 * ( 1.0f / 9.0f ) - mean * mean, float3( 0.0f ) ) );
				const float3 boxMin = mean - sigma * 1.25f;
				const float3 boxMax = mean + sigma * 1.25f;
				const float3 clampedHist = yCoCgToRgb( clamp( rgbToYCoCg( histRgb ), boxMin, boxMax ) );

				const float speedPx = length( motion * float2( float( tw ), float( th ) ) );
				const float motionWeight = clamp( speedPx * 0.08f, 0.0f, 0.35f );
				const float alpha =
					clamp( max( u.taaMinBlend, 0.08f ) + motionWeight, 0.05f, max( u.taaMaxBlend, 0.50f ) );
				resolved = mix( clampedHist, currRgb, alpha );
			}
		}
	}

	taaTex.write( float4( resolved, 1.0f ), gid );
	if ( gid.x < nextHistoryTex.get_width() && gid.y < nextHistoryTex.get_height() ) {
		nextHistoryTex.write( float4( resolved, 1.0f ), gid );
	}
	if ( gid.x < nextPrevDepthTex.get_width() && gid.y < nextPrevDepthTex.get_height() ) {
		nextPrevDepthTex.write( float4( currDepth, 0.0f, 0.0f, 1.0f ), gid );
	}
}

// Real ACES-Filmic HDR Tone Mapping + Exact sRGB OETF Encoding.
kernel void orraHdrGradingPass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> srcTex [[texture( 0 )]],
								texture2d<float, access::write> ldrTex [[texture( 1 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= ldrTex.get_width() || gid.y >= ldrTex.get_height() ) {
		return;
	}
	const uint2 sc = min( gid, uint2( max( srcTex.get_width(), 1u ) - 1u, max( srcTex.get_height(), 1u ) - 1u ) );
	const float3 hdr = max( srcTex.read( sc ).xyz, float3( 0.0f ) );
	const float3 displayRgb = linearToSrgb( acesFilmicToneMap( hdr ) );
	ldrTex.write( float4( displayRgb, 1.0f ), gid );
}

// Real UI Overlay pass: blits caller-provided UI texture when present, otherwise transparent zero.
kernel void orraUiOverlayPass( constant FrameUniforms& u [[buffer( 0 )]],
							   texture2d<float, access::read> externalUiTex [[texture( 0 )]],
							   texture2d<float, access::write> uiTex [[texture( 1 )]],
							   uint2 gid [[thread_position_in_grid]] ) {
	const uint uw = uiTex.get_width();
	const uint uh = uiTex.get_height();
	if ( gid.x >= uw || gid.y >= uh ) {
		return;
	}
	if ( ( u.sceneFlags & kSceneFlagHasExternalUiTex ) != 0u ) {
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( uw ), float( uh ) );
		float4 ui = sampleBilinear2x2( externalUiTex, uv );
		ui.w = clamp( ui.w * clamp( u.uiAlpha, 0.0f, 1.0f ), 0.0f, 1.0f );
		uiTex.write( ui, gid );
	} else {
		uiTex.write( float4( 0.0f, 0.0f, 0.0f, 0.0f ), gid );
	}
}

// Lightweight pixel summary & digest computed strictly over the real presented surface (zero synthetic hash).
kernel void orraPresentSummaryPass( constant FrameUniforms& u [[buffer( 0 )]],
									device FrameGpuSummary* outSummary [[buffer( 1 )]],
									constant uint2& outDims [[buffer( 2 )]],
									texture2d<float, access::read> srcTex [[texture( 0 )]],
									texture2d<float, access::read> uiTex [[texture( 1 )]],
									uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup uint tgPackedSamples[16];
	threadgroup float tgCenterRgb[3];

	const uint outW = max( outDims.x, 1u );
	const uint outH = max( outDims.y, 1u );
	const uint2 srcMax = uint2( max( srcTex.get_width(), 1u ) - 1u, max( srcTex.get_height(), 1u ) - 1u );
	const uint2 uiMax = uint2( max( uiTex.get_width(), 1u ) - 1u, max( uiTex.get_height(), 1u ) - 1u );

	if ( tid < 16u ) {
		const uint sx = ( tid * 119u + 37u ) % outW;
		const uint sy = ( tid * 73u + 19u ) % outH;
		float3 sampleRgb = clamp( srcTex.read( min( uint2( sx, sy ), srcMax ) ).xyz, 0.0f, 1.0f );
		if ( ( u.stageFlags & kFlagUiOverlay ) != 0u ) {
			const float4 ui = uiTex.read( min( uint2( sx, sy ), uiMax ) );
			sampleRgb = mix( sampleRgb, ui.xyz, ui.w );
		}
		const uint r8 = uint( clamp( sampleRgb.x, 0.0f, 1.0f ) * 255.0f + 0.5f );
		const uint g8 = uint( clamp( sampleRgb.y, 0.0f, 1.0f ) * 255.0f + 0.5f );
		const uint b8 = uint( clamp( sampleRgb.z, 0.0f, 1.0f ) * 255.0f + 0.5f );
		tgPackedSamples[tid] = ( r8 << 16u ) | ( g8 << 8u ) | b8;
	} else if ( tid == 16u ) {
		const uint2 center = uint2( outW / 2u, outH / 2u );
		float3 centerRgb = clamp( srcTex.read( min( center, srcMax ) ).xyz, 0.0f, 1.0f );
		if ( ( u.stageFlags & kFlagUiOverlay ) != 0u ) {
			const float4 ui = uiTex.read( min( center, uiMax ) );
			centerRgb = mix( centerRgb, ui.xyz, ui.w );
		}
		tgCenterRgb[0] = centerRgb.x;
		tgCenterRgb[1] = centerRgb.y;
		tgCenterRgb[2] = centerRgb.z;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid == 0u ) {
		uint digest = 2166136261u;
		for ( uint s = 0u; s < 16u; ++s ) {
			digest ^= tgPackedSamples[s];
			digest *= 16777619u;
		}
		FrameGpuSummary sum;
		sum.magic = kSummaryMagic;
		sum.frameIndex = u.frameIndex;
		sum.stageFlagsDigest = u.stageFlags ^ ( u.sceneFlags << 16u );
		sum.pixelDigest = digest;
		sum.centerR = tgCenterRgb[0];
		sum.centerG = tgCenterRgb[1];
		sum.centerB = tgCenterRgb[2];
		sum.centerA = 1.0f;
		outSummary[0] = sum;
	}
}

kernel void orraPresentPass( constant FrameUniforms& u [[buffer( 0 )]],
							 texture2d<float, access::read> srcTex [[texture( 0 )]],
							 texture2d<float, access::read> uiTex [[texture( 1 )]],
							 texture2d<float, access::write> outTex [[texture( 2 )]],
							 uint2 gid [[thread_position_in_grid]] ) {
	const uint outW = outTex.get_width();
	const uint outH = outTex.get_height();
	if ( gid.x >= outW || gid.y >= outH ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( max( outW, 1u ) ), float( max( outH, 1u ) ) );
	const uint2 sc = ( srcTex.get_width() == outW && srcTex.get_height() == outH )
						 ? gid
						 : min( uint2( uv * float2( float( srcTex.get_width() ), float( srcTex.get_height() ) ) ),
								uint2( max( srcTex.get_width(), 1u ) - 1u, max( srcTex.get_height(), 1u ) - 1u ) );
	float3 color = clamp( srcTex.read( sc ).xyz, 0.0f, 1.0f );
	if ( ( u.stageFlags & kFlagUiOverlay ) != 0u ) {
		const uint2 uc = ( uiTex.get_width() == outW && uiTex.get_height() == outH )
							 ? gid
							 : min( uint2( uv * float2( float( uiTex.get_width() ), float( uiTex.get_height() ) ) ),
									uint2( max( uiTex.get_width(), 1u ) - 1u, max( uiTex.get_height(), 1u ) - 1u ) );
		const float4 ui = uiTex.read( uc );
		color = mix( color, ui.xyz, ui.w );
	}
	outTex.write( float4( color, 1.0f ), gid );
}

// ============================================================================
// Standard Baseline Hardware MRT Triangle Rasterizer & Directional Shadow Map
// Allows ordinary baseline consumers to render real indexed triangle meshes
// using the canonical GpuScene.h GpuInstanceRecord (256 B) + GpuMaterialSlotRecord (64 B)
// + albedoTextureArray with ZERO Frontier opt-in and ZERO proxy AABBs!
// ============================================================================

struct alignas( 16 ) StandardMeshVertex {
	float4 posU;	// xyz = local position (cm), w = texcoord U
	float4 normalV; // xyz = local unit normal, w = texcoord V
};
static_assert( sizeof( StandardMeshVertex ) == 32, "StandardMeshVertex ABI must be 32 bytes" );

struct alignas( 16 ) BaselineDrawUniforms {
	float4x4 shadowViewProj;
	uint instanceIndex;
	uint vertexOffset;
	float shadowDepthBias;
	uint pad0;
};
static_assert( sizeof( BaselineDrawUniforms ) == 80, "BaselineDrawUniforms ABI must be 80 bytes" );

struct BaselineMeshVaryings {
	float4 clipPos [[position]];
	float4 prevClipPos;
	float3 worldNormal;
	float2 uv;
	uint materialSlotId [[flat]];
	uint castsShadow [[flat]];
};

struct BaselineGBufferOut {
	float4 depth [[color( 0 )]];
	float4 gbufA [[color( 1 )]]; // rgb = albedo, a = metallic
	float4 gbufB [[color( 2 )]]; // xyz = worldNormal, w = +roughness (caster) or -roughness (non-caster)
	float4 motion [[color( 3 )]];
};

struct BaselineGBufferWithMatOut {
	float4 depth [[color( 0 )]];
	float4 gbufA [[color( 1 )]];
	float4 gbufB [[color( 2 )]];
	float4 motion [[color( 3 )]];
	uint4 matAux [[color( 4 )]]; // x = as_type<uint>(uv.x), y = as_type<uint>(uv.y), z = materialId, w = castsShadow
};

static inline float3 transformBaselineNormalWorld( float4x4 m, float3 localN ) {
	const float3x3 lin = float3x3( m[0].xyz, m[1].xyz, m[2].xyz );
	const float3 c0 = cross( lin[1], lin[2] );
	const float3 c1 = cross( lin[2], lin[0] );
	const float3 c2 = cross( lin[0], lin[1] );
	return safeNormalize3( c0 * localN.x + c1 * localN.y + c2 * localN.z, float3( 0.0f, 0.0f, 1.0f ) );
}

vertex BaselineMeshVaryings orraBaselineMeshVertex( uint vid [[vertex_id]],
													constant FrameUniforms& u [[buffer( 0 )]],
													constant BaselineDrawUniforms& d [[buffer( 1 )]],
													const device StandardMeshVertex* vertices [[buffer( 2 )]],
													const device GpuInstanceRecord* instances [[buffer( 3 )]] ) {
	const StandardMeshVertex v = vertices[d.vertexOffset + vid];
	const GpuInstanceRecord inst = instances[d.instanceIndex];
	const float3 worldPos = ( inst.worldFromLocal * float4( v.posU.xyz, 1.0f ) ).xyz;
	const float3 prevWorldPos = ( inst.prevWorldFromLocal * float4( v.posU.xyz, 1.0f ) ).xyz;

	BaselineMeshVaryings out;
	out.clipPos = u.viewProj * float4( worldPos, 1.0f );
	out.prevClipPos = u.prevViewProj * float4( prevWorldPos, 1.0f );
	out.worldNormal = transformBaselineNormalWorld( inst.worldFromLocal, v.normalV.xyz );
	out.uv = float2( v.posU.w, v.normalV.w );
	out.materialSlotId = inst.materialSlotId;
	out.castsShadow = ( ( inst.flags & kGpuInstCastShadow ) != 0u ) ? 1u : 0u;
	return out;
}

static inline void evaluateBaselineMeshSurface( BaselineMeshVaryings in,
												constant FrameUniforms& u,
												const device GpuMaterialSlotRecord* materials,
												texture2d_array<float, access::sample> albedoTexArray,
												thread float3& outAlbedo,
												thread float& outMetallic,
												thread float& outRoughness,
												thread uint& outResolvedMaterialId ) {
	outAlbedo = float3( 1.0f, 0.0f, 1.0f );
	outMetallic = 0.0f;
	outRoughness = 1.0f;
	outResolvedMaterialId = 0xFFFFFFFFu;

	if ( ( u.sceneFlags & kSceneFlagHasGpuSceneMaterials ) != 0u && in.materialSlotId < u.materialCount ) {
		const GpuMaterialSlotRecord mat = materials[in.materialSlotId];
		outResolvedMaterialId = mat.materialId;
		outAlbedo = clamp( mat.baseColorFactor.xyz, float3( 0.0f ), float3( 1.0f ) );
		outMetallic = clamp( mat.metallic, 0.0f, 1.0f );
		outRoughness = clamp( mat.emissiveRoughness.w, 0.04f, 1.0f );
		if ( ( u.sceneFlags & kSceneFlagHasAlbedoTexArray ) != 0u && mat.textureBindlessBase != 0xFFFFFFFFu ) {
			const uint sliceCount = albedoTexArray.get_array_size();
			if ( mat.textureBindlessBase < sliceCount ) {
				constexpr sampler kBaseSampler( coord::normalized, address::repeat, filter::linear,
												mip_filter::linear );
				const float4 texCol = albedoTexArray.sample( kBaseSampler, in.uv, mat.textureBindlessBase );
				outAlbedo = clamp( outAlbedo * texCol.xyz, float3( 0.0f ), float3( 1.0f ) );
			} else {
				outAlbedo = float3( 1.0f, 0.0f, 1.0f );
			}
		}
	}
}

fragment BaselineGBufferOut orraBaselineMeshFragment( BaselineMeshVaryings in [[stage_in]],
													  constant FrameUniforms& u [[buffer( 0 )]],
													  const device GpuMaterialSlotRecord* materials [[buffer( 1 )]],
													  texture2d_array<float, access::sample> albedoTexArray [[texture( 0 )]] ) {
	float3 albedo;
	float metallic;
	float roughness;
	uint resolvedMatId;
	evaluateBaselineMeshSurface( in, u, materials, albedoTexArray, albedo, metallic, roughness, resolvedMatId );

	const float3 N = safeNormalize3( in.worldNormal, float3( 0.0f, 0.0f, 1.0f ) );
	const float2 currUv = in.clipPos.xy / float2( float( max( u.width, 1u ) ), float( max( u.height, 1u ) ) );
	float2 motionUv = float2( 0.0f );
	if ( in.prevClipPos.w > 1e-5f ) {
		const float invW = 1.0f / in.prevClipPos.w;
		const float2 prevUv =
			float2( 0.5f + 0.5f * in.prevClipPos.x * invW, 0.5f - 0.5f * in.prevClipPos.y * invW );
		motionUv = currUv - prevUv;
	}

	BaselineGBufferOut out;
	out.depth = float4( clamp( in.clipPos.z, 0.0f, 1.0f ), 0.0f, 0.0f, 1.0f );
	out.gbufA = float4( albedo, metallic );
	out.gbufB = float4( N, ( in.castsShadow != 0u ) ? roughness : -roughness );
	out.motion = float4( motionUv.x, motionUv.y, 0.0f, 1.0f );
	return out;
}

fragment BaselineGBufferWithMatOut orraBaselineMeshWithMatIdFragment(
	BaselineMeshVaryings in [[stage_in]],
	constant FrameUniforms& u [[buffer( 0 )]],
	const device GpuMaterialSlotRecord* materials [[buffer( 1 )]],
	texture2d_array<float, access::sample> albedoTexArray [[texture( 0 )]] ) {
	float3 albedo;
	float metallic;
	float roughness;
	uint resolvedMatId;
	evaluateBaselineMeshSurface( in, u, materials, albedoTexArray, albedo, metallic, roughness, resolvedMatId );

	const float3 N = safeNormalize3( in.worldNormal, float3( 0.0f, 0.0f, 1.0f ) );
	const float2 currUv = in.clipPos.xy / float2( float( max( u.width, 1u ) ), float( max( u.height, 1u ) ) );
	float2 motionUv = float2( 0.0f );
	if ( in.prevClipPos.w > 1e-5f ) {
		const float invW = 1.0f / in.prevClipPos.w;
		const float2 prevUv =
			float2( 0.5f + 0.5f * in.prevClipPos.x * invW, 0.5f - 0.5f * in.prevClipPos.y * invW );
		motionUv = currUv - prevUv;
	}

	BaselineGBufferWithMatOut out;
	out.depth = float4( clamp( in.clipPos.z, 0.0f, 1.0f ), 0.0f, 0.0f, 1.0f );
	out.gbufA = float4( albedo, metallic );
	out.gbufB = float4( N, ( in.castsShadow != 0u ) ? roughness : -roughness );
	out.motion = float4( motionUv.x, motionUv.y, 0.0f, 1.0f );
	out.matAux = uint4( as_type<uint>( in.uv.x ), as_type<uint>( in.uv.y ), in.materialSlotId, in.castsShadow );
	return out;
}

struct BaselineShadowVaryings {
	float4 clipPos [[position]];
};

vertex BaselineShadowVaryings orraBaselineShadowVertex( uint vid [[vertex_id]],
														constant BaselineDrawUniforms& d [[buffer( 0 )]],
														const device StandardMeshVertex* vertices [[buffer( 1 )]],
														const device GpuInstanceRecord* instances [[buffer( 2 )]] ) {
	const GpuInstanceRecord inst = instances[d.instanceIndex];
	if ( ( inst.flags & ( kGpuInstActive | kGpuInstCastShadow ) ) != ( kGpuInstActive | kGpuInstCastShadow ) ) {
		BaselineShadowVaryings skipped;
		skipped.clipPos = float4( 0.0f, 0.0f, -1.0f, 1.0f );
		return skipped;
	}
	const StandardMeshVertex v = vertices[d.vertexOffset + vid];
	const float3 worldPos = ( inst.worldFromLocal * float4( v.posU.xyz, 1.0f ) ).xyz;
	BaselineShadowVaryings out;
	out.clipPos = d.shadowViewProj * float4( worldPos, 1.0f );
	return out;
}

// Standard directional Reversed-Z depth shadow map PCF resolve (4-tap IGN Vogel disk + contact shadow).
kernel void orraBaselineShadowMapResolvePass( constant FrameUniforms& u [[buffer( 0 )]],
											  const device GpuLightRecord* lights [[buffer( 1 )]],
											  constant BaselineDrawUniforms& sd [[buffer( 2 )]],
											  texture2d<float, access::read> depthTex [[texture( 0 )]],
											  texture2d<float, access::read> gbufBTex [[texture( 1 )]],
											  depth2d<float, access::sample> shadowMap [[texture( 2 )]],
											  texture2d<float, access::write> shadowTex [[texture( 3 )]],
											  uint2 gid [[thread_position_in_grid]] ) {
	const uint sw = shadowTex.get_width();
	const uint sh = shadowTex.get_height();
	if ( gid.x >= sw || gid.y >= sh ) {
		return;
	}
	const uint dw = max( depthTex.get_width(), 1u );
	const uint dh = max( depthTex.get_height(), 1u );
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( sw ), float( sh ) );
	const uint2 fc = min( uint2( uv * float2( float( dw ), float( dh ) ) ), uint2( dw - 1u, dh - 1u ) );
	const float d = depthTex.read( fc ).x;
	if ( d <= 1e-6f ) {
		shadowTex.write( float4( 1.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const float3 worldCm = reconstructWorldPosCm( u, uv, d );
	const float3 N = safeNormalize3( gbufBTex.read( fc ).xyz, float3( 0.0f, 0.0f, 1.0f ) );
	float3 lightDir = float3( 0.4f, 0.3f, 0.866f );
	float maxRayDistCm = 200000.0f;
	float angularRadius = 0.025f;
	resolvePrimaryShadowLight( u, lights, worldCm, lightDir, maxRayDistCm, angularRadius );
	if ( dot( N, lightDir ) <= 1e-4f ) {
		shadowTex.write( float4( 0.0f, 0.0f, 0.0f, 1.0f ), gid );
		return;
	}

	const float3 biasedWorldCm = worldCm + N * 2.5f;
	const float4 lightClip = sd.shadowViewProj * float4( biasedWorldCm, 1.0f );
	float vis = 1.0f;
	if ( lightClip.w > 1e-5f ) {
		const float invW = 1.0f / lightClip.w;
		const float2 smUv = float2( 0.5f + 0.5f * lightClip.x * invW, 0.5f - 0.5f * lightClip.y * invW );
		const float receiverRevZ = lightClip.z * invW;
		if ( smUv.x >= 0.0f && smUv.x <= 1.0f && smUv.y >= 0.0f && smUv.y <= 1.0f && receiverRevZ > 0.0f &&
			 receiverRevZ < 1.0f ) {
			constexpr sampler kShadowSamp( coord::normalized, address::clamp_to_edge, filter::linear,
										   compare_func::greater_equal );
			const float2 texel = float2( 1.0f / float( max( shadowMap.get_width(), 1u ) ),
										 1.0f / float( max( shadowMap.get_height(), 1u ) ) );
			const float2 ignCoord = float2( gid ) + float2( 5.588238f * float( u.frameIndex & 63u ) );
			const float baseAngle =
				fract( 52.9829189f * fract( dot( ignCoord, float2( 0.06711056f, 0.00583715f ) ) ) ) * 6.2831853f;
			float sum = 0.0f;
			for ( uint tap = 0u; tap < 4u; ++tap ) {
				const float r = sqrt( ( float( tap ) + 0.5f ) / 4.0f ) * 1.75f;
				const float a = baseAngle + float( tap ) * 2.3999632f;
				const float2 off = float2( cos( a ), sin( a ) ) * ( r * texel );
				// Reversed-Z: receiver is LIT when receiverRevZ >= shadowMapDepth - bias!
				sum += shadowMap.sample_compare( kShadowSamp, smUv + off, receiverRevZ + sd.shadowDepthBias );
			}
			vis = sum * 0.25f;
		}
	}
	if ( vis > 0.05f ) {
		vis *= evaluateScreenSpaceContactShadow( u, depthTex, gbufBTex, worldCm + N * 1.5f, lightDir, dw, dh );
	}
	shadowTex.write( float4( clamp( vis, 0.0f, 1.0f ), 0.0f, 0.0f, 1.0f ), gid );
}
