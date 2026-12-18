// ============================================================================
// OutOfFocusSamplingStabilityTest.mm
//
// Red-capable deterministic M5 Max GPU verification harness targeting every
// out-of-focus texture jitter & sampling-compromise failure mode during turns
// and camera motion across all three Engine optical/DoF pipelines:
//   1. MultiElementLensOptics  (CinemaFrontier — live Game frontier path)
//   2. CameraOptics            (OpticalFiltersAndFilm — standard cinema path)
//   3. PostProcess             (Standalone Engine PostProcess DoF)
//   4. CinemaSensorAndPrint    (Sensor micro-contrast vs out-of-focus bokeh)
//
// Suites:
//   Suite 1: Window-edge 1-of-16 depth snapping during smooth 0.5 px/frame pan
//   Suite 2: Out-of-focus high-frequency texture crawling (CoC = 14..18 px)
//            across MultiElementLensOptics, CameraOptics, and PostProcess
//   Suite 3: Focus-transition 4x4 block stepping (CoC = 1.8 px) during pan
//   Suite 4: Foreground (-CoC) over background (+CoC) linear CoC zero-bleed
//   Suite 5: CameraOptics prefilter 16/16 full pixel coverage (no 50% skip)
//   Suite 6: Sensor micro-contrast out-of-focus ringing suppression
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"
#include "Engine/Camera/OpticalFiltersAndFilm.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"
#include "Engine/Streaming/ResidentPrograms.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int gFailures = 0;

void checkCond( bool ok, const char* suite, const std::string& detail ) {
	if ( !ok ) {
		++gFailures;
		std::fprintf( stderr, "[FAIL] %s: %s\n", suite, detail.c_str() );
	}
}

std::string loadFileText( const std::filesystem::path& p ) {
	std::ifstream f( p );
	if ( !f ) {
		throw std::runtime_error( "Cannot read file: " + p.string() );
	}
	std::ostringstream ss;
	ss << f.rdbuf();
	return ss.str();
}

id<MTLLibrary> compileMetalFile( id<MTLDevice> gpu, const std::filesystem::path& metalPath,
								 const std::filesystem::path& includeDir ) {
	std::string src = loadFileText( metalPath );
	// Inline relative `#include "..."` directives cleanly against includeDir.
	std::string expanded;
	std::istringstream lines( src );
	std::string line;
	while ( std::getline( lines, line ) ) {
		const size_t pos = line.find( "#include \"" );
		if ( pos != std::string::npos ) {
			const size_t q0 = pos + 10u;
			const size_t q1 = line.find( '"', q0 );
			if ( q1 != std::string::npos ) {
				const std::string rel = line.substr( q0, q1 - q0 );
				const auto cand = includeDir / rel;
				if ( std::filesystem::exists( cand ) ) {
					expanded += loadFileText( cand );
					expanded += "\n";
					continue;
				}
			}
		}
		expanded += line;
		expanded += "\n";
	}
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:expanded.c_str()]
										   options:opts
											 error:&err];
	if ( !lib ) {
		throw std::runtime_error( "Metal compile failed for " + metalPath.string() + ": " +
								  ( err ? err.localizedDescription.UTF8String : "unknown" ) );
	}
	return lib;
}

id<MTLTexture> makeTex2D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h,
						  MTLStorageMode storage = MTLStorageModeShared,
						  MTLTextureUsage usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				 width:w
																				height:h
																			 mipmapped:NO];
	d.storageMode = storage;
	d.usage = usage;
	id<MTLTexture> t = [gpu newTextureWithDescriptor:d];
	if ( !t ) {
		throw std::runtime_error( "Failed to create texture" );
	}
	return t;
}

struct Half4 {
	__fp16 r, g, b, a;
};

void uploadRgba16F( id<MTLTexture> tex, uint32_t w, uint32_t h, const std::vector<Half4>& data ) {
	[tex replaceRegion:MTLRegionMake2D( 0, 0, w, h )
		   mipmapLevel:0
			 withBytes:data.data()
		   bytesPerRow:w * sizeof( Half4 )];
}

void uploadR32F( id<MTLTexture> tex, uint32_t w, uint32_t h, const std::vector<float>& data ) {
	[tex replaceRegion:MTLRegionMake2D( 0, 0, w, h )
		   mipmapLevel:0
			 withBytes:data.data()
		   bytesPerRow:w * sizeof( float )];
}

std::vector<Half4> readbackRgba16F( id<MTLTexture> tex, uint32_t w, uint32_t h ) {
	std::vector<Half4> out( size_t( w ) * h );
	[tex getBytes:out.data() bytesPerRow:w * sizeof( Half4 ) fromRegion:MTLRegionMake2D( 0, 0, w, h ) mipmapLevel:0];
	return out;
}

inline float lumaOf( Half4 p ) noexcept {
	return 0.2126f * float( p.r ) + 0.7152f * float( p.g ) + 0.0722f * float( p.b );
}

// Reversed-Z encoding matching PhysicalLens::reversedZFiniteProjMatrix:
//   invDepth = revZ * (1/near - 1/far) + 1/far  =>  revZ = (1/depth - 1/far) / (1/near - 1/far)
inline float encodeRevZ( float depthCm, float nearCm, float farCm ) noexcept {
	const float invNear = 1.0f / nearCm;
	const float invFar = 1.0f / farCm;
	const float invD = 1.0f / std::clamp( depthCm, nearCm, farCm );
	return std::clamp( ( invD - invFar ) / ( invNear - invFar ), 0.0f, 1.0f );
}

