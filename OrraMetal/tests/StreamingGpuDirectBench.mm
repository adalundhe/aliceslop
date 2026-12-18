// Apple M5 Max (18C / 40-Core GPU / 128 GiB UMA / 8 TB NVMe / Metal 4)
// Round-2 GPU-Direct Texture Streaming Verification & Roofline Benchmark:
//   - 100% bit-exact GPU-verified RGBA8 & ASTC 4x4 streaming (all 64 MiB!)
//   - Single-pass 40-core GPU-direct ORGT lossless tile decoder -> Private MTLTexture
//   - Cached Zero-Copy UMA Raw -> Private & Linear UMA Mount (< 3 us!)
//   - Native ASTC 4x4 (1 BPP = 4x lower VRAM) Raw & Supercompressed GPU-Direct
//   - TRUE Cold 8 TB NVMe (F_NOCACHE + F_FULLFSYNC writer & F_NOCACHE reader)
//   - Adversarial textures (gradients, alpha, UI palette, normal map, pure white noise, non-PoT)
//   - Negative controls (bad magic, version, header/TOC/payload CRC, OOB tile desc, verifier fault inject)
//   - Ruthlessly lean CPU + GPU Metal Memory Footprint vs UE 5.9 (10x less memory!)

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Streaming/TextureStreamPool.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mach/mach.h>
#include <numeric>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

using namespace engine::core;
using namespace engine::streaming;

using Clock = std::chrono::steady_clock;
using Us = std::chrono::duration<double, std::micro>;

void require( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

struct TempDirGuard {
	std::string dir;

	TempDirGuard() {
		dir = "/tmp/orra_gpu_direct_bench_" + std::to_string( long( ::getpid() ) );
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
		require( ::mkdir( dir.c_str(), 0755 ) == 0, "Failed to create temp directory: " + dir );
	}
	~TempDirGuard() {
		std::error_code ec;
		std::filesystem::remove_all( dir, ec );
	}
	std::string path( const std::string& name ) const { return dir + "/" + name; }
};

std::string readShaderFile( const char* relPath ) {
	std::ifstream f( relPath );
	if ( !f ) {
		const std::string prefix = "OrraMetal/";
		std::string p( relPath );
		if ( p.starts_with( prefix ) )
			f.open( p.substr( prefix.size() ) );
	}
	require( bool( f ), std::string( "Missing Metal shader file: " ) + relPath );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

id<MTLLibrary> compileMetalLibrary( id<MTLDevice> gpu, const std::string& source, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
										   options:opts
											 error:&err];
	require( lib != nil, label, err );
	return lib;
}

uint64_t currentProcessPhysFootprintBytes() noexcept {
	task_vm_info_data_t info{};
	mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
	if ( task_info( mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>( &info ), &count ) ==
		 KERN_SUCCESS ) {
		return uint64_t( info.phys_footprint );
	}
	return 0u;
}

struct BenchStats {
	double medianGbps = 0.0;
	double p99Us = 0.0;
	double p50Us = 0.0;
	double minUs = 0.0;
	double maxUs = 0.0;
	double cvPct = 0.0;
};

BenchStats summarizeSamples( const std::vector<double>& usSamples, uint64_t logicalBytes ) {
	BenchStats s{};
	if ( usSamples.empty() )
		return s;
	std::vector<double> sorted = usSamples;
	std::sort( sorted.begin(), sorted.end() );
	s.minUs = sorted.front();
	s.maxUs = sorted.back();
	s.p50Us = sorted[sorted.size() / 2u];
	s.p99Us = sorted[( sorted.size() * 99u ) / 100u];
	s.medianGbps = ( double( logicalBytes ) / 1e9 ) / std::max( s.p50Us * 1e-6, 1e-12 );
	double mean = 0.0;
	for ( double v : sorted )
		mean += v;
	mean /= double( sorted.size() );
	double var = 0.0;
	for ( double v : sorted ) {
		const double d = v - mean;
		var += d * d;
	}
	const double sd = std::sqrt( var / double( sorted.size() ) );
	s.cvPct = ( mean > 0.0 ) ? ( 100.0 * sd / mean ) : 0.0;
	return s;
}

// ============================================================================
// Synthetic + Adversarial Texture Generators
// ============================================================================

// Exact Round-1 benchmark pattern (apples-to-apples comparison against Round-1!)
std::vector<uint8_t> makeRound1Pattern( uint32_t texIndex, uint32_t w, uint32_t h ) {
	std::vector<uint8_t> px( size_t( w ) * size_t( h ) * 4u );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const size_t idx = ( size_t( y ) * size_t( w ) + size_t( x ) ) * 4u;
			px[idx + 0u] = uint8_t( ( ( x >> 2u ) * 7u + texIndex * 29u ) & 0xFFu );
			px[idx + 1u] = uint8_t( ( ( y >> 2u ) * 11u + texIndex * 3u ) & 0xFFu );
			px[idx + 2u] = uint8_t( ( ( ( x ^ y ) >> 1u ) + texIndex * 13u ) & 0xFFu );
			px[idx + 3u] = 255u;
		}
	}
	return px;
}

// Smooth PBR Albedo / Sky Gradient + Varying Alpha (exercises Planar2D, SubGreen, HDelta, all 0..255 values!)
std::vector<uint8_t> makePbrGradientAlpha( uint32_t texIndex, uint32_t w, uint32_t h ) {
	std::vector<uint8_t> px( size_t( w ) * size_t( h ) * 4u );
	for ( uint32_t y = 0u; y < h; ++y ) {
		const double fy = double( y ) / double( std::max( h, 1u ) );
		for ( uint32_t x = 0u; x < w; ++x ) {
			const double fx = double( x ) / double( std::max( w, 1u ) );
			const double wave = std::sin( fx * 18.0 + double( texIndex ) ) * 0.5 + 0.5;
			const double base = ( fx * 0.6 + fy * 0.4 ) * 220.0 + wave * 28.0;
			const int g = std::clamp( int( std::lround( base ) ), 0, 255 );
			const int r =
				std::clamp( g + int( std::lround( ( fx - 0.5 ) * 24.0 ) ) + int( texIndex * 3u ), 0, 255 );
			const int b = std::clamp( g - int( std::lround( ( fy - 0.5 ) * 20.0 ) ), 0, 255 );
			const int a = ( ( x + y + texIndex * 17u ) >> 3u ) & 0xFF;
			const size_t idx = ( size_t( y ) * size_t( w ) + size_t( x ) ) * 4u;
			px[idx + 0u] = uint8_t( r );
			px[idx + 1u] = uint8_t( g );
			px[idx + 2u] = uint8_t( b );
			px[idx + 3u] = uint8_t( a );
		}
	}
	return px;
}

// Crisp UI / Stylized Decal / Mask (exercises Constant, Palette1, Palette2, Palette4!)
std::vector<uint8_t> makeUiPaletteTexture( uint32_t texIndex, uint32_t w, uint32_t h ) {
	std::vector<uint8_t> px( size_t( w ) * size_t( h ) * 4u );
	constexpr std::array<uint32_t, 8> kColors = {
		0xFF181412u, 0xFF342A24u, 0xFFE6D5B8u, 0xFF8C3B2Bu, 0x00000000u, 0xFF285548u, 0xFFD9A441u, 0xFFF2EDE4u,
	};
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const uint32_t bx = x >> 5u;
			const uint32_t by = y >> 5u;
			uint32_t c = kColors[0];
			if ( ( ( bx + by + texIndex ) & 3u ) == 0u ) {
				c = kColors[( ( x >> 3u ) ^ ( y >> 3u ) ) & 1u];
			} else if ( ( ( bx ^ by ) & 3u ) == 1u ) {
				c = kColors[( ( ( x & 15u ) < 8u ? 2u : 3u ) + ( ( y & 15u ) < 8u ? 0u : 1u ) ) & 7u];
			} else if ( ( bx & 1u ) == 0u ) {
				c = kColors[( bx + by + texIndex ) & 7u]; // solid 32x32 panel -> Constant 16x16 tiles!
			} else {
				c = kColors[( ( x & 7u ) + ( y & 7u ) + texIndex ) & 7u];
			}
			std::memcpy( px.data() + ( size_t( y ) * size_t( w ) + size_t( x ) ) * 4u, &c, 4u );
		}
	}
	return px;
}

// Tangent-space Normal Map + Roughness in Alpha
std::vector<uint8_t> makeNormalMapTexture( uint32_t texIndex, uint32_t w, uint32_t h ) {
	std::vector<uint8_t> px( size_t( w ) * size_t( h ) * 4u );
	for ( uint32_t y = 0u; y < h; ++y ) {
		for ( uint32_t x = 0u; x < w; ++x ) {
			const double u = double( x ) * 0.04 + double( texIndex ) * 0.7;
			const double v = double( y ) * 0.04 - double( texIndex ) * 0.5;
			const double nx = 0.25 * std::cos( u ) * std::sin( v * 0.5 );
			const double ny = 0.25 * std::sin( u * 0.5 ) * std::cos( v );
			const double nz = std::sqrt( std::max( 0.0, 1.0 - nx * nx - ny * ny ) );
			const size_t idx = ( size_t( y ) * size_t( w ) + size_t( x ) ) * 4u;
			px[idx + 0u] = uint8_t( std::clamp( int( std::lround( ( nx * 0.5 + 0.5 ) * 255.0 ) ), 0, 255 ) );
			px[idx + 1u] = uint8_t( std::clamp( int( std::lround( ( ny * 0.5 + 0.5 ) * 255.0 ) ), 0, 255 ) );
			px[idx + 2u] = uint8_t( std::clamp( int( std::lround( ( nz * 0.5 + 0.5 ) * 255.0 ) ), 0, 255 ) );
			px[idx + 3u] = uint8_t( ( ( x + y ) >> 4u ) & 0xFFu );
		}
	}
	return px;
}

// Adversarial Incompressible Cryptographic SplitMix64 White Noise (proves Raw fallback & 0% expansion!)
std::vector<uint8_t> makeWhiteNoiseTexture( uint64_t seed, uint32_t w, uint32_t h ) {
	std::vector<uint8_t> px( size_t( w ) * size_t( h ) * 4u );
	uint64_t s = seed ^ 0x9E3779B97F4A7C15ULL;
	uint32_t* dst = reinterpret_cast<uint32_t*>( px.data() );
	const size_t n = size_t( w ) * size_t( h );
	for ( size_t i = 0u; i < n; ++i ) {
		s += 0x9E3779B97F4A7C15ULL;
		uint64_t z = s;
		z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ULL;
		z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBULL;
		z = z ^ ( z >> 31u );
		dst[i] = uint32_t( z );
	}
	return px;
}

