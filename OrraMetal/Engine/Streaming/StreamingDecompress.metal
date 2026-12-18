#include <metal_stdlib>
using namespace metal;

// ============================================================================
// Apple Silicon 40-Core GPU-Direct Texture Streaming Decompression ("ORGT" v1)
//
// Function-Constant Specialized + Static Uniform Register File Single-Pass GPU
// Decoder for Apple M5 Max (40 GPU cores, ~546+ GB/s Unified Memory):
//   - Compile-time specialization via `kOrgtModeMask [[function_constant(0)]]`
//     dead-code-eliminates unused tile modes per texture while keeping ONE
//     unified shader source & ONE unified `.orgt` binary format!
//   - 100% statically uniform tile descriptors, headers, masks, and bitfield
//     specs -> promoted into Apple Silicon AGX's dedicated Uniform Register
//     File & Uniform Scalar ALU (zero simd_shuffle, zero VGPR bloat, zero
//     branch divergence!).
//   - Zero threadgroup memory (staticTGMem = 0 B), zero threadgroup_barrier,
//     maxTotalThreadsPerThreadgroup = 1024 (100% max 40-core occupancy!).
//   - Fixed-shift packLayout fast paths + 16-bit half-width ushort4/short4 ALU
//     + native L1 byte/ushort loads for palettes, separable lines, & residuals.
//   - Native ASTC 4x4 (1 BPP) GPU-direct supercompressed block unpacker.
//   - 40-core GPU bit-exact verification kernels.
// ============================================================================

constant uint kOrgtTileModeConstant = 0u;
constant uint kOrgtTileModeRaw = 1u;
constant uint kOrgtTileModePalette1 = 2u;
constant uint kOrgtTileModePalette2 = 3u;
constant uint kOrgtTileModePalette4 = 4u;
constant uint kOrgtTileModePlanePack = 5u;
constant uint kOrgtTileModeSepXYPack = 6u;

constant uint kOrgtAstcModeConstant = 0u;
constant uint kOrgtAstcModePalette1 = 1u;
constant uint kOrgtAstcModePalette2 = 2u;
constant uint kOrgtAstcModePalette4 = 3u;
constant uint kOrgtAstcModeByteLanes = 4u;
constant uint kOrgtAstcModeRaw = 5u;

constant uint kOrgtModeMask [[function_constant( 0 )]];
constant bool kOrgtHasModeMask = is_function_constant_defined( kOrgtModeMask );

inline bool orgtModeEnabled( uint mode ) {
	return !kOrgtHasModeMask || ( ( kOrgtModeMask & ( 1u << mode ) ) != 0u );
}

struct OrgtDecodeParams {
	uint width;
	uint height;
	uint tilesX;
	uint tilesY;
	uint totalPayloadWords;
	uint dstStridePixels;
	uint reserved0;
	uint reserved1;
};

struct OrgtAstcDecodeParams {
	uint blocksX;
	uint blocksY;
	uint tilesX;
	uint tilesY;
	uint totalPayloadWords;
	uint reserved0;
	uint reserved1;
	uint reserved2;
};

struct OrgtVerifyParams {
	uint width;
	uint height;
	uint mipLevel;
	uint elementCount;
};

struct OrgtVerifyResult {
	atomic_uint mismatchCount;
	atomic_uint firstMismatchIndex;
	atomic_uint firstExpected;
	atomic_uint firstActual;
};

inline uint orgtLoadPackedNonZero( const device uint* dataWords, uint linearId, uint packCode ) {
	if ( packCode == 1u ) {
		const device uchar* bytes = reinterpret_cast<const device uchar*>( dataWords );
		return ( uint( bytes[linearId >> 1u] ) >> ( ( linearId & 1u ) * 4u ) ) & 0xFu;
	}
	if ( packCode == 2u ) {
		const device uchar* bytes = reinterpret_cast<const device uchar*>( dataWords );
		return uint( bytes[linearId] );
	}
	const device ushort* shorts = reinterpret_cast<const device ushort*>( dataWords );
	return uint( shorts[linearId] );
}

