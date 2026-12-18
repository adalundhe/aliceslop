// ============================================================================
// ILM StageCraft Curved Cylindrical LED Volume, Overhead "Chicken Coop"
// Ceiling Softbox, Camera-Tracked Inner Frustum, Virtual Gaffer Cards &
// 2D Hierarchical Warp-MIP Importance Sampler (Metal 3.1 Compute Kernels)
// ============================================================================

#ifndef ORRA_RENDER_LIGHTING_CINEMA_FRONTIER_STAGE_CRAFT_LED_VOLUME_H
#include "StageCraftLedVolume.h"
#endif

using namespace metal;
using namespace engine::render::lighting::cinema_frontier;

namespace stage_detail {

inline uint32_t wangHash( uint32_t x ) {
	x = ( x ^ 61u ) ^ ( x >> 16u );
	x *= 9u;
	x = x ^ ( x >> 4u );
	x *= 0x27d4eb2du;
	x = x ^ ( x >> 15u );
	return x;
}

inline float hashToFloat01( uint32_t h ) {
	return float( h >> 8u ) * ( 1.0f / 16777216.0f );
}

// Low-discrepancy R2 quasi-random sequence with Cranley-Patterson shift.
inline float2 r2Sample( uint32_t idx, float2 shift ) {
	constexpr float kG1 = 0.7548776662466927f;
	constexpr float kG2 = 0.5698402909980532f;
	return fract( shift + float2( float( idx ) * kG1, float( idx ) * kG2 ) );
}

// Compute cylindrical/ceiling intersection from stage center for a unit dome direction.
inline uint32_t classifyDomeDirection( float3 dir, constant StageCraftUniforms& u, thread float3& outHitPt,
									   thread float& outWallAz, thread float& outWallElev01,
									   thread float2& outCeilUvNorm ) {
	const float3 origin = u.stageOriginRadius.xyz;
	const float wallRadius = max( u.stageOriginRadius.w, 10.0f );
	const float wallHeight = max( u.wallGeom.x, 10.0f );
	const float halfArc = clamp( u.wallGeom.y, 0.1f, kCfPi );
	const float ceilRadius = max( u.wallGeom.z, 10.0f );
	const float zMid = origin.z + 0.5f * wallHeight;
	const float zTop = origin.z + wallHeight;

	const float horizLen = sqrt( max( dir.x * dir.x + dir.y * dir.y, 0.0f ) );
	outWallAz = atan2( dir.y, dir.x );
	outWallElev01 = 0.5f;
	outCeilUvNorm = float2( 0.0f, 0.0f );

	// Check overhead "Chicken Coop" ceiling plane z = zTop
	if ( dir.z > 1e-4f ) {
		const float tCeil = ( zTop - zMid ) / dir.z;
		const float rHit = tCeil * horizLen;
		if ( rHit <= ceilRadius ) {
			outHitPt = float3( origin.x + dir.x * tCeil, origin.y + dir.y * tCeil, zTop );
			outCeilUvNorm = float2( dir.x * tCeil / ceilRadius, dir.y * tCeil / ceilRadius );
			return kStageRegionCeiling;
		}
	}

	// Check stage floor plane z = origin.z
	if ( dir.z < -1e-4f ) {
		const float tFloor = ( origin.z - zMid ) / dir.z;
		const float rHit = tFloor * horizLen;
		if ( rHit <= wallRadius ) {
			outHitPt = float3( origin.x + dir.x * tFloor, origin.y + dir.y * tFloor, origin.z );
			return kStageRegionFloor;
		}
	}

	// Curved cylindrical LED wall of radius wallRadius and arc 2 * halfArc around +X
	const float tCyl = wallRadius / max( horizLen, 1e-5f );
	const float zCyl = zMid + dir.z * tCyl;
	outHitPt = float3( origin.x + dir.x * tCyl, origin.y + dir.y * tCyl, zCyl );
	outWallElev01 = clamp( ( zCyl - origin.z ) / wallHeight, 0.0f, 1.0f );

	if ( fabs( outWallAz ) <= halfArc && zCyl >= origin.z - 1.0f && zCyl <= zTop + 1.0f ) {
		return kStageRegionCylinderWall;
	}
	return kStageRegionOpenBay;
}

// Procedural outer ambient LED wall scenic gradient (independent from camera inner frustum!).
inline float3 evaluateOuterWallBase( float wallAzRad, float wallElev01, constant StageCraftUniforms& u ) {
	const float3 zenithTint = u.outerTintBrightness.rgb;
	const float3 horizonTint = u.outerHorizonAndFloor.rgb;
	const float brightness = max( u.outerTintBrightness.w, 0.0f );
	// Smooth cinema cyclorama vertical gradient (horizon band + upper sky wrap)
	const float hOff = ( wallElev01 - 0.35f ) * 3.2f;
	const float horizonBand = exp( -( hOff * hOff ) );
	const float azSubtle = 0.92f + 0.08f * cos( wallAzRad );
	const float3 grad = mix( zenithTint, horizonTint, 0.55f * horizonBand );
	return max( grad * ( brightness * azSubtle ), float3( 0.0f ) );
}

// Procedural overhead "Chicken Coop" softbox panel array with aluminum truss seams.
inline float3 evaluateChickenCoopCeiling( float2 ceilUvNorm, constant StageCraftUniforms& u ) {
	const float r2 = dot( ceilUvNorm, ceilUvNorm );
	if ( r2 > 1.0f ) {
		return float3( 0.0f );
	}
	// 4x4 overhead softbox panel bay grid with subtle dark truss ribs
	const float2 grid = fract( ( ceilUvNorm * 0.5f + 0.5f ) * 4.0f );
	const float seamX = smoothstep( 0.03f, 0.08f, grid.x ) * smoothstep( 0.03f, 0.08f, 1.0f - grid.x );
	const float seamY = smoothstep( 0.03f, 0.08f, grid.y ) * smoothstep( 0.03f, 0.08f, 1.0f - grid.y );
	const float panelMask = 0.25f + 0.75f * ( seamX * seamY );
	const float edgeFalloff = 1.0f - smoothstep( 0.85f, 1.0f, sqrt( r2 ) );
	return max( u.ceilingTintBrightness.rgb *
					( max( u.ceilingTintBrightness.w, 0.0f ) * panelMask * edgeFalloff ),
				float3( 0.0f ) );
}

// Procedural tracked virtual-set inner frustum scene (evaluated along exact camera ray direction).
inline float3 evaluateInnerFrustumScene( float3 rayDir, constant StageCraftUniforms& u ) {
	const float3 tint = u.innerTintBrightness.rgb;
	const float brightness = max( u.innerTintBrightness.w, 0.0f );
	const float elev = clamp( rayDir.z, -1.0f, 1.0f );
	const float az = atan2( rayDir.y, rayDir.x );

	// Crisp virtual-production horizon ridge + perspective sky/ground contrast
	const float ridgeHeight = 0.06f + 0.05f * sin( az * 3.0f + 0.4f ) + 0.025f * cos( az * 7.0f - 0.8f );
	const float skyMask = smoothstep( ridgeHeight - 0.012f, ridgeHeight + 0.012f, elev );
	const float3 skyCol = mix( float3( 1.25f, 0.96f, 0.78f ), float3( 0.42f, 0.68f, 1.15f ),
							   clamp( ( elev - ridgeHeight ) * 2.2f, 0.0f, 1.0f ) );
	const float3 groundCol = float3( 0.16f, 0.14f, 0.13f ) * ( 0.75f + 0.25f * cos( az * 12.0f ) );
	const float3 plate = mix( groundCol, skyCol, skyMask );
	return max( plate * tint * brightness, float3( 0.0f ) );
}

// Apply ordered list of Virtual Gaffer Elements onto a dome radiance sample.
inline float3 applyGafferCards( float3 baseRgb, float3 dir, uint32_t region, float wallAz, float wallElev01,
								float2 ceilUvNorm, bool forCameraView, constant StageCraftUniforms& u,
								device const LedGafferCard* cards ) {
	float3 col = baseRgb;
	const float3 domeAvg = max( u.diffuseEnvAvgRgb.rgb, float3( 0.05f ) );
	const uint32_t cardCount = u.dimsB.z;

	for ( uint32_t i = 0u; i < cardCount; ++i ) {
		const LedGafferCard c = cards[i];
		const uint32_t flags = c.meta.z;
		if ( forCameraView && ( flags & kLedCardFlagVisibleToCamera ) == 0u ) {
			continue;
		}
		if ( !forCameraView && ( flags & kLedCardFlagVisibleToLighting ) == 0u ) {
			continue;
		}
		const float mask = stageEvalGafferCardMask( c, dir, region, wallAz, wallElev01, ceilUvNorm );
		if ( mask <= 1e-5f ) {
			continue;
		}
		const uint32_t cardType = c.meta.x;
		const float strength = clamp( c.shapingParams.x, 0.0f, 1.0f );

		if ( cardType == kLedCardHdrLightCard ) {
			const float3 cardEmit =
				max( c.colorBrightness.rgb * max( c.colorBrightness.w, 0.0f ), float3( 0.0f ) );
			col = mix( col, cardEmit, mask * strength );
		} else if ( cardType == kLedCardDuvetyneBlackFlag ) {
			// Matte black Duvetyne flag cleanly cuts unwanted wall spill!
			const float cut = clamp( mask * strength, 0.0f, 0.995f );
			col *= ( 1.0f - cut );
		} else if ( cardType == kLedCardUnbleachedMuslinBounce ) {
			// Warm unbleached cotton muslin soft fill card (~3600K cotton spectral reflectance)
			const float3 unbleachedTint = float3( 1.12f, 0.94f, 0.68f );
			const float3 bounceEmit = c.colorBrightness.rgb * unbleachedTint *
									  ( max( c.colorBrightness.w, 0.0f ) + max( c.bounceAmbientDrive, 0.0f ) );
			col = col * ( 1.0f - 0.35f * mask * strength ) + bounceEmit * ( mask * strength );
		} else if ( cardType == kLedCardSilkDiffusionScrim ) {
			// Silk diffusion scrim: exact stop attenuation + spatial diffusion blend
			float transmission = 1.0f;
			float diffBlend = 0.0f;
			stageSilkParameters( uint32_t( c.shapingParams.w + 0.5f ), transmission, diffBlend );
			const float3 diffused = mix( col, domeAvg * c.colorBrightness.rgb, diffBlend );
			const float3 scrimmed = diffused * transmission;
			col = mix( col, scrimmed, mask * strength );
		}
	}
	return max( col, float3( 0.0f ) );
}

// Cook-Torrance Smith-GGX specular + Lambertian diffuse BRDF for a single incoming dome direction L.
inline void evalDomeBrdf( float3 N, float3 V, float3 L, float3 albedo, float roughness, float metallic,
						  float f0Dielectric, thread float3& outDiff, thread float3& outSpec ) {
	const float ndl = max( dot( N, L ), 0.0f );
	if ( ndl <= 1e-5f ) {
		outDiff = float3( 0.0f );
		outSpec = float3( 0.0f );
		return;
	}
	const float ndv = clamp( dot( N, V ), 1e-4f, 1.0f );
	const float3 hSum = V + L;
	const float hLenSq = dot( hSum, hSum );
	const float3 H = ( hLenSq > 1e-10f ) ? ( hSum * rsqrt( hLenSq ) ) : N;
	const float ndh = clamp( dot( N, H ), 0.0f, 1.0f );
	const float vdh = clamp( dot( V, H ), 0.0f, 1.0f );

	const float alpha = ::engine::render::microfacet::slope( roughness );
	const float a2 = alpha * alpha;
	const float D = ::engine::render::microfacet::distribution( ::engine::render::microfacet::angle( N, H, ndh ), a2 );
	const float ggxV = ndl * sqrt( max( ndv * ndv * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float ggxL = ndv * sqrt( max( ndl * ndl * ( 1.0f - a2 ) + a2, 1e-7f ) );
	const float Vis = 0.5f / ( ggxV + ggxL + 1e-6f );

	const float omv = 1.0f - vdh;
	const float fc = omv * omv * omv * omv * omv;
	const float3 f0 = mix( float3( f0Dielectric ), albedo, metallic );
	const float3 F = f0 + ( float3( 1.0f ) - f0 ) * fc;

	outDiff = ( float3( 1.0f ) - F ) * ( 1.0f - metallic ) * albedo * kCfInvPi * ndl;
	outSpec = D * Vis * F * ndl;
}

// 2D Quad-Packed Hierarchical Warp-MIP sample draw (ONE texture read per mip level!):
// Each texel at mip m holds 2x2 child weights (w00, w10, w01, w11) in RGBA16Float.
// Exact unbiased PDF: p_omega = (wLeaf / wTop) / (2 * pi^2 * sin(theta)).
inline float2 sampleHierarchicalWarpMip( texture2d<float, access::sample> quadMipTex, uint32_t W, uint32_t H,
										 uint32_t maxQuadMip, float wTop, float2 xi, thread float& outPdfUv ) {
	uint32_t px = 0u;
	uint32_t py = 0u;
	float rx = clamp( xi.x, 1e-6f, 1.0f - 1e-6f );
	float ry = clamp( xi.y, 1e-6f, 1.0f - 1e-6f );
	float wLeaf = wTop;

	const uint32_t qW = max( 1u, W >> 1u );
	const uint32_t qH = max( 1u, H >> 1u );

	for ( int m = int( maxQuadMip ); m >= 0; --m ) {
		const uint32_t um = uint32_t( m );
		const uint32_t cw = max( 1u, W >> um );
		const uint32_t ch = max( 1u, H >> um );
		const uint32_t pw = max( 1u, qW >> um );
		const uint32_t ph = max( 1u, qH >> um );
		const bool splitX = ( cw > pw );
		const bool splitY = ( ch > ph );

		const float4 q = max( quadMipTex.read( uint2( px, py ), um ), float4( 0.0f ) );

		if ( splitX && splitY ) {
			const float wL = q.x + q.z;
			const float wR = q.y + q.w;
			const float wSumX = wL + wR;
			const float pL = ( wSumX > 1e-12f ) ? ( wL / wSumX ) : 0.5f;

			float wT = q.x;
			float wB = q.z;
			if ( rx < pL ) {
				px = px * 2u;
				rx = clamp( rx / max( pL, 1e-6f ), 0.0f, 1.0f - 1e-6f );
			} else {
				px = px * 2u + 1u;
				rx = clamp( ( rx - pL ) / max( 1.0f - pL, 1e-6f ), 0.0f, 1.0f - 1e-6f );
				wT = q.y;
				wB = q.w;
			}
			const float wSumY = wT + wB;
			const float pT = ( wSumY > 1e-12f ) ? ( wT / wSumY ) : 0.5f;
			if ( ry < pT ) {
				py = py * 2u;
				ry = clamp( ry / max( pT, 1e-6f ), 0.0f, 1.0f - 1e-6f );
				wLeaf = wT;
			} else {
				py = py * 2u + 1u;
				ry = clamp( ( ry - pT ) / max( 1.0f - pT, 1e-6f ), 0.0f, 1.0f - 1e-6f );
				wLeaf = wB;
			}
		} else if ( splitX ) {
			const float w0 = q.x;
			const float w1 = q.y;
			const float p0 = ( w0 + w1 > 1e-12f ) ? ( w0 / ( w0 + w1 ) ) : 0.5f;
			if ( rx < p0 ) {
				px = px * 2u;
				rx = clamp( rx / max( p0, 1e-6f ), 0.0f, 1.0f - 1e-6f );
				wLeaf = w0;
			} else {
				px = px * 2u + 1u;
				rx = clamp( ( rx - p0 ) / max( 1.0f - p0, 1e-6f ), 0.0f, 1.0f - 1e-6f );
				wLeaf = w1;
			}
		} else if ( splitY ) {
			const float w0 = q.x;
			const float w1 = q.z;
			const float p0 = ( w0 + w1 > 1e-12f ) ? ( w0 / ( w0 + w1 ) ) : 0.5f;
			if ( ry < p0 ) {
				py = py * 2u;
				ry = clamp( ry / max( p0, 1e-6f ), 0.0f, 1.0f - 1e-6f );
				wLeaf = w0;
			} else {
				py = py * 2u + 1u;
				ry = clamp( ( ry - p0 ) / max( 1.0f - p0, 1e-6f ), 0.0f, 1.0f - 1e-6f );
				wLeaf = w1;
			}
		}
	}

	outPdfUv = max( wLeaf, 1e-8f ) / wTop;
	return float2( ( float( px ) + rx ) / float( W ), ( float( py ) + ry ) / float( H ) );
}

inline float evalQuadMipTopAverage( texture2d<float, access::sample> quadMipTex, uint32_t W, uint32_t H,
									uint32_t maxQuadMip ) {
	const float4 q = max( quadMipTex.read( uint2( 0u, 0u ), maxQuadMip ), float4( 0.0f ) );
	const uint32_t cw = max( 1u, W >> maxQuadMip );
	const uint32_t ch = max( 1u, H >> maxQuadMip );
	if ( cw > 1u && ch > 1u ) {
		return max( 0.25f * ( q.x + q.y + q.z + q.w ), 1e-8f );
	}
	if ( cw > 1u ) {
		return max( 0.5f * ( q.x + q.y ), 1e-8f );
	}
	if ( ch > 1u ) {
		return max( 0.5f * ( q.x + q.z ), 1e-8f );
	}
	return max( q.x, 1e-8f );
}

inline float readQuadLeafWeight( texture2d<float, access::sample> quadMipTex, uint32_t px, uint32_t py ) {
	const float4 q = max( quadMipTex.read( uint2( px >> 1u, py >> 1u ), 0u ), float4( 0.0f ) );
	const uint32_t ox = px & 1u;
	const uint32_t oy = py & 1u;
	if ( oy == 0u ) {
		return max( ( ox == 0u ) ? q.x : q.y, 1e-8f );
	}
	return max( ( ox == 0u ) ? q.z : q.w, 1e-8f );
}

} // namespace stage_detail

// ============================================================================
// Kernel 1: Overhead "Chicken Coop" Ceiling Softbox Builder
// ============================================================================
kernel void stageCraftBuildCeilingKernel( constant StageCraftUniforms& u [[buffer( 0 )]],
										  device const LedGafferCard* cards [[buffer( 1 )]],
										  texture2d<float, access::write> ceilingOut [[texture( 0 )]],
										  uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t dim = u.dimsA.z;
	if ( gid.x >= dim || gid.y >= dim ) {
		return;
	}
	const float2 uvNorm = ( ( float2( gid ) + 0.5f ) / float( dim ) ) * 2.0f - 1.0f;
	float3 col = stage_detail::evaluateChickenCoopCeiling( uvNorm, u );

	// Compute approximate upward dome direction for ceiling-placed gaffer cards
	const float rCeil = max( u.wallGeom.z, 10.0f );
	const float halfH = max( 0.5f * u.wallGeom.x, 10.0f );
	const float3 dir = normalize( float3( uvNorm.x * rCeil, uvNorm.y * rCeil, halfH ) );
	col = stage_detail::applyGafferCards( col, dir, kStageRegionCeiling, atan2( dir.y, dir.x ), 1.0f, uvNorm,
										  false, u, cards );
	ceilingOut.write( float4( max( col, float3( 0.0f ) ), 1.0f ), gid );
}

// ============================================================================
// Kernel 2: Camera-Tracked Inner Frustum Plate Renderer
// ============================================================================
kernel void stageCraftRenderInnerFrustumKernel( constant StageCraftUniforms& u [[buffer( 0 )]],
												texture2d<float, access::write> innerOut [[texture( 0 )]],
												uint2 gid [[thread_position_in_grid]] ) {
	const uint32_t iw = u.dimsB.x;
	const uint32_t ih = u.dimsB.y;
	if ( gid.x >= iw || gid.y >= ih ) {
		return;
	}
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( iw ), float( ih ) );
	const float2 ndc = uv * 2.0f - 1.0f;
	const float overscan = clamp( u.camPosOverscan.w, 1.0f, 2.0f );
	const float tanX = u.camForwardTanX.w * overscan;
	const float tanY = u.camRightTanY.w * overscan;

	const float3 rayDir = normalize( u.camForwardTanX.xyz + u.camRightTanY.xyz * ( ndc.x * tanX ) +
									 u.camUpFeather.xyz * ( ndc.y * tanY ) );
	const float3 plateRgb = stage_detail::evaluateInnerFrustumScene( rayDir, u );
	innerOut.write( float4( plateRgb, 1.0f ), gid );
}

// ============================================================================
// Kernel 3: Composite Curved Cylindrical LED Wall + Chicken-Coop Ceiling +
//           Gaffer Cards & Fused 4-Level Quad-Packed RGBA16F Warp-MIP (0..3)
//           Dispatched with fixed 16x16 threadgroups over power-of-2 WxH (>=16).
// ============================================================================
kernel void stageCraftCompositeDomeKernel( constant StageCraftUniforms& u [[buffer( 0 )]],
										   device const LedGafferCard* cards [[buffer( 1 )]],
										   texture2d<float, access::sample> innerTex [[texture( 0 )]],
										   texture2d<float, access::write> domeOut [[texture( 1 )]],
										   texture2d<float, access::write> quadMip0Out [[texture( 2 )]],
										   texture2d<float, access::write> quadMip1Out [[texture( 3 )]],
										   texture2d<float, access::write> quadMip2Out [[texture( 4 )]],
										   texture2d<float, access::write> quadMip3Out [[texture( 5 )]],
										   uint2 gid [[thread_position_in_grid]],
										   uint2 tid [[thread_position_in_threadgroup]],
										   uint2 tgId [[threadgroup_position_in_grid]] ) {
	threadgroup float sW[256];

	const uint32_t W = u.dimsA.x;
	const uint32_t H = u.dimsA.y;
	float weight = 0.0f;

	if ( gid.x < W && gid.y < H ) {
		constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( W ), float( H ) );
		float sinTheta = 1.0f;
		const float3 dir = stageDomeUvToDir( uv, sinTheta );

		float3 hitPt = float3( 0.0f );
		float wallAz = 0.0f;
		float wallElev01 = 0.5f;
		float2 ceilUvNorm = float2( 0.0f );
		const uint32_t region =
			stage_detail::classifyDomeDirection( dir, u, hitPt, wallAz, wallElev01, ceilUvNorm );

		float3 col = float3( 0.0f );
		if ( region == kStageRegionCeiling ) {
			col = stage_detail::evaluateChickenCoopCeiling( ceilUvNorm, u );
			col = stage_detail::applyGafferCards( col, dir, region, wallAz, wallElev01, ceilUvNorm, false, u,
												  cards );
		} else if ( region == kStageRegionCylinderWall ) {
			col = stage_detail::evaluateOuterWallBase( wallAz, wallElev01, u );
			if ( ( u.dimsB.w & kStageEvalInnerFrustumToLighting ) != 0u ) {
				float2 innerUv = float2( 0.5f );
				const float innerMask = stageProjectInnerFrustum( hitPt, u, innerUv );
				if ( innerMask > 1e-4f ) {
					const float3 innerCol =
						innerTex.sample( sLin, clamp( innerUv, float2( 0.0f ), float2( 1.0f ) ) ).rgb;
					col = mix( col, innerCol, innerMask );
				}
			}
			col = stage_detail::applyGafferCards( col, dir, region, wallAz, wallElev01, ceilUvNorm, false, u,
												  cards );
		} else if ( region == kStageRegionFloor ) {
			const float floorBounce = clamp( u.outerHorizonAndFloor.w, 0.0f, 1.0f );
			col = u.outerTintBrightness.rgb * ( max( u.outerTintBrightness.w, 0.0f ) * 0.12f * floorBounce );
			col = stage_detail::applyGafferCards( col, dir, region, wallAz, wallElev01, ceilUvNorm, false, u,
												  cards );
		} else {
			col = stage_detail::applyGafferCards( float3( 0.0f ), dir, region, wallAz, wallElev01, ceilUvNorm,
												  false, u, cards );
		}

		col = max( col, float3( 0.0f ) );
		domeOut.write( float4( col, 1.0f ), gid );

		const float epsFloor = max( u.diffuseEnvAvgRgb.w, 1e-5f );
		weight = ( cfLuminance( col ) + epsFloor ) * max( sinTheta, 1e-4f );
	}

