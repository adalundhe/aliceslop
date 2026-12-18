// Built-in Metal compute kernels for EngineFrameRenderer's 16-stage composable frame graph.
// Compiled offline via `xcrun -sdk macosx metal -Wall -Werror` into Engine.metallib or loaded
// directly from disk at runtime by ShaderPipelineStreamer.

#include <metal_stdlib>
using namespace metal;

constant uint kFlagGpuVisibility = 1u << 1u;
constant uint kFlagAsyncCompute = 1u << 2u;
constant uint kFlagShadows = 1u << 3u;
constant uint kFlagGiAndReflections = 1u << 4u;
constant uint kFlagAtmosphere = 1u << 5u;
constant uint kFlagCoupledOitVfx = 1u << 6u;
constant uint kFlagUiOverlay = 1u << 10u;
constant uint kSummaryMagic = 0x055A1080u;

struct FrameUniforms {
	uint width;
	uint height;
	uint frameIndex;
	uint frameSeed;
	uint stageFlags;
	uint asyncWords;
	float dtSec;
	float elapsedSec;
	float exposure;
	float cameraPosX;
	float cameraPosY;
	float cameraPosZ;
	float sunDirX;
	float sunDirY;
	float sunDirZ;
	float uiAlpha;
};
static_assert( sizeof( FrameUniforms ) == 64, "FrameUniforms ABI must be 64 bytes" );

struct FrameGpuSummary {
	uint magic;
	uint frameIndex;
	uint asyncChecksum;
	uint pixelDigest;
	float centerR;
	float centerG;
	float centerB;
	float centerA;
};
static_assert( sizeof( FrameGpuSummary ) == 32, "FrameGpuSummary ABI must be 32 bytes" );

static inline uint asyncPatternWord( uint frameSeed, uint index ) {
	return ( frameSeed * 2654435761u ) ^ ( index * 2246822519u ) ^ 0x5A3C96E1u;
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

kernel void orraAsyncComputePrepass( constant FrameUniforms& u [[buffer( 0 )]],
									 device uint* outWords [[buffer( 1 )]],
									 uint gid [[thread_position_in_grid]] ) {
	if ( gid >= u.asyncWords ) {
		return;
	}
	outWords[gid] = asyncPatternWord( u.frameSeed, gid );
}

kernel void orraViewStreamingPass( constant FrameUniforms& u [[buffer( 0 )]],
								   device uint* residencyTable [[buffer( 1 )]],
								   uint gid [[thread_position_in_grid]] ) {
	if ( gid >= 256u ) {
		return;
	}
	residencyTable[gid] = ( u.frameSeed * 1664525u + gid * 1013904223u ) ^ u.width;
}

kernel void orraGpuVisibilityPass( constant FrameUniforms& u [[buffer( 0 )]],
								   texture2d<float, access::write> motionTex [[texture( 0 )]],
								   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= motionTex.get_width() || gid.y >= motionTex.get_height() ) {
		return;
	}
	motionTex.write( float4( 0.125f, 0.0625f, float( u.frameSeed & 1u ) * 0.0f, 1.0f ), gid );
}

kernel void orraDepthGBufferPass( constant FrameUniforms& u [[buffer( 0 )]],
								  texture2d<float, access::write> depthTex [[texture( 0 )]],
								  texture2d<float, access::write> gbufATex [[texture( 1 )]],
								  texture2d<float, access::write> gbufBTex [[texture( 2 )]],
								  uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	const uint w = depthTex.get_width();
	const uint h = depthTex.get_height();
	if ( gid.x >= w || gid.y >= h ) {
		return;
	}
	const float fx = ( float( gid.x ) + 0.5f ) / float( w );
	const float fy = ( float( gid.y ) + 0.5f ) / float( h );
	const float qx = floor( fx * 4.0f );
	const float hx = floor( fx * 2.0f );
	const float hy = floor( fy * 2.0f );

	const float depthVal = 0.25f + qx * 0.125f;
	const float3 albedo = float3( 0.40f + 0.20f * hx, 0.30f + 0.20f * hy, 0.25f );
	const float roughness = 0.50f;
	const float normalZ = 0.75f;

	depthTex.write( float4( depthVal, 0.0f, 0.0f, 1.0f ), gid );
	gbufATex.write( float4( albedo, roughness ), gid );
	gbufBTex.write( float4( normalZ, 0.0f, 0.0f, 1.0f ), gid );
}

