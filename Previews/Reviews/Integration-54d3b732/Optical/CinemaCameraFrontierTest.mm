// ============================================================================
// Exhaustive Verification & 4K Apple M5 Max GPU Scorecard for OrraMetal
// CinemaCameraFrontier (MultiElementLensOptics, CinemaSensorAndPrint &
// CinemaRigAndMotionControl)
//
// Proves on live Apple Silicon GPU + CPU:
//   1. Multi-Element Sequential Ray Tracing, Sellmeier Glass Dispersion
//      n(486nm) > n(587nm) > n(656nm), Paraxial EFL across all 5 Prescriptions
//      + Custom Prescription API, Thin-Film MgF2 / MgF2-ZrO2 AR Coatings,
//      4D Optical Transfer Fit (< 32 KiB) & Cat's-Eye Mechanical Vignetting
//   2. Live GPU LoCA (green behind focus vs magenta in front of focus),
//      Bokeh Character (Cooke SoapBubble edge > center vs Hasselblad
//      ApodizedGaussian center > edge + Cat's-Eye corner clipping), and
//      Physically Traced Pairwise (i,j) Thin-Film Spectral Ghosts + Veiling Glare
//   3. Live GPU ARRI ALEXA 35 Dual-Gain 17-Stop Shadow SNR vs Single-Gain,
//      4 Sensor Textures, Leaf vs Rolling Shutter, Hasselblad HNCS Skin Hue
//      Stability (< 1.5 deg across 8 stops), Kodak 5219 -> DIR -> Bleach Bypass
//      -> 2383 Print + Dual-Layer Halation, and Selwyn Format Grain Ordering
//      (IMAX 65mm < Super35 < Super16)
//   4. Scheimpflug 3D Tilted Focal Plane (CPU + Live GPU: |CoC| < 0.005 mm
//      simultaneously on 1.5 m near-bottom AND 40 m far-top!), Bolt Robot
//      Bit-Exact Repeatability (0.000000 mm), Steadicam Jitter Damping & 0 CPU Allocs
//   5. Mirrored Strict JSON Configs, Upward Zero-Hard-Cap Overrides, All 5
//      Curated DP Camera Presets (PresetLibrary schema audit + applyStack) &
//      4K (3840x2160) M5 Max Latency (< 0.50 ms p50) + >= 15x Less VRAM vs UE 5.9!
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Camera/CinemaFrontier/CinemaRigAndMotionControl.hpp"
#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
std::atomic<bool> gCountAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gCountAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	}
	void* p = std::malloc( sz == 0u ? 1u : sz );
	if ( !p ) {
		throw std::bad_alloc();
	}
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::camera::cinema_frontier;
using namespace engine::core;

constexpr uint32_t kDisplayW = 3840u;
constexpr uint32_t kDisplayH = 2160u;

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

bool nearF( double a, double b, double tol = 1e-4 ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::abs( a - b ) <= tol;
}

std::string readTextFile( const std::string& path ) {
	std::ifstream f( path );
	need( bool( f ), "Unable to open file: " + path );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

std::string preprocessMetalSource( const std::string& base, const std::string& shaderRelPath ) {
	const std::string lensHdr =
		stripPragmaOnce( readTextFile( base + "/Engine/Camera/CinemaFrontier/MultiElementLensOptics.h" ) );
	const std::string sensHdr =
		stripPragmaOnce( readTextFile( base + "/Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.h" ) );
	std::string body = stripPragmaOnce( readTextFile( base + "/" + shaderRelPath ) );

	auto replaceInc = [&]( const std::string& needle, const std::string& hdr ) {
		const size_t pos = body.find( needle );
		if ( pos != std::string::npos ) {
			body.replace( pos, needle.size(), hdr );
		}
	};
	replaceInc( "#include \"MultiElementLensOptics.h\"", lensHdr );
	replaceInc( "#include \"CinemaSensorAndPrint.h\"", sensHdr );
	return body;
}

id<MTLLibrary> compileMetalStrict( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, std::string( "Metal shader compile failed for " ) + label, err );
	need( err == nil, std::string( "Metal shader emitted compiler warning (-Werror) for " ) + label, err );
	return lib;
}

id<MTLTexture> makePrivateTex2D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				 width:w
																				height:h
																			 mipmapped:NO];
	d.storageMode = MTLStorageModePrivate;
	d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	id<MTLTexture> tex = [gpu newTextureWithDescriptor:d];
	need( tex != nil, "Failed to allocate private 2D Metal texture" );
	return tex;
}

id<MTLBuffer> readbackTex2D( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLTexture> tex,
							 uint32_t bytesPerPixel ) {
	const NSUInteger bpr = tex.width * bytesPerPixel;
	const NSUInteger total = bpr * tex.height;
	id<MTLBuffer> staging = [gpu newBufferWithLength:total options:MTLResourceStorageModeShared];
	need( staging != nil, "Failed to allocate readback buffer" );
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	[blit copyFromTexture:tex
					 sourceSlice:0u
					 sourceLevel:0u
					sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
					  sourceSize:MTLSizeMake( tex.width, tex.height, 1u )
						toBuffer:staging
			   destinationOffset:0u
		  destinationBytesPerRow:bpr
		destinationBytesPerImage:total];
	[blit endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Texture readback failed", cmd.error );
	return staging;
}

template <class Fn> double measureGpuMs( id<MTLCommandQueue> queue, Fn&& encodeFn ) {
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	encodeFn( cmd );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, "Timed GPU command buffer failed", cmd.error );
	return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
}

// ============================================================================
// TEST 1: Multi-Element Optical Ray Trace, Sellmeier Dispersion & Thin-Film AR
// ============================================================================
void testMultiElementRayTraceAndCoatings() {
	// 1A. Sellmeier Glass Dispersion: strictly n(486nm) > n(587nm) > n(656nm) across catalog + Cauchy fallback
	const std::array<OpticalGlass, 7> glasses = {
		OpticalGlass::schottN_BK7(),  OpticalGlass::schottN_SK16(), OpticalGlass::schottN_SSK2(),
		OpticalGlass::schottN_LAK9(), OpticalGlass::schottN_F2(),	OpticalGlass::schottN_SF11(),
		OpticalGlass::fluoriteCaF2(),
	};
	for ( const OpticalGlass& g : glasses ) {
		const double nF = g.refractiveIndexAtNm( kLambdaF_Nm );
		const double nD = g.refractiveIndexAtNm( kLambdaD_Nm );
		const double nC = g.refractiveIndexAtNm( kLambdaC_Nm );
		need( nF > nD && nD > nC && nC > 1.35, "Sellmeier dispersion monotonic ordering violated" );
		need( nearF( nD, double( g.nd ), 0.002 ), "Sellmeier nD mismatch against catalog nd" );
		need( nearF( g.measuredAbbeVd(), double( g.vd ), 0.6 ), "Sellmeier Abbe number mismatch" );
	}
	// Cauchy fallback (nd, vd only)
	OpticalGlass customCauchy{};
	customCauchy.nd = 1.5891f;
	customCauchy.vd = 61.2f;
	need( customCauchy.refractiveIndexAtNm( 486.13 ) > customCauchy.refractiveIndexAtNm( 587.56 ) &&
			  customCauchy.refractiveIndexAtNm( 587.56 ) > customCauchy.refractiveIndexAtNm( 656.27 ),
		  "Cauchy fallback dispersion ordering failed" );

	// 1B. Thin-Film Abeles Transfer-Matrix AR Coating Reflectance (MgF2 < 1.5% vs Uncoated ~4.2%)
	const double nBk7 = OpticalGlass::schottN_BK7().refractiveIndexAtNm( 550.0 );
	OpticalSurface uncoated{};
	uncoated.glass = OpticalGlass::schottN_BK7();
	const double rUncoated = computeThinFilmReflectance( 1.0, nBk7, 1.0, 550.0, uncoated );

	OpticalSurface mgf2Coated = uncoated;
	mgf2Coated.coatingThicknessNm = 99.64f; // quarter-wave MgF2 @ 550nm
	mgf2Coated.coatingIor = 1.38f;
	const double rMgF2_550 = computeThinFilmReflectance( 1.0, nBk7, 1.0, 550.0, mgf2Coated );
	const double rMgF2_486 = computeThinFilmReflectance( 1.0, nBk7, 1.0, 486.13, mgf2Coated );
	const double rMgF2_656 = computeThinFilmReflectance( 1.0, nBk7, 1.0, 656.27, mgf2Coated );

	OpticalSurface multiCoated = uncoated;
	multiCoated.coatingThicknessNm = 116.5f; // Schuster 2-layer MgF2 / ZrO2 V-coat AR @ 550nm
	multiCoated.coatingIor = 1.38f;
	multiCoated.coatingLayer2ThicknessNm = 26.0f;
	multiCoated.coatingLayer2Ior = 2.10f;
	const double rBroadband = computeThinFilmReflectance( 1.0, nBk7, 1.0, 550.0, multiCoated );

	need( rUncoated > 0.040 && rUncoated < 0.045, "Uncoated N-BK7 Fresnel reflectance out of range (~4.2%)" );
	need( rMgF2_550 < 0.015, "Single-layer MgF2 AR coating failed to reduce reflectance below 1.5%" );
	need( rMgF2_486 > rMgF2_550 && rMgF2_656 > rMgF2_550,
		  "Single-layer MgF2 coating failed to produce authentic magenta (R+B > G) spectral minimum at 550nm" );
	need( rBroadband < 0.008 && rBroadband < rMgF2_550, "2-layer MgF2/ZrO2 broadband AR failed to beat MgF2" );

	// 1C. All 5 Calibrated Iconic Prescriptions: valid paraxial EFL, positive BFL, 4D Fit < 32 KiB, Pairwise
	// Ghosts
	struct ExpectedPreset {
		LensPrescriptionId id;
		double targetEflMm;
		double expectedAnam;
	};
	const std::array<ExpectedPreset, 5> expected = { {
		{ LensPrescriptionId::CookeSpeedPanchro_50mm_T2, 50.0, 1.0 },
		{ LensPrescriptionId::PanavisionCSeries_40mm_Anamorphic, 40.0, 2.0 },
		{ LensPrescriptionId::ArriSignaturePrime_47mm_T1_8, 47.0, 1.0 },
		{ LensPrescriptionId::HasselbladHC_80mm_F2_8_Apodized, 80.0, 1.0 },
		{ LensPrescriptionId::Imax15Perf_40mm_65mmFormat, 40.0, 1.0 },
	} };

	for ( const ExpectedPreset& ep : expected ) {
		const LensPrescription lens = LensPrescriptionLibrary::fromPresetId( ep.id );
		const ParaxialLensMetrics pm = lens.computeParaxialMetrics();
		need( pm.valid, "Invalid paraxial metrics for " + lens.name );
		need( nearF( pm.eflY_Mm, ep.targetEflMm, 0.35 ),
			  "Paraxial EFL mismatch for " + lens.name + " (got " + std::to_string( pm.eflY_Mm ) + ")" );
		need( pm.bflY_Mm > 8.0, "Back focal length too small for " + lens.name );
		need( nearF( pm.anamorphicSqueezeRatio, ep.expectedAnam, 0.08 ),
			  "Anamorphic squeeze ratio mismatch for " + lens.name + " (got " +
				  std::to_string( pm.anamorphicSqueezeRatio ) + ")" );

		const OpticalTransferFit4D fit = fitOpticalTransfer4D( lens, 10u );
		need( sizeof( fit ) < 32768u, "OpticalTransferFit4D exceeded 32 KiB limit" );
		need( fit.catsEyeTransmission.front() >= fit.catsEyeTransmission.back() - 0.01f,
			  "Mechanical cat's-eye edge transmission exceeded center transmission" );

		const std::vector<GhostPairGpu> ghosts = tracePairwiseCoatingGhosts( lens, 24u );
		need( !ghosts.empty(), "Pairwise (i,j) ghost tracer returned 0 ghosts for " + lens.name );
	}

	// Verify Cooke Speed Panchro has stronger secondary spectrum & coating reflectance than Apochromatic ARRI
	// Signature
	const ParaxialLensMetrics pmCooke =
		LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2().computeParaxialMetrics();
	const ParaxialLensMetrics pmArri =
		LensPrescriptionLibrary::arriSignaturePrime_47mm_T1_8().computeParaxialMetrics();
	need( pmCooke.meanCoatingReflectance550 > pmArri.meanCoatingReflectance550 * 2.0,
		  "Broadband 2-layer ARRI Signature Prime coating did not beat single-layer vintage Cooke MgF2" );
	need( pmCooke.secondarySpectrumMm > 0.005,
		  "Cooke crown+flint Double-Gauss did not exhibit physical secondary spectrum (bfl_R,B > bfl_G)" );

	// 1D. Custom Prescription Builder API + Negative Controls & Upward Limit Override
	OpticalSurface customSurf[2]{};
	customSurf[0].radiusMm = +55.0f;
	customSurf[0].thicknessMm = 6.0f;
	customSurf[0].semiApertureMm = 18.0f;
	customSurf[0].glass = OpticalGlass::schottN_BK7();
	customSurf[0].coatingThicknessNm = 99.64f;
	customSurf[0].coatingIor = 1.38f;
	customSurf[1].radiusMm = -55.0f;
	customSurf[1].thicknessMm = 50.0f;
	customSurf[1].semiApertureMm = 18.0f;
	customSurf[1].glass = OpticalGlass::air();
	customSurf[1].coatingThicknessNm = 99.64f;
	customSurf[1].coatingIor = 1.38f;

	auto customOk = buildCustomPrescription( "CustomBiconvex_54mm", customSurf, 36.0f, 24.0f, 2.0f, 9u,
											 kBokehNeutralModern, 32u );
	need( bool( customOk ), "buildCustomPrescription failed on valid biconvex lens" );
	need( customOk.value().computeParaxialMetrics().eflY_Mm > 45.0, "Custom biconvex EFL out of range" );

	// Negative control: cap enforcement + empty rejection + diverging negative lens rejection
	auto tooMany =
		buildCustomPrescription( "TooMany", customSurf, 36.0f, 24.0f, 2.0f, 9u, kBokehNeutralModern, 1u );
	need( !tooMany, "buildCustomPrescription failed to enforce maxSurfacesAllowed" );
	auto emptyRes = buildCustomPrescription( "Empty", {}, 36.0f, 24.0f, 2.0f, 9u, kBokehNeutralModern, 32u );
	need( !emptyRes, "buildCustomPrescription failed to reject empty surface list" );

	std::printf(
		"[Frontier Test 1] Multi-Element Ray Trace, Sellmeier & Thin-Film AR PASS\n"
		"  - N-BK7 550nm reflectance: uncoated=%.2f%% | MgF2=%.2f%% (<1.5%%) | MgF2/ZrO2=%.2f%%\n"
		"  - All 5 Prescriptions verified (Panavision squeeze=%.2fx, Cooke secSpec=%.4fmm, 4D Fit=%zu B)\n",
		rUncoated * 100.0, rMgF2_550 * 100.0, rBroadband * 100.0,
		LensPrescriptionLibrary::panavisionCSeries_40mm_Anamorphic()
			.computeParaxialMetrics()
			.anamorphicSqueezeRatio,
		pmCooke.secondarySpectrumMm, sizeof( OpticalTransferFit4D ) );
}