	// Every producer owns its 2x2 input block until the group barrier.
	// Retain the mean in the first leaf of that block. A dense in-place
	// compaction can overwrite the next SIMD group's unread leaves.
	const uint lane = tid.y * 16u + tid.x;
	// A parent represents exactly the four weights a ray can sample.
	// Keep these stores at the mip format, then accumulate in float.
	sW[lane] = float( half( weight ) );
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lane < 64u ) {
		const uint2 q = uint2( lane % 8u, lane / 8u );
		const uint i = ( q.y * 16u + q.x ) * 2u;
		const float4 values( sW[i], sW[i + 1u], sW[i + 16u], sW[i + 17u] );
		quadMip0Out.write( values, tgId * 8u + q );
		sW[i] = float( half( 0.25f * ( values.x + values.y + values.z + values.w ) ) );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lane < 16u ) {
		const uint2 q = uint2( lane % 4u, lane / 4u );
		const uint i = ( q.y * 16u + q.x ) * 4u;
		const float4 values( sW[i], sW[i + 2u], sW[i + 32u], sW[i + 34u] );
		quadMip1Out.write( values, tgId * 4u + q );
		sW[i] = float( half( 0.25f * ( values.x + values.y + values.z + values.w ) ) );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lane < 4u ) {
		const uint2 q = uint2( lane % 2u, lane / 2u );
		const uint i = ( q.y * 16u + q.x ) * 8u;
		const float4 values( sW[i], sW[i + 4u], sW[i + 64u], sW[i + 68u] );
		quadMip2Out.write( values, tgId * 2u + q );
		sW[i] = float( half( 0.25f * ( values.x + values.y + values.z + values.w ) ) );
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( lane < 1u ) {
		constexpr uint i = 0u;
		const float4 values( sW[i], sW[i + 8u], sW[i + 128u], sW[i + 136u] );
		quadMip3Out.write( values, tgId );
	}
}