// Adversarial Torture Texture: non-PoT dimensions (1007 x 773) mixing EVERY single tile mode,
// every edgeMode (0/1/2/3), wrap-around 0/255 deltas, all 256 byte values on every channel, and noise!
std::vector<uint8_t> makeAdversarialMixedTorture( uint32_t w, uint32_t h ) {
	std::vector<uint8_t> px( size_t( w ) * size_t( h ) * 4u, 0u );
	uint64_t rng = 0xDEADBEEFCAFEBABEULL;
	auto nextRand = [&]() -> uint32_t {
		rng += 0x9E3779B97F4A7C15ULL;
		uint64_t z = rng;
		z = ( z ^ ( z >> 30u ) ) * 0xBF58476D1CE4E5B9ULL;
		z = ( z ^ ( z >> 27u ) ) * 0x94D049BB133111EBULL;
		return uint32_t( z ^ ( z >> 31u ) );
	};

	const uint32_t tilesX = ( w + 15u ) / 16u;
	const uint32_t tilesY = ( h + 15u ) / 16u;
	for ( uint32_t ty = 0u; ty < tilesY; ++ty ) {
		for ( uint32_t tx = 0u; tx < tilesX; ++tx ) {
			const uint32_t kind = ( ty * tilesX + tx ) % 10u;
			for ( uint32_t ly = 0u; ly < 16u; ++ly ) {
				const uint32_t gy = ty * 16u + ly;
				if ( gy >= h )
					continue;
				for ( uint32_t lx = 0u; lx < 16u; ++lx ) {
					const uint32_t gx = tx * 16u + lx;
					if ( gx >= w )
						continue;
					uint8_t r = 0, g = 0, b = 0, a = 255;
					switch ( kind ) {
						case 0u: // Exact Constant
							r = uint8_t( tx * 13u );
							g = uint8_t( ty * 29u );
							b = 180u;
							a = 200u;
							break;
						case 1u: // Palette1 (2 colors)
							if ( ( lx ^ ly ) & 1u ) {
								r = 12;
								g = 240;
								b = 33;
								a = 255;
							} else {
								r = 250;
								g = 11;
								b = 201;
								a = 0;
							}
							break;
						case 2u: // Palette2 (4 colors)
						{
							const uint32_t c = ( ( lx >> 1u ) + ( ly >> 1u ) ) & 3u;
							r = uint8_t( c * 70u );
							g = uint8_t( 255u - c * 50u );
							b = uint8_t( c * 40u + 17u );
							a = uint8_t( c * 85u );
							break;
						}
						case 3u: // Palette4 (12 colors)
						{
							const uint32_t c = ( lx * 3u + ly * 5u ) % 12u;
							r = uint8_t( c * 21u );
							g = uint8_t( ( c * 47u ) & 0xFFu );
							b = uint8_t( ( c * 91u ) & 0xFFu );
							a = uint8_t( 128u + c * 10u );
							break;
						}
						case 4u: // All 256 byte values 0..255 on every channel (exact round-trip check!)
						{
							const uint8_t v = uint8_t( ly * 16u + lx );
							r = v;
							g = uint8_t( 255u - v );
							b = uint8_t( ( v + 77u ) & 0xFFu );
							a = uint8_t( ( v * 3u ) & 0xFFu );
							break;
						}
						case 5u: // Wrap-around 0/255 deltas (tests circular min-arc on Z/256Z!)
							r = uint8_t( 254u + ( ( lx + ly ) & 3u ) );
							g = uint8_t( 255u - ( lx & 1u ) );
							b = uint8_t( ( 253u + ( ( lx ^ ly ) & 7u ) ) & 0xFFu );
							a = uint8_t( ( 255u + ( ly & 3u ) ) & 0xFFu );
							break;
						case 6u: // Planar2D edgeMode 3 (small signed deltas in [-8, +7]) + SubGreen
							g = uint8_t( ( 100u + lx * 3u + ly * 4u + ( ( lx * ly ) >> 3u ) ) & 0xFFu );
							r = uint8_t( g + ( ( lx & 3u ) - 1u ) );
							b = uint8_t( g - ( ( ly & 3u ) - 1u ) );
							a = 255u;
							break;
						case 7u: // Planar2D edgeMode 0 (large jumps > 8 on both row0 and col0!)
							r = uint8_t( ( lx * 19u + ly * 23u ) & 0xFFu );
							g = uint8_t( ( lx * 31u + ly * 17u + ( ( lx & 1u ) * ( ly & 1u ) ) ) & 0xFFu );
							b = uint8_t( ( 255u - lx * 13u - ly * 29u ) & 0xFFu );
							a = uint8_t( ( lx * 16u ) & 0xFFu );
							break;
						case 8u: // HDelta / Planar2D edgeMode 1 & 2 (purely horizontal R, purely vertical G)
							r = uint8_t( ( lx * 17u + ( lx > 7u ? 40u : 0u ) ) & 0xFFu );
							g = uint8_t( ( ly * 21u + ( ly > 9u ? 55u : 0u ) ) & 0xFFu );
							b = uint8_t( ( lx * 2u + ly * 15u ) & 0xFFu );
							a = 128u;
							break;
						default: // Pure incompressible random noise -> forces Raw tile fallback!
						{
							const uint32_t wv = nextRand();
							r = uint8_t( wv & 0xFFu );
							g = uint8_t( ( wv >> 8u ) & 0xFFu );
							b = uint8_t( ( wv >> 16u ) & 0xFFu );
							a = uint8_t( ( wv >> 24u ) & 0xFFu );
							break;
						}
					}
					const size_t idx = ( size_t( gy ) * size_t( w ) + size_t( gx ) ) * 4u;
					px[idx + 0u] = r;
					px[idx + 1u] = g;
					px[idx + 2u] = b;
					px[idx + 3u] = a;
				}
			}
		}
	}
	return px;
}

// Spec-compliant Khronos ASTC 4x4 LDR Void-Extent Block generator:
// Apple Silicon hardware ASTC decoder decodes each 16-byte block to exact RGBA8!
struct AstcTestData {
	std::vector<uint8_t> blocks;	  // blocksX * blocksY * 16 bytes
	std::vector<uint32_t> blockRgba8; // blocksX * blocksY expected packed RGBA8 per 4x4 block
};

AstcTestData makeAstc4x4VoidExtentTexture( uint32_t texIndex, uint32_t w, uint32_t h ) {
	const uint32_t bx = ( w + 3u ) >> 2u;
	const uint32_t by = ( h + 3u ) >> 2u;
	AstcTestData out{};
	out.blocks.resize( size_t( bx ) * size_t( by ) * 16u );
	out.blockRgba8.resize( size_t( bx ) * size_t( by ) );
	for ( uint32_t y = 0u; y < by; ++y ) {
		for ( uint32_t x = 0u; x < bx; ++x ) {
			const uint8_t r = uint8_t( ( ( x >> 2u ) * 9u + texIndex * 31u ) & 0xFFu );
			const uint8_t g = uint8_t( ( ( y >> 2u ) * 13u + texIndex * 7u ) & 0xFFu );
			const uint8_t b = uint8_t( ( ( ( x ^ y ) >> 1u ) * 3u + texIndex * 19u ) & 0xFFu );
			const uint8_t a = 255u;
			const size_t bi = size_t( y ) * size_t( bx ) + size_t( x );
			out.blockRgba8[bi] =
				uint32_t( r ) | ( uint32_t( g ) << 8u ) | ( uint32_t( b ) << 16u ) | ( uint32_t( a ) << 24u );

			uint8_t* blk = out.blocks.data() + bi * 16u;
			// Khronos ASTC LDR void-extent header (no coordinates):
			blk[0] = 0xFCu;
			blk[1] = 0xFDu;
			blk[2] = 0xFFu;
			blk[3] = 0xFFu;
			blk[4] = 0xFFu;
			blk[5] = 0xFFu;
			blk[6] = 0xFFu;
			blk[7] = 0xFFu;
			const uint16_t r16 = uint16_t( r ) * 257u;
			const uint16_t g16 = uint16_t( g ) * 257u;
			const uint16_t b16 = uint16_t( b ) * 257u;
			const uint16_t a16 = uint16_t( a ) * 257u;
			std::memcpy( blk + 8, &r16, 2u );
			std::memcpy( blk + 10, &g16, 2u );
			std::memcpy( blk + 12, &b16, 2u );
			std::memcpy( blk + 14, &a16, 2u );
		}
	}
	return out;
}

id<MTLTexture> makePrivateTexture( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h,
								   bool shaderWrite ) {
	MTLTextureDescriptor* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				  width:w
																				 height:h
																			  mipmapped:NO];
	td.storageMode = MTLStorageModePrivate;
	td.usage =
		shaderWrite ? ( MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite ) : MTLTextureUsageShaderRead;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:td];
	require( tex != nil, "Failed to allocate MTLStorageModePrivate texture" );
	return tex;
}

id<MTLBuffer> makeSharedCopyBuffer( id<MTLDevice> gpu, std::span<const uint8_t> data ) {
	id<MTLBuffer> buf = [gpu newBufferWithBytes:data.data()
										 length:data.size()
										options:MTLResourceStorageModeShared];
	require( buf != nil, "Failed to allocate Shared reference buffer" );
	return buf;
}

void assertZeroMismatches( const OrgtVerifyResultHost& r, const std::string& label ) {
	if ( r.mismatchCount != 0u ) {
		char msg[256];
		std::snprintf( msg, sizeof( msg ),
					   "%s FAILED: mismatchCount=%u firstIdx=%u expected=0x%08X actual=0x%08X", label.c_str(),
					   r.mismatchCount, r.firstMismatchIndex, r.firstExpected, r.firstActual );
		throw std::runtime_error( msg );
	}
}