constant uint kOrgtPackNone = 0u;
constant uint kOrgtPackSingle4 = 1u;
constant uint kOrgtPack1111 = 2u;
constant uint kOrgtPack2222 = 3u;
constant uint kOrgtPack3320 = 4u;
constant uint kOrgtPack4444 = 5u;

inline ushort4 orgtLoadAndUnpackResiduals( const device uint* dataWords, uint linearId, uint packCode,
										   uint packLayout, uint singleCh, uint spec ) {
	if ( packLayout == kOrgtPackNone || packCode == 0u ) {
		return ushort4( 0u );
	}
	if ( packLayout == kOrgtPackSingle4 ) {
		const device uchar* bytes = reinterpret_cast<const device uchar*>( dataWords );
		const ushort nib = ushort( ( uint( bytes[linearId >> 1u] ) >> ( ( linearId & 1u ) * 4u ) ) & 0xFu );
		return select( ushort4( 0u ), ushort4( nib ),
					   ushort4( 0u, 1u, 2u, 3u ) == ushort4( ushort( singleCh ) ) );
	}
	if ( packLayout == kOrgtPack1111 ) {
		const device uchar* bytes = reinterpret_cast<const device uchar*>( dataWords );
		const uint p = ( uint( bytes[linearId >> 1u] ) >> ( ( linearId & 1u ) * 4u ) ) & 0xFu;
		return ushort4( p & 1u, ( p >> 1u ) & 1u, ( p >> 2u ) & 1u, p >> 3u );
	}
	if ( packLayout == kOrgtPack2222 ) {
		const device uchar* bytes = reinterpret_cast<const device uchar*>( dataWords );
		const uint p = uint( bytes[linearId] );
		return ushort4( p & 3u, ( p >> 2u ) & 3u, ( p >> 4u ) & 3u, p >> 6u );
	}
	if ( packLayout == kOrgtPack3320 ) {
		const device uchar* bytes = reinterpret_cast<const device uchar*>( dataWords );
		const uint p = uint( bytes[linearId] );
		return ushort4( p & 7u, ( p >> 3u ) & 7u, p >> 6u, 0u );
	}
	if ( packLayout == kOrgtPack4444 ) {
		const device ushort* shorts = reinterpret_cast<const device ushort*>( dataWords );
		const uint p = uint( shorts[linearId] );
		return ushort4( p & 15u, ( p >> 4u ) & 15u, ( p >> 8u ) & 15u, p >> 12u );
	}
	// General arbitrary bit-split fallback (uniform shifts & masks computed on Uniform Scalar ALU!)
	const uint p = orgtLoadPackedNonZero( dataWords, linearId, packCode );
	const uint s0 = spec & 0xFu;
	const uint m0 = ( 1u << ( ( spec >> 4u ) & 0xFu ) ) - 1u;
	const uint s1 = ( spec >> 8u ) & 0xFu;
	const uint m1 = ( 1u << ( ( spec >> 12u ) & 0xFu ) ) - 1u;
	const uint s2 = ( spec >> 16u ) & 0xFu;
	const uint m2 = ( 1u << ( ( spec >> 20u ) & 0xFu ) ) - 1u;
	const uint s3 = ( spec >> 24u ) & 0xFu;
	const uint m3 = ( 1u << ( ( spec >> 28u ) & 0xFu ) ) - 1u;
	return ushort4( ( p >> s0 ) & m0, ( p >> s1 ) & m1, ( p >> s2 ) & m2, ( p >> s3 ) & m3 );
}