// ============================================================================
// Kernel 4: Single-Pass 4-Level Quad-Packed Threadgroup Warp-MIP Reducer
//           Reduces ANY Power-of-Two Quad-MIP Chain Down to Exact 1x1!
// ============================================================================
kernel void stageCraftWarpMipReduce4Kernel( constant StageWarpMipUniforms& mu [[buffer( 0 )]],
											texture2d<float, access::read> srcTex [[texture( 0 )]],
											texture2d<float, access::write> dst1Tex [[texture( 1 )]],
											texture2d<float, access::write> dst2Tex [[texture( 2 )]],
											texture2d<float, access::write> dst3Tex [[texture( 3 )]],
											texture2d<float, access::write> dst4Tex [[texture( 4 )]],
											uint2 gid [[thread_position_in_grid]],
											uint2 tid [[thread_position_in_threadgroup]],
											uint2 tgId [[threadgroup_position_in_grid]] ) {
	threadgroup float sW[256];
	float initAvg = 0.0f;
	if ( gid.x < mu.srcWidth && gid.y < mu.srcHeight ) {
		const float4 sq = srcTex.read( gid );
		if ( mu.srcSplitMask == 3u ) {
			initAvg = 0.25f * ( sq.x + sq.y + sq.z + sq.w );
		} else if ( mu.srcSplitMask == 1u ) {
			initAvg = 0.5f * ( sq.x + sq.y );
		} else if ( mu.srcSplitMask == 2u ) {
			initAvg = 0.5f * ( sq.x + sq.z );
		} else {
			initAvg = sq.x;
		}
	}
	sW[tid.y * 16u + tid.x] = float( half( initAvg ) );

	uint32_t curW = mu.srcWidth;
	uint32_t curH = mu.srcHeight;
	uint32_t tileW = min( 16u, mu.srcWidth );
	uint32_t tileH = min( 16u, mu.srcHeight );

	for ( uint32_t step = 0u; step < mu.numLevels; ++step ) {
		const uint32_t nxtW = max( 1u, curW >> 1u );
		const uint32_t nxtH = max( 1u, curH >> 1u );
		const bool splitX = ( curW > nxtW );
		const bool splitY = ( curH > nxtH );
		const uint32_t nextTileW = splitX ? max( 1u, tileW >> 1u ) : tileW;
		const uint32_t nextTileH = splitY ? max( 1u, tileH >> 1u ) : tileH;

		threadgroup_barrier( mem_flags::mem_threadgroup );

		float4 outQ = float4( 0.0f );
		float outAvg = 0.0f;
		const bool active = ( tid.x < nextTileW && tid.y < nextTileH );
		if ( active ) {
			if ( splitX && splitY ) {
				const uint32_t x2 = tid.x * 2u;
				const uint32_t y2 = tid.y * 2u;
				outQ = float4( sW[y2 * 16u + x2], sW[y2 * 16u + x2 + 1u], sW[( y2 + 1u ) * 16u + x2],
							   sW[( y2 + 1u ) * 16u + x2 + 1u] );
				outAvg = 0.25f * ( outQ.x + outQ.y + outQ.z + outQ.w );
			} else if ( splitX ) {
				const uint32_t x2 = tid.x * 2u;
				outQ = float4( sW[tid.y * 16u + x2], sW[tid.y * 16u + x2 + 1u], 0.0f, 0.0f );
				outAvg = 0.5f * ( outQ.x + outQ.y );
			} else if ( splitY ) {
				const uint32_t y2 = tid.y * 2u;
				outQ = float4( sW[y2 * 16u + tid.x], 0.0f, sW[( y2 + 1u ) * 16u + tid.x], 0.0f );
				outAvg = 0.5f * ( outQ.x + outQ.z );
			} else {
				outAvg = sW[tid.y * 16u + tid.x];
				outQ = float4( outAvg, 0.0f, 0.0f, 0.0f );
			}
		}

		threadgroup_barrier( mem_flags::mem_threadgroup );

		if ( active ) {
			sW[tid.y * 16u + tid.x] = float( half( outAvg ) );
			const uint2 outCoord = uint2( tgId.x * nextTileW + tid.x, tgId.y * nextTileH + tid.y );
			if ( outCoord.x < nxtW && outCoord.y < nxtH ) {
				if ( step == 0u ) {
					dst1Tex.write( outQ, outCoord );
				} else if ( step == 1u ) {
					dst2Tex.write( outQ, outCoord );
				} else if ( step == 2u ) {
					dst3Tex.write( outQ, outCoord );
				} else {
					dst4Tex.write( outQ, outCoord );
				}
			}
		}

		curW = nxtW;
		curH = nxtH;
		tileW = nextTileW;
		tileH = nextTileH;
	}
}