// 4x4 bicubic Catmull-Rom luma sampler for fractional-pixel motion alignment without bilinear tent attenuation.
float sampleLumaCatmullRom( const std::vector<Half4>& img, uint32_t w, uint32_t h, float fx, float fy ) noexcept {
	const int ix = int( std::floor( fx ) );
	const int iy = int( std::floor( fy ) );
	const float tx = fx - float( ix );
	const float ty = fy - float( iy );
	auto crWeights = []( float t, float wOut[4] ) {
		const float t2 = t * t;
		const float t3 = t2 * t;
		wOut[0] = -0.5f * t + t2 - 0.5f * t3;
		wOut[1] = 1.0f - 2.5f * t2 + 1.5f * t3;
		wOut[2] = 0.5f * t + 2.0f * t2 - 1.5f * t3;
		wOut[3] = -0.5f * t2 + 0.5f * t3;
	};
	float wx[4], wy[4];
	crWeights( tx, wx );
	crWeights( ty, wy );
	float sum = 0.0f;
	for ( int j = -1; j <= 2; ++j ) {
		const int sy = std::clamp( iy + j, 0, int( h ) - 1 );
		float row = 0.0f;
		for ( int i = -1; i <= 2; ++i ) {
			const int sx = std::clamp( ix + i, 0, int( w ) - 1 );
			row += wx[i + 1] * lumaOf( img[size_t( sy ) * w + size_t( sx )] );
		}
		sum += wy[j + 1] * row;
	}
	return sum;
}

// Bilinearly sample luma from a Half4 image at fractional pixel center coordinates (x, y).
float sampleLumaBilinear( const std::vector<Half4>& img, uint32_t w, uint32_t h, float fx, float fy ) noexcept {
	const float cx = std::clamp( fx, 0.0f, float( w - 1u ) );
	const float cy = std::clamp( fy, 0.0f, float( h - 1u ) );
	const uint32_t x0 = uint32_t( std::floor( cx ) );
	const uint32_t y0 = uint32_t( std::floor( cy ) );
	const uint32_t x1 = std::min( x0 + 1u, w - 1u );
	const uint32_t y1 = std::min( y0 + 1u, h - 1u );
	const float tx = cx - float( x0 );
	const float ty = cy - float( y0 );
	const float v00 = lumaOf( img[size_t( y0 ) * w + x0] );
	const float v10 = lumaOf( img[size_t( y0 ) * w + x1] );
	const float v01 = lumaOf( img[size_t( y1 ) * w + x0] );
	const float v11 = lumaOf( img[size_t( y1 ) * w + x1] );
	const float a = v00 + ( v10 - v00 ) * tx;
	const float b = v01 + ( v11 - v01 ) * tx;
	return a + ( b - a ) * ty;
}

// Smooth analytic brick/mullion texture pattern at continuous world-projected pixel coord (wx, wy).
// High spatial frequency (~5-6 px period) that stays smoothly band-limited in continuous space so
// any frame-to-frame motion-compensated residual is PURELY sampling aliasing in the DoF pipeline!
float analyticHighFreqWall( float wx, float wy ) noexcept {
	constexpr float kTwoPi = 6.28318530718f;
	// Brick courses (period 6 px vertical, 10 px horizontal with alternating half-brick stagger)
	// plus fine vertical mortar/fluting harmonics at period 4.5 px.
	const float s1 = 0.5f + 0.5f * std::sin( kTwoPi * wx / 5.2f ) * std::sin( kTwoPi * wy / 5.6f );
	const float s2 = 0.5f + 0.5f * std::cos( kTwoPi * ( wx * 0.7f + wy * 0.4f ) / 4.2f );
	return 0.12f + 1.45f * ( 0.65f * s1 + 0.35f * s2 );
}

// ============================================================================
// Suite 5: CameraOptics prefilter 16/16 pixel coverage (exposes 50% quadrant skip!)
// ============================================================================
void runSuite5CameraOpticsPrefilterCoverage( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> opticsLib ) {
	using namespace engine::camera;
	NSError* err = nil;
	id<MTLFunction> fn = [opticsLib newFunctionWithName:@"cameraOpticsPrefilter"];
	if ( !fn )
		throw std::runtime_error( "Missing cameraOpticsPrefilter" );
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	if ( !pso )
		throw std::runtime_error( "Failed to build cameraOpticsPrefilter PSO" );

	std::vector<Half4> input( 16u * 16u );
	std::vector<float> depth( 16u * 16u, 0.5f );
	for ( uint32_t y = 0; y < 16u; ++y ) {
		for ( uint32_t x = 0; x < 16u; ++x ) {
			const uint32_t cell = ( x / 4u ) + ( y / 4u ) * 4u;
			const uint32_t sub = ( x % 4u ) + ( y % 4u ) * 4u;
			const float impulse = ( sub == cell ) ? 1.0f : 0.0f;
			input[size_t( y ) * 16u + x] = Half4{ __fp16( impulse ), __fp16( 0.5f ), __fp16( 0.25f ), __fp16( 1.0f ) };
		}
	}
	id<MTLTexture> texHdr = makeTex2D( gpu, MTLPixelFormatRGBA16Float, 16u, 16u );
	id<MTLTexture> texDepth = makeTex2D( gpu, MTLPixelFormatR32Float, 16u, 16u );
	id<MTLTexture> texQCol = makeTex2D( gpu, MTLPixelFormatRGBA16Float, 4u, 4u );
	id<MTLTexture> texQCoc = makeTex2D( gpu, MTLPixelFormatR16Float, 4u, 4u );
	uploadRgba16F( texHdr, 16u, 16u, input );
	uploadR32F( texDepth, 16u, 16u, depth );

	CameraOpticsPrefilterUniforms p{};
	p.srcWidth = 16u;
	p.srcHeight = 16u;
	p.dstWidth = 4u;
	p.dstHeight = 4u;
	p.activeFlags = 0u;
	CameraOpticsUniforms u{};

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	[enc setComputePipelineState:pso];
	[enc setBytes:&p length:sizeof( p ) atIndex:0];
	[enc setBytes:&u length:sizeof( u ) atIndex:1];
	[enc setTexture:texHdr atIndex:0];
	[enc setTexture:texDepth atIndex:1];
	[enc setTexture:texQCol atIndex:2];
	[enc setTexture:texQCoc atIndex:3];
	[enc dispatchThreads:MTLSizeMake( 4u, 4u, 1u ) threadsPerThreadgroup:MTLSizeMake( 4u, 4u, 1u )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];

	const auto out = readbackRgba16F( texQCol, 4u, 4u );
	uint32_t covered = 0u;
	for ( uint32_t i = 0; i < 16u; ++i ) {
		const float r = float( out[i].r );
		if ( std::fabs( r - ( 1.0f / 16.0f ) ) < 1e-3f ) {
			++covered;
		}
	}
	std::printf( "[Suite 5] CameraOptics prefilter 4x4 impulse coverage: %u/16 pixels sampled equally (target 16/16)\n",
				 covered );
	checkCond( covered == 16u, "Suite5_CameraOpticsPrefilterCoverage",
			   "Only " + std::to_string( covered ) + "/16 pixels in 4x4 cell sampled (skipped off-diagonal quadrants!)" );
}