inline uint orgtDecodeRgba8PixelSimd( const device uint2* tileDescs, const device uint* payloadWords,
									  constant OrgtDecodeParams& params, uint2 tileCoord, uint simdId,
									  uint laneId ) {
	// Keep tileIdx -> d2 -> basePtr -> header loads 100% STATICALLY UNIFORM (no laneId-predicated
	// loads or simd_shuffle!), allowing Apple Silicon AGX to promote all tile metadata, headers,
	// masks, and bitfield specs into the dedicated Uniform Register File & Uniform Scalar ALU!
	const uint tileIdx = tileCoord.y * params.tilesX + tileCoord.x;
	const uint2 d2 = tileDescs[tileIdx];
	const uint payloadWordOffset = d2.x;
	const uint meta = d2.y;
	const uint mode = meta & 0x7u;

	if ( orgtModeEnabled( kOrgtTileModeConstant ) && mode == kOrgtTileModeConstant ) {
		return payloadWordOffset;
	}

	const uint wordCount = ( meta >> 4u ) & 0xFFFu;
	if ( payloadWordOffset > params.totalPayloadWords ||
		 wordCount > params.totalPayloadWords - payloadWordOffset ) {
		return 0u;
	}

	const device uint* basePtr = payloadWords + payloadWordOffset;
	const uint linearId = simdId * 32u + laneId;

	if ( orgtModeEnabled( kOrgtTileModeRaw ) && mode == kOrgtTileModeRaw ) {
		return ( wordCount >= 256u ) ? basePtr[linearId] : 0u;
	}

	if ( orgtModeEnabled( kOrgtTileModePalette1 ) && mode == kOrgtTileModePalette1 ) {
		if ( wordCount < 10u ) {
			return 0u;
		}
		const uint c0 = basePtr[0u];
		const uint c1 = basePtr[1u];
		const uint idx = ( basePtr[2u + simdId] >> laneId ) & 1u;
		return ( idx == 0u ) ? c0 : c1;
	}
	if ( orgtModeEnabled( kOrgtTileModePalette2 ) && mode == kOrgtTileModePalette2 ) {
		if ( wordCount < 20u ) {
			return 0u;
		}
		const uint w0 = basePtr[4u + simdId * 2u];
		const uint w1 = basePtr[5u + simdId * 2u];
		const uint w = ( laneId < 16u ) ? w0 : w1;
		const uint idx = ( w >> ( ( laneId & 15u ) * 2u ) ) & 3u;
		return basePtr[idx];
	}
	if ( orgtModeEnabled( kOrgtTileModePalette4 ) && mode == kOrgtTileModePalette4 ) {
		if ( wordCount < 48u ) {
			return 0u;
		}
		const device uchar* idxBytes = reinterpret_cast<const device uchar*>( basePtr + 16u );
		const uint idx = ( uint( idxBytes[linearId >> 1u] ) >> ( ( linearId & 1u ) * 4u ) ) & 15u;
		return basePtr[idx];
	}

	const uint packCode = ( meta >> 16u ) & 0x3u;
	const uint packLayout = ( meta >> 26u ) & 0x7u;
	const uint singleCh = ( meta >> 29u ) & 0x3u;
	const uint subGreen = ( meta >> 3u ) & 1u;
	const uint lx = laneId & 15u;
	const uint ly = simdId * 2u + ( laneId >> 4u );
	const uint resWords = ( packCode == 0u ) ? 0u : ( 16u << packCode );

	if ( orgtModeEnabled( kOrgtTileModePlanePack ) && mode == kOrgtTileModePlanePack ) {
		if ( wordCount < 4u + resWords ) {
			return 0u;
		}
		// 16-bit half-width Apple Silicon AGX registers (ushort4/short4 = 2 regs instead of 4,
		// 2x 16-bit ALU throughput!) + fixed-shift packLayout (zero dynamic extract_bits!).
		ushort4 ch = ushort4( as_type<uchar4>( basePtr[0u] ) );
		const short4 dx = short4( as_type<char4>( basePtr[1u] ) );
		const short4 dy = short4( as_type<char4>( basePtr[2u] ) );
		ch += ushort4( ( dx * short( lx ) + dy * short( ly ) ) >> 4 );
		if ( packCode != 0u ) {
			const uint spec = ( packLayout > kOrgtPack4444 ) ? basePtr[3u] : 0u;
			ch += orgtLoadAndUnpackResiduals( basePtr + 4u, linearId, packCode, packLayout, singleCh, spec );
		}
		if ( subGreen != 0u ) {
			ch.x += ch.y;
			ch.z += ch.y;
		}
		return as_type<uint>( uchar4( ch ) );
	}

	if ( orgtModeEnabled( kOrgtTileModeSepXYPack ) && mode == kOrgtTileModeSepXYPack ) {
		const uint rowMask = ( meta >> 18u ) & 0xFu;
		const uint colMask = ( meta >> 22u ) & 0xFu;
		const uint rowLineCount = popcount( rowMask );
		const uint colLineCount = popcount( colMask );
		const uint lineWords = ( rowLineCount + colLineCount ) * 4u;
		if ( wordCount < 2u + lineWords + resWords ) {
			return 0u;
		}
		const device uchar* rowBytes = reinterpret_cast<const device uchar*>( basePtr + 2u );
		const device uchar* colBytes = rowBytes + rowLineCount * 16u;

		// Ultra-lean single-register fast path (1 row channel + 1 col channel + 1 4-bit residual channel,
		// no subGreen): zero ushort4/uint4 temporaries, ~12 scalar ops total -> matches Palette occupancy!
		if ( rowLineCount == 1u && colLineCount == 1u && packLayout == kOrgtPackSingle4 && subGreen == 0u ) {
			uint px = basePtr[0u];
			const uint rShift = ctz( rowMask ) * 8u;
			const uint rb = ( ( px >> rShift ) + uint( rowBytes[lx] ) ) & 0xFFu;
			px = ( px & ~( 0xFFu << rShift ) ) | ( rb << rShift );
			const uint cShift = ctz( colMask ) * 8u;
			const uint cb = ( ( px >> cShift ) + uint( colBytes[ly] ) ) & 0xFFu;
			px = ( px & ~( 0xFFu << cShift ) ) | ( cb << cShift );
			const device uchar* resBytes = reinterpret_cast<const device uchar*>( basePtr + 10u );
			const uint nib = ( uint( resBytes[linearId >> 1u] ) >> ( ( linearId & 1u ) * 4u ) ) & 0xFu;
			const uint pShift = singleCh * 8u;
			const uint pb = ( ( px >> pShift ) + nib ) & 0xFFu;
			return ( px & ~( 0xFFu << pShift ) ) | ( pb << pShift );
		}

		// General SepXYPack in half-width 16-bit ushort4 registers (2 VGPRs instead of 4!)
		ushort4 sum = ushort4( as_type<uchar4>( basePtr[0u] ) );
		if ( rowMask != 0u ) {
			uint rOff = 0u;
			if ( ( rowMask & 1u ) != 0u ) {
				sum.x += ushort( rowBytes[rOff + lx] );
				rOff += 16u;
			}
			if ( ( rowMask & 2u ) != 0u ) {
				sum.y += ushort( rowBytes[rOff + lx] );
				rOff += 16u;
			}
			if ( ( rowMask & 4u ) != 0u ) {
				sum.z += ushort( rowBytes[rOff + lx] );
				rOff += 16u;
			}
			if ( ( rowMask & 8u ) != 0u ) {
				sum.w += ushort( rowBytes[rOff + lx] );
			}
		}
		if ( colMask != 0u ) {
			uint cOff = 0u;
			if ( ( colMask & 1u ) != 0u ) {
				sum.x += ushort( colBytes[cOff + ly] );
				cOff += 16u;
			}
			if ( ( colMask & 2u ) != 0u ) {
				sum.y += ushort( colBytes[cOff + ly] );
				cOff += 16u;
			}
			if ( ( colMask & 4u ) != 0u ) {
				sum.z += ushort( colBytes[cOff + ly] );
				cOff += 16u;
			}
			if ( ( colMask & 8u ) != 0u ) {
				sum.w += ushort( colBytes[cOff + ly] );
			}
		}
		if ( packCode != 0u ) {
			const uint spec = ( packLayout > kOrgtPack4444 ) ? basePtr[1u] : 0u;
			sum += orgtLoadAndUnpackResiduals( basePtr + 2u + lineWords, linearId, packCode, packLayout,
											   singleCh, spec );
		}
		if ( subGreen != 0u ) {
			sum.x += sum.y;
			sum.z += sum.y;
		}
		return as_type<uint>( uchar4( sum ) );
	}

	return 0u;
}