// ============================================================================
// Kernel 5: Low-Variance Hierarchical Warp-MIP Importance-Sampled Surface Eval
// ============================================================================
kernel void stageCraftEvalLightingKernel( constant StageCraftUniforms& u [[buffer( 0 )]],
										  device const StageSurfaceQuery* queries [[buffer( 1 )]],
										  device StageShadeResult* results [[buffer( 2 )]],
										  texture2d<float, access::sample> domeTex [[texture( 0 )]],
										  texture2d<float, access::sample> warpMipTex [[texture( 1 )]],
										  uint gid [[threadgroup_position_in_grid]],
										  uint lane [[thread_index_in_simdgroup]],
										  uint width [[threads_per_threadgroup]] ) {
	// Exactly one SIMD group per receiver. Stratification and MIS weights
	// are defined in sample space and do not depend on execution width.
	if ( gid >= u.queryAndSampleCounts.x ) {
		return;
	}
	StageShadeResult out{};
	if ( ( u.dimsB.w & kStageEvalEnabled ) == 0u ) {
		if ( lane == 0u ) results[gid] = out;
		return;
	}

	constexpr sampler sLin( coord::normalized, address::repeat, filter::linear );
	const StageSurfaceQuery q = queries[gid];
	const float3 N = normalize( q.normalMetal.xyz );
	const float metallic = clamp( q.normalMetal.w, 0.0f, 1.0f );
	const float roughness = saturate( q.posRough.w );
	const float3 V = normalize( q.viewDirF0.xyz );
	const float f0Dielectric = clamp( q.viewDirF0.w, 0.0f, 1.0f );
	const float3 albedo = max( q.albedoSampleSeed.xyz, float3( 0.0f ) );

	const uint32_t W = u.dimsA.x;
	const uint32_t H = u.dimsA.y;
	const uint32_t maxMip = u.dimsA.w;
	const uint32_t numSamples = max( u.queryAndSampleCounts.y, 1u );
	const bool uniformControl = ( ( u.dimsB.w & kStageEvalUniformControl ) != 0u ) ||
								( ( q.channelMaskFlags.z & kStageEvalUniformControl ) != 0u );

	const uint32_t seedBase =
		stage_detail::wangHash( gid * 747796405u + uint32_t( q.albedoSampleSeed.w * 65536.0f ) +
								u.queryAndSampleCounts.z * 2891336453u );
	const float2 cpShift =
		float2( stage_detail::hashToFloat01( seedBase ),
				stage_detail::hashToFloat01( stage_detail::wangHash( seedBase ^ 0x9E3779B9u ) ) );

	float3 diffAccum = float3( 0.0f );
	float3 specAccum = float3( 0.0f );
	float pdfAccum = 0.0f;

	if ( uniformControl ) {
		// Exact uniform spherical Monte Carlo control (pdf_omega = 1 / (4*pi))
		for ( uint32_t s = lane; s < numSamples; s += min( width, numSamples - s ) ) {
			const float2 xi = stage_detail::r2Sample( s, cpShift );
			const float cosTheta = 1.0f - 2.0f * xi.y;
			const float sinTheta = sqrt( max( 1.0f - cosTheta * cosTheta, 0.0f ) );
			const float phi = ( xi.x - 0.5f ) * kCfTwoPi;
			const float3 L = float3( sinTheta * cos( phi ), sinTheta * sin( phi ), cosTheta );
			const float2 uv = float2( xi.x, acos( clamp( cosTheta, -1.0f, 1.0f ) ) * kCfInvPi );
			pdfAccum += kCfInvFourPi;
			if ( dot( N, L ) <= 1e-5f ) {
				continue;
			}
			const float2 clampedUv =
				float2( fract( uv.x ), clamp( uv.y, 0.5f / float( H ), 1.0f - 0.5f / float( H ) ) );
			const float3 rad = max( domeTex.sample( sLin, clampedUv ).rgb, float3( 0.0f ) );
			float3 dBrdf = float3( 0.0f );
			float3 sBrdf = float3( 0.0f );
			stage_detail::evalDomeBrdf( N, V, L, albedo, roughness, metallic, f0Dielectric, dBrdf, sBrdf );
			const float invPdf = 1.0f / kCfInvFourPi;
			diffAccum += dBrdf * rad * invPdf;
			specAccum += sBrdf * rad * invPdf;
		}
		diffAccum = simd_sum( diffAccum );
		specAccum = simd_sum( specAccum );
		pdfAccum = simd_sum( pdfAccum );
		if ( lane != 0u )
			return;
		const float invN = 1.0f / float( numSamples );
		const float3 diff = diffAccum * invN;
		const float3 spec = specAccum * invN;
		const float3 total = diff + spec;
		out.diffuseRgb = float4( diff, float( numSamples ) );
		out.specularRgb = float4( spec, pdfAccum * invN );
		out.totalRgb = float4( total, cfLuminance( total ) );
		results[gid] = out;
		return;
	}

	// Two-strategy Veach Balance-Heuristic MIS:
	//   Strategy 1 (nWarp): 2D Hierarchical Warp-MIP dome luminance importance sampling
	//   Strategy 2 (nCos) : Cosine-weighted hemisphere sampling around N (guarantees low-variance
	//                       shadow-side bounce & flag accuracy even when a huge HDR key sits behind N!)
	const uint32_t nCos = ( numSamples >= 4u ) ? max( 1u, numSamples / 4u ) : 0u;
	const uint32_t nWarp = numSamples - nCos;
	const float fNWarp = float( nWarp );
	const float fNCos = float( nCos );
	const float wTop = stage_detail::evalQuadMipTopAverage( warpMipTex, W, H, maxMip );

	// Strategy 1: Hierarchical Warp-MIP samples
	for ( uint32_t s = lane; s < nWarp; s += min( width, nWarp - s ) ) {
		const float2 xi = stage_detail::r2Sample( s, cpShift );
		float pdfUv = 1.0f;
		const float2 uv = stage_detail::sampleHierarchicalWarpMip( warpMipTex, W, H, maxMip, wTop, xi, pdfUv );
		float sinTheta = 1.0f;
		const float3 L = stageDomeUvToDir( uv, sinTheta );
		const float pWarp = max( pdfUv / max( 2.0f * kCfPi * kCfPi * sinTheta, 1e-6f ), 1e-6f );
		pdfAccum += pWarp;

		const float ndl = dot( N, L );
		if ( ndl <= 1e-5f ) {
			continue;
		}
		const float pCos = ndl * kCfInvPi;
		const float misDenom = max( fNWarp * pWarp + fNCos * pCos, 1e-8f );
		const float weight = 1.0f / misDenom;

		const float2 clampedUv =
			float2( fract( uv.x ), clamp( uv.y, 0.5f / float( H ), 1.0f - 0.5f / float( H ) ) );
		const float3 rad = max( domeTex.sample( sLin, clampedUv ).rgb, float3( 0.0f ) );
		float3 dBrdf = float3( 0.0f );
		float3 sBrdf = float3( 0.0f );
		stage_detail::evalDomeBrdf( N, V, L, albedo, roughness, metallic, f0Dielectric, dBrdf, sBrdf );
		diffAccum += dBrdf * rad * weight;
		specAccum += sBrdf * rad * weight;
	}

	// Strategy 2: Cosine-weighted hemisphere MIS samples around N
	if ( nCos > 0u ) {
		const float3 upRef = ( fabs( N.z ) < 0.99f ) ? float3( 0.0f, 0.0f, 1.0f ) : float3( 1.0f, 0.0f, 0.0f );
		const float3 T1 = normalize( cross( upRef, N ) );
		const float3 T2 = cross( N, T1 );
		const float2 cpCos = fract( cpShift + float2( 0.371f, 0.618f ) );

		for ( uint32_t s = lane; s < nCos; s += min( width, nCos - s ) ) {
			const float2 xi = stage_detail::r2Sample( s, cpCos );
			const float rDisk = sqrt( clamp( xi.x, 1e-6f, 1.0f - 1e-6f ) );
			const float phiDisk = kCfTwoPi * xi.y;
			const float lx = rDisk * cos( phiDisk );
			const float ly = rDisk * sin( phiDisk );
			const float lz = sqrt( max( 1.0f - xi.x, 1e-6f ) );
			const float3 L = normalize( T1 * lx + T2 * ly + N * lz );

			const float ndl = max( dot( N, L ), 1e-5f );
			const float pCos = ndl * kCfInvPi;
			const float2 uv = stageDirToDomeUv( L );
			const uint32_t px = min( uint32_t( clamp( uv.x, 0.0f, 0.999999f ) * float( W ) ), W - 1u );
			const uint32_t py = min( uint32_t( clamp( uv.y, 0.0f, 0.999999f ) * float( H ) ), H - 1u );
			const float wLeaf = stage_detail::readQuadLeafWeight( warpMipTex, px, py );
			const float sinTheta = sqrt( max( 1.0f - L.z * L.z, 1e-6f ) );
			const float pWarp = max( ( wLeaf / wTop ) / max( 2.0f * kCfPi * kCfPi * sinTheta, 1e-6f ), 1e-6f );
			pdfAccum += pCos;

			const float misDenom = max( fNWarp * pWarp + fNCos * pCos, 1e-8f );
			const float weight = 1.0f / misDenom;

			const float2 clampedUv =
				float2( fract( uv.x ), clamp( uv.y, 0.5f / float( H ), 1.0f - 0.5f / float( H ) ) );
			const float3 rad = max( domeTex.sample( sLin, clampedUv ).rgb, float3( 0.0f ) );
			float3 dBrdf = float3( 0.0f );
			float3 sBrdf = float3( 0.0f );
			stage_detail::evalDomeBrdf( N, V, L, albedo, roughness, metallic, f0Dielectric, dBrdf, sBrdf );
			diffAccum += dBrdf * rad * weight;
			specAccum += sBrdf * rad * weight;
		}
	}

	diffAccum = simd_sum( diffAccum );
	specAccum = simd_sum( specAccum );
	pdfAccum = simd_sum( pdfAccum );
	if ( lane != 0u )
		return;
	const float3 total = diffAccum + specAccum;
	out.diffuseRgb = float4( diffAccum, float( numSamples ) );
	out.specularRgb = float4( specAccum, pdfAccum / float( numSamples ) );
	out.totalRgb = float4( total, cfLuminance( total ) );
	results[gid] = out;
}