kernel void orraShadowsPass( constant FrameUniforms& u [[buffer( 0 )]],
							 texture2d<float, access::read> depthTex [[texture( 0 )]],
							 texture2d<float, access::write> shadowTex [[texture( 1 )]],
							 uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= shadowTex.get_width() || gid.y >= shadowTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 2u, uint2( depthTex.get_width() - 1u, depthTex.get_height() - 1u ) );
	const float d = depthTex.read( fc ).x;
	const float shadow = ( d >= 0.50f ) ? 0.50f : 1.00f;
	shadowTex.write( float4( shadow, 0.0f, 0.0f, 1.0f ), gid );
}

kernel void orraDirectLightingPass( constant FrameUniforms& u [[buffer( 0 )]],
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
	const float4 gbA = gbufATex.read( gid );
	const float nz = gbufBTex.read( gid ).x;
	float shadow = 1.0f;
	if ( ( u.stageFlags & kFlagShadows ) != 0u ) {
		// Depth-aware 2x2 bilateral upsample of half-res shadow mask (eliminates silhouette bleed).
		const uint sw = max( shadowTex.get_width(), 1u );
		const uint sh = max( shadowTex.get_height(), 1u );
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( dw ), float( dh ) );
		const float2 hPos = uv * float2( float( sw ), float( sh ) ) - 0.5f;
		const int2 hp0 = int2( floor( hPos ) );
		const float2 hf = clamp( hPos - float2( hp0 ), float2( 0.0f ), float2( 1.0f ) );
		const int2 hMax = int2( int( sw ) - 1, int( sh ) - 1 );
		const uint2 dMax = uint2( max( depthTex.get_width(), 1u ) - 1u, max( depthTex.get_height(), 1u ) - 1u );
		const float centerD = depthTex.read( min( gid, dMax ) ).x;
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
				const float tapD = depthTex.read( min( hc * 2u, dMax ) ).x;
				const float diff = ( centerD - tapD ) * 50.0f;
				const float w = bw * max( exp( -( diff * diff ) ), 1e-6f );
				shSum += shadowTex.read( hc ).x * w;
				wSum += w;
			}
		}
		shadow = ( wSum > 0.0f ) ? ( shSum / wSum )
								 : shadowTex.read( min( gid / 2u, uint2( sw - 1u, sh - 1u ) ) ).x;
	}
	const float3 direct = gbA.xyz * nz * shadow * 0.80f;
	directTex.write( float4( direct, 1.0f ), gid );
}

kernel void orraGiRadiancePass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> depthTex [[texture( 0 )]],
								texture2d<float, access::read> gbufATex [[texture( 1 )]],
								texture2d<float, access::read> gbufBTex [[texture( 2 )]],
								texture2d<float, access::write> giTex [[texture( 3 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= giTex.get_width() || gid.y >= giTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( depthTex.get_width() - 1u, depthTex.get_height() - 1u ) );
	const float d = depthTex.read( fc ).x;
	const float3 albedo = gbufATex.read( fc ).xyz;
	const float nz = gbufBTex.read( fc ).x;
	const float3 gi = albedo * ( 0.125f * nz + 0.0625f * d );
	giTex.write( float4( gi, 1.0f ), gid );
}

kernel void orraReflectionsPass( constant FrameUniforms& u [[buffer( 0 )]],
								 texture2d<float, access::read> depthTex [[texture( 0 )]],
								 texture2d<float, access::read> gbufATex [[texture( 1 )]],
								 texture2d<float, access::read> gbufBTex [[texture( 2 )]],
								 texture2d<float, access::write> reflTex [[texture( 3 )]],
								 uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= reflTex.get_width() || gid.y >= reflTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( depthTex.get_width() - 1u, depthTex.get_height() - 1u ) );
	const float d = depthTex.read( fc ).x;
	const float roughness = gbufATex.read( fc ).w;
	const float nz = gbufBTex.read( fc ).x;
	const float3 refl = float3( 0.0625f, 0.125f, 0.1875f ) * ( 1.0f - roughness ) * ( 0.50f + d ) * nz;
	reflTex.write( float4( refl, 1.0f ), gid );
}