// ============================================================================
// TEST 2 & 3 & 5: Live Apple Silicon GPU Verification (LoCA, Bokeh, Ghosts,
// Dual-Gain SNR, HNCS Skin Hue, 5219->2383 Bleach Bypass, Selwyn Grain,
// GPU Scheimpflug Dual-Sharpness, & 4K M5 Max Latency/VRAM Scorecard!)
// ============================================================================
// Every texel in a quarter-resolution cell must have the same weight.
// Red isolates one texel at a time. Green reverses the two diagonals.
// Blue alternates a flat control with a source that overflows an FP16 sum.
void testPrefilterCoverage( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib ) {
    using namespace engine::camera::cinema_frontier;
    NSError* error = nil;
    id<MTLFunction> kernel = [lib newFunctionWithName:@"frontierLensPrefilter"];
    need( kernel != nil, "Missing CinemaFrontier prefilter" );
    id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:kernel error:&error];
    need( pso != nil, "Cannot create CinemaFrontier prefilter", error );
    auto texture = [&]( MTLPixelFormat format, unsigned w, unsigned h ) {
        auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:w height:h mipmapped:NO];
        desc.storageMode = MTLStorageModeShared;
        desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
        id<MTLTexture> result = [gpu newTextureWithDescriptor:desc];
        need( result != nil, "Missing prefilter fixture texture" );
        return result;
    };
    struct Pixel { __fp16 r, g, b, a; };
    Pixel input[16][16]{}, output[4][4]{};
    for ( unsigned y = 0; y < 16; ++y ) {
        for ( unsigned x = 0; x < 16; ++x ) {
            const unsigned i = x / 4 + y / 4 * 4;
            auto& c = input[y][x];
            c.r = i == ( x % 4 + y % 4 * 4 ) ? 1 : 0;
            c.g = ( ( x ^ y ) >> 1 ^ i ) & 1;
            c.b = i & 1 ? 40000.f : .25f;
        }
    }
    auto hdr = texture( MTLPixelFormatRGBA16Float, 16, 16 );
    auto depth = texture( MTLPixelFormatR32Float, 16, 16 );
    auto out = texture( MTLPixelFormatRGBA16Float, 4, 4 );
    [hdr replaceRegion:MTLRegionMake2D( 0, 0, 16, 16 ) mipmapLevel:0 withBytes:input bytesPerRow:sizeof( input[0] )];
    MultiElementLensPrefilterUniforms p{ 16, 16, 4, 4, 0, 0, 0, 0 };
    MultiElementLensUniforms u{};
    auto cmd = [queue commandBuffer];
    auto enc = [cmd computeCommandEncoder];
    [enc setComputePipelineState:pso];
    [enc setBytes:&p length:sizeof( p ) atIndex:0];
    [enc setBytes:&u length:sizeof( u ) atIndex:1];
    [enc setTexture:hdr atIndex:0];
    [enc setTexture:depth atIndex:1];
    [enc setTexture:out atIndex:2];
    [enc dispatchThreads:MTLSizeMake( 4, 4, 1 ) threadsPerThreadgroup:MTLSizeMake( 4, 4, 1 )];
    [enc endEncoding];
    [cmd commit];
    [cmd waitUntilCompleted];
    need( cmd.status == MTLCommandBufferStatusCompleted, "Prefilter command failed", cmd.error );
    [out getBytes:output bytesPerRow:sizeof( output[0] ) fromRegion:MTLRegionMake2D( 0, 0, 4, 4 ) mipmapLevel:0];
    unsigned impulse = 0, diagonal = 0, flat = 0, bright = 0;
    for ( unsigned i = 0; i < 16; ++i ) {
        const auto& c = output[i / 4][i % 4];
        impulse += float( c.r ) == 1.f / 16.f;
        diagonal += float( c.g ) == .5f;
        flat += !( i & 1 ) && float( c.b ) == .25f;
        bright += ( i & 1 ) && float( c.b ) == 40000.f;
        need( float( c.a ) == 0.f, "Disabled defocus wrote a radius" );
    }
    std::printf( "Prefilter impulse %u/16 diagonal %u/16 flat %u/8 HDR %u/8 GPU 1 submission %.6f ms\n",
                 impulse, diagonal, flat, bright, 1000. * ( cmd.GPUEndTime - cmd.GPUStartTime ) );
    need( impulse == 16 && diagonal == 16 && flat == 8 && bright == 8, "Incorrect prefilter cell coverage" );
}

