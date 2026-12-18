#ifndef ORRA_ENGINE_RENDER_HIZ_BUILD_INCLUDED
#define ORRA_ENGINE_RENDER_HIZ_BUILD_INCLUDED
#include <metal_stdlib>
using namespace metal;

// ============================================================================
// 1. SPD-Style Fused 4-Mip & Conservative Odd-Dimension Hi-Z Pyramid Builders
// ============================================================================
kernel void hiZBuildSpd4Kernel( uint2 gid [[thread_position_in_grid]],
								uint2 tid [[thread_position_in_threadgroup]],
								uint2 tgId [[threadgroup_position_in_grid]],
								constant uint& mipBatchCount [[buffer( 0 )]],
								texture2d<float, access::read> srcMip [[texture( 0 )]],
								texture2d<float, access::write> dstMip1 [[texture( 1 )]],
								texture2d<float, access::write> dstMip2 [[texture( 2 )]],
								texture2d<float, access::write> dstMip3 [[texture( 3 )]],
								texture2d<float, access::write> dstMip4 [[texture( 4 )]] ) {
	threadgroup float tgMax16[16][16];
	threadgroup float tgMax8[8][8];
	threadgroup float tgMax4[4][4];

	const uint dst1W = dstMip1.get_width();
	const uint dst1H = dstMip1.get_height();
	float m1 = 0.0f;
	if ( gid.x < dst1W && gid.y < dst1H ) {
		const uint2 b = gid * 2u;
		m1 = max( max( srcMip.read( b ).r, srcMip.read( b + uint2( 1u, 0u ) ).r ),
				  max( srcMip.read( b + uint2( 0u, 1u ) ).r, srcMip.read( b + uint2( 1u, 1u ) ).r ) );
		dstMip1.write( float4( m1, 0.0f, 0.0f, 1.0f ), gid );
	}
	tgMax16[tid.y][tid.x] = m1;
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid.x < 8u && tid.y < 8u ) {
		const uint2 p = tid * 2u;
		const float m2 = max( max( tgMax16[p.y][p.x], tgMax16[p.y][p.x + 1u] ),
							  max( tgMax16[p.y + 1u][p.x], tgMax16[p.y + 1u][p.x + 1u] ) );
		const uint2 g2 = tgId * 8u + tid;
		if ( g2.x < dstMip2.get_width() && g2.y < dstMip2.get_height() ) {
			dstMip2.write( float4( m2, 0.0f, 0.0f, 1.0f ), g2 );
		}
		tgMax8[tid.y][tid.x] = m2;
	}
	if ( mipBatchCount < 3u ) {
		return;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid.x < 4u && tid.y < 4u ) {
		const uint2 p = tid * 2u;
		const float m3 = max( max( tgMax8[p.y][p.x], tgMax8[p.y][p.x + 1u] ),
							  max( tgMax8[p.y + 1u][p.x], tgMax8[p.y + 1u][p.x + 1u] ) );
		const uint2 g3 = tgId * 4u + tid;
		if ( g3.x < dstMip3.get_width() && g3.y < dstMip3.get_height() ) {
			dstMip3.write( float4( m3, 0.0f, 0.0f, 1.0f ), g3 );
		}
		tgMax4[tid.y][tid.x] = m3;
	}
	if ( mipBatchCount < 4u ) {
		return;
	}
	threadgroup_barrier( mem_flags::mem_threadgroup );

	if ( tid.x < 2u && tid.y < 2u ) {
		const uint2 p = tid * 2u;
		const float m4 = max( max( tgMax4[p.y][p.x], tgMax4[p.y][p.x + 1u] ),
							  max( tgMax4[p.y + 1u][p.x], tgMax4[p.y + 1u][p.x + 1u] ) );
		const uint2 g4 = tgId * 2u + tid;
		if ( g4.x < dstMip4.get_width() && g4.y < dstMip4.get_height() ) {
			dstMip4.write( float4( m4, 0.0f, 0.0f, 1.0f ), g4 );
		}
	}
}

// Conservative single-mip reduction handling odd mip dimensions (e.g. 240x135 -> 120x67).
kernel void hiZBuildMipKernel( uint2 gid [[thread_position_in_grid]],
							   texture2d<float, access::read> srcMip [[texture( 0 )]],
							   texture2d<float, access::write> dstMip [[texture( 1 )]] ) {
	const uint dstW = dstMip.get_width();
	const uint dstH = dstMip.get_height();
	if ( gid.x >= dstW || gid.y >= dstH ) {
		return;
	}

	const uint srcW = srcMip.get_width();
	const uint srcH = srcMip.get_height();
	const uint2 base = gid * 2u;
	const uint x0 = min( base.x, srcW - 1u );
	const uint x1 = min( base.x + 1u, srcW - 1u );
	const uint y0 = min( base.y, srcH - 1u );
	const uint y1 = min( base.y + 1u, srcH - 1u );

	float maxZ = max( max( srcMip.read( uint2( x0, y0 ) ).r, srcMip.read( uint2( x1, y0 ) ).r ),
					  max( srcMip.read( uint2( x0, y1 ) ).r, srcMip.read( uint2( x1, y1 ) ).r ) );

	// Extra texel fold for odd source dimensions so the max-depth pyramid stays strictly conservative.
	const bool oddX = ( ( srcW & 1u ) != 0u ) && ( gid.x + 1u == dstW ) && ( base.x + 2u < srcW );
	const bool oddY = ( ( srcH & 1u ) != 0u ) && ( gid.y + 1u == dstH ) && ( base.y + 2u < srcH );
	if ( oddX ) {
		const uint x2 = base.x + 2u;
		maxZ = max( maxZ, max( srcMip.read( uint2( x2, y0 ) ).r, srcMip.read( uint2( x2, y1 ) ).r ) );
	}
	if ( oddY ) {
		const uint y2 = base.y + 2u;
		maxZ = max( maxZ, max( srcMip.read( uint2( x0, y2 ) ).r, srcMip.read( uint2( x1, y2 ) ).r ) );
		if ( oddX ) {
			maxZ = max( maxZ, srcMip.read( uint2( base.x + 2u, y2 ) ).r );
		}
	}

	dstMip.write( float4( maxZ, 0.0f, 0.0f, 1.0f ), gid );
}

#endif