kernel void orraAtmospherePass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> directTex [[texture( 0 )]],
								texture2d<float, access::write> atmoTex [[texture( 1 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= atmoTex.get_width() || gid.y >= atmoTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( directTex.get_width() - 1u, directTex.get_height() - 1u ) );
	const float3 direct = directTex.read( fc ).xyz;
	const float3 atmo = float3( 0.04f, 0.06f, 0.10f ) + direct * 0.05f;
	atmoTex.write( float4( atmo, 1.0f ), gid );
}

kernel void orraCoupledOitVfxPass( constant FrameUniforms& u [[buffer( 0 )]],
								   texture2d<float, access::read> directTex [[texture( 0 )]],
								   texture2d<float, access::write> vfxTex [[texture( 1 )]],
								   uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= vfxTex.get_width() || gid.y >= vfxTex.get_height() ) {
		return;
	}
	const uint2 fc = min( gid * 4u, uint2( directTex.get_width() - 1u, directTex.get_height() - 1u ) );
	const float3 direct = directTex.read( fc ).xyz;
	const float3 accum = float3( 0.08f, 0.04f, 0.02f ) + direct * 0.02f;
	vfxTex.write( float4( accum, 1.0f ), gid );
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
	float3 color = directTex.read( gid ).xyz;
	if ( ( u.stageFlags & kFlagGiAndReflections ) != 0u ) {
		color += sampleBilinear2x2( giTex, uv ).xyz + sampleBilinear2x2( reflTex, uv ).xyz;
	}
	if ( ( u.stageFlags & kFlagAtmosphere ) != 0u ) {
		color += sampleBilinear2x2( atmoTex, uv ).xyz;
	}
	if ( ( u.stageFlags & kFlagCoupledOitVfx ) != 0u ) {
		color += sampleBilinear2x2( vfxTex, uv ).xyz;
	}
	hdrTex.write( float4( color * u.exposure, 1.0f ), gid );
}

kernel void orraCinemaOpticsPass( constant FrameUniforms& u [[buffer( 0 )]],
								  texture2d<float, access::read> hdrTex [[texture( 0 )]],
								  texture2d<float, access::write> opticsTex [[texture( 1 )]],
								  uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= opticsTex.get_width() || gid.y >= opticsTex.get_height() ) {
		return;
	}
	const float3 c = hdrTex.read( gid ).xyz;
	opticsTex.write( float4( c * float3( 1.02f, 1.00f, 0.96f ), 1.0f ), gid );
}