// ============================================================================
// Kernel 6: Camera-Tracked LED Wall Ray Evaluation (Inner Frustum + Outer Wall
//           + Physical LED Pixel-Pitch Moire + Off-Axis Viewing-Angle Shift)
// ============================================================================
kernel void stageCraftEvalCameraRaysKernel( constant StageCraftUniforms& u [[buffer( 0 )]],
											device const LedGafferCard* cards [[buffer( 1 )]],
											device const StageCameraRayQuery* rays [[buffer( 2 )]],
											device StageCameraRayResult* results [[buffer( 3 )]],
											texture2d<float, access::sample> ceilingTex [[texture( 0 )]],
											texture2d<float, access::sample> innerTex [[texture( 1 )]],
											uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.queryAndSampleCounts.x ) {
		return;
	}
	constexpr sampler sLin( coord::normalized, address::clamp_to_edge, filter::linear );

	const StageCameraRayQuery rq = rays[gid];
	const float3 ro = rq.rayOriginPxPitch.xyz;
	const float3 rd = normalize( rq.rayDirFocal.xyz );
	const float3 origin = u.stageOriginRadius.xyz;
	const float wallRadius = max( u.stageOriginRadius.w, 10.0f );
	const float wallHeight = max( u.wallGeom.x, 10.0f );
	const float halfArc = clamp( u.wallGeom.y, 0.1f, kCfPi );
	const float ceilRadius = max( u.wallGeom.z, 10.0f );
	const float zTop = origin.z + wallHeight;

	// Intersect camera ray with curved cylinder wall (x-ox)^2 + (y-oy)^2 = R^2
	const float2 oc = ro.xy - origin.xy;
	const float a = dot( rd.xy, rd.xy );
	const float b = 2.0f * dot( oc, rd.xy );
	const float c = dot( oc, oc ) - wallRadius * wallRadius;
	float tWall = 1e30f;
	if ( a > 1e-8f ) {
		const float disc = b * b - 4.0f * a * c;
		if ( disc >= 0.0f ) {
			const float sq = sqrt( disc );
			const float t1 = ( -b + sq ) / ( 2.0f * a );
			const float t0 = ( -b - sq ) / ( 2.0f * a );
			if ( t0 > 1e-3f ) {
				tWall = t0;
			} else if ( t1 > 1e-3f ) {
				tWall = t1;
			}
		}
	}

	float tCeil = 1e30f;
	if ( rd.z > 1e-4f ) {
		const float tc = ( zTop - ro.z ) / rd.z;
		if ( tc > 1e-3f ) {
			const float2 hitXY = ( ro.xy + rd.xy * tc ) - origin.xy;
			if ( length( hitXY ) <= ceilRadius ) {
				tCeil = tc;
			}
		}
	}

	float tFloor = 1e30f;
	if ( rd.z < -1e-4f ) {
		const float tf = ( origin.z - ro.z ) / rd.z;
		if ( tf > 1e-3f ) {
			const float2 hitXY = ( ro.xy + rd.xy * tf ) - origin.xy;
			if ( length( hitXY ) <= wallRadius ) {
				tFloor = tf;
			}
		}
	}

	StageCameraRayResult out{};
	uint32_t region = kStageRegionOpenBay;
	float tHit = 1e30f;
	if ( tCeil < tWall && tCeil < tFloor ) {
		region = kStageRegionCeiling;
		tHit = tCeil;
	} else if ( tFloor < tWall ) {
		region = kStageRegionFloor;
		tHit = tFloor;
	} else if ( tWall < 1e29f ) {
		const float3 wp = ro + rd * tWall;
		const float az = atan2( wp.y - origin.y, wp.x - origin.x );
		if ( wp.z >= origin.z && wp.z <= zTop && fabs( az ) <= halfArc ) {
			region = kStageRegionCylinderWall;
			tHit = tWall;
		}
	}

	if ( region == kStageRegionOpenBay ) {
		out.visibleRgb = float4( 0.0f, 0.0f, 0.0f, 0.0f );
		out.innerOuterDiag = float4( 0.0f, 1.0f, 0.0f, float( region ) );
		results[gid] = out;
		return;
	}

	const float3 hitPt = ro + rd * tHit;
	const float wallAz = atan2( hitPt.y - origin.y, hitPt.x - origin.x );
	const float wallElev01 = clamp( ( hitPt.z - origin.z ) / wallHeight, 0.0f, 1.0f );
	const float2 ceilUvNorm = ( hitPt.xy - origin.xy ) / ceilRadius;
	const float3 domeDir = normalize( hitPt - float3( origin.x, origin.y, origin.z + 0.5f * wallHeight ) );

	float3 outerCol = float3( 0.0f );
	float3 surfaceNormal = float3( 0.0f, 0.0f, 1.0f );
	if ( region == kStageRegionCeiling ) {
		outerCol = ceilingTex.sample( sLin, ceilUvNorm * 0.5f + 0.5f ).rgb;
		surfaceNormal = float3( 0.0f, 0.0f, -1.0f );
	} else if ( region == kStageRegionCylinderWall ) {
		outerCol = stage_detail::evaluateOuterWallBase( wallAz, wallElev01, u );
		outerCol = stage_detail::applyGafferCards( outerCol, domeDir, region, wallAz, wallElev01, ceilUvNorm,
												   true, u, cards );
		surfaceNormal = normalize( float3( origin.x - hitPt.x, origin.y - hitPt.y, 0.0f ) );
	} else {
		outerCol = u.outerTintBrightness.rgb * ( max( u.outerTintBrightness.w, 0.0f ) * 0.12f *
												 clamp( u.outerHorizonAndFloor.w, 0.0f, 1.0f ) );
		surfaceNormal = float3( 0.0f, 0.0f, 1.0f );
	}

	// Track camera Inner Frustum projection on cylinder wall
	float2 innerUv = float2( 0.5f );
	const float innerMask =
		( region == kStageRegionCylinderWall ) ? stageProjectInnerFrustum( hitPt, u, innerUv ) : 0.0f;
	const float3 innerPlate =
		( innerMask > 1e-4f ) ? innerTex.sample( sLin, clamp( innerUv, float2( 0.0f ), float2( 1.0f ) ) ).rgb
							  : float3( 0.0f );

	float3 visible = mix( outerCol, innerPlate, innerMask );

	// Optional physical LED Pixel-Pitch Moire & Off-Axis Viewing-Angle Shift (SMD LED tiles)
	const float cosView = clamp( dot( -rd, surfaceNormal ), 0.02f, 1.0f );
	const float offAxisRad = acos( cosView );
	float moireFactor = 1.0f;
	float offAxisShiftMag = 0.0f;

	if ( region == kStageRegionCylinderWall || region == kStageRegionCeiling ) {
		if ( ( u.dimsB.w & kStageEvalLedMoire ) != 0u ) {
			const float pitchMm = max( u.ledHardwareParams.x, 0.25f );
			const float fill = clamp( u.ledHardwareParams.y, 0.1f, 0.98f );
			// Physical arc coordinate along cylinder wall in mm
			const float arcMm = ( region == kStageRegionCylinderWall ) ? ( wallAz * wallRadius * 10.0f )
																	   : ( ( hitPt.x - origin.x ) * 10.0f );
			const float vertMm = ( region == kStageRegionCylinderWall ) ? ( ( hitPt.z - origin.z ) * 10.0f )
																		: ( ( hitPt.y - origin.y ) * 10.0f );
			// Projected camera pixel footprint at hit distance determines aliasing visibility
			const float camFootprintMm = max( rq.rayOriginPxPitch.w, 0.5f ) * ( tHit * kCfCmToM );
			const float nyquistRatio = pitchMm / max( camFootprintMm, 0.1f );
			const float aliasStrength = smoothstep( 0.25f, 1.35f, nyquistRatio ) * ( 1.0f - fill );
			const float gx = cos( kCfTwoPi * arcMm / pitchMm );
			const float gy = cos( kCfTwoPi * vertMm / pitchMm );
			moireFactor = clamp( 1.0f + aliasStrength * 0.35f * ( 0.5f * ( gx + gy ) ), 0.55f, 1.45f );
			visible *= moireFactor;
		}
		if ( ( u.dimsB.w & kStageEvalOffAxisShift ) != 0u ) {
			const float shiftStrength = clamp( u.ledHardwareParams.z, 0.0f, 1.0f );
			const float grazing = pow( 1.0f - cosView, 1.6f );
			// Real SMD LED viewing-angle luminance falloff + cyan/green chromatic shift off-axis
			const float lumFalloff = mix( 1.0f, pow( cosView, 0.35f ), shiftStrength );
			const float3 chromaShift =
				float3( 1.0f - 0.38f * shiftStrength * grazing, 1.0f + 0.08f * shiftStrength * grazing,
						1.0f + 0.28f * shiftStrength * grazing );
			visible *= lumFalloff * chromaShift;
			offAxisShiftMag = shiftStrength * grazing;
		}
	}

	out.visibleRgb = float4( max( visible, float3( 0.0f ) ), tHit );
	out.innerOuterDiag = float4( innerMask, moireFactor, offAxisRad, float( region ) );
	out.innerPlateRgb = float4( innerPlate, offAxisShiftMag );
	results[gid] = out;
}