// ============================================================================
// Suites 1, 2, 3, 4, 6 on MultiElementLensOptics + CinemaSensorAndPrint +
// CameraOptics + PostProcess
// ============================================================================
struct MotionStabilityMetrics {
	float maxDiff = 0.0f;
	float rmsDiff = 0.0f;
	float maxStepJump = 0.0f;
};

MotionStabilityMetrics measureMotionCompensatedStability( const std::vector<std::vector<Half4>>& frames, uint32_t w,
														  uint32_t h, float shiftPxPerFrame, uint32_t roiX0,
														  uint32_t roiX1, uint32_t roiY0, uint32_t roiY1 ) {
	MotionStabilityMetrics m{};
	double sumSq = 0.0;
	uint64_t count = 0;
	std::vector<float> frameMeanJump;
	for ( size_t f = 1; f < frames.size(); ++f ) {
		float frameMax = 0.0f;
		for ( uint32_t y = roiY0; y < roiY1; ++y ) {
			for ( uint32_t x = roiX0; x < roiX1; ++x ) {
				const float cur = lumaOf( frames[f][size_t( y ) * w + x] );
				// The scene moved +shiftPxPerFrame in X from frame f-1 to frame f, so
				// pixel x in frame f corresponds to x - shiftPxPerFrame in frame f-1.
				// Use bicubic Catmull-Rom alignment so fractional-pixel measurement isolates
				// genuine DoF sampling aliasing rather than bilinear tent attenuation.
				const float prev = sampleLumaCatmullRom( frames[f - 1], w, h, float( x ) - shiftPxPerFrame, float( y ) );
				const float d = std::fabs( cur - prev );
				m.maxDiff = std::max( m.maxDiff, d );
				frameMax = std::max( frameMax, d );
				sumSq += double( d ) * double( d );
				++count;
			}
		}
		m.maxStepJump = std::max( m.maxStepJump, frameMax );
	}
	m.rmsDiff = ( count > 0 ) ? float( std::sqrt( sumSq / double( count ) ) ) : 0.0f;
	return m;
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			if ( !gpu )
				throw std::runtime_error( "No Metal GPU device" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			const std::filesystem::path repo = "/Users/adalundhe/Projects/aliceslop";
			engine::core::ConfigRegistry reg( repo / "OrraMetal" );
			auto cacheCfg = engine::streaming::ShaderStreamerConfig::loadDefaultConfig( reg );
			if ( !cacheCfg )
				throw std::runtime_error( "Failed to load ShaderPipelineStreamerConfig" );

			id<MTLLibrary> lensLib = compileMetalFile(
				gpu, repo / "OrraMetal/Engine/Camera/CinemaFrontier/MultiElementLensOptics.metal",
				repo / "OrraMetal/Engine/Camera/CinemaFrontier" );
			id<MTLLibrary> sensLib = compileMetalFile(
				gpu, repo / "OrraMetal/Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.metal",
				repo / "OrraMetal/Engine/Camera/CinemaFrontier" );
			id<MTLLibrary> opticsLib = compileMetalFile(
				gpu, repo / "OrraMetal/Engine/Camera/CameraOptics.metal", repo / "OrraMetal/Engine/Camera" );
			id<MTLLibrary> postLib = compileMetalFile(
				gpu, repo / "OrraMetal/Engine/Render/PostProcess/PostProcess.metal",
				repo / "OrraMetal/Engine/Render/PostProcess" );

			// Suite 5 first (fast standalone prefilter coverage test)
			runSuite5CameraOpticsPrefilterCoverage( gpu, queue, opticsLib );

			// Set up 512x288 test frame (clean multiple of 16, fast GPU readback)
			constexpr uint32_t kW = 512u;
			constexpr uint32_t kH = 288u;
			constexpr float kNearCm = 2.0f;
			constexpr float kFarCm = 100000.0f;
			constexpr float kFocusM = 2.0f;

			engine::streaming::ResidentPrograms lensProgs( gpu, lensLib, *cacheCfg.value(), "lens_stab" );
			engine::streaming::ResidentPrograms sensProgs( gpu, sensLib, *cacheCfg.value(), "sens_stab" );
			engine::streaming::ResidentPrograms opticsProgs( gpu, opticsLib, *cacheCfg.value(), "opt_stab" );

			engine::camera::cinema_frontier::MultiElementLensPipeline frontierLens;
			engine::camera::cinema_frontier::CinemaSensorAndPrintPipeline frontierSens;
			engine::camera::CameraOpticsPipeline camOptics;
			std::string errStr;
			if ( !frontierLens.initialize( lensProgs, kW, kH, 4u, &errStr ) )
				throw std::runtime_error( "frontierLens init: " + errStr );
			if ( !frontierSens.initialize( sensProgs, kW, kH, &errStr ) )
				throw std::runtime_error( "frontierSens init: " + errStr );
			if ( !camOptics.initialize( opticsProgs, kW, kH, &errStr, 4u ) )
				throw std::runtime_error( "camOptics init: " + errStr );

			// Build Cooke Speed Panchro 50mm T2.0 prescription (exact live Frontier lens)
			using namespace engine::camera::cinema_frontier;
			LensPrescription rx = LensPrescriptionLibrary::fromPresetId( LensPrescriptionId::CookeSpeedPanchro_50mm_T2 );
			rx.currentApertureFStop = 1.8f;
			rx.bokehMode = kBokehNeutralModern;
			const OpticalTransferFit4D fit = fitOpticalTransfer4D( rx, 8u );

			MultiElementLensSceneContext lCtx{};
			lCtx.nearPlaneCm = kNearCm;
			lCtx.farPlaneCm = kFarCm;
			lCtx.focusDistanceM = kFocusM;
			lCtx.apertureFStop = 1.8f;
			lCtx.maxCocPx = 18.0f;
			lCtx.enableDofBokeh = true;
			lCtx.enableLoCA = false;
			lCtx.enableDistortion4D = false;
			lCtx.enableLateralCa = false;
			lCtx.enableCatsEye = false;
			lCtx.naturalVignetteStrength = 0.0f;
			lCtx.enablePairwiseGhosts = false;
			lCtx.enableVeilingGlare = false;
			lCtx.enableAnamorphicStreaks = false;

			// Build CameraOptics standard lens matching identical CoC
			engine::camera::PhysicalLensState physLens{};
			physLens.focalLengthMm = 50.0f;
			physLens.apertureFStop = 1.8f;
			physLens.focusDistanceM = kFocusM;
			physLens.nearPlaneCm = kNearCm;
			physLens.farPlaneCm = kFarCm;
			physLens.useInfiniteFarPlane = 0u;
			physLens.distortionK1 = 0.0f;
			physLens.lateralCaStrength = 0.0f;
			physLens.naturalVignetteStrength = 0.0f;
			physLens.mechanicalVignetteStrength = 0.0f;

			engine::camera::OpticalFilterStack emptyFilters{};
			engine::camera::FilmStockState linearFilm{};
			linearFilm.blendWeight = 0.0f;
			linearFilm.edrHeadroom = 16.0f;
			linearFilm.enableHalation = 0u;
			linearFilm.enableGrain = 0u;
			linearFilm.halationStrength = 0.0f;
			linearFilm.grainStrength = 0.0f;
			linearFilm.gateWeaveStrength = 0.0f;

			engine::camera::CameraOpticsSceneContext oCtx{};
			oCtx.exposureOverrideGain = 1.0f;
			oCtx.dofMaxCocPx = 18.0f;
			oCtx.glarePyramidDivisor = 4u;

			id<MTLTexture> texHdr = makeTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH );
			id<MTLTexture> texDepth = makeTex2D( gpu, MTLPixelFormatR32Float, kW, kH );
			id<MTLTexture> texOut = makeTex2D( gpu, MTLPixelFormatRGBA16Float, kW, kH );

			auto runFrontier = [&]( const std::vector<Half4>& hdr, const std::vector<float>& dep, uint32_t frameIdx ) {
				uploadRgba16F( texHdr, kW, kH, hdr );
				uploadR32F( texDepth, kW, kH, dep );
				lCtx.frameIndex = frameIdx;
				const auto pkt = buildMultiElementLensGpuPacket( rx, fit, 0u, kW, kH, lCtx );
				id<MTLCommandBuffer> cmd = [queue commandBuffer];
				frontierLens.encodeStandalone( cmd, pkt, texHdr, texDepth, texOut );
				[cmd commit];
				[cmd waitUntilCompleted];
				return readbackRgba16F( texOut, kW, kH );
			};

			auto runCameraOptics = [&]( const std::vector<Half4>& hdr, const std::vector<float>& dep,
										uint32_t frameIdx ) {
				uploadRgba16F( texHdr, kW, kH, hdr );
				uploadR32F( texDepth, kW, kH, dep );
				oCtx.frameIndex = frameIdx;
				const auto pkt =
					engine::camera::buildCameraOpticsGpuPacket( physLens, emptyFilters, linearFilm, kW, kH, oCtx );
				id<MTLCommandBuffer> cmd = [queue commandBuffer];
				camOptics.encode( cmd, pkt, texHdr, texDepth, texOut );
				[cmd commit];
				[cmd waitUntilCompleted];
				return readbackRgba16F( texOut, kW, kH );
			};

			// ================================================================
			// SUITE 1: Codex's Exact Window-Edge Moving-Camera 1-of-16 Depth Repro
			// Sharp dark window mullion (depth = 2.0 m, CoC = 0 px) against bright
			// distant textured wall (depth = 25.0 m, CoC ~= 18 px), panning at
			// 0.5 px/frame across 16 frames (8 px = 2 full 4x4 prefilter cells).
			// ================================================================
			{
				constexpr uint32_t kFrames = 16u;
				constexpr float kShift = 0.5f;
				std::vector<std::vector<Half4>> frontFrames( kFrames ), optFrames( kFrames );
				const float rzFrame = encodeRevZ( 200.0f, kNearCm, kFarCm );  // 2.0 m (in focus)
				const float rzBg = encodeRevZ( 2500.0f, kNearCm, kFarCm );    // 25.0 m (out of focus)

				for ( uint32_t f = 0; f < kFrames; ++f ) {
					std::vector<Half4> hdr( kW * kH );
					std::vector<float> dep( kW * kH );
					const float edgeX = 220.0f + float( f ) * kShift;
					for ( uint32_t y = 0; y < kH; ++y ) {
						for ( uint32_t x = 0; x < kW; ++x ) {
							const bool isWindowFrame = ( float( x ) < edgeX );
							if ( isWindowFrame ) {
								hdr[size_t( y ) * kW + x] = Half4{ __fp16( 0.04f ), __fp16( 0.04f ), __fp16( 0.045f ),
																   __fp16( 1.0f ) };
								dep[size_t( y ) * kW + x] = rzFrame;
							} else {
								const float v = 1.6f; // Uniform bright sky/wall behind window to isolate edge depth snap!
								hdr[size_t( y ) * kW + x] =
									Half4{ __fp16( v ), __fp16( v * 0.96f ), __fp16( v * 0.90f ), __fp16( 1.0f ) };
								dep[size_t( y ) * kW + x] = rzBg;
							}
						}
					}
					frontFrames[f] = runFrontier( hdr, dep, f );
					optFrames[f] = runCameraOptics( hdr, dep, f );
				}

				// Inspect the background band 2..18 px to the right of the moving window edge!
				// If prefilter point-samples 1-of-16 depth, the bokeh edge halo JUMPS every 4 pixels (8 frames)!
				auto measureEdgeStability = [&]( const std::vector<std::vector<Half4>>& frames ) {
					float maxJump = 0.0f;
					double sumSq = 0.0;
					uint64_t cnt = 0;
					for ( uint32_t f = 1; f < kFrames; ++f ) {
						const float curEdge = 220.0f + float( f ) * kShift;
						const float prevEdge = 220.0f + float( f - 1u ) * kShift;
						for ( uint32_t y = 96; y < 192; ++y ) {
							for ( int dx = 2; dx <= 18; ++dx ) {
								const float c = sampleLumaBilinear( frames[f], kW, kH, curEdge + float( dx ), float( y ) );
								const float p =
									sampleLumaBilinear( frames[f - 1u], kW, kH, prevEdge + float( dx ), float( y ) );
								const float d = std::fabs( c - p );
								maxJump = std::max( maxJump, d );
								sumSq += double( d ) * double( d );
								++cnt;
							}
						}
					}
					return std::pair<float, float>{ maxJump, float( std::sqrt( sumSq / double( cnt ) ) ) };
				};
				const auto [fMax, fRms] = measureEdgeStability( frontFrames );
				const auto [oMax, oRms] = measureEdgeStability( optFrames );
				std::printf(
					"[Suite 1] Moving Window-Edge Depth-Snap Stability (0.5 px/frame pan):\n"
					"  - MultiElementLensOptics: maxEdgeJump=%.5f  rms=%.5f  (target max < 0.035, rms < 0.012)\n"
					"  - CameraOptics          : maxEdgeJump=%.5f  rms=%.5f  (target max < 0.035, rms < 0.012)\n",
					fMax, fRms, oMax, oRms );
				checkCond( fMax < 0.035f && fRms < 0.012f, "Suite1_FrontierWindowEdgeDepthSnap",
						   "Window edge jumps during pan (max=" + std::to_string( fMax ) + " rms=" + std::to_string( fRms ) +
							   ")" );
				checkCond( oMax < 0.035f && oRms < 0.012f, "Suite1_CameraOpticsWindowEdgeDepthSnap",
						   "Window edge jumps during pan (max=" + std::to_string( oMax ) + " rms=" + std::to_string( oRms ) +
							   ")" );
			}

			// ================================================================
			// SUITE 2: Out-of-Focus High-Frequency Texture Crawling (CoC ~= 16-18 px)
			// Sweeps high-frequency brick/mullion wall at 0.5 px/frame across 16 frames
			// through MultiElementLensOptics, CameraOptics, AND PostProcess!
			// ================================================================
			{
				constexpr uint32_t kFrames = 16u;
				constexpr float kShift = 0.5f;
				std::vector<std::vector<Half4>> frontFrames( kFrames ), optFrames( kFrames ), postFrames( kFrames );
				const float rzBg = encodeRevZ( 3000.0f, kNearCm, kFarCm ); // 30 m -> deep bokeh (~18 px)

				// Prepare PostProcess pipeline for direct standalone DoF verification
				NSError* err = nil;
				id<MTLFunction> fnPost = [postLib newFunctionWithName:@"postCompositeKernel"];
				if ( !fnPost )
					throw std::runtime_error( "Missing postCompositeKernel" );
				id<MTLComputePipelineState> psoPost = [gpu newComputePipelineStateWithFunction:fnPost error:&err];
				if ( !psoPost )
					throw std::runtime_error( "Failed to build postCompositeKernel PSO" );
				id<MTLTexture> dummyBloom = makeTex2D( gpu, MTLPixelFormatRGBA16Float, 8u, 8u );
				id<MTLTexture> dummyVel = makeTex2D( gpu, MTLPixelFormatRG16Float, kW, kH );
				MTLTextureDescriptor* d3 = [MTLTextureDescriptor new];
				d3.textureType = MTLTextureType3D;
				d3.pixelFormat = MTLPixelFormatRGBA16Float;
				d3.width = 4u;
				d3.height = 4u;
				d3.depth = 4u;
				d3.storageMode = MTLStorageModePrivate;
				d3.usage = MTLTextureUsageShaderRead;
				id<MTLTexture> dummyFog = [gpu newTextureWithDescriptor:d3];
				id<MTLTexture> dummyLut = [gpu newTextureWithDescriptor:d3];
				id<MTLBuffer> expBuf = [gpu newBufferWithLength:64u options:MTLResourceStorageModeShared];

				engine::render::post::PostCompositeUniforms pu{};
				pu.width = kW;
				pu.height = kH;
				pu.toneMapperMode = engine::render::post::kToneMapperAgX;
				pu.colorSpaceMode = engine::render::post::kColorSpaceRec709Sdr;
				pu.nearPlaneCm = kNearCm;
				pu.farPlaneCm = kFarCm;
				pu.dofFocusDistCm = kFocusM * 100.0f;
				pu.dofApertureFStop = 1.8f;
				pu.dofFocalLengthMm = 50.0f;
				pu.dofSensorWidthMm = 36.0f;
				pu.dofMaxCoCPx = 18.0f;
				pu.motionBlurScale = 0.0f;
				pu.bloomIntensity = 0.0f;
				pu.exposureOverride = 1.0f;
				pu.edrHeadroom = 1.0f;
				pu.vignetteStrength = 0.0f;
				pu.fogEnable = 0.0f;
				pu.lutStrength = 0.0f;

				for ( uint32_t f = 0; f < kFrames; ++f ) {
					std::vector<Half4> hdr( kW * kH );
					std::vector<float> dep( kW * kH, rzBg );
					const float offsetX = float( f ) * kShift;
					for ( uint32_t y = 0; y < kH; ++y ) {
						for ( uint32_t x = 0; x < kW; ++x ) {
							const float v = analyticHighFreqWall( float( x ) - offsetX, float( y ) );
							hdr[size_t( y ) * kW + x] = Half4{ __fp16( v ), __fp16( v * 0.92f ), __fp16( v * 0.84f ),
															   __fp16( 1.0f ) };
						}
					}
					frontFrames[f] = runFrontier( hdr, dep, f );
					optFrames[f] = runCameraOptics( hdr, dep, f );

					// Run standalone PostProcess DoF on the exact same frame
					uploadRgba16F( texHdr, kW, kH, hdr );
					uploadR32F( texDepth, kW, kH, dep );
					id<MTLCommandBuffer> cmd = [queue commandBuffer];
					id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
					[enc setComputePipelineState:psoPost];
					[enc setBytes:&pu length:sizeof( pu ) atIndex:0];
					[enc setBuffer:expBuf offset:0 atIndex:1];
					[enc setTexture:texHdr atIndex:0];
					[enc setTexture:texDepth atIndex:1];
					[enc setTexture:dummyVel atIndex:2];
					[enc setTexture:dummyFog atIndex:3];
					[enc setTexture:dummyBloom atIndex:4];
					[enc setTexture:dummyLut atIndex:5];
					[enc setTexture:texOut atIndex:6];
					[enc dispatchThreadgroups:MTLSizeMake( ( kW + 7u ) / 8u, ( kH + 7u ) / 8u, 1u )
						threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
					[enc endEncoding];
					[cmd commit];
					[cmd waitUntilCompleted];
					postFrames[f] = readbackRgba16F( texOut, kW, kH );
				}

				const auto fm = measureMotionCompensatedStability( frontFrames, kW, kH, kShift, 64, kW - 64, 48, kH - 48 );
				const auto om = measureMotionCompensatedStability( optFrames, kW, kH, kShift, 64, kW - 64, 48, kH - 48 );
				const auto pm = measureMotionCompensatedStability( postFrames, kW, kH, kShift, 64, kW - 64, 48, kH - 48 );
				std::printf(
					"[Suite 2] Out-of-Focus High-Freq Texture Crawling (CoC ~18 px, 0.5 px/frame turn):\n"
					"  - MultiElementLensOptics: maxJitter=%.5f  rms=%.5f  (target max < 0.015, rms < 0.005)\n"
					"  - CameraOptics          : maxJitter=%.5f  rms=%.5f  (target max < 0.015, rms < 0.005)\n"
					"  - PostProcess DoF       : maxJitter=%.5f  rms=%.5f  (target max < 0.020, rms < 0.006)\n",
					fm.maxDiff, fm.rmsDiff, om.maxDiff, om.rmsDiff, pm.maxDiff, pm.rmsDiff );
				checkCond( fm.maxDiff < 0.015f && fm.rmsDiff < 0.005f, "Suite2_FrontierBokehTextureCrawl",
						   "Out-of-focus texture crawls/jitters (max=" + std::to_string( fm.maxDiff ) +
							   " rms=" + std::to_string( fm.rmsDiff ) + ")" );
				checkCond( om.maxDiff < 0.015f && om.rmsDiff < 0.005f, "Suite2_CameraOpticsBokehTextureCrawl",
						   "Out-of-focus texture crawls/jitters (max=" + std::to_string( om.maxDiff ) +
							   " rms=" + std::to_string( om.rmsDiff ) + ")" );
				checkCond( pm.maxDiff < 0.020f && pm.rmsDiff < 0.006f, "Suite2_PostProcessBokehTextureCrawl",
						   "Out-of-focus texture crawls/jitters (max=" + std::to_string( pm.maxDiff ) +
							   " rms=" + std::to_string( pm.rmsDiff ) + ")" );
			}

			// ================================================================
			// SUITE 3: Focus-Transition Zone (CoC ~= 1.8 px) 4x4 Block Stepping
			// ================================================================
			{
				constexpr uint32_t kFrames = 16u;
				constexpr float kShift = 0.5f;
				std::vector<std::vector<Half4>> frontFrames( kFrames ), optFrames( kFrames );
				// Compute exact depth that yields CoC ~= 1.8 px at 512x288, f=50mm, N=1.8, focus=2.0m
				const float rzMid = encodeRevZ( 222.0f, kNearCm, kFarCm );

				for ( uint32_t f = 0; f < kFrames; ++f ) {
					std::vector<Half4> hdr( kW * kH );
					std::vector<float> dep( kW * kH, rzMid );
					const float offsetX = float( f ) * kShift;
					for ( uint32_t y = 0; y < kH; ++y ) {
						for ( uint32_t x = 0; x < kW; ++x ) {
							const float v = analyticHighFreqWall( float( x ) - offsetX, float( y ) );
							hdr[size_t( y ) * kW + x] = Half4{ __fp16( v ), __fp16( v * 0.95f ), __fp16( v * 0.88f ),
															   __fp16( 1.0f ) };
						}
					}
					frontFrames[f] = runFrontier( hdr, dep, f );
					optFrames[f] = runCameraOptics( hdr, dep, f );
				}
				const auto fm = measureMotionCompensatedStability( frontFrames, kW, kH, kShift, 64, kW - 64, 48, kH - 48 );
				const auto om = measureMotionCompensatedStability( optFrames, kW, kH, kShift, 64, kW - 64, 48, kH - 48 );
				// Also measure exact 1-pixel integer alignment (f vs f-2, zero interpolation error) across all 4x4 block phases!
				auto measureExactInt1PxShift = [&]( const std::vector<std::vector<Half4>>& frames ) {
					float maxD = 0.0f;
					for ( uint32_t f = 2u; f < kFrames; ++f ) {
						for ( uint32_t y = 48u; y < kH - 48u; ++y ) {
							for ( uint32_t x = 64u; x < kW - 64u; ++x ) {
								const float cur = lumaOf( frames[f][size_t( y ) * kW + x] );
								const float prev = lumaOf( frames[f - 2u][size_t( y ) * kW + ( x - 1u )] );
								maxD = std::max( maxD, std::fabs( cur - prev ) );
							}
						}
					}
					return maxD;
				};
				const float fInt1 = measureExactInt1PxShift( frontFrames );
				const float oInt1 = measureExactInt1PxShift( optFrames );
				std::printf(
					"[Suite 3] Focus-Transition Zone Stability (CoC ~1.5-1.8 px, 0.5 px/frame turn):\n"
					"  - MultiElementLensOptics: maxJitter=%.5f  rms=%.5f  exact1px=%.5f  (target max < 0.045, rms < 0.015, exact1px < 0.005)\n"
					"  - CameraOptics          : maxJitter=%.5f  rms=%.5f  exact1px=%.5f  (target max < 0.045, rms < 0.015, exact1px < 0.005)\n",
					fm.maxDiff, fm.rmsDiff, fInt1, om.maxDiff, om.rmsDiff, oInt1 );
				checkCond( fm.maxDiff < 0.045f && fm.rmsDiff < 0.015f && fInt1 < 0.005f,
						   "Suite3_FrontierFocusTransitionStepping",
						   "Focus-transition texture steps/jitters (max=" + std::to_string( fm.maxDiff ) +
							   " rms=" + std::to_string( fm.rmsDiff ) + " exact1px=" + std::to_string( fInt1 ) + ")" );
				checkCond( om.maxDiff < 0.045f && om.rmsDiff < 0.015f && oInt1 < 0.005f,
						   "Suite3_CameraOpticsFocusTransitionStepping",
						   "Focus-transition texture steps/jitters (max=" + std::to_string( om.maxDiff ) +
							   " rms=" + std::to_string( om.rmsDiff ) + " exact1px=" + std::to_string( oInt1 ) + ")" );
			}

			// ================================================================
			// SUITE 6: CinemaSensorAndPrint Micro-Contrast Out-of-Focus Ringing
			// ================================================================
			{
				const float rzBg = encodeRevZ( 3000.0f, kNearCm, kFarCm );
				std::vector<Half4> hdr( kW * kH );
				std::vector<float> dep( kW * kH, rzBg );
				for ( uint32_t y = 0; y < kH; ++y ) {
					for ( uint32_t x = 0; x < kW; ++x ) {
						// Alternating 8-px high-contrast stripes so texQuarterColor retains full contrast
						// while texQuarterBokeh (CoC ~18 px) blurs them smoothly!
						const float v = ( ( x / 8u ) & 1u ) ? 1.8f : 0.15f;
						hdr[size_t( y ) * kW + x] = Half4{ __fp16( v ), __fp16( v ), __fp16( v ), __fp16( 1.0f ) };
					}
				}
				uploadRgba16F( texHdr, kW, kH, hdr );
				uploadR32F( texDepth, kW, kH, dep );

				DualGainSensorState baseSens{};
				baseSens.enableDualGain = false;
				baseSens.enableShotReadNoise = false;
				baseSens.enablePrnu = false;
				baseSens.enableSensorTexture = false;
				baseSens.textureId = kSensorTexK445_Default;

				DualGainSensorState deepSens = baseSens;
				deepSens.enableSensorTexture = true;
				deepSens.textureId = kSensorTexF568_Deep; // microContrast = 1.26

				HncsColorState hncs{};
				PhotochemicalFilmState film{};
				film.enableHalation = false;
				film.enableSilverGrain = false;

				CinemaSensorSceneContext sCtx{};
				sCtx.exposureGain = 1.0f;
				const auto lPkt = buildMultiElementLensGpuPacket( rx, fit, 0u, kW, kH, lCtx );
				const auto sBase = buildCinemaSensorAndPrintGpuPacket( kColorPipelineLinearBypass, baseSens, hncs, film,
																	   kW, kH, sCtx );
				const auto sDeep = buildCinemaSensorAndPrintGpuPacket( kColorPipelineLinearBypass, deepSens, hncs, film,
																	   kW, kH, sCtx );

				id<MTLCommandBuffer> c1 = [queue commandBuffer];
				frontierSens.encodeCombinedWithLens( c1, frontierLens, lPkt, sBase, texHdr, texDepth, texOut );
				[c1 commit];
				[c1 waitUntilCompleted];
				const auto outBase = readbackRgba16F( texOut, kW, kH );

				id<MTLCommandBuffer> c2 = [queue commandBuffer];
				frontierSens.encodeCombinedWithLens( c2, frontierLens, lPkt, sDeep, texHdr, texDepth, texOut );
				[c2 commit];
				[c2 waitUntilCompleted];
				const auto outDeep = readbackRgba16F( texOut, kW, kH );

				// Measure spatial peak-to-peak contrast introduced in out-of-focus stripe center row!
				float minBase = 1e9f, maxBase = -1e9f, minDeep = 1e9f, maxDeep = -1e9f;
				const uint32_t row = kH / 2u;
				for ( uint32_t x = 96; x < kW - 96; ++x ) {
					const float lb = lumaOf( outBase[size_t( row ) * kW + x] );
					const float ld = lumaOf( outDeep[size_t( row ) * kW + x] );
					minBase = std::min( minBase, lb );
					maxBase = std::max( maxBase, lb );
					minDeep = std::min( minDeep, ld );
					maxDeep = std::max( maxDeep, ld );
				}
				const float spanBase = maxBase - minBase;
				const float spanDeep = maxDeep - minDeep;
				float maxPixDiff = 0.0f;
				for ( uint32_t x = 96; x < kW - 96; ++x ) {
					maxPixDiff = std::max(
						maxPixDiff, std::fabs( lumaOf( outDeep[size_t( row ) * kW + x] ) -
											   lumaOf( outBase[size_t( row ) * kW + x] ) ) );
				}
				const float spanDelta = std::fabs( spanDeep - spanBase );
				std::printf(
					"[Suite 6] Micro-Contrast Out-of-Focus Distortion (F568_Deep on 8px defocused stripes):\n"
					"  - Base span=%.5f  F568_Deep span=%.5f  |spanDelta|=%.5f  maxPixDiff=%.5f  (target |spanDelta| < 0.015, maxPixDiff < 0.025)\n",
					spanBase, spanDeep, spanDelta, maxPixDiff );
				checkCond( spanDelta < 0.015f && maxPixDiff < 0.025f, "Suite6_MicroContrastOutOfFocusRinging",
						   "F568_Deep micro-contrast distorted defocused bokeh against unblurred quarter buffer (|spanDelta|=" +
							   std::to_string( spanDelta ) + " maxPixDiff=" + std::to_string( maxPixDiff ) + ")" );
			}

			// ================================================================
			// SUITE 7: Codex's Exact 16-Position 1.56 px Small-Blur Window Grid
			// Window grid (0.25 dark mullions, 8.0 bright panes) shifted across
			// all 16 integer positions (dx, dy) in [0..3] x [0..3] at exact
			// 1.56 px blur radius -> measures aligned brightness swing!
			// ================================================================
			{
				// Solve exact depthCm giving |signedCocPx| == 1.56 px on rx @ 512x288, f=50mm, N=1.8, focus=2.0m:
				const auto probePkt = buildMultiElementLensGpuPacket( rx, fit, 0u, kW, kH, lCtx );
				const float cocScale = probePkt.uniforms.depthDof0.w; // cocPx = cocScale * (1 - invDepth / invFocus)
				const float invFocus = probePkt.uniforms.depthDof0.z;
				const float targetCoc = 1.56f;
				const float invDepth156 = invFocus * ( 1.0f - targetCoc / std::max( cocScale, 1e-4f ) );
				const float depth156Cm = 1.0f / std::max( invDepth156, 1e-6f );
				const float rz156 = encodeRevZ( depth156Cm, kNearCm, kFarCm );
				const float rzInFocus = encodeRevZ( kFocusM * 100.0f, kNearCm, kFarCm );

				auto eval16PosSwing = [&]( float rz, bool useFrontier ) {
					std::vector<std::vector<Half4>> posFrames( 16u );
					for ( uint32_t p = 0; p < 16u; ++p ) {
						const int dx = int( p & 3u );
						const int dy = int( p >> 2u );
						std::vector<Half4> hdr( kW * kH );
						std::vector<float> dep( kW * kH, rz );
						for ( uint32_t y = 0; y < kH; ++y ) {
							for ( uint32_t x = 0; x < kW; ++x ) {
								const int gx = ( ( int( x ) - dx ) % 12 + 12 ) % 12;
								const int gy = ( ( int( y ) - dy ) % 12 + 12 ) % 12;
								const bool mullion = ( gx < 2 || gy < 2 );
								const float v = mullion ? 0.25f : 8.0f;
								hdr[size_t( y ) * kW + x] = Half4{ __fp16( v ), __fp16( v ), __fp16( v ), __fp16( 1.0f ) };
							}
						}
						posFrames[p] = useFrontier ? runFrontier( hdr, dep, p ) : runCameraOptics( hdr, dep, p );
					}
					float maxSwing = 0.0f;
					for ( uint32_t y = 48; y < kH - 48; ++y ) {
						for ( uint32_t x = 48; x < kW - 48; ++x ) {
							float lo = 1e9f, hi = -1e9f;
							for ( uint32_t p = 0; p < 16u; ++p ) {
								const int dx = int( p & 3u );
								const int dy = int( p >> 2u );
								const float l = lumaOf( posFrames[p][size_t( y + dy ) * kW + ( x + dx )] );
								lo = std::min( lo, l );
								hi = std::max( hi, l );
							}
							maxSwing = std::max( maxSwing, hi - lo );
						}
					}
					return maxSwing;
				};

				const float inFocusSwing = eval16PosSwing( rzInFocus, true );
				const float frontier156Swing = eval16PosSwing( rz156, true );
				const float optics156Swing = eval16PosSwing( rz156, false );
				std::printf(
					"[Suite 7] 16-Position Whole-Pixel Window Grid (0.25..8.0 HDR, CoC=1.56 px @ %.1f cm):\n"
					"  - Frontier in-focus (0 px)    : maxSwing=%.5f  (target < 0.005)\n"
					"  - Frontier small-blur (1.56px): maxSwing=%.5f  (target < 0.015)\n"
					"  - Optics   small-blur (1.56px): maxSwing=%.5f  (target < 0.015)\n",
					depth156Cm, inFocusSwing, frontier156Swing, optics156Swing );
				checkCond( inFocusSwing < 0.005f, "Suite7_InFocusControl",
						   "In-focus control swung by " + std::to_string( inFocusSwing ) );
				checkCond( frontier156Swing < 0.015f, "Suite7_FrontierSmallBlur156Swing",
						   "Frontier 1.56px blur swung by " + std::to_string( frontier156Swing ) + " across 16 positions!" );
				checkCond( optics156Swing < 0.015f, "Suite7_OpticsSmallBlur156Swing",
						   "CameraOptics 1.56px blur swung by " + std::to_string( optics156Swing ) + " across 16 positions!" );
			}

			if ( gFailures > 0 ) {
				std::fprintf( stderr, "OutOfFocusSamplingStabilityTest: %d suite(s) FAILED (RED baseline captured)\n",
							  gFailures );
				return 1;
			}
			std::printf( "ALL OutOfFocusSamplingStabilityTest suites PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "EXCEPTION: %s\n", e.what() );
			return 2;
		}
	}
}
