#include <metal_stdlib>
using namespace metal;

// ============================================================================
// GPU-Driven Texture Mip Feedback & Private-Texture Pixel Verification
//
// Tiny GPU feedback footprint: 2 uint32s (8 bytes) per streamed texture
// (32 KiB for 4,096 textures — stays hot in M5 Max L1/L2 cache!).
// Double-buffered Shared storage enables ZERO GPU sync stalls on CPU readback.
// ============================================================================

struct FeedbackDrawItem {
	float worldPosX;
	float worldPosY;
	float worldPosZ;
	float boundingRadiusCm;
	uint textureId;
	float texelDensityScale; // full-res (mip 0) texels per cm across object diameter
	uint totalMips;
	uint flags; // bit 0: visible, bit 1: forceHighPriority
};

struct FeedbackCameraUniforms {
	float cameraPosX;
	float cameraPosY;
	float cameraPosZ;
	float cameraVelX;
	float cameraVelY;
	float cameraVelZ;
	float viewportHeightPx;
	float tanHalfFovY;
	float predictionLeadSec;
	float lodBias;
	uint itemCount;
	uint maxTextures;
};

struct MipVerifyParams {
	uint width;
	uint height;
	uint mipLevel;
	uint reserved;
};

kernel void resetStreamingFeedback( device uint* minRequestedMip [[buffer( 0 )]],
									device uint* maxCoverageFixed [[buffer( 1 )]],
									constant uint& maxTextures [[buffer( 2 )]],
									uint tid [[thread_position_in_grid]] ) {
	if ( tid < maxTextures ) {
		minRequestedMip[tid] = 0xFFFFFFFFu;
		maxCoverageFixed[tid] = 0u;
	}
}

kernel void recordStreamingFeedback( const device FeedbackDrawItem* items [[buffer( 0 )]],
									 constant FeedbackCameraUniforms& uniforms [[buffer( 1 )]],
									 device atomic_uint* minRequestedMip [[buffer( 2 )]],
									 device atomic_uint* maxCoverageFixed [[buffer( 3 )]],
									 uint tid [[thread_position_in_grid]],
									 uint laneId [[thread_index_in_simdgroup]] ) {
	bool valid = false;
	uint texId = 0xFFFFFFFFu;
	uint reqMip = 0xFFFFFFFFu;
	uint coverageFixed = 0u;

	if ( tid < uniforms.itemCount ) {
		const FeedbackDrawItem item = items[tid];
		if ( ( item.flags & 1u ) != 0u && item.textureId < uniforms.maxTextures ) {
			valid = true;
			texId = item.textureId;

			const float3 objPos = float3( item.worldPosX, item.worldPosY, item.worldPosZ );
			const float3 camNow = float3( uniforms.cameraPosX, uniforms.cameraPosY, uniforms.cameraPosZ );
			const float3 camVel = float3( uniforms.cameraVelX, uniforms.cameraVelY, uniforms.cameraVelZ );
			const float3 camPred = camNow + camVel * uniforms.predictionLeadSec;

			const float minDist = max( 1.0f, item.boundingRadiusCm * 0.1f );
			const float distNow = max( length( objPos - camNow ) - item.boundingRadiusCm, minDist );
			const float distPred = max( length( objPos - camPred ) - item.boundingRadiusCm, minDist );
			const float effDist = min( distNow, distPred );

			const float safeTan = max( uniforms.tanHalfFovY, 1e-3f );
			const float projectedPx =
				( item.boundingRadiusCm * uniforms.viewportHeightPx ) / ( effDist * safeTan );
			const float worldTexels = max( 1.0f, 2.0f * item.boundingRadiusCm * item.texelDensityScale );
			const float texelsPerPixel = worldTexels / max( projectedPx, 1e-3f );

			const float maxMipF = float( max( item.totalMips, 1u ) - 1u );
			const float rawMip = floor( log2( max( texelsPerPixel, 1.0f ) ) + uniforms.lodBias );
			reqMip = uint( clamp( rawMip, 0.0f, maxMipF ) );

			const float priorityBoost = ( ( item.flags & 2u ) != 0u ) ? 4096.0f : 0.0f;
			coverageFixed = uint( clamp( projectedPx * 16.0f + priorityBoost, 1.0f, 16777215.0f ) );
		}
	}

	// SIMD-group coalesced reduction: collapses 32 writes targeting the same
	// texture ID into a single relaxed atomic update with zero lane divergence.
	const uint firstTex = simd_broadcast_first( texId );
	if ( simd_all( valid && ( texId == firstTex ) ) ) {
		const uint groupMinMip = simd_min( reqMip );
		const uint groupMaxCov = simd_max( coverageFixed );
		if ( laneId == 0u ) {
			atomic_fetch_min_explicit( &minRequestedMip[firstTex], groupMinMip, memory_order_relaxed );
			atomic_fetch_max_explicit( &maxCoverageFixed[firstTex], groupMaxCov, memory_order_relaxed );
		}
	} else if ( valid ) {
		atomic_fetch_min_explicit( &minRequestedMip[texId], reqMip, memory_order_relaxed );
		atomic_fetch_max_explicit( &maxCoverageFixed[texId], coverageFixed, memory_order_relaxed );
	}
}

kernel void readbackStreamedTextureMip( texture2d<float, access::read> tex [[texture( 0 )]],
										constant MipVerifyParams& params [[buffer( 0 )]],
										device uchar4* outPixels [[buffer( 1 )]],
										uint2 gid [[thread_position_in_grid]] ) {
	if ( gid.x >= params.width || gid.y >= params.height ) {
		return;
	}
	const float4 c = tex.read( gid, params.mipLevel );
	const uint4 q = uint4( clamp( round( c * 255.0f ), 0.0f, 255.0f ) );
	outPixels[gid.y * params.width + gid.x] = uchar4( q );
}