// ============================================================================
// Kernel 1: Single-Pass 40-Core GPU-Direct ORGT -> MTLStorageModePrivate Texture
// Dispatch: threadgroups = (tilesX, tilesY, 1), threadsPerThreadgroup = (256, 1, 1)
// ============================================================================
kernel void orgtDecodeToPrivateTexture( const device uint2* tileDescs [[buffer( 0 )]],
										const device uint* payloadWords [[buffer( 1 )]],
										constant OrgtDecodeParams& params [[buffer( 2 )]],
										texture2d<float, access::write> dstTex [[texture( 0 )]],
										uint2 tileCoord [[threadgroup_position_in_grid]],
										uint simdId [[simdgroup_index_in_threadgroup]],
										uint laneId [[thread_index_in_simdgroup]] ) {
	if ( tileCoord.x >= params.tilesX || tileCoord.y >= params.tilesY ) {
		return;
	}
	const uint rgba = orgtDecodeRgba8PixelSimd( tileDescs, payloadWords, params, tileCoord, simdId, laneId );
	const uint gx = tileCoord.x * 16u + ( laneId & 15u );
	const uint gy = tileCoord.y * 16u + simdId * 2u + ( laneId >> 4u );
	if ( gx < params.width && gy < params.height ) {
		dstTex.write( unpack_unorm4x8_to_float( rgba ), uint2( gx, gy ) );
	}
}