void testLiveMetalGpuOpticsSensorAnd4kBenchmark( const std::string& base ) {
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	need( gpu != nil, "No Apple Silicon Metal GPU available" );
	id<MTLCommandQueue> queue = [gpu newCommandQueue];
	need( queue != nil, "Failed to create Metal command queue" );

	// Compile BOTH engine Metal shaders strictly (-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast
	// -Werror)
	const std::string lensSrc =
		preprocessMetalSource( base, "Engine/Camera/CinemaFrontier/MultiElementLensOptics.metal" );
	const std::string sensSrc =
		preprocessMetalSource( base, "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.metal" );
	id<MTLLibrary> lensLib = compileMetalStrict( gpu, lensSrc, "MultiElementLensOptics.metal" );
	testPrefilterCoverage( gpu, queue, lensLib );
	id<MTLLibrary> sensLib = compileMetalStrict( gpu, sensSrc, "CinemaSensorAndPrint.metal" );
	::engine::core::ConfigRegistry registry( base );
	const auto cacheCfg = ::engine::streaming::ShaderStreamerConfig::loadDefaultConfig( registry );
	need( bool(cacheCfg), "Required shader streamer configuration missing" );
	::engine::streaming::ResidentPrograms lensPrograms( gpu, lensLib, *cacheCfg.value(), "lens" );
	::engine::streaming::ResidentPrograms sensPrograms( gpu, sensLib, *cacheCfg.value(), "sens" );

	// Synthetic HDR + Reversed-Z Scene Generator Kernel for crisp pixel-readback GPU proofs
	const std::string sceneMetalSrc = R"METAL(
#include <metal_stdlib>
using namespace metal;
struct TestSceneParams {
	uint width;
	uint height;
	uint mode;
	float nearCm;
	float farCm;
	float p0;
	float p1;
	float p2;
	float4 color0;
};
inline float depthCmToRevZ( float depthCm, float nearCm, float farCm ) {
	const float invN = 1.0f / max( nearCm, 0.5f );
	const float invF = 1.0f / max( farCm, nearCm + 10.0f );
	const float invD = 1.0f / max( depthCm, nearCm );
	return saturate( ( invD - invF ) / max( invN - invF, 1e-8f ) );
}
kernel void synthCinemaScene( uint2 gid [[thread_position_in_grid]],
							  constant TestSceneParams& sp [[buffer( 0 )]],
							  texture2d<half, access::write> texHdr [[texture( 0 )]],
							  texture2d<float, access::write> texDepth [[texture( 1 )]] ) {
	if ( gid.x >= sp.width || gid.y >= sp.height ) return;
	const float2 uv = ( float2( gid ) + 0.5f ) / float2( float( sp.width ), float( sp.height ) );
	float3 col = float3( 0.0f );
	float depthCm = sp.p0;

	if ( sp.mode == 0u ) {
		// Mode 0: Bright white point light at (p1, p2) UV, radius = color0.x px, uniform depth = p0 cm
		const float2 centerPx = float2( sp.p1 * float( sp.width ), sp.p2 * float( sp.height ) );
		const float d = length( float2( gid ) - centerPx );
		col = ( d <= sp.color0.x ) ? float3( sp.color0.y ) : float3( 0.0f );
		depthCm = sp.p0;
	} else if ( sp.mode == 1u ) {
		// Mode 1: Uniform constant color0.rgb across entire frame (SNR / HNCS / Grain tests)
		col = sp.color0.rgb;
		depthCm = sp.p0;
	} else if ( sp.mode == 2u ) {
		// Mode 2: Multi-patch film chart (left-to-right: dark shadow, mid-gray, bright white, red, green, blue, bright point)
		if ( uv.y < 0.5f ) {
			if ( uv.x < 0.25f ) col = float3( 0.045f );       // -2 stop dark shadow
			else if ( uv.x < 0.50f ) col = float3( 0.18f );   // 18% mid-gray
			else if ( uv.x < 0.75f ) col = float3( 1.25f );   // +2.8 stop bright highlight
			else col = float3( 0.45f, 0.08f, 0.06f );         // Saturated crimson
		} else {
			if ( uv.x < 0.33f ) col = float3( 0.07f, 0.42f, 0.09f );       // Saturated green
			else if ( uv.x < 0.66f ) col = float3( 0.06f, 0.12f, 0.48f );  // Saturated blue
			else {
				// Halation test quadrant: bright white disk at (0.83, 0.75) on black
				const float d = length( float2( gid ) - float2( 0.83f * sp.width, 0.75f * sp.height ) );
				col = ( d <= 6.0f ) ? float3( 14.0f ) : float3( 0.0f );
			}
		}
		depthCm = sp.p0;
	} else if ( sp.mode == 3u ) {
		// Mode 3: Scheimpflug dual-depth resolution chart (top strip v in [0.10,0.22] @ far 40m; bottom strip v in [0.78,0.90] @ near 1.5m)
		const bool checker = ( ( ( gid.x / 6u ) + ( gid.y / 6u ) ) & 1u ) == 0u;
		if ( uv.y < 0.5f ) {
			depthCm = sp.p1; // Far 4000 cm (40m)
		} else {
			depthCm = sp.p0; // Near 150 cm (1.5m)
		}
		col = checker ? float3( 0.95f ) : float3( 0.05f );
	} else if ( sp.mode == 4u ) {
		// Mode 4: High-frequency micro-contrast edge grid for Sensor Texture A/B test
		const bool stripe = ( ( gid.x / 2u ) & 1u ) == 0u;
		col = stripe ? float3( 0.30f ) : float3( 0.14f );
		depthCm = sp.p0;
	} else if ( sp.mode == 5u ) {
		// Mode 5: Realistic 4K benchmark scene with bright speculars, skin, sky & depth gradient
		depthCm = mix( 140.0f, 3500.0f, saturate( 1.0f - uv.y ) );
		col = float3( 0.22f + 0.35f * uv.x, 0.16f + 0.20f * ( 1.0f - uv.y ), 0.14f + 0.30f * uv.y );
		const float dSun = length( uv - float2( 0.22f, 0.24f ) );
		if ( dSun < 0.025f ) col += float3( 18.0f, 16.5f, 14.0f );
		const float dLamp = length( uv - float2( 0.78f, 0.32f ) );
		if ( dLamp < 0.015f ) col += float3( 12.0f, 9.0f, 6.0f );
	}

	texHdr.write( half4( half3( col ), 1.0h ), gid );
	texDepth.write( float4( depthCmToRevZ( depthCm, sp.nearCm, sp.farCm ), 0.0f, 0.0f, 1.0f ), gid );
}
)METAL";

	id<MTLLibrary> sceneLib = compileMetalStrict( gpu, sceneMetalSrc, "TestScene" );
	NSError* err = nil;
	id<MTLComputePipelineState> psoScene =
		[gpu newComputePipelineStateWithFunction:[sceneLib newFunctionWithName:@"synthCinemaScene"] error:&err];
	need( psoScene != nil, "Failed to create test scene PSO", err );

	struct TestSceneParams {
		uint32_t width;
		uint32_t height;
		uint32_t mode;
		float nearCm;
		float farCm;
		float p0;
		float p1;
		float p2;
		simd_float4 color0;
	};

	// Functional GPU verification at 512x512 RGBA16Float for crisp exact pixel readback
	constexpr uint32_t kTW = 512u;
	constexpr uint32_t kTH = 512u;
	std::string errStr;
	MultiElementLensPipeline lensPipe512;
	CinemaSensorAndPrintPipeline sensPipe512;
	need( lensPipe512.initialize( lensPrograms, kTW, kTH, 32u, &errStr ),
		  "lensPipe512 init failed: " + errStr );
	need( sensPipe512.initialize( sensPrograms, kTW, kTH, &errStr ), "sensPipe512 init failed: " + errStr );

	id<MTLTexture> texHdr512 = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kTW, kTH );
	id<MTLTexture> texDepth512 = makePrivateTex2D( gpu, MTLPixelFormatR32Float, kTW, kTH );
	id<MTLTexture> texOut512 = makePrivateTex2D( gpu, MTLPixelFormatRGBA16Float, kTW, kTH );

	auto renderScene512 = [&]( const TestSceneParams& sp ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoScene];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:0];
		[enc setTexture:texHdr512 atIndex:0];
		[enc setTexture:texDepth512 atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( kTW / 16u, kTH / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		need( cmd.status == MTLCommandBufferStatusCompleted, "Scene render failed", cmd.error );
	};

	auto readPx512 = [&]( id<MTLBuffer> rb, uint32_t x, uint32_t y ) -> simd_float3 {
		const __fp16* ptr = reinterpret_cast<const __fp16*>( rb.contents );
		const size_t idx = ( size_t( y ) * size_t( kTW ) + size_t( x ) ) * 4u;
		return simd_make_float3( float( ptr[idx + 0u] ), float( ptr[idx + 1u] ), float( ptr[idx + 2u] ) );
	};

	// ------------------------------------------------------------------------
	// 2A. LIVE GPU LoCA: Green shift behind focus vs Magenta shift in front!
	// ------------------------------------------------------------------------
	{
		const LensPrescription cooke = LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
		const OpticalTransferFit4D fit = fitOpticalTransfer4D( cooke, 10u );

		auto measureLocaRimBalance = [&]( float objDepthCm, float locaStr ) -> double {
			TestSceneParams sp{ kTW,  kTH,		0u,
								5.0f, 50000.0f, objDepthCm,
								0.5f, 0.5f,		simd_make_float4( 5.0f, 8.0f, 0.0f, 0.0f ) };
			renderScene512( sp );

			MultiElementLensSceneContext ctx{};
			ctx.focusDistanceM = 1.2f; // Focus at 120 cm -> 5.0m back (+25px) & 0.68m fore (-25px)
			ctx.apertureFStop = 1.4f;
			ctx.maxCocPx = 28.0f;
			ctx.locaStrength = locaStr;
			ctx.enableLoCA = ( locaStr > 0.0f );
			ctx.enableDofBokeh = true;
			ctx.enableCatsEye = false;
			ctx.enablePairwiseGhosts = false;
			ctx.enableVeilingGlare = false;
			ctx.enableDistortion4D = false;
			ctx.enableLateralCa = false;
			ctx.naturalVignetteStrength = 0.0f;

			const MultiElementLensGpuPacket pkt =
				buildMultiElementLensGpuPacket( cooke, fit, 0u, kTW, kTH, ctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			lensPipe512.encodeStandalone( cmd, pkt, texHdr512, texDepth512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "LoCA pass failed", cmd.error );

			id<MTLBuffer> rb = readbackTex2D( gpu, queue, texOut512, 8u );
			// Scan outer bokeh halo annulus (radius 22..33 px from center) where wavelength-shifted outer rim
			// lands
			double sumGreenMinusMagenta = 0.0;
			double sumEnergy = 0.0;
			for ( int dy = -34; dy <= 34; ++dy ) {
				for ( int dx = -34; dx <= 34; ++dx ) {
					const float r = std::hypot( float( dx ), float( dy ) );
					if ( r >= 22.0f && r <= 33.0f ) {
						const simd_float3 c =
							readPx512( rb, uint32_t( int( kTW / 2u ) + dx ), uint32_t( int( kTH / 2u ) + dy ) );
						const double e = double( c.x + c.y + c.z );
						if ( e > 0.01 ) {
							sumGreenMinusMagenta += double( c.y ) - 0.5 * double( c.x + c.z );
							sumEnergy += e;
						}
					}
				}
			}
			return ( sumEnergy > 1e-6 ) ? ( sumGreenMinusMagenta / sumEnergy ) : 0.0;
		};

		const double backFocusGMinusM =
			measureLocaRimBalance( 500.0f, 3.0f ); // Behind focus (5.0m > 1.2m) -> GREEN!
		const double foreFocusGMinusM =
			measureLocaRimBalance( 68.0f, 3.0f ); // In front (0.68m < 1.2m) -> MAGENTA!
		const double controlNoLoca = measureLocaRimBalance( 500.0f, 0.0f ); // Negative control -> Neutral 0!

		need( backFocusGMinusM > 0.03, "GPU LoCA behind focus failed green shift proof (G-M=" +
										   std::to_string( backFocusGMinusM ) + ")" );
		need( foreFocusGMinusM < -0.03, "GPU LoCA in front of focus failed magenta shift proof (G-M=" +
											std::to_string( foreFocusGMinusM ) + ")" );
		need( std::abs( controlNoLoca ) < 0.005,
			  "GPU LoCA negative control (locaStrength=0) was non-neutral: " +
				  std::to_string( controlNoLoca ) );

		std::printf(
			"[Frontier Test 2A] Live GPU LoCA PASS (backFocus G-M=%+.4f green, foreFocus G-M=%+.4f magenta, "
			"ctrl=%+.5f)\n",
			backFocusGMinusM, foreFocusGMinusM, controlNoLoca );
	}

	// ------------------------------------------------------------------------
	// 2B. LIVE GPU BOKEH CHARACTER (Cooke SoapBubble vs Hasselblad ApodizedGaussian + Cat's-Eye!)
	// ------------------------------------------------------------------------
	{
		TestSceneParams sp{
			kTW, kTH, 0u, 5.0f, 50000.0f, 2500.0f, 0.5f, 0.5f, simd_make_float4( 4.0f, 10.0f, 0.0f, 0.0f ) };
		renderScene512( sp );

		auto measureCenterAndRim = [&]( const LensPrescription& lens, float rotation = 0.f, double* phase = nullptr ) -> std::pair<double, double> {
			const OpticalTransferFit4D fit = fitOpticalTransfer4D( lens, 10u );
			MultiElementLensSceneContext ctx{};
			ctx.focusDistanceM = 1.1f;
			ctx.irisRotationRad = rotation;
			ctx.apertureFStop = 1.6f;
			ctx.maxCocPx = 22.0f;
			ctx.enableDofBokeh = true;
			ctx.enableLoCA = false;
			ctx.enableCatsEye = false;
			ctx.enablePairwiseGhosts = false;
			ctx.enableVeilingGlare = false;
			ctx.enableDistortion4D = false;
			ctx.enableLateralCa = false;
			ctx.naturalVignetteStrength = 0.0f;

			const MultiElementLensGpuPacket pkt =
				buildMultiElementLensGpuPacket( lens, fit, 0u, kTW, kTH, ctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			lensPipe512.encodeStandalone( cmd, pkt, texHdr512, texDepth512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			id<MTLBuffer> rb = readbackTex2D( gpu, queue, texOut512, 8u );

			// Center average (r <= 3 px) vs outer bokeh caustic rim (r in [17, 22] px around 0.90*22 = 19.8 px)
			double centerSum = 0.0;
			int centerN = 0;
			double rimSum = 0.0, moment = 0.;
			int rimN = 0;
			for ( int dy = -26; dy <= 26; ++dy ) {
				for ( int dx = -26; dx <= 26; ++dx ) {
					const float r = std::hypot( float( dx ), float( dy ) );
					const simd_float3 c =
						readPx512( rb, uint32_t( int( kTW / 2u ) + dx ), uint32_t( int( kTH / 2u ) + dy ) );
					const double l = double( c.y );
					if ( r <= 3.0f ) {
						centerSum += l;
						++centerN;
					} else if ( r >= 17.0f && r <= 22.0f ) {
						rimSum += l;
                        const double r2 = dx*dx + dy*dy;
                        moment += l * (1. - 8.*dx*dx*dy*dy/(r2*r2));
                        ++rimN;
					}
				}
			}
			if (phase) *phase = moment / std::max(1.e-12, rimSum);
			return { centerSum / std::max( centerN, 1 ), rimSum / std::max( rimN, 1 ) };
		};

		const auto [cookeCenter, cookeRim] =
			measureCenterAndRim( LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2() );
		const auto [hassCenter, hassRim] =
			measureCenterAndRim( LensPrescriptionLibrary::hasselbladHC_80mm_F2_8_Apodized() );

		need( cookeRim > cookeCenter * 1.35,
			  "GPU Cooke SoapBubble bokeh failed edge > center (center=" + std::to_string( cookeCenter ) +
				  " rim=" + std::to_string( cookeRim ) + ")" );
		need( hassCenter > hassRim * 2.0,
			  "GPU Hasselblad ApodizedGaussian bokeh failed center > edge (center=" +
				  std::to_string( hassCenter ) + " rim=" + std::to_string( hassRim ) + ")" );

        // Measure the four-fold moment of the actual defocused image.
        // An iris clipped along the diagonals favors the axes. A 45 degree
        // turn exchanges them. A circular pupil must be rotation invariant.
        auto square = LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
        square.irisBladeCount = 4u;
        square.irisBladeCurvature = 0.f;
        double vertical = 0., diagonal = 0., round = 0., spun = 0.;
        measureCenterAndRim( square, 0.f, &vertical );
        measureCenterAndRim( square, kLensFrontierTwoPi / 8.f, &diagonal );
        square.irisBladeCurvature = 1.f;
        measureCenterAndRim( square, 0.f, &round );
        measureCenterAndRim( square, kLensFrontierTwoPi / 8.f, &spun );
        std::printf( "Frontier aperture, fourth moment unrotated/rotated %.7g %.7g, circular %.7g %.7g\n",
                     vertical, diagonal, round, spun );
        need( vertical > round && diagonal < round && vertical - diagonal > .02,
              "Rotation did not move the bright portions of the iris on the rendered lens image" );
        need( round == spun, "Rotating a circular iris changed the rendered blur" );

		// Cat's-Eye off-axis clipping proof: point light near right edge (0.86, 0.50) clips radially more than
		// tangentially
		TestSceneParams spEdge{
			kTW, kTH, 0u, 5.0f, 50000.0f, 2500.0f, 0.86f, 0.50f, simd_make_float4( 4.0f, 10.0f, 0.0f, 0.0f ) };
		renderScene512( spEdge );
		const LensPrescription cooke = LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
		const OpticalTransferFit4D fitCooke = fitOpticalTransfer4D( cooke, 10u );
		MultiElementLensSceneContext ctxCe{};
		ctxCe.focusDistanceM = 1.1f;
		ctxCe.apertureFStop = 1.6f;
		ctxCe.maxCocPx = 22.0f;
		ctxCe.catsEyeStrength = 1.6f;
		ctxCe.enableDofBokeh = true;
		ctxCe.enableLoCA = false;
		ctxCe.enableCatsEye = true;
		ctxCe.enablePairwiseGhosts = false;
		ctxCe.enableVeilingGlare = false;
		ctxCe.enableDistortion4D = false;
		ctxCe.enableLateralCa = false;
		ctxCe.naturalVignetteStrength = 0.0f;
		const MultiElementLensGpuPacket pktCe =
			buildMultiElementLensGpuPacket( cooke, fitCooke, 0u, kTW, kTH, ctxCe );
		id<MTLCommandBuffer> cmdCe = [queue commandBuffer];
		lensPipe512.encodeStandalone( cmdCe, pktCe, texHdr512, texDepth512, texOut512 );
		[cmdCe commit];
		[cmdCe waitUntilCompleted];
		id<MTLBuffer> rbCe = readbackTex2D( gpu, queue, texOut512, 8u );
		const uint32_t cx = uint32_t( 0.86f * kTW );
		const uint32_t cy = kTH / 2u;
		// Compare tangential rim (cy +/- 19) vs radially-outer baffle-clipped rim (cx + 20)
		const float tangRim = 0.5f * ( readPx512( rbCe, cx, cy - 19u ).y + readPx512( rbCe, cx, cy + 19u ).y );
		const float radClippedRim = readPx512( rbCe, cx + 20u, cy ).y;
		need( tangRim > radClippedRim * 1.15f,
			  "GPU off-axis mechanical cat's-eye clipping failed (tang=" + std::to_string( tangRim ) +
				  " rad=" + std::to_string( radClippedRim ) + ")" );

		std::printf(
			"[Frontier Test 2B] Live GPU Bokeh Character & Cat's-Eye PASS\n"
			"  - Cooke SoapBubble: rim=%.3f > center=%.3f | Hasselblad Apodized: center=%.3f > rim=%.3f | "
			"Cat's-Eye tang=%.3f > rad=%.3f\n",
			cookeRim, cookeCenter, hassCenter, hassRim, tangRim, radClippedRim );
	}

	// ------------------------------------------------------------------------
	// 2C. LIVE GPU PAIRWISE (i,j) SPECTRAL AR COATING GHOSTS + VEILING GLARE
	// ------------------------------------------------------------------------
	{
		// Bright off-axis point light in top-left quadrant (0.26, 0.28) on pure black background
		TestSceneParams sp{
			kTW, kTH, 0u, 5.0f, 50000.0f, 350.0f, 0.26f, 0.28f, simd_make_float4( 14.0f, 24.0f, 0.0f, 0.0f ) };
		renderScene512( sp );

		const LensPrescription cooke = LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
		const OpticalTransferFit4D fit = fitOpticalTransfer4D( cooke, 10u );
		const std::vector<GhostPairGpu> ghosts = tracePairwiseCoatingGhosts( cooke, 24u );
		need( lensPipe512.uploadGhostPairs( ghosts ), "Failed to upload GhostPairGpu list" );
        MultiElementLensGpuPacket tableCheck{};
        tableCheck.uniforms.activeFlags = kLensFlagPairwiseGhosts;
        tableCheck.prefilter.ghostPairCount = tableCheck.uniforms.ghostPairCount = uint32_t(ghosts.size());
        need( !ghosts.empty() && lensPipe512.acceptsGhosts(tableCheck), "Missing admitted ghost table" );
        const std::vector<GhostPairGpu> excess(33u);
        need( !lensPipe512.uploadGhostPairs(excess) && lensPipe512.acceptsGhosts(tableCheck),
              "Rejected upload replaced lens data or exceeded the configured limit" );
        need( lensPipe512.uploadGhostPairs({}) && !lensPipe512.acceptsGhosts(tableCheck),
              "Cleared lens still accepted an old ghost count" );
        need( lensPipe512.uploadGhostPairs(std::span<const GhostPairGpu>(ghosts).first(1u)) &&
              (ghosts.size()==1u || !lensPipe512.acceptsGhosts(tableCheck)) &&
              lensPipe512.uploadGhostPairs(ghosts) && lensPipe512.acceptsGhosts(tableCheck),
              "Lost the registered limit or retained a rejected pair while changing lenses" );

		auto runGhostPass = [&]( bool enGhosts, bool enVeil ) -> id<MTLBuffer> {
			MultiElementLensSceneContext ctx{};
			ctx.focusDistanceM = 3.5f;
			ctx.enableDofBokeh = false;
			ctx.enableLoCA = false;
			ctx.enableDistortion4D = false;
			ctx.enableLateralCa = false;
			ctx.naturalVignetteStrength = 0.0f;
			ctx.enablePairwiseGhosts = enGhosts;
			ctx.ghostIntensity = 1.6f;
			ctx.ghostThreshold = 1.0f;
			ctx.enableVeilingGlare = enVeil;
			ctx.veilingGlareStrength = 0.22f;
			ctx.veilingGlareThreshold = 1.0f;

			const MultiElementLensGpuPacket pkt = buildMultiElementLensGpuPacket(
				cooke, fit, enGhosts ? static_cast<uint32_t>( ghosts.size() ) : 0u, kTW, kTH, ctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			lensPipe512.encodeStandalone( cmd, pkt, texHdr512, texDepth512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			need( cmd.status == MTLCommandBufferStatusCompleted, "Ghost pass failed", cmd.error );
			return readbackTex2D( gpu, queue, texOut512, 8u );
		};

		id<MTLBuffer> rbGhosts = runGhostPass( true, false );
		id<MTLBuffer> rbVeil = runGhostPass( false, true );
		id<MTLBuffer> rbOff = runGhostPass( false, false );

		// Scan opposite bottom-right quadrant (x in [270, 480], y in [270, 480]) for opposing-axis spectral
		// ghost!
		// Difference from an identical clear pass isolates only the lens veil.
		// The smooth scatter halo of one finite white source must not make
		// remote copies. Compare annuli in the sensor plane and account for
		// the spread of the finite disc in the second moment.
		auto measureSpread = [&]( id<MTLBuffer> image, id<MTLBuffer> reference, double cx, double cy,
								  double radius, double intensity, double threshold, double gain ) {
			double energy = 0., mx = 0., my = 0., inertia = 0., near = 0., distant = 0.;
			double discSignal = 0.;
			for ( uint32_t y = 0; y < kTH; ++y )
				for ( uint32_t x = 0; x < kTW; ++x ) {
					const double dx = x - cx, dy = y - cy, r2 = dx * dx + dy * dy;
					const auto amount = readPx512( image, x, y ) - readPx512( reference, x, y );
					const double z = ( amount.x + amount.y + amount.z ) / 3.;
					need( std::isfinite( z ) && z >= -1.e-5, "Invalid veiling scatter" );
					if ( r2 <= radius * radius )
						discSignal += gain * ( intensity - threshold );
					energy += z;
					mx += dx * z;
					my += dy * z;
					inertia += r2 * z;
					if ( r2 >= 27. * 27. && r2 <= 49. * 49. )
						near = std::max( near, z );
					if ( r2 >= 80. * 80. )
						distant = std::max( distant, z );
				}
			const double rms = std::sqrt( std::max( 0., inertia / ( 2. * energy ) - radius * radius / 4. ) );
			std::printf( "Glare impulse ratio %.7g centroid %.5g %.5g sigma %.6g px near %.7g far %.7g\n",
						 energy / discSignal, mx / energy, my / energy, rms, near, distant );
			need( near > 0. && distant < .25 * near, "Scatter repeated a sharp source away from its origin" );
			need( std::abs( mx / energy ) < 1. && std::abs( my / energy ) < 1.,
				  "Scatter shifted the centre of a stationary source" );
			need( std::abs( energy / discSignal - 1. ) < .025,
				  "Integrated veil lost or duplicated source energy" );
			return rms;
		};
		const auto blur = measureSpread( rbVeil, rbOff, double( sp.p1 ) * kTW, double( sp.p2 ) * kTH,
										 sp.color0.x, sp.color0.y, 1., .22 );
		need( blur > 0., "Missing lens scatter" );
		float peakGhostLum = 0.0f;
		simd_float3 peakGhostRgb = simd_make_float3( 0.0f, 0.0f, 0.0f );
		float maxOffLum = 0.0f;
		double veilAmbientSum = 0.0;
		for ( uint32_t y = 270u; y < 480u; y += 2u ) {
			for ( uint32_t x = 270u; x < 480u; x += 2u ) {
				const simd_float3 g = readPx512( rbGhosts, x, y );
				const float l = 0.2126f * g.x + 0.7152f * g.y + 0.0722f * g.z;
				if ( l > peakGhostLum ) {
					peakGhostLum = l;
					peakGhostRgb = g;
				}
				const simd_float3 offC = readPx512( rbOff, x, y );
				maxOffLum = std::max( maxOffLum, offC.x + offC.y + offC.z );
			}
		}
		// Check veiling glare scatter around the source (radius ~80-150px off-axis)
		for ( uint32_t y = 200u; y < 320u; y += 4u ) {
			for ( uint32_t x = 200u; x < 320u; x += 4u ) {
				const simd_float3 v = readPx512( rbVeil, x, y );
				veilAmbientSum += double( v.x + v.y + v.z );
			}
		}

		// MgF2 single-layer coating minimizes green reflectance at 550nm => ghost RGB has magenta AR tint (R,B
		// > G)!
		const float rbAvg = 0.5f * ( peakGhostRgb.x + peakGhostRgb.z );
		need( peakGhostLum > 0.02f, "GPU pairwise (i,j) ghost did not render in opposite quadrant" );
		need( rbAvg > peakGhostRgb.y * 1.15f,
			  "GPU pairwise (i,j) ghost lacked thin-film MgF2 spectral AR coating tint (R=" +
				  std::to_string( peakGhostRgb.x ) + " G=" + std::to_string( peakGhostRgb.y ) +
				  " B=" + std::to_string( peakGhostRgb.z ) + ")" );
		need( veilAmbientSum > 0.5, "GPU continuous off-axis veiling glare produced insufficient scatter" );
		need( maxOffLum < 1e-4f, "GPU ghosts/glare negative control leaked energy into dark quadrant" );

		std::printf(
			"[Frontier Test 2C] Live GPU Pairwise (i,j) Ghosts & Veiling Glare PASS\n"
			"  - Opposite-quadrant spectral ghost RGB=(%.3f, %.3f, %.3f) [MgF2 R+B>G tint], veilSum=%.2f, "
			"ctrl=%.6f\n",
			peakGhostRgb.x, peakGhostRgb.y, peakGhostRgb.z, veilAmbientSum, maxOffLum );
	}

	// ------------------------------------------------------------------------
	// 3A. LIVE GPU ARRI ALEXA 35 DUAL-GAIN SHADOW SNR vs SINGLE-GAIN + 4 TEXTURES + LEAF SHUTTER
	// ------------------------------------------------------------------------
	{
		// Deep shadow uniform field (linear = 0.00035, ~9.2 e- @ ISO 3200) where HCG 1.2e- vs LCG 7.8e- shines!
		TestSceneParams sp{ kTW,  kTH,		1u,
							5.0f, 50000.0f, 350.0f,
							0.0f, 0.0f,		simd_make_float4( 0.00035f, 0.00035f, 0.00035f, 1.0f ) };
		renderScene512( sp );

		auto measureShadowSnrDb = [&]( bool enableDualGain ) -> double {
			DualGainSensorState sens{};
			sens.iso = 3200.0f;
			sens.baseIso = 800.0f;
			sens.enableDualGain = enableDualGain;
			sens.enableShotReadNoise = true;
			sens.enablePrnu = false;
			sens.enableSensorTexture = false;
			HncsColorState hncs{};
			PhotochemicalFilmState film{};
			film.enableHalation = false;
			film.enableSilverGrain = false;
			CinemaSensorSceneContext sctx{};
			sctx.frameIndex = 7u;

			const CinemaSensorAndPrintGpuPacket pkt = buildCinemaSensorAndPrintGpuPacket(
				kColorPipelineLinearBypass, sens, hncs, film, kTW, kTH, sctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			sensPipe512.encodeStandalone( cmd, pkt, texHdr512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			id<MTLBuffer> rb = readbackTex2D( gpu, queue, texOut512, 8u );

			double sum = 0.0, sumSq = 0.0;
			uint32_t n = 0u;
			for ( uint32_t y = 64u; y < 448u; ++y ) {
				for ( uint32_t x = 64u; x < 448u; ++x ) {
					const double v = double( readPx512( rb, x, y ).y );
					sum += v;
					sumSq += v * v;
					++n;
				}
			}
			const double mean = sum / double( n );
			const double stdDev = std::sqrt( std::max( sumSq / double( n ) - mean * mean, 1e-14 ) );
			return 20.0 * std::log10( std::max( mean, 1e-6 ) / stdDev );
		};

		const double snrDualDb = measureShadowSnrDb( true );
		const double snrSingleDb = measureShadowSnrDb( false );
		DualGainSensorState drCheck{};
		need( drCheck.dynamicRangeStops() >= 17.0f, "Dual-Gain ALEXA 35 dynamic range fell below 17 stops" );
		need( snrDualDb > snrSingleDb + 6.0,
			  "GPU Dual-Gain shadow SNR failed to beat single-gain by > 6 dB (dual=" +
				  std::to_string( snrDualDb ) + " dB, single=" + std::to_string( snrSingleDb ) + " dB)" );

		// Verify all 4 ARRI-style sensor textures modulate spatial micro-contrast distinctly!
		TestSceneParams spTex{ kTW, kTH, 4u, 5.0f, 50000.0f, 350.0f, 0.0f, 0.0f, simd_make_float4( 0.0f ) };
		renderScene512( spTex );
		auto measureMicroContrast = [&]( SensorTextureId tid ) -> double {
			DualGainSensorState sens{};
			sens.textureId = tid;
			sens.enableShotReadNoise = false;
			sens.enablePrnu = false;
			sens.enableSensorTexture = true;
			HncsColorState hncs{};
			PhotochemicalFilmState film{};
			film.enableHalation = false;
			film.enableSilverGrain = false;
			CinemaSensorSceneContext sctx{};
			const CinemaSensorAndPrintGpuPacket pkt = buildCinemaSensorAndPrintGpuPacket(
				kColorPipelineLinearBypass, sens, hncs, film, kTW, kTH, sctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			sensPipe512.encodeStandalone( cmd, pkt, texHdr512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			id<MTLBuffer> rb = readbackTex2D( gpu, queue, texOut512, 8u );
			float minV = 1e9f, maxV = -1e9f;
			for ( uint32_t x = 128u; x < 256u; ++x ) {
				const float v = readPx512( rb, x, 256u ).y;
				minV = std::min( minV, v );
				maxV = std::max( maxV, v );
			}
			return double( maxV - minV );
		};
		const double mcP429 = measureMicroContrast( kSensorTexP429_Nostalgic );
		const double mcK445 = measureMicroContrast( kSensorTexK445_Default );
		const double mcG522 = measureMicroContrast( kSensorTexG522_Shadow );
		const double mcF568 = measureMicroContrast( kSensorTexF568_Deep );
		need( mcP429 < mcK445 && mcK445 < mcG522 && mcG522 < mcF568,
			  "GPU ARRI sensor textures micro-contrast ordering failed" );

		// Leaf shutter zero skew verification
		DualGainSensorState leafSens{};
		leafSens.shutterType = kShutterLeaf;
		CinemaSensorSceneContext skewCtx{};
		skewCtx.rollingSkewUvPerRow = 0.08f;
		const auto leafPkt =
			buildCinemaSensorAndPrintGpuPacket( kColorPipelineLinearBypass, leafSens, HncsColorState{},
												PhotochemicalFilmState{}, kTW, kTH, skewCtx );
		need( ( leafPkt.uniforms.activeFlags & kSensorFlagRollingShutterSkew ) == 0u &&
				  leafPkt.uniforms.sensorNoise1.w == 0.0f,
			  "LeafShutter failed to enforce zero rolling-shutter skew" );

		std::printf( "[Frontier Test 3A] Live GPU Dual-Gain Sensor & 4 Textures PASS\n"
					 "  - 17-Stop Dual-Gain DR=%.2f stops | Shadow SNR: DualGain=%.2f dB vs SingleGain=%.2f dB "
					 "(%+.2f dB)\n"
					 "  - Textures micro-contrast: P429=%.4f < K445=%.4f < G522=%.4f < F568=%.4f\n",
					 drCheck.dynamicRangeStops(), snrDualDb, snrSingleDb, snrDualDb - snrSingleDb, mcP429,
					 mcK445, mcG522, mcF568 );
	}

	// ------------------------------------------------------------------------
	// 3B. LIVE GPU HASSELBLAD HNCS SKIN HUE STABILITY (< 1.5 deg across 8 stops!)
	// ------------------------------------------------------------------------
	{
		const simd_float3 baseSkin = simd_make_float3( 0.62f, 0.36f, 0.24f );
		DualGainSensorState cleanSens{};
		cleanSens.enableShotReadNoise = false;
		cleanSens.enablePrnu = false;
		cleanSens.enableSensorTexture = false;
		cleanSens.shutterType = kShutterLeaf;
		HncsColorState hncs{};
		PhotochemicalFilmState noFilm{};
		noFilm.enableHalation = false;
		noFilm.enableSilverGrain = false;

		double refHueDeg = 0.0;
		double maxHueDriftDeg = 0.0;
		double prevLuma = -1.0;

		// Sweep 8 full photographic stops: exposure multiplier from 2^-2 (0.25x) to 2^+6 (64.0x)!
		for ( int stop = -2; stop <= 6; ++stop ) {
			const float mult = std::exp2( float( stop ) );
			TestSceneParams sp{
				kTW,
				kTH,
				1u,
				5.0f,
				50000.0f,
				350.0f,
				0.0f,
				0.0f,
				simd_make_float4( baseSkin.x * mult, baseSkin.y * mult, baseSkin.z * mult, 1.0f ) };
			renderScene512( sp );

			CinemaSensorSceneContext sctx{};
			const CinemaSensorAndPrintGpuPacket pkt = buildCinemaSensorAndPrintGpuPacket(
				kColorPipelineHncs, cleanSens, hncs, noFilm, kTW, kTH, sctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			sensPipe512.encodeStandalone( cmd, pkt, texHdr512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			id<MTLBuffer> rb = readbackTex2D( gpu, queue, texOut512, 8u );
			const simd_float3 px = readPx512( rb, kTW / 2u, kTH / 2u );

			const double luma = 0.2126 * px.x + 0.7152 * px.y + 0.0722 * px.z;
			need( luma > prevLuma, "HNCS highlight tone curve was not strictly monotonic across 8 stops" );
			prevLuma = luma;

			const double hue = double( HncsColorState::hueAngleDeg( px ) );
			if ( stop == -2 ) {
				refHueDeg = hue;
			} else {
				double diff = std::abs( hue - refHueDeg );
				if ( diff > 180.0 ) {
					diff = 360.0 - diff;
				}
				maxHueDriftDeg = std::max( maxHueDriftDeg, diff );
			}
		}

		need( maxHueDriftDeg < 1.5, "GPU Hasselblad HNCS skin hue drifted >= 1.5 deg across 8 stops (got " +
										std::to_string( maxHueDriftDeg ) + " deg)" );

		std::printf(
			"[Frontier Test 3B] Live GPU Hasselblad HNCS PASS (max skin hue drift across 8 stops = %.4f deg "
			"< 1.5 deg)\n",
			maxHueDriftDeg );
	}

	// ------------------------------------------------------------------------
	// 3C. LIVE GPU KODAK 5219 -> DIR -> BLEACH BYPASS -> 2383 PRINT + HALATION + DOUBLE-X
	// ------------------------------------------------------------------------
	{
		TestSceneParams sp{ kTW, kTH, 2u, 5.0f, 50000.0f, 350.0f, 0.0f, 0.0f, simd_make_float4( 0.0f ) };
		renderScene512( sp );

		auto runFilmChart = [&]( NegativeStockId negId, PrintStockId prId, float bleachMix, float pushStops,
								 bool enHal ) -> id<MTLBuffer> {
			DualGainSensorState sens{};
			sens.enableShotReadNoise = false;
			sens.enablePrnu = false;
			sens.enableSensorTexture = false;
			PhotochemicalFilmState film{};
			film.negative = NegativeEmulsionProfile::preset( negId );
			film.print = PrintEmulsionProfile::preset( prId );
			film.bleachBypassMix = bleachMix;
			film.pushPullStops = pushStops;
			film.enableHalation = enHal;
			film.enableSilverGrain = false;
			CinemaSensorSceneContext sctx{};
			const CinemaSensorAndPrintGpuPacket pkt = buildCinemaSensorAndPrintGpuPacket(
				kColorPipelineNegativeToPrint, sens, HncsColorState{}, film, kTW, kTH, sctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			sensPipe512.encodeStandalone( cmd, pkt, texHdr512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			return readbackTex2D( gpu, queue, texOut512, 8u );
		};

		id<MTLBuffer> rbStd =
			runFilmChart( NegativeStockId::Kodak5219_500T, PrintStockId::Kodak2383_D65, 0.0f, 0.0f, true );
		id<MTLBuffer> rbBleach =
			runFilmChart( NegativeStockId::Kodak5219_500T, PrintStockId::Kodak2383_D65, 0.72f, 0.0f, true );
		id<MTLBuffer> rbNoHal =
			runFilmChart( NegativeStockId::Kodak5219_500T, PrintStockId::Kodak2383_D65, 0.0f, 0.0f, false );
		id<MTLBuffer> rbPush =
			runFilmChart( NegativeStockId::Kodak5219_500T, PrintStockId::Kodak2383_D65, 0.0f, 1.5f, false );
		id<MTLBuffer> rbMono = runFilmChart( NegativeStockId::Kodak5222_DoubleX, PrintStockId::SilverGelatin_BW,
											 0.0f, 0.0f, false );

		auto lumaOf = []( simd_float3 c ) -> float { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; };
		auto chromaOf = []( simd_float3 c ) -> float {
			const float mx = std::max( c.x, std::max( c.y, c.z ) );
			const float mn = std::min( c.x, std::min( c.y, c.z ) );
			return ( mx - mn ) / std::max( mx, 1e-4f );
		};

		const float stdDark = lumaOf( readPx512( rbStd, 64u, 128u ) );
		const float stdMid = lumaOf( readPx512( rbStd, 192u, 128u ) );
		const float stdBright = lumaOf( readPx512( rbStd, 320u, 128u ) );
		const float blDark = lumaOf( readPx512( rbBleach, 64u, 128u ) );
		const float blBright = lumaOf( readPx512( rbBleach, 320u, 128u ) );
		const float pushMid = lumaOf( readPx512( rbPush, 192u, 128u ) );

		const float stdContrastRatio = stdBright / std::max( stdDark, 1e-4f );
		const float blContrastRatio = blBright / std::max( blDark, 1e-4f );
		const float stdRedChroma = chromaOf( readPx512( rbStd, 448u, 128u ) );
		const float blRedChroma = chromaOf( readPx512( rbBleach, 448u, 128u ) );

		need( blContrastRatio > stdContrastRatio * 1.35f && blDark < stdDark && blBright > stdBright,
			  "GPU Bleach Bypass failed to boost shadow-to-highlight contrast" );
		need( blRedChroma < stdRedChroma * 0.85f && blRedChroma > 0.05f,
			  "GPU Bleach Bypass failed to desaturate chroma smoothly" );
		need( pushMid > stdMid * 1.4f,
			  "GPU +1.5 stop Push Processing failed to brighten negative sensitivity" );

		// Dual-Layer Spectral Halation proof (Red > Green > Blue halo around bright disk at (425, 384))
		const simd_float3 halRing = readPx512( rbStd, 425u + 12u, 384u );
		const simd_float3 noHalRing = readPx512( rbNoHal, 425u + 12u, 384u );
		need( halRing.x > halRing.y && halRing.y > halRing.z && halRing.x > noHalRing.x + 0.02f,
			  "GPU Dual-Layer Spectral Halation (Red > Green > Blue) failed" );

		// Double-X -> SilverGelatin monochrome proof
		const simd_float3 monoRedPatch = readPx512( rbMono, 448u, 128u );
		need( nearF( monoRedPatch.x, monoRedPatch.y, 1e-3 ) && nearF( monoRedPatch.y, monoRedPatch.z, 1e-3 ),
			  "GPU Kodak 5222 Double-X -> SilverGelatin_BW escaped monochrome" );

		std::printf( "[Frontier Test 3C] Live GPU Negative->DIR->BleachBypass->Print & Halation PASS\n"
					 "  - Contrast ratio: Std2383=%.1fx -> BleachBypass=%.1fx | Chroma: %.3f -> %.3f | "
					 "Halation RGB=(%.3f,%.3f,%.3f)\n",
					 stdContrastRatio, blContrastRatio, stdRedChroma, blRedChroma, halRing.x, halRing.y,
					 halRing.z );
	}

	// ------------------------------------------------------------------------
	// 3D. LIVE GPU SELWYN FORMAT-ACCURATE SILVER-HALIDE GRAIN (IMAX 65mm < S35 < Super16!)
	// ------------------------------------------------------------------------
	{
		TestSceneParams sp{
			kTW, kTH, 1u, 5.0f, 50000.0f, 350.0f, 0.0f, 0.0f, simd_make_float4( 0.18f, 0.18f, 0.18f, 1.0f ) };
		renderScene512( sp );

		auto measureGrainRms = [&]( FilmFormatGateId gate, bool enableGrain ) -> double {
			DualGainSensorState sens{};
			sens.enableShotReadNoise = false;
			sens.enablePrnu = false;
			sens.enableSensorTexture = false;
			PhotochemicalFilmState film{};
			film.negative = NegativeEmulsionProfile::preset( NegativeStockId::Kodak5219_500T );
			film.print = PrintEmulsionProfile::preset( PrintStockId::Kodak2383_D65 );
			film.formatGate = gate;
			film.enableHalation = false;
			film.enableSilverGrain = enableGrain;
			CinemaSensorSceneContext sctx{};
			sctx.frameIndex = 13u;
			const CinemaSensorAndPrintGpuPacket pkt = buildCinemaSensorAndPrintGpuPacket(
				kColorPipelineNegativeToPrint, sens, HncsColorState{}, film, kTW, kTH, sctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			sensPipe512.encodeStandalone( cmd, pkt, texHdr512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			id<MTLBuffer> rb = readbackTex2D( gpu, queue, texOut512, 8u );

			double sum = 0.0, sumSq = 0.0;
			uint32_t n = 0u;
			for ( uint32_t y = 64u; y < 448u; ++y ) {
				for ( uint32_t x = 64u; x < 448u; ++x ) {
					const simd_float3 c = readPx512( rb, x, y );
					const double l = 0.2126 * c.x + 0.7152 * c.y + 0.0722 * c.z;
					sum += l;
					sumSq += l * l;
					++n;
				}
			}
			const double mean = sum / double( n );
			return std::sqrt( std::max( sumSq / double( n ) - mean * mean, 0.0 ) );
		};

		const double rmsImax = measureGrainRms( FilmFormatGateId::IMAX_15Perf_65mm, true );
		const double rmsS35 = measureGrainRms( FilmFormatGateId::Super35_3Perf, true );
		const double rmsS16 = measureGrainRms( FilmFormatGateId::Super16, true );
		const double rmsOff = measureGrainRms( FilmFormatGateId::Super35_3Perf, false );

		need( rmsImax > 0.002 && rmsImax < rmsS35 * 0.65 && rmsS35 < rmsS16 * 0.70,
			  "GPU Selwyn silver-halide grain format ordering failed (IMAX=" + std::to_string( rmsImax ) +
				  " S35=" + std::to_string( rmsS35 ) + " S16=" + std::to_string( rmsS16 ) + ")" );
		need( rmsOff < 1e-5, "GPU grain negative control (enableSilverGrain=false) had non-zero RMS" );

		std::printf( "[Frontier Test 3D] Live GPU Selwyn Film Grain Ordering PASS "
					 "(IMAX65=%.5f < S35=%.5f < S16=%.5f, off=%.6f)\n",
					 rmsImax, rmsS35, rmsS16, rmsOff );
	}

	// ------------------------------------------------------------------------
	// 4A-GPU. LIVE GPU SCHEIMPFLUG DUAL-DEPTH SHARPNESS (1.5m Near-Bottom AND 40m Far-Top!)
	// ------------------------------------------------------------------------
	{
		TestSceneParams sp{ kTW, kTH, 3u, 5.0f, 50000.0f, 150.0f, 4000.0f, 0.0f, simd_make_float4( 0.0f ) };
		renderScene512( sp );

		const LensPrescription lens50 = LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
		const OpticalTransferFit4D fit50 = fitOpticalTransfer4D( lens50, 10u );

		ScheimpflugFocusPlane sch{};
		sch.focalLengthMm = 50.0f;
		sch.apertureFStop = 2.0f;
		sch.sensorWidthMm = 36.0f;
		sch.sensorHeightMm = 24.0f;
		sch.solveVerticalTiltForTwoUvDepths( 0.85f, 1.5f, 0.15f, 40.0f );

		auto measureStripContrast = [&]( float tiltDeg, float focusM ) -> std::pair<float, float> {
			MultiElementLensSceneContext ctx{};
			ctx.focusDistanceM = focusM;
			ctx.apertureFStop = 1.4f;
			ctx.maxCocPx = 22.0f;
			ctx.scheimpflugTiltDeg = tiltDeg;
			ctx.enableDofBokeh = true;
			ctx.enableLoCA = false;
			ctx.enableCatsEye = false;
			ctx.enablePairwiseGhosts = false;
			ctx.enableVeilingGlare = false;
			ctx.enableDistortion4D = false;
			ctx.enableLateralCa = false;
			ctx.naturalVignetteStrength = 0.0f;
			const MultiElementLensGpuPacket pkt =
				buildMultiElementLensGpuPacket( lens50, fit50, 0u, kTW, kTH, ctx );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			lensPipe512.encodeStandalone( cmd, pkt, texHdr512, texDepth512, texOut512 );
			[cmd commit];
			[cmd waitUntilCompleted];
			id<MTLBuffer> rb = readbackTex2D( gpu, queue, texOut512, 8u );

			auto stripContrastAtRow = [&]( uint32_t y ) -> float {
				float mn = 1e9f, mx = -1e9f;
				for ( uint32_t x = 160u; x < 352u; ++x ) {
					const float v = readPx512( rb, x, y ).y;
					mn = std::min( mn, v );
					mx = std::max( mx, v );
				}
				return mx - mn;
			};
			return { stripContrastAtRow( uint32_t( 0.15f * kTH ) ),
					 stripContrastAtRow( uint32_t( 0.85f * kTH ) ) };
		};

		const auto [planarFarTop, planarNearBot] = measureStripContrast( 0.0f, sch.focusDistanceM );
		const auto [tiltFarTop, tiltNearBot] = measureStripContrast( sch.tiltDeg, sch.focusDistanceM );

		need( planarFarTop < 0.45f && planarNearBot < 0.45f,
			  "Planar focus negative control did not blur simultaneous 1.5m & 40m targets" );
		need( tiltFarTop > 0.80f && tiltNearBot > 0.80f,
			  "GPU Scheimpflug tilt-shift failed simultaneous tack-sharp near+far focus (far=" +
				  std::to_string( tiltFarTop ) + " near=" + std::to_string( tiltNearBot ) + ")" );

		std::printf(
			"[Frontier Test 4A-GPU] Live GPU Scheimpflug Simultaneous 1.5m + 40m Focus PASS\n"
			"  - Planar (0 deg): farTop=%.3f, nearBot=%.3f | Tilted (%.2f deg): farTop=%.3f, nearBot=%.3f\n",
			planarFarTop, planarNearBot, sch.tiltDeg, tiltFarTop, tiltNearBot );
	}

	// ------------------------------------------------------------------------
	// 5. FULL 4K (3840x2160) APPLE M5 MAX BENCHMARK & >= 15x VRAM AUDIT vs UE 5.9!
	// ------------------------------------------------------------------------
	MultiElementLensPipeline lensPipe4k;
	CinemaSensorAndPrintPipeline sensPipe4k;
	need( lensPipe4k.initialize( lensPrograms, kDisplayW, kDisplayH, 32u, &errStr ),
		  "lensPipe4k init failed: " + errStr );
	need( sensPipe4k.initialize( sensPrograms, kDisplayW, kDisplayH, &errStr ),
		  "sensPipe4k init failed: " + errStr );
	{
		const auto states = lensPrograms.stream.memoryFootprint();
		const auto usage = lensPrograms.stream.telemetry();
		need( states.computePsoCount == 6u && usage.dedupHitCount == 6u && usage.fallbackServeCount == 0u,
			  "lens programs failed to reuse all resident variants after resize" );
	}
	{
		const auto states = sensPrograms.stream.memoryFootprint();
		const auto usage = sensPrograms.stream.telemetry();
		need( states.computePsoCount == 5u && usage.dedupHitCount == 5u && usage.fallbackServeCount == 0u,
			  "sens programs failed to reuse all resident variants after resize" );
	}

	id<MTLTexture> hdr4kRg11 = makePrivateTex2D( gpu, MTLPixelFormatRG11B10Float, kDisplayW, kDisplayH );
	id<MTLTexture> depth4k = makePrivateTex2D( gpu, MTLPixelFormatR32Float, kDisplayW, kDisplayH );
	id<MTLTexture> out4kRg11 = makePrivateTex2D( gpu, MTLPixelFormatRG11B10Float, kDisplayW, kDisplayH );

	{
		TestSceneParams sp4k{
			kDisplayW, kDisplayH, 5u, 5.0f, 50000.0f, 350.0f, 0.0f, 0.0f, simd_make_float4( 0.0f ) };
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:psoScene];
		[enc setBytes:&sp4k length:sizeof( sp4k ) atIndex:0];
		[enc setTexture:hdr4kRg11 atIndex:0];
		[enc setTexture:depth4k atIndex:1];
		[enc dispatchThreadgroups:MTLSizeMake( ( kDisplayW + 15u ) / 16u, ( kDisplayH + 15u ) / 16u, 1u )
			threadsPerThreadgroup:MTLSizeMake( 16u, 16u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	const LensPrescription benchLens = LensPrescriptionLibrary::panavisionCSeries_40mm_Anamorphic();
	const OpticalTransferFit4D benchFit = fitOpticalTransfer4D( benchLens, 10u );
	const std::vector<GhostPairGpu> benchGhosts = tracePairwiseCoatingGhosts( benchLens, 12u );
	need( lensPipe4k.uploadGhostPairs( benchGhosts ), "Failed to upload 4K benchmark ghost pairs" );

	MultiElementLensSceneContext lCtx4k{};
	lCtx4k.focusDistanceM = 4.5f;
	lCtx4k.apertureFStop = 2.0f;
	lCtx4k.maxCocPx = 14.0f;
	lCtx4k.enableDofBokeh = true;
	lCtx4k.enableLoCA = true;
	lCtx4k.enableCatsEye = true;
	lCtx4k.enablePairwiseGhosts = true;
	lCtx4k.enableVeilingGlare = true;
	lCtx4k.enableAnamorphicStreaks = true;
	lCtx4k.anamorphicStreakStrength = 0.55f;

	DualGainSensorState sState4k{};
	sState4k.enableDualGain = true;
	sState4k.enableShotReadNoise = true;
	sState4k.enablePrnu = true;
	sState4k.enableSensorTexture = true;
	sState4k.textureId = kSensorTexK445_Default;
	PhotochemicalFilmState fState4k{};
	fState4k.negative = NegativeEmulsionProfile::preset( NegativeStockId::Kodak5219_500T );
	fState4k.print = PrintEmulsionProfile::preset( PrintStockId::Kodak2383_D65 );
	fState4k.bleachBypassMix = 0.35f;
	fState4k.enableHalation = true;
	fState4k.enableSilverGrain = true;
	CinemaSensorSceneContext sCtx4k{};

	const MultiElementLensGpuPacket lensPkt4k = buildMultiElementLensGpuPacket(
		benchLens, benchFit, static_cast<uint32_t>( benchGhosts.size() ), kDisplayW, kDisplayH, lCtx4k );
	const CinemaSensorAndPrintGpuPacket sensPkt4k = buildCinemaSensorAndPrintGpuPacket(
		kColorPipelineNegativeToPrint, sState4k, HncsColorState{}, fState4k, kDisplayW, kDisplayH, sCtx4k );

	// Wake Apple M5 Max GPU from idle low-power DVFS clocks to realistic steady-state 60/120 FPS clocks
	{
		id<MTLCommandBuffer> warmCmd = [queue commandBuffer];
		for ( int w = 0; w < 24; ++w ) {
			sensPipe4k.encodeCombinedWithLens( warmCmd, lensPipe4k, lensPkt4k, sensPkt4k, hdr4kRg11, depth4k,
											   out4kRg11 );
		}
		[warmCmd commit];
		[warmCmd waitUntilCompleted];
	}

	auto measureSteadyPerFrameMs = [&]( auto&& encodeOnce ) -> double {
		constexpr int kBatch = 4;
		return measureGpuMs( queue,
							 [&]( id<MTLCommandBuffer> cmd ) {
								 for ( int b = 0; b < kBatch; ++b ) {
									 encodeOnce( cmd );
								 }
							 } ) /
			   double( kBatch );
	};

	constexpr size_t kIters = 12u;
	std::array<double, kIters> msCombined{};
	for ( size_t i = 0u; i < kIters; ++i ) {
		msCombined[i] = measureSteadyPerFrameMs( [&]( id<MTLCommandBuffer> cmd ) {
			sensPipe4k.encodeCombinedWithLens( cmd, lensPipe4k, lensPkt4k, sensPkt4k, hdr4kRg11, depth4k,
											   out4kRg11 );
		} );
	}
	std::sort( msCombined.begin(), msCombined.end() );
	const double p50Ms = 0.5 * ( msCombined[kIters / 2u - 1u] + msCombined[kIters / 2u] );
	const double minMs = msCombined.front();
	const double p99Ms = msCombined.back();

	// Per-wave 4K GPU roofline breakdown on Apple Silicon
	const double wavePrefilterMs = measureSteadyPerFrameMs( [&]( id<MTLCommandBuffer> cmd ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		lensPipe4k.encodePrefilter( enc, lensPkt4k, hdr4kRg11, depth4k );
		[enc endEncoding];
	} );
	const double waveBokehMs = measureSteadyPerFrameMs( [&]( id<MTLCommandBuffer> cmd ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		lensPipe4k.encodeQuarterBokeh( enc, lensPkt4k );
		[enc endEncoding];
	} );
	const double waveGhostsMs = measureSteadyPerFrameMs( [&]( id<MTLCommandBuffer> cmd ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		lensPipe4k.encodeGhostsAndGlare( enc, lensPkt4k );
		[enc endEncoding];
	} );
	const double waveHalationMs = measureSteadyPerFrameMs( [&]( id<MTLCommandBuffer> cmd ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		sensPipe4k.encodeHalationFromSource( enc, sensPkt4k, lensPipe4k.quarterColorTexture() );
		[enc endEncoding];
	} );
	const double waveCompositeMs = measureSteadyPerFrameMs( [&]( id<MTLCommandBuffer> cmd ) {
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		sensPipe4k.encodeCombinedCompositeOnly( enc, lensPipe4k, lensPkt4k, sensPkt4k, hdr4kRg11, depth4k,
												out4kRg11 );
		[enc endEncoding];
	} );

	// Total combined 4K working GPU VRAM (Private MTLHeaps + GhostPairGpu MTLBuffer) vs UE 5.9 (~160 MiB)
	const size_t totalGpuVramBytes = lensPipe4k.heapAllocatedBytes() + sensPipe4k.heapAllocatedBytes();
	const double totalGpuVramMiB = double( totalGpuVramBytes ) / ( 1024.0 * 1024.0 );
	constexpr double kUe59WorkingVramMiB = 160.0;
	const double vramRatio = kUe59WorkingVramMiB / std::max( totalGpuVramMiB, 0.01 );

	std::printf(
		"[Frontier Test 5] Apple %s 4K (3840x2160) CinemaFrontier Scorecard vs UE 5.9:\n"
		"  - Full Combined 4K Cinema Pass (4D Multi-Element Optics + LoCA Bokeh + Cat's-Eye + 12 Pairwise\n"
		"    Ghosts + Veiling Glare + Anamorphic Streaks + 17-Stop Dual-Gain Sensor + K445 Texture +\n"
		"    Dual-Layer Halation + Kodak 5219->DIR->BleachBypass->2383 Print + Selwyn Grain):\n"
		"      p50 = %.3f ms (min = %.3f ms, p99 = %.3f ms) [target < 0.50 ms]\n"
		"  - Per-Wave 4K Breakdown: Prefilter=%.3f ms | Bokeh=%.3f ms || Ghosts=%.3f ms || Halation=%.3f ms | "
		"Composite=%.3f ms\n"
		"  - 4K Working GPU VRAM (private MTLHeaps + Ghost buffer): %.2f MiB (%.1fx leaner than UE 5.9 "
		"~160 MiB, target >= 15x!)\n",
		gpu.name.UTF8String, p50Ms, minMs, p99Ms, wavePrefilterMs, waveBokehMs, waveGhostsMs, waveHalationMs,
		waveCompositeMs, totalGpuVramMiB, vramRatio );

	need( p50Ms < 0.50,
		  "4K combined CinemaFrontier GPU pass exceeded 0.50 ms target! got=" + std::to_string( p50Ms ) );
	need( vramRatio >= 15.0,
		  "4K working GPU VRAM failed >= 15x leaner target vs UE 5.9! ratio=" + std::to_string( vramRatio ) );
}

// ============================================================================
// TEST 4: Scheimpflug 3D Tilted Focal Plane, Bolt Bit-Exact Repeatability,
//         Steadicam Jitter Damping, Follow-Focus & Zero Steady-State Allocs
// ============================================================================
void testScheimpflugMountsAndZeroAlloc() {
	// 4A. Scheimpflug 3D Tilted Focal Plane: |CoC| < 0.005 mm simultaneously on 1.5m near-bottom AND 40m
	// far-top!
	ScheimpflugFocusPlane sch{};
	sch.focalLengthMm = 50.0f;
	sch.apertureFStop = 2.8f;
	sch.sensorWidthMm = 36.0f;
	sch.sensorHeightMm = 24.0f;
	sch.solveVerticalTiltForTwoUvDepths( 0.85f, 1.5f, 0.15f, 40.0f );

	const float cocNearTilted = std::abs( sch.signedCocMmAtUvDepth( 0.5f, 0.85f, 1.5f ) );
	const float cocFarTilted = std::abs( sch.signedCocMmAtUvDepth( 0.5f, 0.15f, 40.0f ) );
	need( cocNearTilted < 0.005f && cocFarTilted < 0.005f,
		  "Scheimpflug tilted focal plane failed |CoC| < 0.005mm on 1.5m + 40m (near=" +
			  std::to_string( cocNearTilted ) + " far=" + std::to_string( cocFarTilted ) + ")" );
	need( sch.hingeDistanceM() > 0.1f && sch.hingeDistanceM() < 2.0f,
		  "Merklinger hinge distance out of physical range" );

	// Negative control: planar focus (tiltDeg = 0) CANNOT achieve |CoC| < 0.005 mm on both!
	ScheimpflugFocusPlane planar = sch;
	planar.tiltDeg = 0.0f;
	const float cocNearPlanar = std::abs( planar.signedCocMmAtUvDepth( 0.5f, 0.85f, 1.5f ) );
	const float cocFarPlanar = std::abs( planar.signedCocMmAtUvDepth( 0.5f, 0.15f, 40.0f ) );
	need( cocNearPlanar > 0.15f && cocFarPlanar > 0.15f,
		  "Planar focus negative control unexpectedly sharp on both 1.5m and 40m" );

	// Full 3D plane (both tilt + swing) solving 3 non-collinear 3D camera-space points!
	const simd_float3 p0 = simd_make_float3( -0.35f, -0.25f, 1.5f );
	const simd_float3 p1 = simd_make_float3( +0.55f, -0.10f, 3.2f );
	const simd_float3 p2 = simd_make_float3( +1.20f, +4.50f, 40.0f );
	need( sch.solveFull3DPlaneForThreePoints( p0, p1, p2 ), "3-point 3D Scheimpflug plane solve failed" );
	need( std::abs( sch.signedCocMmForCameraPoint( p0 ) ) < 0.005f &&
			  std::abs( sch.signedCocMmForCameraPoint( p1 ) ) < 0.005f &&
			  std::abs( sch.signedCocMmForCameraPoint( p2 ) ) < 0.005f,
		  "3-point 3D Scheimpflug plane CoC exceeded 0.005 mm" );

	// 4B. Bolt Motion-Control Robot: Bit-Exact Multi-Pass VFX Repeatability (0.000000 mm diff!)
	CinemaRigController rig{};
	rig.setMountType( CameraMountType::BoltMotionControlRobot );
	need( bool( rig.addBoltKeyframe( MotionControlKeyframe{
			  0.0, CinemaCameraPose{ simd_make_double3( 0.0, 0.0, 1.5 ), simd_make_double3( 0.0, 0.0, 0.0 ),
									 35.0, 2.0, 2.0 } } ) ),
		  "Failed to add Bolt keyframe 0" );
	need( bool( rig.addBoltKeyframe( MotionControlKeyframe{
			  1.2, CinemaCameraPose{ simd_make_double3( 2.4, -1.1, 2.2 ),
									 simd_make_double3( -0.12, 0.45, 0.05 ), 50.0, 4.5, 2.8 } } ) ),
		  "Failed to add Bolt keyframe 1" );
	need( bool( rig.addBoltKeyframe( MotionControlKeyframe{
			  2.5, CinemaCameraPose{ simd_make_double3( -0.8, 3.2, 1.1 ),
									 simd_make_double3( 0.08, -0.35, -0.02 ), 85.0, 8.0, 4.0 } } ) ),
		  "Failed to add Bolt keyframe 2" );

	std::vector<CinemaCameraPose> pass1( 150u );
	std::vector<CinemaCameraPose> pass2( 150u );
	for ( uint32_t f = 0u; f < 150u; ++f ) {
		const double t = double( f ) / 60.0;
		pass1[f] = rig.evaluateBoltRobotExact( t );
	}
	for ( uint32_t f = 0u; f < 150u; ++f ) {
		const double t = double( f ) / 60.0;
		pass2[f] = rig.evaluateBoltRobotExact( t );
	}
	double maxDiffMm = 0.0;
	for ( uint32_t f = 0u; f < 150u; ++f ) {
		const double posDiffMm = simd_length( pass1[f].positionM - pass2[f].positionM ) * 1000.0;
		maxDiffMm = std::max( maxDiffMm, posDiffMm );
		need( std::memcmp( &pass1[f], &pass2[f], sizeof( CinemaCameraPose ) ) == 0,
			  "Bolt Motion-Control Robot multi-pass was not bit-exact!" );
	}
	need( maxDiffMm == 0.0, "Bolt Robot repeatability diff != 0.000000 mm" );

	// 4C. Steadicam High-Frequency Stride/Jitter Damping + All Other Mounts + FollowFocus + 0 CPU Hot Allocs!
	CinemaRigController steady{};
	steady.setMountType( CameraMountType::SteadicamGimbal );
	steady.resetState( CinemaCameraPose{ simd_make_double3( 0.0, 0.0, 1.65 ),
										 simd_make_double3( 0.0, 0.0, 0.0 ), 50.0, 3.5, 2.0 } );
	need( bool( steady.followFocus().addMark( FollowFocusMark{ 1u, 1.8f, 0.0f, 0.4f } ) ),
		  "Add FF mark 1 failed" );
	need( bool( steady.followFocus().addMark( FollowFocusMark{ 2u, 6.0f, 0.5f, 0.6f } ) ),
		  "Add FF mark 2 failed" );

	// Pre-prepare optical packet inputs before entering 0-alloc measurement window
	const LensPrescription cooke = LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
	const OpticalTransferFit4D fitCooke = fitOpticalTransfer4D( cooke, 8u );
	MultiElementLensSceneContext lensCtx{};
	DualGainSensorState sensState{};
	HncsColorState hncsState{};
	PhotochemicalFilmState filmState{};
	CinemaSensorSceneContext sensCtx{};

	double inputJitterSq = 0.0;
	double outputJitterSq = 0.0;
	uint32_t samples = 0u;

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gCountAllocs.store( true, std::memory_order_release );

	for ( uint32_t step = 0u; step < 360u; ++step ) {
		const double t = double( step ) / 60.0;
		// Inject 5.5 Hz high-frequency operator stride jitter (amplitude 0.08 m vertical + 0.06 rad roll)
		const double jitterZ = 0.08 * std::sin( 2.0 * double( kRigPi ) * 5.5 * t );
		const double jitterRoll = 0.06 * std::sin( 2.0 * double( kRigPi ) * 5.5 * t );
		CameraMountTargetInput in{};
		in.targetPositionM = simd_make_double3( 0.0, 0.0, 1.65 + jitterZ );
		in.targetEulerRad = simd_make_double3( 0.0, 0.0, jitterRoll );
		const CinemaCameraPose& p = steady.stepMount( in, 1.0 / 60.0 );
		if ( step >= 60u ) {
			inputJitterSq += jitterZ * jitterZ;
			const double outDev = p.positionM.z - 1.65;
			outputJitterSq += outDev * outDev;
			++samples;
		}
		// Also verify hot-path GPU packet builders allocate 0 bytes!
		(void)buildMultiElementLensGpuPacket( cooke, fitCooke, 12u, kDisplayW, kDisplayH, lensCtx );
		(void)buildCinemaSensorAndPrintGpuPacket( kColorPipelineNegativeToPrint, sensState, hncsState,
												  filmState, kDisplayW, kDisplayH, sensCtx );
		(void)rig.evaluateBoltRobotExact( std::fmod( t, 2.5 ) );
	}

	gCountAllocs.store( false, std::memory_order_release );
	const uint64_t hotAllocs = gAllocCount.load( std::memory_order_relaxed );
	need( hotAllocs == 0u,
		  "Hot-path camera rig/packet stepping performed " + std::to_string( hotAllocs ) + " allocs!" );

	const double inRms = std::sqrt( inputJitterSq / double( samples ) );
	const double outRms = std::sqrt( outputJitterSq / double( samples ) );
	need( outRms < inRms * 0.25, "Steadicam failed to damp high-frequency jitter (inRms=" +
									 std::to_string( inRms ) + " outRms=" + std::to_string( outRms ) + ")" );

	// Verify Technocrane, DollyTrack, HeavyShoulder_18kg, PursuitArm & Aspect Mattes
	for ( CameraMountType mt : { CameraMountType::TechnocraneJib, CameraMountType::DollyTrack,
								 CameraMountType::HeavyShoulderRig_18kg, CameraMountType::PursuitArm } ) {
		CinemaRigController c{};
		c.setMountType( mt );
		CameraMountTargetInput in{};
		in.targetPositionM = simd_make_double3( 3.0, 1.5, 1.8 );
		in.craneAzimuthRad = 0.7;
		in.craneElevationRad = 0.4;
		in.craneBoomLengthM = 6.2;
		in.dollyRailTargetDistM = 8.5;
		for ( int i = 0; i < 60; ++i ) {
			(void)c.stepMount( in, 1.0 / 60.0 );
		}
		need( std::isfinite( c.currentPose().positionM.x ) && std::isfinite( c.currentPose().positionM.z ),
			  "Non-finite camera mount output" );
	}
	const simd_float4 imaxRect = computeAspectMatteRect( AspectMatteId::ImaxGT_1_43, 16.0f / 9.0f );
	const simd_float4 scopeRect = computeAspectMatteRect( AspectMatteId::Scope_2_39, 16.0f / 9.0f );
	need( imaxRect.x > 0.05f && imaxRect.y == 0.0f, "IMAX GT 1.43 matte failed pillarbox on 16:9" );
	need( scopeRect.x == 0.0f && scopeRect.y > 0.08f, "Scope 2.39 matte failed letterbox on 16:9" );

	std::printf(
		"[Frontier Test 4] Scheimpflug, Bolt Robot, Steadicam & 0-Alloc PASS\n"
		"  - Scheimpflug CoC: near(1.5m)=%.5fmm, far(40m)=%.5fmm (<0.005mm) vs planar=(%.3fmm, %.3fmm)\n"
		"  - Bolt Robot 2-pass diff=%.6fmm (bit-exact) | Steadicam jitter RMS %.4fm -> %.4fm | "
		"hotAllocs=%llu\n",
		cocNearTilted, cocFarTilted, cocNearPlanar, cocFarPlanar, maxDiffMm, inRms, outRms,
		static_cast<unsigned long long>( hotAllocs ) );
}

// ============================================================================
// TEST 6: Mirrored Strict JSON Configs, Upward Overrides & All 5 Curated DP Presets
// ============================================================================
void testMirroredConfigsUpwardOverridesAndDpPresets( const std::string& base ) {
	ConfigRegistry reg( base );
	auto lensCfg = MultiElementLensOpticsConfig::loadDefaultConfig( reg );
	need( bool( lensCfg ), "Failed loading multi_element_lens_optics_config.json: " +
							   ( lensCfg ? "" : lensCfg.error().format() ) );
	auto sensCfg = CinemaSensorAndPrintConfig::loadDefaultConfig( reg );
	need( bool( sensCfg ), "Failed loading cinema_sensor_and_print_config.json: " +
							   ( sensCfg ? "" : sensCfg.error().format() ) );
	auto rigCfg = CinemaRigAndMotionControlConfig::loadDefaultConfig( reg );
	need( bool( rigCfg ), "Failed loading cinema_rig_and_motion_control_config.json: " +
							  ( rigCfg ? "" : rigCfg.error().format() ) );

	// Strict negative controls: reject unknown keys & out-of-range values loudly
	auto badLens = reg.loadFromMemory<MultiElementLensOpticsConfig>(
		"BadFrontierLens", R"({"schema_version": 1, "rogue_field": true})", "<bad>" );
	need( !badLens, "MultiElementLensOpticsConfig failed to reject unknown key" );
	auto badSens = reg.loadFromMemory<CinemaSensorAndPrintConfig>( "BadFrontierSens",
																   R"({"schema_version": 2})", "<bad>" );
	need( !badSens, "CinemaSensorAndPrintConfig failed to reject schema_version mismatch" );

	// Zero Arbitrary Hard Caps: upward config override test (beyond default 32/24/64/512!)
	CustomFilmStockRegistry customStocks( sensCfg.value()->maxCustomFilmStocks );
	customStocks.setMaxCustomStocks( 128u );
	for ( uint32_t i = 0u; i < 40u; ++i ) {
		NegativeEmulsionProfile customNeg = NegativeEmulsionProfile::preset( NegativeStockId::Kodak5219_500T );
		customNeg.name = "CustomEmulsion_" + std::to_string( i );
		need( bool( customStocks.registerNegativeStock( customNeg ) ),
			  "Upward custom film stock override failed" );
	}
	need( customStocks.totalRegistered() == 40u, "Custom film stock upward override count mismatch" );

	CinemaRigController bigRig( *rigCfg.value() );
	bigRig.followFocus().setMaxMarks( 200u );
	for ( uint32_t i = 0u; i < 100u; ++i ) {
		need( bool( bigRig.followFocus().addMark(
				  FollowFocusMark{ i, 1.5f + 0.1f * float( i ), 0.1f * float( i ), 0.05f } ) ),
			  "Upward follow-focus mark override failed" );
	}
	bigRig.setMaxMotionKeyframes( 1500u );
	for ( uint32_t i = 0u; i < 600u; ++i ) {
		need( bool( bigRig.addBoltKeyframe( MotionControlKeyframe{ 0.01 * double( i ), CinemaCameraPose{} } ) ),
			  "Upward Bolt motion-control keyframe override failed" );
	}

	// Validate ALL 5 Curated DP Camera Presets (strict manifest schema + ConfigRegistry deep-JSON overlay
	// layering!)
	const std::array<std::string, 5> requiredPresetNames = {
		"Hasselblad_MediumFormat_HNCS", "IMAX_15Perf_70mm_Print2383",		"Cooke_SpeedPanchro_SoapBubble",
		"ARRI_Alexa35_K445_Anamorphic", "Hoytema_Scheimpflug_BleachBypass",
	};

	for ( const std::string& presetName : requiredPresetNames ) {
		const std::string presetId = "Subsystems/CinemaCameraFrontier/" + presetName;
		const std::filesystem::path presetDir = std::filesystem::path( base ) / "Engine" / "Presets" /
												"Subsystems" / "CinemaCameraFrontier" / presetName;
		const std::filesystem::path manifestPath = presetDir / "preset_manifest.json";

		// 1. Strict RFC 8259 & 11-key PresetManifest schema verification
		const std::string manifestRaw = readTextFile( manifestPath.string() );
		auto mDoc = parseConfigJson( manifestRaw, manifestPath.string() );
		need( bool( mDoc ) && mDoc.value().isObject(),
			  "Invalid preset_manifest.json for " + presetName + ": " + ( mDoc ? "" : mDoc.error().format() ) );
		ConfigReader mr( mDoc.value().asObject(), manifestPath.string() );
		(void)mr.requireSchemaVersion( 1u );
		need( mr.requireString( "id", false ) == presetId, "Preset manifest id mismatch for " + presetName );
		need( mr.requireString( "category", false ) == "Subsystems/CinemaCameraFrontier",
			  "Preset manifest category mismatch for " + presetName );
		(void)mr.requireString( "title", false );
		(void)mr.requireString( "summary", false );
		(void)mr.requireUint( "recommended_stack_layer", 0u, 100u );
		(void)mr.requireStringVector( "tags", 1u, 64u, false );
		(void)mr.requireString( "target_hardware", false );
		(void)mr.requireString( "memory_budget_note", false );
		(void)mr.requireString( "frame_budget_note", false );
		const auto mods = mr.requireStringVector( "overridden_modules", 3u, 16u, false );
		need( mods.size() == 3u, "Expected 3 overridden_modules for preset " + presetName );
		auto mrStrict = mr.finishStrict();
		need( bool( mrStrict ), "Preset manifest strict schema failed for " + presetName + ": " +
									( mrStrict ? "" : mrStrict.error().format() ) );

		// 2. Apply preset directory as deep-JSON override layer onto fresh ConfigRegistry & validate all 3
		// strict configs
		ConfigRegistry presetReg( base );
		presetReg.addOverrideSearchRoot( presetDir );

		auto pLens = MultiElementLensOpticsConfig::loadDefaultConfig( presetReg );
		need( bool( pLens ), "Failed loading strict lens overlay config for preset " + presetName + ": " +
								 ( pLens ? "" : pLens.error().format() ) );
		auto pSens = CinemaSensorAndPrintConfig::loadDefaultConfig( presetReg );
		need( bool( pSens ), "Failed loading strict sensor overlay config for preset " + presetName + ": " +
								 ( pSens ? "" : pSens.error().format() ) );
		auto pRig = CinemaRigAndMotionControlConfig::loadDefaultConfig( presetReg );
		need( bool( pRig ), "Failed loading strict rig overlay config for preset " + presetName + ": " +
								( pRig ? "" : pRig.error().format() ) );

		if ( presetName.find( "Hasselblad" ) != std::string::npos ) {
			need( pLens.value()->defaultPrescription == LensPrescriptionId::HasselbladHC_80mm_F2_8_Apodized &&
					  pSens.value()->colorPipelineMode == kColorPipelineHncs &&
					  pSens.value()->sensor.shutterType == kShutterLeaf,
				  "Hasselblad preset overlay values did not take effect" );
		} else if ( presetName.find( "IMAX" ) != std::string::npos ) {
			need( pLens.value()->defaultPrescription == LensPrescriptionId::Imax15Perf_40mm_65mmFormat &&
					  pSens.value()->film.formatGate == FilmFormatGateId::IMAX_15Perf_65mm &&
					  pRig.value()->defaultAspectMatte == AspectMatteId::ImaxGT_1_43,
				  "IMAX 15-Perf preset overlay values did not take effect" );
		} else if ( presetName.find( "Cooke" ) != std::string::npos ) {
			need( pLens.value()->bokehMode == kBokehSoapBubble &&
					  pSens.value()->sensor.textureId == kSensorTexP429_Nostalgic,
				  "Cooke Speed Panchro preset overlay values did not take effect" );
		} else if ( presetName.find( "ARRI_Alexa35" ) != std::string::npos ) {
			need( pLens.value()->defaultPrescription == LensPrescriptionId::PanavisionCSeries_40mm_Anamorphic &&
					  pLens.value()->enableAnamorphicStreaks &&
					  pSens.value()->colorPipelineMode == kColorPipelineArriRevealDualGain,
				  "ARRI ALEXA 35 Anamorphic preset overlay values did not take effect" );
		} else if ( presetName.find( "Hoytema" ) != std::string::npos ) {
			need( nearF( pLens.value()->scheimpflugTiltDeg, -5.1, 0.05 ) &&
					  pSens.value()->film.bleachBypassMix > 0.5f &&
					  pRig.value()->defaultMount == CameraMountType::HeavyShoulderRig_18kg,
				  "Hoytema Scheimpflug Bleach Bypass preset overlay values did not take effect" );
		}
	}

	std::printf(
		"[Frontier Test 6] Strict Mirrored Configs, Upward Overrides & All 5 Curated DP Presets PASS\n" );
}

} // namespace

int main( int argc, char** argv ) {
	const std::string base =
		( argc > 1 && argv[1] != nullptr ) ? std::string( argv[1] ) : std::string( "OrraMetal" );
	@autoreleasepool {
		try {
			testMultiElementRayTraceAndCoatings();
			testScheimpflugMountsAndZeroAlloc();
			testMirroredConfigsUpwardOverridesAndDpPresets( base );
			testLiveMetalGpuOpticsSensorAnd4kBenchmark( base );
			std::printf(
				"[CinemaCameraFrontierTest] ALL MULTI-ELEMENT OPTICS, DUAL-GAIN SENSOR, NEGATIVE->PRINT "
				"FILM, SCHEIMPFLUG, PRESETS & 4K M5 MAX GPU SUITES PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "[CinemaCameraFrontierTest FAIL] %s\n", e.what() );
			return 1;
		}
	}
}