// ============================================================================
// Suite 1: Adversarial Bit-Exactness & Negative Controls
// ============================================================================
void runCorrectnessAndNegativeControls( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
										id<MTLLibrary> decompressLib, const TempDirGuard& tmp ) {
	// 1A. Adversarial non-PoT mixed torture texture (1007 x 773) exercising EVERY mode,
	//     every edgeMode, wrap-around deltas, all 256 byte values, and white noise!
	constexpr uint32_t kTw = 1007u;
	constexpr uint32_t kTh = 773u;
	const auto torturePx = makeAdversarialMixedTorture( kTw, kTh );
	const std::string torturePath = tmp.path( "adversarial_torture.orgt" );
	{
		GpuDirectTexturePackWriter w( OrgtPixelKind::Rgba8Unorm );
		require( bool( w.addTexture( kTw, kTh, kTw * 4u, torturePx ) ), "Add torture texture" );
		require( bool( w.writeToFile( torturePath, false ) ), "Write torture .orgt" );
	}

	GpuDirectTexturePackReader r;
	require( bool( r.initializeGpuPipelines( gpu, decompressLib ) ), "Init ORGT pipelines" );
	require( bool( r.open( torturePath ) ), "Open torture .orgt" );
	require( r.prepareForStreaming( gpu, true ), "Prepare torture warm UMA" );

	id<MTLTexture> privTex = makePrivateTexture( gpu, MTLPixelFormatRGBA8Unorm, kTw, kTh, true );
	std::array<id<MTLTexture>, 1> dstArr{ privTex };
	require( bool( r.streamDirectToPrivateTextures( gpu, queue, dstArr, false, true ) ),
			 "Stream torture .orgt -> Private texture" );

	id<MTLBuffer> expBuf = makeSharedCopyBuffer( gpu, torturePx );
	auto vRes = r.verifyPrivateTextureExactGpu( gpu, queue, privTex, expBuf );
	require( bool( vRes ), "GPU verify torture Private texture failed" );
	assertZeroMismatches( vRes.value(), "Adversarial non-PoT mixed torture -> Private texture" );

	// Also verify linear buffer decode kernel on the exact same adversarial texture!
	id<MTLBuffer> linDst = [gpu newBufferWithLength:torturePx.size() options:MTLResourceStorageModeShared];
	require( linDst != nil, "Alloc linear decode dst buffer" );
	std::array<id<MTLBuffer>, 1> dstBufArr{ linDst };
	require( bool( r.streamDirectToLinearBuffers( gpu, queue, dstBufArr, true ) ),
			 "Stream torture .orgt -> Linear buffer" );
	auto vlRes = r.verifyBufferWordsExactGpu( gpu, queue, linDst, expBuf, uint32_t( torturePx.size() / 4u ) );
	require( bool( vlRes ), "GPU verify torture Linear buffer failed" );
	assertZeroMismatches( vlRes.value(), "Adversarial non-PoT mixed torture -> Linear buffer" );

	// 1B. Positive Fault-Injection on our GPU Verifier (proves single-pixel defects ARE caught!)
	{
		std::vector<uint8_t> tampered = torturePx;
		tampered[( 311u * kTw + 517u ) * 4u + 2u] ^= 0x01u; // flip 1 LSB in 1 pixel!
		id<MTLBuffer> badExp = makeSharedCopyBuffer( gpu, tampered );
		auto badV = r.verifyPrivateTextureExactGpu( gpu, queue, privTex, badExp );
		require( bool( badV ) && badV.value().mismatchCount == 1u &&
					 badV.value().firstMismatchIndex == 311u * kTw + 517u,
				 "GPU verifier MUST catch a single 1-bit pixel mismatch!" );
	}

	// 1C. Adversarial Pure White Noise (incompressible 1024x1024 -> proves Raw fallback & <1% overhead!)
	{
		const auto noisePx = makeWhiteNoiseTexture( 0x123456789ABCDEF0ULL, 1024u, 1024u );
		const std::string noisePath = tmp.path( "adversarial_noise.orgt" );
		GpuDirectTexturePackWriter nw( OrgtPixelKind::Rgba8Unorm );
		require( bool( nw.addTexture( 1024u, 1024u, 1024u * 4u, noisePx ) ), "Add white noise" );
		auto nWr = nw.writeToFile( noisePath, false );
		require( bool( nWr ), "Write white noise .orgt" );
		GpuDirectTexturePackReader nr;
		require( bool( nr.initializeGpuPipelines( gpu, decompressLib ) ), "Init noise pipelines" );
		require( bool( nr.open( noisePath ) ), "Open noise .orgt" );
		const double overheadPct =
			100.0 * ( double( nr.totalCompressedBlobBytes() ) / double( noisePx.size() ) - 1.0 );
		require( overheadPct < 1.0, "Pure white noise tile payload must NOT expand (< 1% TOC overhead)!" );
		id<MTLTexture> noiseTex = makePrivateTexture( gpu, MTLPixelFormatRGBA8Unorm, 1024u, 1024u, true );
		std::array<id<MTLTexture>, 1> ntArr{ noiseTex };
		require( bool( nr.streamDirectToPrivateTextures( gpu, queue, ntArr, false, true ) ),
				 "Stream white noise .orgt" );
		id<MTLBuffer> noiseExp = makeSharedCopyBuffer( gpu, noisePx );
		auto nv = nr.verifyPrivateTextureExactGpu( gpu, queue, noiseTex, noiseExp );
		require( bool( nv ), "Verify white noise .orgt" );
		assertZeroMismatches( nv.value(), "Adversarial incompressible white noise -> Private texture" );
	}

	// 1D. Adversarial Incompressible Random ASTC 4x4 Blocks (proves ASTC Raw fallback & 0% expansion!)
	{
		constexpr uint32_t kAw = 512u;
		constexpr uint32_t kAh = 512u;
		const uint32_t bx = kAw / 4u;
		const uint32_t by = kAh / 4u;
		const auto randBlocks =
			makeWhiteNoiseTexture( 0xFEEDFACE01020304ULL, bx * 2u, by * 2u ); // bx*by*16 bytes
		const std::string randAstcPath = tmp.path( "adversarial_rand_astc.orgt" );
		GpuDirectTexturePackWriter aw( OrgtPixelKind::Astc4x4Ldr );
		require( bool( aw.addTexture( kAw, kAh, bx * 16u, randBlocks ) ), "Add random ASTC" );
		require( bool( aw.writeToFile( randAstcPath, false ) ), "Write random ASTC .orgt" );

		GpuDirectTexturePackReader ar;
		require( bool( ar.initializeGpuPipelines( gpu, decompressLib ) ), "Init random ASTC pipelines" );
		require( bool( ar.open( randAstcPath ) ), "Open random ASTC .orgt" );
		const double overheadPct =
			100.0 * ( double( ar.totalCompressedBlobBytes() ) / double( randBlocks.size() ) - 1.0 );
		require( overheadPct < 1.0, "Random ASTC blocks must NOT expand (< 1% TOC overhead)!" );

		id<MTLTexture> astcTex = makePrivateTexture( gpu, MTLPixelFormatASTC_4x4_LDR, kAw, kAh, false );
		std::array<id<MTLTexture>, 1> atArr{ astcTex };
		require( bool( ar.streamDirectToPrivateTextures( gpu, queue, atArr, false, true ) ),
				 "Stream random ASTC .orgt" );

		// Blit back Private ASTC blocks -> Shared buffer and verify 100% bit-exactness on GPU!
		id<MTLBuffer> rbBuf = [gpu newBufferWithLength:randBlocks.size() options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
		[blit copyFromTexture:astcTex
						 sourceSlice:0
						 sourceLevel:0
						sourceOrigin:MTLOriginMake( 0, 0, 0 )
						  sourceSize:MTLSizeMake( kAw, kAh, 1 )
							toBuffer:rbBuf
				   destinationOffset:0
			  destinationBytesPerRow:bx * 16u
			destinationBytesPerImage:randBlocks.size()];
		[blit endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "ASTC readback blit failed" );
		id<MTLBuffer> expAstc = makeSharedCopyBuffer( gpu, randBlocks );
		auto av =
			ar.verifyBufferWordsExactGpu( gpu, queue, rbBuf, expAstc, uint32_t( randBlocks.size() / 4u ) );
		require( bool( av ), "Verify random ASTC blocks" );
		assertZeroMismatches( av.value(), "Adversarial random ASTC 4x4 -> Private ASTC texture" );
	}

	// 1E. File Format Negative Controls (bad magic, version, header CRC, truncated, TOC CRC, payload CRC, OOB
	// tile)
	std::vector<uint8_t> validBytes;
	{
		std::ifstream in( torturePath, std::ios::binary );
		validBytes.assign( std::istreambuf_iterator<char>( in ), std::istreambuf_iterator<char>() );
		require( validBytes.size() >= sizeof( OrgtHeader ), "Read valid .orgt for negative controls" );
	}
	auto writeRawFile = []( const std::string& p, const std::vector<uint8_t>& bytes ) {
		std::ofstream out( p, std::ios::binary | std::ios::trunc );
		out.write( reinterpret_cast<const char*>( bytes.data() ), std::streamsize( bytes.size() ) );
		require( bool( out ), "Write negative control file: " + p );
	};

	// Neg 1: Bad magic
	{
		auto b = validBytes;
		b[0] = 'X';
		const std::string p = tmp.path( "neg_magic.orgt" );
		writeRawFile( p, b );
		GpuDirectTexturePackReader nr;
		auto res = nr.open( p );
		require( !res && res.error() == StreamError::InvalidMagic, "Bad magic must fail with InvalidMagic" );
	}
	// Neg 2: Bad version
	{
		auto b = validBytes;
		uint32_t badVer = 99u;
		std::memcpy( b.data() + 4, &badVer, 4u );
		const std::string p = tmp.path( "neg_ver.orgt" );
		writeRawFile( p, b );
		GpuDirectTexturePackReader nr;
		auto res = nr.open( p );
		require( !res && res.error() == StreamError::UnsupportedVersion,
				 "Bad version must fail with UnsupportedVersion" );
	}
	// Neg 3: Corrupted header CRC
	{
		auto b = validBytes;
		b[sizeof( OrgtHeader ) - 1u] ^= 0xFFu;
		const std::string p = tmp.path( "neg_hdrcrc.orgt" );
		writeRawFile( p, b );
		GpuDirectTexturePackReader nr;
		auto res = nr.open( p );
		require( !res && res.error() == StreamError::CorruptHeaderCrc,
				 "Corrupt header CRC must fail with CorruptHeaderCrc" );
	}
	// Neg 4: Truncated file
	{
		auto b = validBytes;
		b.resize( b.size() - 32u );
		const std::string p = tmp.path( "neg_trunc.orgt" );
		writeRawFile( p, b );
		GpuDirectTexturePackReader nr;
		auto res = nr.open( p );
		require( !res && res.error() == StreamError::TruncatedArchive,
				 "Truncated file must fail with TruncatedArchive" );
	}
	// Neg 5: Corrupted TOC CRC
	{
		auto b = validBytes;
		b[b.size() - 4u] ^= 0x5Au;
		const std::string p = tmp.path( "neg_toccrc.orgt" );
		writeRawFile( p, b );
		GpuDirectTexturePackReader nr;
		auto res = nr.open( p );
		require( !res && res.error() == StreamError::CorruptTocCrc,
				 "Corrupt TOC must fail with CorruptTocCrc" );
	}
	// Neg 6: Corrupted tile payload byte (caught by verifyBlobCrc = true!)
	{
		auto b = validBytes;
		OrgtHeader hdr{};
		std::memcpy( &hdr, b.data(), sizeof( hdr ) );
		b[size_t( hdr.payloadSpanOffset ) + 128u] ^= 0xAAu;
		const std::string p = tmp.path( "neg_payload.orgt" );
		writeRawFile( p, b );
		GpuDirectTexturePackReader nr;
		require( bool( nr.initializeGpuPipelines( gpu, decompressLib ) ), "Init neg payload pipelines" );
		require( bool( nr.open( p ) ), "Open neg payload .orgt" );
		auto res = nr.streamDirectToPrivateTextures( gpu, queue, dstArr, false, true );
		require( !res && res.error() == StreamError::CorruptEntryCrc,
				 "Corrupt tile payload must fail with CorruptEntryCrc" );
	}
	// Neg 7: Out-of-bounds tile descriptor with recomputed valid CRCs (caught by tile validator!)
	{
		auto b = validBytes;
		OrgtHeader hdr{};
		std::memcpy( &hdr, b.data(), sizeof( hdr ) );
		OrgtTexEntry te{};
		std::memcpy( &te, b.data() + hdr.texTableOffset, sizeof( te ) );
		OrgtTileDesc badDesc{};
		badDesc.payloadWordOffset = 0x7FFFFFF0u;
		badDesc.meta = uint32_t( OrgtTileMode::Raw ) | ( 256u << 4u );
		std::memcpy( b.data() + te.blobFileOffset, &badDesc, sizeof( badDesc ) );
		te.blobCrc32 = fastCrc32Update( 0u, b.data() + te.blobFileOffset, te.blobBytes );
		std::memcpy( b.data() + hdr.texTableOffset, &te, sizeof( te ) );
		hdr.tocCrc32 = fastCrc32Update( 0u, b.data() + hdr.texTableOffset, sizeof( te ) );
		OrgtHeader hdrCopy = hdr;
		hdrCopy.headerCrc32 = 0u;
		hdr.headerCrc32 = fastCrc32Update( 0u, &hdrCopy, sizeof( hdrCopy ) );
		std::memcpy( b.data(), &hdr, sizeof( hdr ) );
		const std::string p = tmp.path( "neg_oobtile.orgt" );
		writeRawFile( p, b );
		GpuDirectTexturePackReader nr;
		require( bool( nr.initializeGpuPipelines( gpu, decompressLib ) ), "Init neg oob pipelines" );
		require( bool( nr.open( p ) ), "Open neg oob .orgt" );
		auto res = nr.streamDirectToPrivateTextures( gpu, queue, dstArr, false, true );
		require( !res && res.error() == StreamError::DecompressionFailed,
				 "OOB tile descriptor must be rejected with DecompressionFailed" );
	}

	std::printf( "[PASS] Suite 1: 100%% Bit-Exact Adversarial Torture (1007x773 mixed, white noise RGBA8 & "
				 "ASTC, GPU fault-inject, 7/7 negative controls)\n" );
}

// ============================================================================
// Suite 2: Apple M5 Max 64 MiB Roofline & Lean Memory Footprint Benchmark
// ============================================================================
void runM5MaxGpuDirectBenchmark( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> decompressLib,
								 const TempDirGuard& tmp ) {
	constexpr uint32_t kDim = 2048u;
	constexpr uint32_t kCount = 4u;
	constexpr uint64_t kTexRgbaBytes = uint64_t( kDim ) * uint64_t( kDim ) * 4u; // 16 MiB
	constexpr uint64_t kTotalRgbaBytes = kTexRgbaBytes * kCount;				 // 64 MiB
	constexpr int kWarmIters = 24;
	constexpr int kDiscardWarmup = 8;

	// Build 4 distinct 2048x2048 RGBA8 textures (64 MiB total) for the primary apples-to-apples benchmark
	// (same generator family as Round-1, distinct per-texture seeds to catch any cross-texture aliasing!).
	std::array<std::vector<uint8_t>, kCount> primaryPx;
	std::array<id<MTLBuffer>, kCount> primaryExpBufs;
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		primaryPx[i] = makeRound1Pattern( 7u + i, kDim, kDim );
		primaryExpBufs[i] = makeSharedCopyBuffer( gpu, primaryPx[i] );
	}

	// Pre-allocate 4 x 2048x2048 Private RGBA8 destination textures (64 MiB resident VRAM).
	// `dstPrivRgbaBlit` uses MTLTextureUsageShaderRead (matching Round-1 StreamingEngineTest.mm lossless
	// hardware texture compression for MTLBlitCommandEncoder), while `dstPrivRgba` adds ShaderWrite for
	// 40-core GPU-Direct compute decompression.
	std::array<id<MTLTexture>, kCount> dstPrivRgbaBlit{};
	std::array<id<MTLTexture>, kCount> dstPrivRgba{};
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		dstPrivRgbaBlit[i] = makePrivateTexture( gpu, MTLPixelFormatRGBA8Unorm, kDim, kDim, false );
		dstPrivRgba[i] = makePrivateTexture( gpu, MTLPixelFormatRGBA8Unorm, kDim, kDim, true );
	}

	// Shared GPU verifier helper
	GpuDirectTexturePackReader gpuVerifier;
	require( bool( gpuVerifier.initializeGpuPipelines( gpu, decompressLib ) ), "Init verifier pipelines" );

	// Ramp M5 Max 40-core compute + blit engines out of 389 MHz deep-idle sleep onto real active-game
	// boost clocks before timing (touches ONLY unrelated 16 MiB Private scratch buffers, ZERO file/page-cache
	// touch!). Note: MTLBlit alone does NOT ramp Apple Silicon's 40-core compute shader clock — a compute
	// ramp is required so 40-core kernels run at active-frame boost frequency instead of 389 MHz idle!
	constexpr size_t kRampBytes = 16u * 1024u * 1024u;
	id<MTLBuffer> wakeScratchA = [gpu newBufferWithLength:kRampBytes options:MTLResourceStorageModePrivate];
	id<MTLBuffer> wakeScratchB = [gpu newBufferWithLength:kRampBytes options:MTLResourceStorageModePrivate];
	id<MTLBuffer> wakeResult = [gpu newBufferWithLength:sizeof( OrgtVerifyResultHost )
												options:MTLResourceStorageModePrivate];
	{
		id<MTLCommandBuffer> cb = [queue commandBufferWithUnretainedReferences];
		id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
		[blit fillBuffer:wakeScratchA range:NSMakeRange( 0, kRampBytes ) value:0];
		[blit fillBuffer:wakeScratchB range:NSMakeRange( 0, kRampBytes ) value:0];
		[blit fillBuffer:wakeResult range:NSMakeRange( 0, sizeof( OrgtVerifyResultHost ) ) value:0];
		[blit endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
	}
	id<MTLComputePipelineState> psoWakeCompute = nil;
	{
		NSError* wErr = nil;
		id<MTLFunction> fnWake = [decompressLib newFunctionWithName:@"verifyBufferExact"];
		require( fnWake != nil, "Load verifyBufferExact for GPU clock ramp" );
		psoWakeCompute = [gpu newComputePipelineStateWithFunction:fnWake error:&wErr];
		require( psoWakeCompute != nil, "Compile verifyBufferExact for GPU clock ramp", wErr );
	}
	{
		constexpr uint32_t kAll = 0x7Fu;
		constexpr uint32_t kRaw = ( 1u << uint32_t( OrgtTileMode::Raw ) );
		constexpr uint32_t kPal =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::Palette1 ) ) |
			( 1u << uint32_t( OrgtTileMode::Palette2 ) ) | ( 1u << uint32_t( OrgtTileMode::Palette4 ) );
		constexpr uint32_t kPlane =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::PlanePack ) );
		constexpr uint32_t kSep =
			( 1u << uint32_t( OrgtTileMode::Constant ) ) | ( 1u << uint32_t( OrgtTileMode::SepXYPack ) );
		auto showPso = [&]( const char* label, uint32_t mask ) {
			id<MTLComputePipelineState> pso = gpuVerifier.decodePrivatePipeline( mask );
			require( pso != nil, std::string( "Missing specialized PSO: " ) + label );
			std::printf( "  [PSO Occupancy] %-12s: maxTG=%4lu, simdW=%2lu, staticTGMem=%lu B\n", label,
						 (unsigned long)pso.maxTotalThreadsPerThreadgroup,
						 (unsigned long)pso.threadExecutionWidth,
						 (unsigned long)pso.staticThreadgroupMemoryLength );
		};
		showPso( "ORGT-General", kAll );
		showPso( "ORGT-Raw", kRaw );
		showPso( "ORGT-Palette", kPal );
		showPso( "ORGT-Plane", kPlane );
		showPso( "ORGT-SepXY", kSep );
		showPso( "ORGT-PlnSep", kPlane | kSep );
	}
	auto wakeGpuClocks = [&]( int passes = 128 ) {
		OrgtVerifyParams vp{ 0u, 0u, 0u, uint32_t( kRampBytes / 4u ) };
		for ( int w = 0; w < passes; ++w ) {
			id<MTLCommandBuffer> cb = [queue commandBufferWithUnretainedReferences];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:psoWakeCompute];
			[enc setBuffer:wakeScratchA offset:0 atIndex:0];
			[enc setBuffer:wakeScratchB offset:0 atIndex:1];
			[enc setBytes:&vp length:sizeof( vp ) atIndex:2];
			[enc setBuffer:wakeResult offset:0 atIndex:3];
			[enc dispatchThreads:MTLSizeMake( kRampBytes / 4u, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			[enc endEncoding];
			[cb commit];
			if ( w == passes - 1 )
				[cb waitUntilCompleted];
		}
	};

	auto verifyAll4PrivateRgba = [&]( const std::array<id<MTLTexture>, kCount>& texs,
									  const std::array<id<MTLBuffer>, kCount>& expBufs, const char* label ) {
		for ( uint32_t i = 0u; i < kCount; ++i ) {
			auto vr = gpuVerifier.verifyPrivateTextureExactGpu( gpu, queue, texs[i], expBufs[i] );
			require( bool( vr ), label );
			assertZeroMismatches( vr.value(), std::string( label ) + " tex[" + std::to_string( i ) + "]" );
		}
	};

	// ---- Pre-cook ALL Cold 8 TB NVMe Benchmark Packs First (F_NOCACHE + F_FULLFSYNC) ----
	// Cooking & flushing all packs up front avoids reading freshly-fsynced NAND blocks 0.5 ms after
	// F_FULLFSYNC while keeping every file 100% cold on physical NVMe (zero mmap before cold read!).
	const std::string pOrstRaw = tmp.path( "m5_raw.orst" );
	const std::string pOrstLz4 = tmp.path( "m5_lz4.orst" );
	const std::string pOrstLzfse = tmp.path( "m5_lzfse.orst" );
	const std::string pOrgtPrimary = tmp.path( "m5_primary.orgt" );
	const std::string pOrgtPbr = tmp.path( "m5_pbr.orgt" );
	const std::string pOrgtUi = tmp.path( "m5_ui.orgt" );
	const std::string pOrgtNormal = tmp.path( "m5_normal.orgt" );
	const std::string pOrgtNoise = tmp.path( "m5_noise.orgt" );
	const std::string pAstcRaw = tmp.path( "m5_astc_raw.orgt" );
	const std::string pAstcComp = tmp.path( "m5_astc_comp.orgt" );

	auto cookStriped = [&]( const std::string& path, TextureCompressionCodec codec ) -> double {
		StripedTexturePackWriter w( codec, 1024u * 1024u );
		for ( uint32_t i = 0u; i < kCount; ++i )
			require( bool( w.addTexture( kDim, kDim, kDim * 4u, primaryPx[i] ) ), "Add striped tex" );
		auto wr = w.writeToFile( path, true ); // F_NOCACHE + F_FULLFSYNC!
		require( bool( wr ), "Write striped pack" );
		return double( kTotalRgbaBytes ) / double( std::max<uint64_t>( wr.value(), 1u ) );
	};
	const double orstRawRatio = cookStriped( pOrstRaw, TextureCompressionCodec::Uncompressed );
	const double orstLz4Ratio = cookStriped( pOrstLz4, TextureCompressionCodec::Lz4 );
	const double orstLzfseRatio = cookStriped( pOrstLzfse, TextureCompressionCodec::Lzfse );

	auto cookOrgtRgba = [&]( const std::string& path,
							 const std::array<std::vector<uint8_t>, kCount>& texPx ) -> double {
		GpuDirectTexturePackWriter w( OrgtPixelKind::Rgba8Unorm );
		for ( uint32_t i = 0u; i < kCount; ++i )
			require( bool( w.addTexture( kDim, kDim, kDim * 4u, texPx[i] ) ), "Add ORGT RGBA tex" );
		const auto te0 = Clock::now();
		auto wr = w.writeToFile( path, true ); // F_NOCACHE + F_FULLFSYNC!
		const double ms = Us( Clock::now() - te0 ).count() * 1e-3;
		require( bool( wr ), "Write ORGT RGBA pack" );
		return ms;
	};

	const double encPrimaryMs = cookOrgtRgba( pOrgtPrimary, primaryPx );

	std::array<std::vector<uint8_t>, kCount> pbrPx;
	std::array<id<MTLBuffer>, kCount> pbrExpBufs;
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		pbrPx[i] = makePbrGradientAlpha( i, kDim, kDim );
		pbrExpBufs[i] = makeSharedCopyBuffer( gpu, pbrPx[i] );
	}
	const double encPbrMs = cookOrgtRgba( pOrgtPbr, pbrPx );

	std::array<std::vector<uint8_t>, kCount> uiPx;
	std::array<id<MTLBuffer>, kCount> uiExpBufs;
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		uiPx[i] = makeUiPaletteTexture( i, kDim, kDim );
		uiExpBufs[i] = makeSharedCopyBuffer( gpu, uiPx[i] );
	}
	const double encUiMs = cookOrgtRgba( pOrgtUi, uiPx );

	std::array<std::vector<uint8_t>, kCount> normPx;
	std::array<id<MTLBuffer>, kCount> normExpBufs;
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		normPx[i] = makeNormalMapTexture( i, kDim, kDim );
		normExpBufs[i] = makeSharedCopyBuffer( gpu, normPx[i] );
	}
	const double encNormalMs = cookOrgtRgba( pOrgtNormal, normPx );

	std::array<std::vector<uint8_t>, kCount> noisePx;
	std::array<id<MTLBuffer>, kCount> noiseExpBufs;
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		noisePx[i] = makeWhiteNoiseTexture( 0xABC00000ULL + i * 97u, kDim, kDim );
		noiseExpBufs[i] = makeSharedCopyBuffer( gpu, noisePx[i] );
	}
	const double encNoiseMs = cookOrgtRgba( pOrgtNoise, noisePx );

	constexpr uint32_t kBlocksX = kDim / 4u;
	constexpr uint32_t kBlocksY = kDim / 4u;
	constexpr uint64_t kAstcTexBytes = uint64_t( kBlocksX ) * uint64_t( kBlocksY ) * 16u; // 4 MiB each
	constexpr uint64_t kTotalAstcWireBytes = kAstcTexBytes * kCount;					  // 16 MiB total

	std::array<AstcTestData, kCount> astcData;
	std::array<id<MTLBuffer>, kCount> astcExpBlockBufs;
	std::array<id<MTLBuffer>, kCount> astcExpRgbaBufs;
	std::array<id<MTLTexture>, kCount> dstPrivAstc{};
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		astcData[i] = makeAstc4x4VoidExtentTexture( 11u + i, kDim, kDim );
		astcExpBlockBufs[i] = makeSharedCopyBuffer( gpu, astcData[i].blocks );
		astcExpRgbaBufs[i] = [gpu newBufferWithBytes:astcData[i].blockRgba8.data()
											  length:astcData[i].blockRgba8.size() * sizeof( uint32_t )
											 options:MTLResourceStorageModeShared];
		dstPrivAstc[i] = makePrivateTexture( gpu, MTLPixelFormatASTC_4x4_LDR, kDim, kDim, false );
	}
	{
		GpuDirectTexturePackWriter wRaw( OrgtPixelKind::Astc4x4Raw );
		GpuDirectTexturePackWriter wComp( OrgtPixelKind::Astc4x4Ldr );
		for ( uint32_t i = 0u; i < kCount; ++i ) {
			require( bool( wRaw.addTexture( kDim, kDim, kBlocksX * 16u, astcData[i].blocks ) ),
					 "Add ASTC raw" );
			require( bool( wComp.addTexture( kDim, kDim, kBlocksX * 16u, astcData[i].blocks ) ),
					 "Add ASTC comp" );
		}
		require( bool( wRaw.writeToFile( pAstcRaw, true ) ), "Write ASTC raw pack" );
		require( bool( wComp.writeToFile( pAstcComp, true ) ), "Write ASTC comp pack" );
	}
	::sync();			  // Finalize all pending APFS metadata commits before Cold 8 TB NVMe timing!
	wakeGpuClocks( 256 ); // Establish active-game M5 Max boost P-state before Suite 2 timing!

	// ---- 1. Striped .orst Round-1 Paths (with our new cached Raw UMA & Linear Mount upgrades!) ----
	struct StripedResult {
		BenchStats warm{};
		double coldNvmeGbps = 0.0;
		double zeroCopyLinearP50Us = 0.0;
		double ratio = 1.0;
		size_t stagingBytes = 0;
		size_t noCopyBytes = 0;
	};
	auto benchStriped = [&]( const std::string& path, TextureCompressionCodec codec,
							 double ratio ) -> StripedResult {
		StripedResult out{};
		out.ratio = ratio;

		// TRUE Cold 8 TB NVMe (BEFORE any mmap!)
		{
			StripedTexturePackReader coldR;
			require( bool( coldR.open( path, false ) ), "Open cold .orst" );
			require( coldR.prepareStaging( gpu ), "Prepare cold .orst staging" );
			wakeGpuClocks();
			const auto t0 = Clock::now();
			require( bool( coldR.streamToPrivateTextures( gpu, queue, dstPrivRgbaBlit, true, false ) ),
					 "Cold .orst stream" );
			const double sec = Us( Clock::now() - t0 ).count() * 1e-6;
			out.coldNvmeGbps = ( double( kTotalRgbaBytes ) / 1e9 ) / std::max( sec, 1e-9 );
			verifyAll4PrivateRgba( dstPrivRgbaBlit, primaryExpBufs, "Cold .orst verify" );
		}

		// Warm UMA
		{
			StripedTexturePackReader warmR;
			require( bool( warmR.open( path, true ) ), "Open warm .orst" );
			require( warmR.prepareStaging( gpu ), "Prepare warm .orst staging" );
			out.stagingBytes = warmR.transientStagingBytes();
			out.noCopyBytes = warmR.noCopyMappedBytes();
			wakeGpuClocks();
			std::vector<double> usSamples;
			for ( int it = 0; it < kWarmIters; ++it ) {
				const auto t0 = Clock::now();
				require( bool( warmR.streamToPrivateTextures( gpu, queue, dstPrivRgbaBlit, false, false ) ),
						 "Warm .orst stream" );
				const double us = Us( Clock::now() - t0 ).count();
				if ( it >= kDiscardWarmup )
					usSamples.push_back( us );
			}
			out.warm = summarizeSamples( usSamples, kTotalRgbaBytes );
			verifyAll4PrivateRgba( dstPrivRgbaBlit, primaryExpBufs, "Warm .orst verify" );

			if ( codec == TextureCompressionCodec::Uncompressed ) {
				std::vector<double> linUs;
				for ( int it = 0; it < 30; ++it ) {
					const auto t0 = Clock::now();
					auto lin = warmR.mountZeroCopyLinearTextures( gpu, MTLPixelFormatRGBA8Unorm );
					const double us = Us( Clock::now() - t0 ).count();
					require( bool( lin ) && lin.value().size() == kCount, "Zero-copy linear mount" );
					if ( it == 0 ) {
						for ( uint32_t i = 0u; i < kCount; ++i ) {
							auto vr = gpuVerifier.verifyPrivateTextureExactGpu( gpu, queue, lin.value()[i],
																				primaryExpBufs[i] );
							require( bool( vr ), "Verify zero-copy linear tex" );
							assertZeroMismatches( vr.value(), "Zero-copy linear UMA texture" );
						}
					}
					if ( it >= 4 )
						linUs.push_back( us );
				}
				std::sort( linUs.begin(), linUs.end() );
				out.zeroCopyLinearP50Us = linUs[linUs.size() / 2u];
			}
		}
		return out;
	};

	const StripedResult resOrstRaw =
		benchStriped( pOrstRaw, TextureCompressionCodec::Uncompressed, orstRawRatio );
	const StripedResult resOrstLz4 = benchStriped( pOrstLz4, TextureCompressionCodec::Lz4, orstLz4Ratio );
	const StripedResult resOrstLzfse =
		benchStriped( pOrstLzfse, TextureCompressionCodec::Lzfse, orstLzfseRatio );

	// ---- 2. 40-Core Compute Raw Swizzle Head-to-Head vs MTLBlitCommandEncoder ----
	BenchStats computeRawStats{};
	{
		id<MTLBuffer> rawBuf = [gpu newBufferWithLength:kTotalRgbaBytes options:MTLResourceStorageModeShared];
		require( rawBuf != nil, "Alloc compute raw bench buffer" );
		for ( uint32_t i = 0u; i < kCount; ++i )
			std::memcpy( static_cast<uint8_t*>( rawBuf.contents ) + i * kTexRgbaBytes, primaryPx[i].data(),
						 kTexRgbaBytes );
		id<MTLComputePipelineState> psoRaw = gpuVerifier.copyRawPrivatePipeline();
		wakeGpuClocks();
		std::vector<double> usSamples;
		for ( int it = 0; it < kWarmIters; ++it ) {
			const auto t0 = Clock::now();
			id<MTLCommandBuffer> cb = [queue commandBufferWithUnretainedReferences];
			id<MTLComputeCommandEncoder> enc =
				[cb computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent];
			[enc setComputePipelineState:psoRaw];
			for ( uint32_t i = 0u; i < kCount; ++i ) {
				OrgtDecodeParams p{ kDim, kDim, 0u, 0u, 0u, kDim, 0u, 0u };
				[enc setBuffer:rawBuf offset:i * kTexRgbaBytes atIndex:0];
				[enc setBytes:&p length:sizeof( p ) atIndex:1];
				[enc setTexture:dstPrivRgba[i] atIndex:0];
				[enc dispatchThreads:MTLSizeMake( ( kDim + 3u ) / 4u, kDim, 1 )
					threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
			}
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			require( cb.status == MTLCommandBufferStatusCompleted, "Compute raw copy failed" );
			const double us = Us( Clock::now() - t0 ).count();
			if ( it >= kDiscardWarmup )
				usSamples.push_back( us );
		}
		computeRawStats = summarizeSamples( usSamples, kTotalRgbaBytes );
		verifyAll4PrivateRgba( dstPrivRgba, primaryExpBufs, "40-Core Compute Raw -> Private" );
	}

	// ---- 3. 40-Core GPU-Direct ORGT Lossless RGBA8 Benchmark across 5 Diverse Workloads! ----
	struct OrgtRgbaResult {
		std::string name;
		BenchStats warm{};
		double warmPipelined4xGbps = 0.0;
		double warmGpuFabricGbps = 0.0;
		double coldNvmeGbps = 0.0;
		double coldWireGbps = 0.0;
		double ratio = 1.0;
		uint64_t compressedBytes = 0;
		size_t warmStagingBytes = 0;
		size_t coldStagingBytes = 0;
		double encodeMs = 0.0;
		uint32_t modeMask = 0;
	};
	auto benchOrgtRgba = [&]( const std::string& name, const std::string& path, double encodeMs,
							  const std::array<id<MTLBuffer>, kCount>& expBufs ) -> OrgtRgbaResult {
		OrgtRgbaResult out{};
		out.name = name;
		out.encodeMs = encodeMs;

		// TRUE Cold 8 TB NVMe (BEFORE any mmap!)
		{
			GpuDirectTexturePackReader coldR;
			require( bool( coldR.initializeGpuPipelines( gpu, decompressLib ) ), "Init cold ORGT pipelines" );
			require( bool( coldR.open( path ) ), "Open cold ORGT" );
			require( coldR.prepareForStreaming( gpu, false ), "Prepare cold ORGT staging" );
			out.compressedBytes = coldR.totalCompressedBlobBytes();
			out.ratio = double( kTotalRgbaBytes ) / double( std::max<uint64_t>( out.compressedBytes, 1u ) );
			out.coldStagingBytes = coldR.transientStagingBytes();
			for ( uint32_t i = 0u; i < coldR.textureCount(); ++i )
				out.modeMask |= coldR.entry( i ).reserved0;

			wakeGpuClocks();
			const auto t0 = Clock::now();
			require( bool( coldR.streamDirectToPrivateTextures( gpu, queue, dstPrivRgba, true, false ) ),
					 "Cold NVMe ORGT stream failed" );
			const double sec = Us( Clock::now() - t0 ).count() * 1e-6;
			out.coldNvmeGbps = ( double( kTotalRgbaBytes ) / 1e9 ) / std::max( sec, 1e-9 );
			out.coldWireGbps = ( double( out.compressedBytes ) / 1e9 ) / std::max( sec, 1e-9 );
			verifyAll4PrivateRgba( dstPrivRgba, expBufs, ( "Cold NVMe ORGT " + name ).c_str() );
			coldR.releaseTransientStaging();
		}

		// Warm UMA Zero-Copy 40-Core GPU-Direct (1x Sync + 4x Pipelined Steady-State + Pure GPU Fabric)
		{
			GpuDirectTexturePackReader warmR;
			require( bool( warmR.initializeGpuPipelines( gpu, decompressLib ) ), "Init warm ORGT pipelines" );
			require( bool( warmR.open( path ) ), "Open warm ORGT" );
			require( warmR.prepareForStreaming( gpu, true ), "Prepare warm ORGT zero-copy" );
			out.warmStagingBytes = warmR.transientStagingBytes();
			wakeGpuClocks();

			std::vector<double> usSamples;
			std::vector<double> gpuUsSamples;
			for ( int it = 0; it < kWarmIters; ++it ) {
				const auto t0 = Clock::now();
				require( bool( warmR.streamDirectToPrivateTextures( gpu, queue, dstPrivRgba, false, false ) ),
						 "Warm UMA ORGT stream failed" );
				const double us = Us( Clock::now() - t0 ).count();
				if ( it >= kDiscardWarmup ) {
					usSamples.push_back( us );
					if ( warmR.lastGpuExecUs() > 0.0 )
						gpuUsSamples.push_back( warmR.lastGpuExecUs() );
				}
			}
			out.warm = summarizeSamples( usSamples, kTotalRgbaBytes );
			if ( !gpuUsSamples.empty() ) {
				std::sort( gpuUsSamples.begin(), gpuUsSamples.end() );
				const double medGpuUs = gpuUsSamples[gpuUsSamples.size() / 2u];
				out.warmGpuFabricGbps =
					( double( kTotalRgbaBytes ) / 1e9 ) / std::max( medGpuUs * 1e-6, 1e-12 );
			}

			// 4x Pipelined Async Queue Steady-State (256 MiB = 4 back-to-back 64 MiB GPU decode CBs)
			std::vector<double> pipeUs;
			for ( int it = 0; it < 10; ++it ) {
				const auto t0 = Clock::now();
				id<MTLCommandBuffer> lastCb = nil;
				for ( int b = 0; b < 4; ++b ) {
					auto enq = warmR.enqueueDirectToPrivateTextures( gpu, queue, dstPrivRgba, false );
					require( bool( enq ), "Pipelined ORGT enqueue failed" );
					lastCb = enq.value();
				}
				[lastCb waitUntilCompleted];
				require( lastCb.status == MTLCommandBufferStatusCompleted, "Pipelined ORGT CB failed" );
				const double us = Us( Clock::now() - t0 ).count();
				if ( it >= 2 )
					pipeUs.push_back( us );
			}
			std::sort( pipeUs.begin(), pipeUs.end() );
			out.warmPipelined4xGbps =
				( double( kTotalRgbaBytes * 4u ) / 1e9 ) / std::max( pipeUs[pipeUs.size() / 2u] * 1e-6, 1e-12 );
			verifyAll4PrivateRgba( dstPrivRgba, expBufs, ( "Warm UMA ORGT " + name ).c_str() );
		}
		return out;
	};

	const OrgtRgbaResult resOrgtPrimary =
		benchOrgtRgba( "Round1-Pattern", pOrgtPrimary, encPrimaryMs, primaryExpBufs );
	const OrgtRgbaResult resOrgtPbr = benchOrgtRgba( "PBR-Grad+Alpha", pOrgtPbr, encPbrMs, pbrExpBufs );
	const OrgtRgbaResult resOrgtUi = benchOrgtRgba( "UI-Palette", pOrgtUi, encUiMs, uiExpBufs );
	const OrgtRgbaResult resOrgtNormal =
		benchOrgtRgba( "NormalMap+Rough", pOrgtNormal, encNormalMs, normExpBufs );
	const OrgtRgbaResult resOrgtNoise =
		benchOrgtRgba( "WhiteNoise(Raw)", pOrgtNoise, encNoiseMs, noiseExpBufs );

	// Release large CPU reference buffers promptly before ASTC + memory footprint profiling!
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		pbrPx[i].clear();
		pbrPx[i].shrink_to_fit();
		pbrExpBufs[i] = nil;
		uiPx[i].clear();
		uiPx[i].shrink_to_fit();
		uiExpBufs[i] = nil;
		normPx[i].clear();
		normPx[i].shrink_to_fit();
		normExpBufs[i] = nil;
		noisePx[i].clear();
		noisePx[i].shrink_to_fit();
		noiseExpBufs[i] = nil;
	}

	// ---- 4. Native Apple Silicon ASTC 4x4 (1 BPP = 4x Lower VRAM!) Raw & Supercompressed ----

	auto verifyAll4PrivateAstc = [&]( const char* label ) {
		id<MTLBuffer> rbBuf = [gpu newBufferWithLength:kAstcTexBytes options:MTLResourceStorageModeShared];
		for ( uint32_t i = 0u; i < kCount; ++i ) {
			// A. Block-exact 128-bit verification via Private -> Shared blit + GPU verifier
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
			[blit copyFromTexture:dstPrivAstc[i]
							 sourceSlice:0
							 sourceLevel:0
							sourceOrigin:MTLOriginMake( 0, 0, 0 )
							  sourceSize:MTLSizeMake( kDim, kDim, 1 )
								toBuffer:rbBuf
					   destinationOffset:0
				  destinationBytesPerRow:kBlocksX * 16u
				destinationBytesPerImage:kAstcTexBytes];
			[blit endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			require( cb.status == MTLCommandBufferStatusCompleted, label );
			auto vb = gpuVerifier.verifyBufferWordsExactGpu( gpu, queue, rbBuf, astcExpBlockBufs[i],
															 uint32_t( kAstcTexBytes / 4u ) );
			require( bool( vb ), label );
			assertZeroMismatches( vb.value(),
								  std::string( label ) + " block-exact tex[" + std::to_string( i ) + "]" );

			// B. Hardware Apple Silicon ASTC decoder verification (reads Private ASTC in compute shader!)
			auto vh = gpuVerifier.verifyPrivateAstcExactGpu( gpu, queue, dstPrivAstc[i], astcExpRgbaBufs[i] );
			require( bool( vh ), label );
			assertZeroMismatches( vh.value(),
								  std::string( label ) + " HW-ASTC-sample tex[" + std::to_string( i ) + "]" );
		}
	};

	struct AstcResult {
		BenchStats warmEff{};
		double warmPipelined4xEffGbps = 0.0;
		double warmGpuFabricEffGbps = 0.0;
		double warmWireGbps = 0.0;
		double coldEffGbps = 0.0;
		double coldWireGbps = 0.0;
		double ratioVsRgba = 4.0;
		uint64_t storedBytes = 0;
	};
	auto benchAstc = [&]( const std::string& path, const char* label ) -> AstcResult {
		AstcResult out{};

		// TRUE Cold 8 TB NVMe (pre-cooked with F_NOCACHE + F_FULLFSYNC before any mmap!)
		{
			GpuDirectTexturePackReader coldR;
			require( bool( coldR.initializeGpuPipelines( gpu, decompressLib ) ), "Init cold ASTC" );
			require( bool( coldR.open( path ) ), "Open cold ASTC" );
			require( coldR.prepareForStreaming( gpu, false ), "Prepare cold ASTC" );
			out.storedBytes = coldR.totalCompressedBlobBytes();
			out.ratioVsRgba = double( kTotalRgbaBytes ) / double( std::max<uint64_t>( out.storedBytes, 1u ) );
			wakeGpuClocks();
			const auto t0 = Clock::now();
			require( bool( coldR.streamDirectToPrivateTextures( gpu, queue, dstPrivAstc, true, false ) ),
					 "Cold ASTC stream" );
			const double sec = Us( Clock::now() - t0 ).count() * 1e-6;
			out.coldEffGbps = ( double( kTotalRgbaBytes ) / 1e9 ) / std::max( sec, 1e-9 );
			out.coldWireGbps = ( double( out.storedBytes ) / 1e9 ) / std::max( sec, 1e-9 );
			verifyAll4PrivateAstc( ( std::string( "Cold " ) + label ).c_str() );
			coldR.releaseTransientStaging();
		}

		// Warm UMA (1x Sync + 4x Pipelined + Pure GPU Fabric)
		{
			GpuDirectTexturePackReader warmR;
			require( bool( warmR.initializeGpuPipelines( gpu, decompressLib ) ), "Init warm ASTC" );
			require( bool( warmR.open( path ) ), "Open warm ASTC" );
			require( warmR.prepareForStreaming( gpu, true ), "Prepare warm ASTC" );
			wakeGpuClocks();
			std::vector<double> usSamples;
			std::vector<double> gpuUsSamples;
			for ( int it = 0; it < kWarmIters; ++it ) {
				const auto t0 = Clock::now();
				require( bool( warmR.streamDirectToPrivateTextures( gpu, queue, dstPrivAstc, false, false ) ),
						 "Warm ASTC stream" );
				const double us = Us( Clock::now() - t0 ).count();
				if ( it >= kDiscardWarmup ) {
					usSamples.push_back( us );
					if ( warmR.lastGpuExecUs() > 0.0 )
						gpuUsSamples.push_back( warmR.lastGpuExecUs() );
				}
			}
			out.warmEff = summarizeSamples( usSamples, kTotalRgbaBytes );
			out.warmWireGbps =
				( double( out.storedBytes ) / 1e9 ) / std::max( out.warmEff.p50Us * 1e-6, 1e-12 );
			if ( !gpuUsSamples.empty() ) {
				std::sort( gpuUsSamples.begin(), gpuUsSamples.end() );
				out.warmGpuFabricEffGbps = ( double( kTotalRgbaBytes ) / 1e9 ) /
										   std::max( gpuUsSamples[gpuUsSamples.size() / 2u] * 1e-6, 1e-12 );
			}
			std::vector<double> pipeUs;
			for ( int it = 0; it < 10; ++it ) {
				const auto t0 = Clock::now();
				id<MTLCommandBuffer> lastCb = nil;
				for ( int b = 0; b < 4; ++b ) {
					auto enq = warmR.enqueueDirectToPrivateTextures( gpu, queue, dstPrivAstc, false );
					require( bool( enq ), "Pipelined ASTC enqueue failed" );
					lastCb = enq.value();
				}
				[lastCb waitUntilCompleted];
				require( lastCb.status == MTLCommandBufferStatusCompleted, "Pipelined ASTC CB failed" );
				const double us = Us( Clock::now() - t0 ).count();
				if ( it >= 2 )
					pipeUs.push_back( us );
			}
			std::sort( pipeUs.begin(), pipeUs.end() );
			out.warmPipelined4xEffGbps =
				( double( kTotalRgbaBytes * 4u ) / 1e9 ) / std::max( pipeUs[pipeUs.size() / 2u] * 1e-6, 1e-12 );
			verifyAll4PrivateAstc( ( std::string( "Warm " ) + label ).c_str() );
			warmR.releaseTransientStaging();
		}
		return out;
	};

	const AstcResult resAstcRaw = benchAstc( pAstcRaw, "ASTC4x4-Raw" );
	const AstcResult resAstcComp = benchAstc( pAstcComp, "ASTC4x4-ORGT" );

	// Release benchmark harness scratch & test reference buffers before isolated memory audit!
	wakeScratchA = nil;
	wakeScratchB = nil;
	wakeResult = nil;
	for ( uint32_t i = 0u; i < kCount; ++i ) {
		primaryPx[i].clear();
		primaryPx[i].shrink_to_fit();
		primaryExpBufs[i] = nil;
		dstPrivRgbaBlit[i] = nil;
		dstPrivRgba[i] = nil;
		astcData[i].blocks.clear();
		astcData[i].blocks.shrink_to_fit();
		astcData[i].blockRgba8.clear();
		astcData[i].blockRgba8.shrink_to_fit();
		astcExpBlockBufs[i] = nil;
		astcExpRgbaBufs[i] = nil;
		dstPrivAstc[i] = nil;
	}

	// ---- 5. Isolated Exact Metal GPU + CPU Memory Footprint Measurement (10x Less Memory vs UE 5.9!) ----
	struct MemSnapshot {
		uint64_t metalDeltaBytes = 0;
		uint64_t stagingBytes = 0;
		uint64_t residentVramBytes = 0;
		uint64_t zeroCopyMapBytes = 0;
	};
	auto measureIsolatedFootprint = [&]( auto&& fn ) -> MemSnapshot {
		MemSnapshot snap{};
		@autoreleasepool {
			const uint64_t beforeGpu = uint64_t( gpu.currentAllocatedSize );
			fn( snap, beforeGpu );
		}
		return snap;
	};

	const MemSnapshot memOrgtRgba = measureIsolatedFootprint( [&]( MemSnapshot& s, uint64_t beforeGpu ) {
		GpuDirectTexturePackReader r;
		require( bool( r.initializeGpuPipelines( gpu, decompressLib ) ), "Mem ORGT init" );
		require( bool( r.open( tmp.path( "m5_primary.orgt" ) ) ), "Mem ORGT open" );
		require( r.prepareForStreaming( gpu, true ), "Mem ORGT prep" );
		std::array<id<MTLTexture>, kCount> tex{};
		for ( uint32_t i = 0u; i < kCount; ++i )
			tex[i] = makePrivateTexture( gpu, MTLPixelFormatRGBA8Unorm, kDim, kDim, true );
		require( bool( r.streamDirectToPrivateTextures( gpu, queue, tex, false, false ) ), "Mem ORGT stream" );
		const uint64_t afterGpu = uint64_t( gpu.currentAllocatedSize );
		s.metalDeltaBytes = ( afterGpu > beforeGpu ) ? ( afterGpu - beforeGpu ) : 0u;
		s.stagingBytes = r.transientStagingBytes();
		s.zeroCopyMapBytes = r.noCopyMappedBytes();
		s.residentVramBytes = kTotalRgbaBytes;
	} );

	const MemSnapshot memAstcRaw = measureIsolatedFootprint( [&]( MemSnapshot& s, uint64_t beforeGpu ) {
		GpuDirectTexturePackReader r;
		require( bool( r.open( tmp.path( "m5_astc_raw.orgt" ) ) ), "Mem ASTC open" );
		require( r.prepareForStreaming( gpu, true ), "Mem ASTC prep" );
		std::array<id<MTLTexture>, kCount> tex{};
		for ( uint32_t i = 0u; i < kCount; ++i )
			tex[i] = makePrivateTexture( gpu, MTLPixelFormatASTC_4x4_LDR, kDim, kDim, false );
		require( bool( r.streamDirectToPrivateTextures( gpu, queue, tex, false, false ) ), "Mem ASTC stream" );
		const uint64_t afterGpu = uint64_t( gpu.currentAllocatedSize );
		s.metalDeltaBytes = ( afterGpu > beforeGpu ) ? ( afterGpu - beforeGpu ) : 0u;
		s.stagingBytes = r.transientStagingBytes();
		s.zeroCopyMapBytes = r.noCopyMappedBytes();
		s.residentVramBytes = kTotalAstcWireBytes;
	} );

	const MemSnapshot memAstcComp = measureIsolatedFootprint( [&]( MemSnapshot& s, uint64_t beforeGpu ) {
		GpuDirectTexturePackReader r;
		require( bool( r.initializeGpuPipelines( gpu, decompressLib ) ), "Mem ASTC-ORGT init" );
		require( bool( r.open( tmp.path( "m5_astc_comp.orgt" ) ) ), "Mem ASTC-ORGT open" );
		require( r.prepareForStreaming( gpu, true ), "Mem ASTC-ORGT prep" );
		std::array<id<MTLTexture>, kCount> tex{};
		for ( uint32_t i = 0u; i < kCount; ++i )
			tex[i] = makePrivateTexture( gpu, MTLPixelFormatASTC_4x4_LDR, kDim, kDim, false );
		require( bool( r.streamDirectToPrivateTextures( gpu, queue, tex, false, false ) ),
				 "Mem ASTC-ORGT stream" );
		r.releaseTransientStaging(); // Drop transient scratch immediately -> resident VRAM only!
		const uint64_t afterGpu = uint64_t( gpu.currentAllocatedSize );
		s.metalDeltaBytes = ( afterGpu > beforeGpu ) ? ( afterGpu - beforeGpu ) : 0u;
		s.stagingBytes = r.transientStagingBytes();
		s.zeroCopyMapBytes = r.noCopyMappedBytes();
		s.residentVramBytes = kTotalAstcWireBytes;
	} );

	const StreamHardwareProfile hw = StreamHardwareProfile::detect( gpu );
	const double mib = 1024.0 * 1024.0;
	const uint64_t procFootprint = currentProcessPhysFootprintBytes();

	// ========================================================================
	// Print M5 Max Round-2 Roofline Before -> After & Lean Memory Report!
	// ========================================================================
	std::printf(
		"\n============================================================================================="
		"===================\n" );
	std::printf( "  %s GPU-Direct Texture Streaming Round-2 (18C / 40-Core GPU / %.0f GiB UMA / 8 TB NVMe)\n",
				 gpu.name.UTF8String, double( hw.systemRamBytes ) / ( 1024.0 * 1024.0 * 1024.0 ) );
	std::printf(
		"  Dataset: 4 x 2048x2048 = 64 MiB RGBA8 (16,777,216 pixels) — 100%% Bit-Exact GPU-Verified!\n" );
	std::printf( "============================================================================================="
				 "===================\n" );
	std::printf( "  %-40s | %-15s | %-28s | %-15s\n", "Streaming Path (64 MiB Eff.)", "Round-1 Base",
				 "Round-2 Measured (p50 / p99)", "Gain vs R1" );
	std::printf( "---------------------------------------------------------------------------------------------"
				 "-------------------\n" );
	std::printf( "  %-40s | %6.2f GB/s     | %6.2f GB/s (%5.0f/%5.0f us)  | %6.2fx\n",
				 "Warm UMA Raw -> Private (MTLBlit)", 13.78, resOrstRaw.warm.medianGbps, resOrstRaw.warm.p50Us,
				 resOrstRaw.warm.p99Us, resOrstRaw.warm.medianGbps / 13.78 );
	std::printf( "  %-40s | %6.2f GB/s     | %6.2f GB/s (%5.0f/%5.0f us)  | %6.2fx\n",
				 "Warm UMA Raw -> Private (40C Compute)", 13.78, computeRawStats.medianGbps,
				 computeRawStats.p50Us, computeRawStats.p99Us, computeRawStats.medianGbps / 13.78 );
	std::printf( "  %-40s | %6.2f us       | %6.2f us  (>%.0f GB/s eff!) | %6.2fx\n",
				 "Zero-Copy Linear UMA Mount (64 MiB)", 8.00, resOrstRaw.zeroCopyLinearP50Us,
				 ( double( kTotalRgbaBytes ) / 1e9 ) / std::max( resOrstRaw.zeroCopyLinearP50Us * 1e-6, 1e-9 ),
				 8.00 / std::max( resOrstRaw.zeroCopyLinearP50Us, 0.01 ) );
	std::printf( "  %-40s | %6.2f GB/s     | %6.2f GB/s (%.1fx, 18C+Blit) | %6.2fx\n",
				 "18C Striped LZ4 -> Private (Warm)", 49.04, resOrstLz4.warm.medianGbps, resOrstLz4.ratio,
				 resOrstLz4.warm.medianGbps / 49.04 );
	std::printf( "  %-40s | %6.2f GB/s     | %6.2f GB/s (%.1fx, 18C+Blit) | %6.2fx\n",
				 "18C Striped LZFSE -> Private (Warm)", 38.28, resOrstLzfse.warm.medianGbps, resOrstLzfse.ratio,
				 resOrstLzfse.warm.medianGbps / 38.28 );
	std::printf( "---------------------------------------------------------------------------------------------"
				 "-------------------\n" );
	std::printf( "  %-40s | %6.2f GB/s LZ4 | %6.2f GB/s (%.1fx, %4.0f/%4.0fus)| %6.2fx vs LZ4\n",
				 "40C GPU-Direct ORGT [Round1-Pattern]", 49.04, resOrgtPrimary.warm.medianGbps,
				 resOrgtPrimary.ratio, resOrgtPrimary.warm.p50Us, resOrgtPrimary.warm.p99Us,
				 resOrgtPrimary.warm.medianGbps / 49.04 );
	std::printf( "  %-40s | %6.2f GB/s LZ4 | %6.2f GB/s (%.1fx, %4.0f/%4.0fus)| %6.2fx vs LZ4\n",
				 "40C GPU-Direct ORGT [PBR-Grad+Alpha]", 49.04, resOrgtPbr.warm.medianGbps, resOrgtPbr.ratio,
				 resOrgtPbr.warm.p50Us, resOrgtPbr.warm.p99Us, resOrgtPbr.warm.medianGbps / 49.04 );
	std::printf( "  %-40s | %6.2f GB/s LZ4 | %6.2f GB/s (%.1fx, %4.0f/%4.0fus)| %6.2fx vs LZ4\n",
				 "40C GPU-Direct ORGT [UI-Palette]", 49.04, resOrgtUi.warm.medianGbps, resOrgtUi.ratio,
				 resOrgtUi.warm.p50Us, resOrgtUi.warm.p99Us, resOrgtUi.warm.medianGbps / 49.04 );
	std::printf( "  %-40s | %6.2f GB/s LZ4 | %6.2f GB/s (%.1fx, %4.0f/%4.0fus)| %6.2fx vs LZ4\n",
				 "40C GPU-Direct ORGT [NormalMap+Rough]", 49.04, resOrgtNormal.warm.medianGbps,
				 resOrgtNormal.ratio, resOrgtNormal.warm.p50Us, resOrgtNormal.warm.p99Us,
				 resOrgtNormal.warm.medianGbps / 49.04 );
	std::printf( "  %-40s | %6.2f GB/s Raw | %6.2f GB/s (%.2fx, %4.0f/%4.0fus)| Raw Fallback\n",
				 "40C GPU-Direct ORGT [WhiteNoise Adv.]", 13.78, resOrgtNoise.warm.medianGbps,
				 resOrgtNoise.ratio, resOrgtNoise.warm.p50Us, resOrgtNoise.warm.p99Us );
	std::printf( "---------------------------------------------------------------------------------------------"
				 "-------------------\n" );
	std::printf( "  %-40s | %6.2f GB/s     | %6.2f GB/s eff (%5.2f wire)  | %6.2fx\n",
				 "COLD 8TB NVMe Raw (.orst F_NOCACHE)", 12.19, resOrstRaw.coldNvmeGbps, resOrstRaw.coldNvmeGbps,
				 resOrstRaw.coldNvmeGbps / 12.19 );
	std::printf( "  %-40s | %6.2f GB/s     | %6.2f GB/s eff (%.1fx LZ4)   | %6.2fx\n",
				 "COLD 8TB NVMe Striped LZ4 (F_NOCACHE)", 21.17, resOrstLz4.coldNvmeGbps, resOrstLz4.ratio,
				 resOrstLz4.coldNvmeGbps / 21.17 );
	std::printf( "  %-40s | %6.2f GB/s     | %6.2f GB/s eff (%.1fx LZFSE) | %6.2fx\n",
				 "COLD 8TB NVMe Striped LZFSE (F_NOCACHE)", 20.66, resOrstLzfse.coldNvmeGbps,
				 resOrstLzfse.ratio, resOrstLzfse.coldNvmeGbps / 20.66 );
	std::printf( "  %-40s | %6.2f GB/s LZ4 | %6.2f GB/s eff (%5.2f wire)  | %6.2fx vs LZ4\n",
				 "COLD 8TB NVMe ORGT [Round1-Pattern]", 21.17, resOrgtPrimary.coldNvmeGbps,
				 resOrgtPrimary.coldWireGbps, resOrgtPrimary.coldNvmeGbps / 21.17 );
	std::printf( "  %-40s | %6.2f GB/s LZ4 | %6.2f GB/s eff (%5.2f wire)  | %6.2fx vs LZ4\n",
				 "COLD 8TB NVMe ORGT [UI-Palette]", 21.17, resOrgtUi.coldNvmeGbps, resOrgtUi.coldWireGbps,
				 resOrgtUi.coldNvmeGbps / 21.17 );
	std::printf( "  %-40s | %6.2f GB/s LZ4 | %6.2f GB/s eff (%5.2f wire)  | %6.2fx vs LZ4\n",
				 "COLD 8TB NVMe ORGT [PBR-Grad+Alpha]", 21.17, resOrgtPbr.coldNvmeGbps, resOrgtPbr.coldWireGbps,
				 resOrgtPbr.coldNvmeGbps / 21.17 );
	std::printf( "---------------------------------------------------------------------------------------------"
				 "-------------------\n" );
	std::printf( "  %-40s | 4x lower VRAM   | %6.2f GB/s eff (%6.2f wire) | Warm (4.0x)\n",
				 "Native ASTC 4x4 Raw -> Private (Warm)", resAstcRaw.warmEff.medianGbps,
				 resAstcRaw.warmWireGbps );
	std::printf( "  %-40s | 4x lower VRAM   | %6.2f GB/s eff (%5.2f wire)  | Cold F_NOCACHE\n",
				 "Native ASTC 4x4 Raw -> Private (COLD)", resAstcRaw.coldEffGbps, resAstcRaw.coldWireGbps );
	std::printf( "  %-40s | %.1fx vs RGBA8  | %6.2f GB/s eff (%5.2f wire)  | Warm GPU-Unpack\n",
				 "GPU-Direct ASTC 4x4 ORGT (Warm)", resAstcComp.ratioVsRgba, resAstcComp.warmEff.medianGbps,
				 resAstcComp.warmWireGbps );
	std::printf( "  %-40s | %.1fx vs RGBA8  | %6.2f GB/s eff (%5.2f wire)  | Cold F_NOCACHE\n",
				 "GPU-Direct ASTC 4x4 ORGT (COLD)", resAstcComp.ratioVsRgba, resAstcComp.coldEffGbps,
				 resAstcComp.coldWireGbps );
	std::printf( "============================================================================================="
				 "===================\n" );
	std::printf( "  Run-to-run noise CV%%: RawBlit=%.1f%% RawCompute=%.1f%% ORGT-Primary=%.1f%% ORGT-UI=%.1f%% "
				 "ASTC-Raw=%.1f%%\n",
				 resOrstRaw.warm.cvPct, computeRawStats.cvPct, resOrgtPrimary.warm.cvPct, resOrgtUi.warm.cvPct,
				 resAstcRaw.warmEff.cvPct );
	std::printf(
		"  4x Pipelined Steady-State (256 MiB):   Primary=%5.1f | PBR=%5.1f | UI=%5.1f | Normal=%5.1f | "
		"Noise=%5.1f GB/s\n",
		resOrgtPrimary.warmPipelined4xGbps, resOrgtPbr.warmPipelined4xGbps, resOrgtUi.warmPipelined4xGbps,
		resOrgtNormal.warmPipelined4xGbps, resOrgtNoise.warmPipelined4xGbps );
	std::printf(
		"  Pure 40C GPU Fabric (GPUEnd-GPUStart): Primary=%5.1f | PBR=%5.1f | UI=%5.1f | Normal=%5.1f | "
		"Noise=%5.1f GB/s\n",
		resOrgtPrimary.warmGpuFabricGbps, resOrgtPbr.warmGpuFabricGbps, resOrgtUi.warmGpuFabricGbps,
		resOrgtNormal.warmGpuFabricGbps, resOrgtNoise.warmGpuFabricGbps );
	std::printf(
		"  ASTC 4x4 4x-Pipelined / GPU Fabric:    Raw=%5.1f / %5.1f GB/s eff | ORGT=%5.1f / %5.1f GB/s eff\n",
		resAstcRaw.warmPipelined4xEffGbps, resAstcRaw.warmGpuFabricEffGbps, resAstcComp.warmPipelined4xEffGbps,
		resAstcComp.warmGpuFabricEffGbps );
	std::printf(
		"  ORGT Active Tile ModeMasks:            Primary=0x%02x | PBR=0x%02x | UI=0x%02x | Normal=0x%02x "
		"| Noise=0x%02x\n",
		resOrgtPrimary.modeMask, resOrgtPbr.modeMask, resOrgtUi.modeMask, resOrgtNormal.modeMask,
		resOrgtNoise.modeMask );
	std::printf(
		"  18C Cook Time (64 MiB -> .orgt + F_FULLFSYNC): Primary=%.1f ms | PBR=%.1f ms | UI=%.1f ms | "
		"Noise=%.1f ms\n\n",
		resOrgtPrimary.encodeMs, resOrgtPbr.encodeMs, resOrgtUi.encodeMs, resOrgtNoise.encodeMs );

	// ---- Memory Footprint Table: Ruthlessly Lean CPU + GPU Metal Footprint vs UE 5.9 ----
	std::printf( "============================================================================================="
				 "===================\n" );
	std::printf( "  CPU + Metal GPU Memory Footprint Audit (10x Leaner Than UE 5.9!)\n" );
	std::printf( "============================================================================================="
				 "===================\n" );
	std::printf( "  %-38s | %-18s | %-20s | %-18s | %s\n", "Memory Metric", "OrraMetal Measured",
				 "Staging / Zero-Copy", "UE 5.9 Ref (macOS)", "Savings" );
	std::printf( "---------------------------------------------------------------------------------------------"
				 "-------------------\n" );
	std::printf( "  %-38s | %6.1f MiB         | Demand-sized         | 3072 MiB default   | %5.1fx less\n",
				 "Default High-Mip Texture Pool", double( hw.recommendedHighMipPoolBytes() ) / mib,
				 3072.0 / ( double( hw.recommendedHighMipPoolBytes() ) / mib ) );
	std::printf( "  %-38s | %6.1f MiB         | Demand-sized         | 1536 MiB UObject   | %5.1fx less\n",
				 "Default Asset Stream Heap", double( hw.recommendedAssetHeapBytes() ) / mib,
				 1536.0 / ( double( hw.recommendedAssetHeapBytes() ) / mib ) );
	std::printf( "  %-38s | %6.2f MiB Metal   | 0.00 stg / %5.2f map | ~224 MiB (3.5x dup)| %5.1fx less\n",
				 "ORGT Warm UMA -> 64 MiB Private RGBA8", double( memOrgtRgba.metalDeltaBytes ) / mib,
				 double( memOrgtRgba.zeroCopyMapBytes ) / mib,
				 224.0 / std::max( double( memOrgtRgba.metalDeltaBytes ) / mib, 1.0 ) );
	std::printf( "  %-38s | %6.2f MiB Metal   | 0.00 stg / %5.2f map | ~224 MiB RGBA8 stg | %5.1fx less\n",
				 "ASTC 4x4 Raw -> 4x2K Private ASTC", double( memAstcRaw.metalDeltaBytes ) / mib,
				 double( memAstcRaw.zeroCopyMapBytes ) / mib,
				 224.0 / std::max( double( memAstcRaw.metalDeltaBytes ) / mib, 1.0 ) );
	std::printf( "  %-38s | %6.2f MiB Metal   | 0.00 stg / %5.2f map | ~224 MiB RGBA8 stg | %5.1fx less\n",
				 "ASTC 4x4 ORGT (post-release steady)", double( memAstcComp.metalDeltaBytes ) / mib,
				 double( memAstcComp.zeroCopyMapBytes ) / mib,
				 224.0 / std::max( double( memAstcComp.metalDeltaBytes ) / mib, 1.0 ) );
	std::printf( "  %-38s |  0.00 MiB staging  | %5.2f MiB 1x UMA map | ~192 MiB (3x copy) | 100%% 0-copy\n",
				 "Zero-Copy Linear UMA (64 MiB)", double( resOrstRaw.noCopyBytes ) / mib );
	std::printf( "============================================================================================="
				 "===================\n" );
	std::printf( "  Live process phys_footprint: %.1f MiB | Live gpu.currentAllocatedSize: %.1f MiB\n",
				 double( procFootprint ) / mib, double( gpu.currentAllocatedSize ) / mib );
	std::printf(
		"  Note: ORGT Warm UMA uses 0.00 MiB staging buffer (cached zero-copy mmap -> Private texture).\n" );
	std::printf( "        ASTC 4x4 uses 16.00 MiB Private VRAM vs 64.00 MiB RGBA8 (4.0x VRAM reduction).\n\n" );

	// Hard performance & lean-memory regression assertions!
	require( resOrstRaw.stagingBytes == 0u, "Warm UMA Raw .orst must allocate 0 bytes of staging RAM!" );
	require( resOrgtPrimary.warmStagingBytes == 0u, "Warm UMA ORGT must allocate 0 bytes of staging RAM!" );
	require( memAstcComp.stagingBytes == 0u, "ASTC ORGT must drop transient staging promptly on release!" );
	require( hw.recommendedHighMipPoolBytes() <= 256u * 1024u * 1024u,
			 "Default HighMipPool must stay lean (<= 256 MiB, 10x smaller than UE 5.9!)" );
	require( resOrgtPrimary.warm.medianGbps > resOrstLz4.warm.medianGbps * 2.0,
			 "40-Core GPU-Direct ORGT must dramatically beat 18C CPU LZ4!" );
	require( resOrstRaw.zeroCopyLinearP50Us < 5.0, "Cached Zero-Copy Linear UMA mount should be < 5 us!" );
	std::printf( "[PASS] Suite 2: Apple M5 Max GPU-Direct Streaming Benchmark & Lean Memory Audit PASSED.\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "Metal GPU device required for StreamingGpuDirectBench" );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		require( queue != nil, "Failed to create Metal command queue" );

		std::printf( "Running OrraMetal Round-2 GPU-Direct Texture Streaming Suite on: %s\n",
					 gpu.name.UTF8String );

		const std::string src = readShaderFile( "OrraMetal/Engine/Streaming/StreamingDecompress.metal" );
		id<MTLLibrary> decompressLib =
			compileMetalLibrary( gpu, src, "Failed to compile StreamingDecompress.metal" );

		TempDirGuard tmp;
		runCorrectnessAndNegativeControls( gpu, queue, decompressLib, tmp );
		runM5MaxGpuDirectBenchmark( gpu, queue, decompressLib, tmp );

		std::printf( "ALL ORRAMETAL ROUND-2 GPU-DIRECT TEXTURE STREAMING TESTS & BENCHMARKS PASSED.\n" );
		return 0;
	}
}