// ============================================================================
// Kernel 2: Single-Pass 40-Core GPU-Direct ORGT -> Linear RGBA8 Buffer
// Dispatch: threadgroups = (tilesX, tilesY, 1), threadsPerThreadgroup = (256, 1, 1)
// ============================================================================
kernel void orgtDecodeToLinearBuffer( const device uint2* tileDescs [[buffer( 0 )]],
									  const device uint* payloadWords [[buffer( 1 )]],
									  constant OrgtDecodeParams& params [[buffer( 2 )]],
									  device uint* dstPixels [[buffer( 3 )]],
									  uint2 tileCoord [[threadgroup_position_in_grid]],
									  uint simdId [[simdgroup_index_in_threadgroup]],
									  uint laneId [[thread_index_in_simdgroup]] ) {
	if ( tileCoord.x >= params.tilesX || tileCoord.y >= params.tilesY ) {
		return;
	}
	const uint rgba = orgtDecodeRgba8PixelSimd( tileDescs, payloadWords, params, tileCoord, simdId, laneId );
	const uint gx = tileCoord.x * 16u + ( laneId & 15u );
	const uint gy = tileCoord.y * 16u + simdId * 2u + ( laneId >> 4u );
	if ( gx < params.width && gy < params.height ) {
		const uint stride = ( params.dstStridePixels > 0u ) ? params.dstStridePixels : params.width;
		dstPixels[gy * stride + gx] = rgba;
	}
}

// ============================================================================
// Kernel 3: 40-Core Vectorized Compute Raw RGBA8 -> MTLStorageModePrivate Tex
// Dispatch: threads = ((width + 3)/4, height, 1), threadsPerThreadgroup = (16, 16, 1)
// ============================================================================
kernel void orgtCopyRawToPrivateTexture( const device uint* srcPixels [[buffer( 0 )]],
										 constant OrgtDecodeParams& params [[buffer( 1 )]],
										 texture2d<float, access::write> dstTex [[texture( 0 )]],
										 uint2 gid [[thread_position_in_grid]] ) {
	const uint gx0 = gid.x * 4u;
	const uint gy = gid.y;
	if ( gx0 >= params.width || gy >= params.height ) {
		return;
	}
	const uint stride = ( params.dstStridePixels > 0u ) ? params.dstStridePixels : params.width;
	const uint baseIdx = gy * stride + gx0;
	if ( gx0 + 3u < params.width && ( stride & 3u ) == 0u ) {
		const uint4 px4 = ( reinterpret_cast<const device uint4*>( srcPixels ) )[baseIdx >> 2u];
		dstTex.write( unpack_unorm4x8_to_float( px4.x ), uint2( gx0 + 0u, gy ) );
		dstTex.write( unpack_unorm4x8_to_float( px4.y ), uint2( gx0 + 1u, gy ) );
		dstTex.write( unpack_unorm4x8_to_float( px4.z ), uint2( gx0 + 2u, gy ) );
		dstTex.write( unpack_unorm4x8_to_float( px4.w ), uint2( gx0 + 3u, gy ) );
	} else {
		for ( uint k = 0u; k < 4u && gx0 + k < params.width; ++k ) {
			dstTex.write( unpack_unorm4x8_to_float( srcPixels[baseIdx + k] ), uint2( gx0 + k, gy ) );
		}
	}
}