kernel void orraTaaUpscalePass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> srcTex [[texture( 0 )]],
								texture2d<float, access::read> motionTex [[texture( 1 )]],
								texture2d<float, access::write> taaTex [[texture( 2 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	const uint tw = taaTex.get_width();
	const uint th = taaTex.get_height();
	if ( gid.x >= tw || gid.y >= th ) {
		return;
	}
	const float3 c = srcTex.read( gid ).xyz;
	float mx = 0.0f;
	if ( ( u.stageFlags & kFlagGpuVisibility ) != 0u ) {
		const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( tw ), float( th ) );
		mx = sampleBilinear2x2( motionTex, uv ).x;
	}
	taaTex.write( float4( c * ( 1.0f + 0.04f * mx ), 1.0f ), gid );
}

kernel void orraHdrGradingPass( constant FrameUniforms& u [[buffer( 0 )]],
								texture2d<float, access::read> srcTex [[texture( 0 )]],
								texture2d<float, access::write> ldrTex [[texture( 1 )]],
								uint2 gid [[thread_position_in_grid]] ) {
	(void)u;
	if ( gid.x >= ldrTex.get_width() || gid.y >= ldrTex.get_height() ) {
		return;
	}
	const float3 c = max( srcTex.read( gid ).xyz, float3( 0.0f ) );
	const float3 mapped = c / ( float3( 1.0f ) + c );
	ldrTex.write( float4( clamp( mapped, 0.0f, 1.0f ), 1.0f ), gid );
}

kernel void orraUiOverlayPass( constant FrameUniforms& u [[buffer( 0 )]],
							   texture2d<float, access::write> uiTex [[texture( 0 )]],
							   uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= uiTex.get_width() || gid.y >= uiTex.get_height() ) {
		return;
	}
	if ( gid.x < 256u && gid.y < 64u ) {
		uiTex.write( float4( 0.90f, 0.75f, 0.25f, clamp( u.uiAlpha, 0.0f, 1.0f ) ), gid );
	} else {
		uiTex.write( float4( 0.0f, 0.0f, 0.0f, 0.0f ), gid );
	}
}

// Parallel 256-thread TG-SRAM summary reduction:
//   - 16 parallel pixel samples + center pixel sample (zero serial center-tile wave stall)
//   - Coalesced 256-wide DRAM -> TG-SRAM chunked fetch for bit-exact async FNV-1a checksum
kernel void orraPresentSummaryPass( constant FrameUniforms& u [[buffer( 0 )]],
									device const uint* asyncWords [[buffer( 1 )]],
									device FrameGpuSummary* outSummary [[buffer( 2 )]],
									constant uint2& outDims [[buffer( 3 )]],
									texture2d<float, access::read> srcTex [[texture( 0 )]],
									texture2d<float, access::read> uiTex [[texture( 1 )]],
									uint tid [[thread_index_in_threadgroup]] ) {
	threadgroup uint tgPackedSamples[16];
	threadgroup float tgCenterRgb[3];
	threadgroup uint tgAsyncChunk[256];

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

	uint asyncHash = 0u;
	if ( ( u.stageFlags & kFlagAsyncCompute ) != 0u && u.asyncWords > 0u ) {
		asyncHash = 2166136261u;
		for ( uint base = 0u; base < u.asyncWords; base += 256u ) {
			const uint idx = base + tid;
			if ( idx < u.asyncWords ) {
				tgAsyncChunk[tid] = asyncWords[idx];
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
			if ( tid == 0u ) {
				const uint chunkCount = min( 256u, u.asyncWords - base );
				for ( uint i = 0u; i < chunkCount; ++i ) {
					asyncHash ^= tgAsyncChunk[i];
					asyncHash *= 16777619u;
				}
			}
			threadgroup_barrier( mem_flags::mem_threadgroup );
		}
	} else {
		threadgroup_barrier( mem_flags::mem_threadgroup );
	}

	if ( tid == 0u ) {
		uint digest = 2166136261u;
		for ( uint s = 0u; s < 16u; ++s ) {
			digest ^= tgPackedSamples[s];
			digest *= 16777619u;
		}
		FrameGpuSummary sum;
		sum.magic = kSummaryMagic;
		sum.frameIndex = u.frameIndex;
		sum.asyncChecksum = asyncHash;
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
	const uint2 sc = min( gid, uint2( srcTex.get_width() - 1u, srcTex.get_height() - 1u ) );
	float3 color = clamp( srcTex.read( sc ).xyz, 0.0f, 1.0f );
	if ( ( u.stageFlags & kFlagUiOverlay ) != 0u ) {
		const uint2 uc = min( gid, uint2( uiTex.get_width() - 1u, uiTex.get_height() - 1u ) );
		const float4 ui = uiTex.read( uc );
		color = mix( color, ui.xyz, ui.w );
	}
	outTex.write( float4( color, 1.0f ), gid );
}