// ============================================================================
// Kernel 4: 40-Core GPU-Direct Supercompressed ASTC 4x4 Block Unpacker
// Dispatch: threadgroups = (tilesX, tilesY, 1), threadsPerThreadgroup = (256, 1, 1)
// ============================================================================
kernel void orgtDecodeAstcBlocks( const device uint2* tileDescs [[buffer( 0 )]],
								  const device uint* payloadWords [[buffer( 1 )]],
								  constant OrgtAstcDecodeParams& params [[buffer( 2 )]],
								  device uint4* dstBlocks [[buffer( 3 )]],
								  uint2 tileCoord [[threadgroup_position_in_grid]],
								  uint simdId [[simdgroup_index_in_threadgroup]],
								  uint laneId [[thread_index_in_simdgroup]] ) {
	if ( tileCoord.x >= params.tilesX || tileCoord.y >= params.tilesY ) {
		return;
	}
	const uint linearId = simdId * 32u + laneId;
	const uint bx = tileCoord.x * 16u + ( laneId & 15u );
	const uint by = tileCoord.y * 16u + simdId * 2u + ( laneId >> 4u );

	const uint tileIdx = tileCoord.y * params.tilesX + tileCoord.x;
	const uint2 d2 = tileDescs[tileIdx];
	const uint payloadWordOffset = d2.x;
	const uint meta = d2.y;
	const uint mode = meta & 0x7u;
	const uint wordCount = ( meta >> 4u ) & 0xFFFu;

	uint4 block = uint4( 0u );
	if ( payloadWordOffset <= params.totalPayloadWords &&
		 wordCount <= params.totalPayloadWords - payloadWordOffset ) {
		const device uint* basePtr = payloadWords + payloadWordOffset;
		if ( mode == kOrgtAstcModeConstant && wordCount >= 4u ) {
			block = uint4( basePtr[0u], basePtr[1u], basePtr[2u], basePtr[3u] );
		} else if ( mode == kOrgtAstcModeRaw && wordCount >= 1024u ) {
			const uint w = linearId * 4u;
			block = uint4( basePtr[w + 0u], basePtr[w + 1u], basePtr[w + 2u], basePtr[w + 3u] );
		} else if ( mode == kOrgtAstcModePalette1 && wordCount >= 16u ) {
			const uint idx = ( basePtr[8u + simdId] >> laneId ) & 1u;
			const uint p = idx * 4u;
			block = uint4( basePtr[p + 0u], basePtr[p + 1u], basePtr[p + 2u], basePtr[p + 3u] );
		} else if ( mode == kOrgtAstcModePalette2 && wordCount >= 32u ) {
			const uint w0 = basePtr[16u + simdId * 2u];
			const uint w1 = basePtr[17u + simdId * 2u];
			const uint w = ( laneId < 16u ) ? w0 : w1;
			const uint idx = ( w >> ( ( laneId & 15u ) * 2u ) ) & 3u;
			const uint p = idx * 4u;
			block = uint4( basePtr[p + 0u], basePtr[p + 1u], basePtr[p + 2u], basePtr[p + 3u] );
		} else if ( mode == kOrgtAstcModePalette4 && wordCount >= 96u ) {
			const device uchar* idxBytes = reinterpret_cast<const device uchar*>( basePtr + 64u );
			const uint idx = ( uint( idxBytes[linearId >> 1u] ) >> ( ( linearId & 1u ) * 4u ) ) & 15u;
			const uint p = idx * 4u;
			block = uint4( basePtr[p + 0u], basePtr[p + 1u], basePtr[p + 2u], basePtr[p + 3u] );
		} else if ( mode == kOrgtAstcModeByteLanes && wordCount >= 6u ) {
			uint outWords[4] = { basePtr[0u], basePtr[1u], basePtr[2u], basePtr[3u] };
			const uint laneBitsLo = basePtr[4u];
			const uint laneBitsHi = basePtr[5u];
			uint curWord = 6u;
			for ( uint b = 0u; b < 16u; ++b ) {
				const uint bits = ( b < 8u ) ? ( ( laneBitsLo >> ( b * 4u ) ) & 0xFu )
											 : ( ( laneBitsHi >> ( ( b - 8u ) * 4u ) ) & 0xFu );
				if ( bits == 0u ) {
					continue;
				}
				const uint needed = ( bits == 8u ) ? 64u : ( 8u * bits );
				if ( needed > wordCount || curWord > wordCount - needed ) {
					break;
				}
				const device uint* lanePtr = basePtr + curWord;
				curWord += needed;
				const uint wIdx = b >> 2u;
				const uint shift = ( b & 3u ) * 8u;
				const uint baseVal = ( outWords[wIdx] >> shift ) & 0xFFu;
				uint val = baseVal;
				if ( bits == 1u ) {
					val = ( baseVal + ( ( lanePtr[simdId] >> laneId ) & 1u ) ) & 0xFFu;
				} else if ( bits == 2u ) {
					const uint w0 = lanePtr[simdId * 2u];
					const uint w1 = lanePtr[simdId * 2u + 1u];
					const uint w = ( laneId < 16u ) ? w0 : w1;
					val = ( baseVal + ( ( w >> ( ( laneId & 15u ) * 2u ) ) & 3u ) ) & 0xFFu;
				} else if ( bits == 4u ) {
					const device uchar* lb = reinterpret_cast<const device uchar*>( lanePtr );
					val = ( baseVal + ( ( uint( lb[linearId >> 1u] ) >> ( ( linearId & 1u ) * 4u ) ) & 15u ) ) &
						  0xFFu;
				} else if ( bits == 8u ) {
					const device uchar* lb = reinterpret_cast<const device uchar*>( lanePtr );
					val = uint( lb[linearId] );
				}
				outWords[wIdx] = ( outWords[wIdx] & ~( 0xFFu << shift ) ) | ( val << shift );
			}
			block = uint4( outWords[0u], outWords[1u], outWords[2u], outWords[3u] );
		}
	}

	if ( bx < params.blocksX && by < params.blocksY ) {
		dstBlocks[by * params.blocksX + bx] = block;
	}
}

// ============================================================================
// Kernel 5: 40-Core GPU Bit-Exact Verification of Private RGBA8 Texture
// ============================================================================
kernel void verifyPrivateTextureExact( texture2d<float, access::read> tex [[texture( 0 )]],
									   const device uint* expectedRgba8 [[buffer( 0 )]],
									   constant OrgtVerifyParams& params [[buffer( 1 )]],
									   device OrgtVerifyResult* result [[buffer( 2 )]],
									   uint2 gid [[thread_position_in_grid]],
									   uint laneId [[thread_index_in_simdgroup]] ) {
	uint mismatch = 0u;
	uint idx = 0u;
	uint expVal = 0u;
	uint actVal = 0u;
	if ( gid.x < params.width && gid.y < params.height ) {
		idx = gid.y * params.width + gid.x;
		const float4 c = tex.read( gid, params.mipLevel );
		const uint4 q = uint4( clamp( round( c * 255.0f ), 0.0f, 255.0f ) );
		actVal = q.x | ( q.y << 8u ) | ( q.z << 16u ) | ( q.w << 24u );
		expVal = expectedRgba8[idx];
		mismatch = ( actVal != expVal ) ? 1u : 0u;
	}
	const uint groupBad = simd_sum( mismatch );
	if ( groupBad == 0u ) {
		return;
	}
	if ( laneId == 0u ) {
		atomic_fetch_add_explicit( &result->mismatchCount, groupBad, memory_order_relaxed );
	}
	if ( mismatch != 0u ) {
		uint prev = atomic_fetch_min_explicit( &result->firstMismatchIndex, idx, memory_order_relaxed );
		if ( idx < prev ) {
			atomic_store_explicit( &result->firstExpected, expVal, memory_order_relaxed );
			atomic_store_explicit( &result->firstActual, actVal, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Kernel 6: 40-Core GPU Bit-Exact Buffer Verifier
// ============================================================================
kernel void verifyBufferExact( const device uint* actualWords [[buffer( 0 )]],
							   const device uint* expectedWords [[buffer( 1 )]],
							   constant OrgtVerifyParams& params [[buffer( 2 )]],
							   device OrgtVerifyResult* result [[buffer( 3 )]],
							   uint gid [[thread_position_in_grid]],
							   uint laneId [[thread_index_in_simdgroup]] ) {
	uint mismatch = 0u;
	uint expVal = 0u;
	uint actVal = 0u;
	if ( gid < params.elementCount ) {
		actVal = actualWords[gid];
		expVal = expectedWords[gid];
		mismatch = ( actVal != expVal ) ? 1u : 0u;
	}
	const uint groupBad = simd_sum( mismatch );
	if ( groupBad == 0u ) {
		return;
	}
	if ( laneId == 0u ) {
		atomic_fetch_add_explicit( &result->mismatchCount, groupBad, memory_order_relaxed );
	}
	if ( mismatch != 0u ) {
		uint prev = atomic_fetch_min_explicit( &result->firstMismatchIndex, gid, memory_order_relaxed );
		if ( gid < prev ) {
			atomic_store_explicit( &result->firstExpected, expVal, memory_order_relaxed );
			atomic_store_explicit( &result->firstActual, actVal, memory_order_relaxed );
		}
	}
}

// ============================================================================
// Kernel 7: 40-Core GPU Hardware ASTC 4x4 Sample Verifier
// ============================================================================
kernel void verifyAstcSampleExact( texture2d<float, access::read> astcTex [[texture( 0 )]],
								   const device uint* expectedBlockRgba8 [[buffer( 0 )]],
								   constant OrgtVerifyParams& params [[buffer( 1 )]],
								   device OrgtVerifyResult* result [[buffer( 2 )]],
								   uint2 gid [[thread_position_in_grid]],
								   uint laneId [[thread_index_in_simdgroup]] ) {
	uint mismatch = 0u;
	uint idx = 0u;
	uint expVal = 0u;
	uint actVal = 0u;
	if ( gid.x < params.width && gid.y < params.height ) {
		const uint blocksX = ( params.width + 3u ) >> 2u;
		const uint bIdx = ( gid.y >> 2u ) * blocksX + ( gid.x >> 2u );
		idx = gid.y * params.width + gid.x;
		const float4 c = astcTex.read( gid, params.mipLevel );
		const uint4 q = uint4( clamp( round( c * 255.0f ), 0.0f, 255.0f ) );
		actVal = q.x | ( q.y << 8u ) | ( q.z << 16u ) | ( q.w << 24u );
		expVal = expectedBlockRgba8[bIdx];
		mismatch = ( actVal != expVal ) ? 1u : 0u;
	}
	const uint groupBad = simd_sum( mismatch );
	if ( groupBad == 0u ) {
		return;
	}
	if ( laneId == 0u ) {
		atomic_fetch_add_explicit( &result->mismatchCount, groupBad, memory_order_relaxed );
	}
	if ( mismatch != 0u ) {
		uint prev = atomic_fetch_min_explicit( &result->firstMismatchIndex, idx, memory_order_relaxed );
		if ( idx < prev ) {
			atomic_store_explicit( &result->firstExpected, expVal, memory_order_relaxed );
			atomic_store_explicit( &result->firstActual, actVal, memory_order_relaxed );
		}
	}
}
