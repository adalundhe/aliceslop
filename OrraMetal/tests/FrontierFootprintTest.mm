#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp"
#include "Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace engine::camera::cinema_frontier;
constexpr int side = 128, cells = side / 4;
constexpr float low = .25f, high = 8.f, farCm = 1800.f;
struct Pixel {
	_Float16 r, g, b, a;
};
static_assert( sizeof( Pixel ) == 8 );

void need( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
void need( bool ok, const std::string& reason ) {
	need( ok, reason.c_str() );
}

id<MTLLibrary> shaders( id<MTLDevice> device ) {
	NSMutableString* code = [NSMutableString string];
	for ( NSString* file in @[ @"MultiElementLensOptics.h", @"CinemaSensorAndPrint.h",
							   @"MultiElementLensOptics.metal", @"CinemaSensorAndPrint.metal" ] ) {
		auto path = [@"OrraMetal/Engine/Camera/CinemaFrontier/" stringByAppendingString:file];
		NSError* error = nil;
		auto text = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:&error];
		need( text != nil, std::string( "Missing Frontier source " ) + path.UTF8String );
		[code appendString:[text stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""]];
		[code appendString:@"\n"];
	}
	auto options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	options.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* error = nil;
	auto lib = [device newLibraryWithSource:code options:options error:&error];
	need( lib != nil && error == nil, error ? error.localizedDescription.UTF8String : "No Frontier library" );
	return lib;
}

struct Range {
	double lo = 1e20, hi = -1e20;
	void include( double value ) {
		need( std::isfinite( value ), "Non-finite Frontier response" );
		lo = std::min( lo, value );
		hi = std::max( hi, value );
	}
	double spread() const { return hi - lo; }
};

// Use the mounted programs, including the full objective and linear sensor.
// Accumulate every submission, including the untracked heap readbacks.
struct Cost {
	unsigned submitted = 0;
	double totalMs = 0.;
	void finish( id<MTLCommandBuffer> cmd ) {
		need( cmd != nil, "Missing Frontier command buffer" );
		[cmd commit];
		[cmd waitUntilCompleted];
		totalMs += ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.;
		++submitted;
		need( cmd.status == MTLCommandBufferStatusCompleted, "Frontier submission failed" );
	}
};

struct Fixture {
	engine::streaming::ResidentPrograms& programs;
	Cost& cost;
	const int width, height, qw, qh, stride;
	id<MTLCommandQueue> queue;
	id<MTLTexture> hdr, out, quarter, reverseZ;
	id<MTLBuffer> readback;
	MultiElementLensPipeline lens;
	CinemaSensorAndPrintPipeline sensor;
	MultiElementLensGpuPacket optical{};
	CinemaSensorAndPrintGpuPacket print{};
	const LensPrescription glass = LensPrescriptionLibrary::cookeSpeedPanchro_50mm_T2();
	const OpticalTransferFit4D fit = fitOpticalTransfer4D( glass, 10u );
	std::vector<Pixel> image, packed;

	Fixture( engine::streaming::ResidentPrograms& resident, Cost& timer, int w = side, int h = side )
		: programs( resident ), cost( timer ), width( w ), height( h ),
		  qw( ( w + 3 ) / 4 ), qh( ( h + 3 ) / 4 ), stride( ( qw + 31 ) / 32 * 32 ),
		  image( w * h ), packed( qw * qh ) {
		auto gpu = programs.device();
		queue = [gpu newCommandQueue];
		need( queue != nil, "Missing Metal command queue" );
		std::string reason;
		need( lens.initialize( programs, width, height, 32, &reason ), reason );
		need( sensor.initialize( programs, width, height, &reason ), reason );

		DualGainSensorState detector{};
		detector.enableShotReadNoise = detector.enablePrnu = detector.enableSensorTexture = false;
		detector.enableDualGain = false;
		PhotochemicalFilmState film{};
		film.enableHalation = film.enableSilverGrain = false;
		print = buildCinemaSensorAndPrintGpuPacket( kColorPipelineLinearBypass, detector, {}, film,
												  width, height, {} );
		auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																	 width:width height:height mipmapped:NO];
		desc.storageMode = MTLStorageModeShared;
		desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		hdr = [gpu newTextureWithDescriptor:desc];
		out = [gpu newTextureWithDescriptor:desc];
		desc.pixelFormat = MTLPixelFormatR32Float;
		desc.usage = MTLTextureUsageShaderRead;
		reverseZ = [gpu newTextureWithDescriptor:desc];
		quarter = lens.quarterColorTexture();
		readback = [gpu newBufferWithLength:stride * qh * sizeof( Pixel ) options:MTLResourceStorageModeShared];
		need( hdr && out && reverseZ && readback && quarter.width == NSUInteger( qw ) && quarter.height == NSUInteger( qh ) &&
				  quarter.pixelFormat == MTLPixelFormatRGBA16Float, "Missing packed CoC or signal textures" );
	}

	void setFocus( float focusCm, float unitCm = 1.f, bool tilted = false ) {
		MultiElementLensSceneContext view{};
		view.focusDistanceM = focusCm * .01f;
		view.apertureFStop = 2.f;
		view.signedDepthUnitCm = unitCm;
		view.nearPlaneCm = 8.f;
		view.farPlaneCm = 2048.f;
		view.scheimpflugTiltDeg = tilted ? 1.25f : 0.f;
		view.scheimpflugSwingDeg = tilted ? -.75f : 0.f;
		view.enableDofBokeh = true;
		view.enableLoCA = view.enableCatsEye = view.enablePairwiseGhosts = false;
		view.enableAnamorphicStreaks = view.enableVeilingGlare = false;
		view.enableDistortion4D = view.enableLateralCa = false;
		view.naturalVignetteStrength = 0.f;
		optical = buildMultiElementLensGpuPacket( glass, fit, 0u, width, height, view );
		const auto flags = optical.uniforms.activeFlags;
		need( bool( flags & kLensFlagSignedDepthAlpha ) == ( unitCm > 0.f ) &&
			  bool( flags & kLensFlagScheimpflugTilt ) == tilted, "Wrong depth or tilt program" );
		need( optical.needsBokehPass && !optical.needsGhostGlarePass && !print.uniforms.activeFlags,
			  "Expected isolated defocus with a linear sensor" );
		if ( !sensor.usesPreparedComposite( optical, print ) ) {
			std::string reason;
			need( sensor.prepareComposite( programs, cinemaProgram( optical, print ), false, &reason ), reason );
		}
		need( sensor.usesPreparedComposite( optical, print ), "Missing prepared combined lens program" );
	}

	template<class Sample>
	Pixel project( Sample sample, const std::vector<float>* z = nullptr ) {
		need( ( z == nullptr ) == bool( optical.uniforms.activeFlags & kLensFlagSignedDepthAlpha ),
			  "Depth resource and profile disagree" );
		for ( int y = 0; y < height; ++y )
			for ( int x = 0; x < width; ++x )
				image[x + y * width] = sample( x, y );
		const auto region = MTLRegionMake2D( 0, 0, width, height );
		[hdr replaceRegion:region mipmapLevel:0 withBytes:image.data() bytesPerRow:width * sizeof( Pixel )];
		if ( z ) {
			need( z->size() == image.size(), "Wrong reverse-Z dimensions" );
			[reverseZ replaceRegion:region mipmapLevel:0 withBytes:z->data() bytesPerRow:width * sizeof( float )];
		}
		auto cmd = [queue commandBuffer];
		sensor.encodeCombinedWithLens( cmd, lens, optical, print, hdr, z ? reverseZ : hdr, out );
		// The objective owns an untracked placement heap. Complete its
		// compute pass before a separate readback can observe this cell.
		cost.finish( cmd );
		cmd = [queue commandBuffer];
		auto blit = [cmd blitCommandEncoder];
		[blit copyFromTexture:quarter sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake( 0, 0, 0 )
				  sourceSize:MTLSizeMake( qw, qh, 1 ) toBuffer:readback destinationOffset:0
		   destinationBytesPerRow:stride * sizeof( Pixel ) destinationBytesPerImage:stride * qh * sizeof( Pixel )];
		[blit endEncoding];
		cost.finish( cmd );
		[out getBytes:image.data() bytesPerRow:width * sizeof( Pixel ) fromRegion:region mipmapLevel:0];
		for ( int y = 0; y < qh; ++y )
			std::copy_n( static_cast<const Pixel*>( readback.contents ) + y * stride, qw, packed.data() + y * qw );
		return packed[qw / 2 + ( qh / 2 ) * qw];
	}
};

Pixel signalAt( float radiance, float depthCm ) {
	const auto c = _Float16( radiance );
	return { c, c, c, _Float16( depthCm ) };
}

// Every phase keeps eight samples of each depth and identical radiance in
// each 4x4 footprint. Only compare output sites that retained their depth.
bool distant( int x, int y, int phase ) {
	if ( phase < 0 )
		return phase == -1;
	return ( ( ( x + phase % 4 ) / 2 ) ^ ( ( y + phase / 4 ) / 2 ) ) & 1;
}
float cellSource( int x, int y ) {
	return x / 4 == cells / 2 && y / 4 == cells / 2 ? high : low;
}

// An adjacent, entirely focused strip forces the same mixed cells to
// exercise the depth-edge branch. It has constant colour and depth over
// time. Each mixed cell still has exactly eight samples of each plane.
void checkDepthPhase( Fixture& fixture, bool besideEdge ) {
	constexpr float focusCm = 75.f;
	fixture.setFocus( focusCm );
	const auto& image = fixture.image;
	std::vector<Range> held( 2 * side * side );
	Range coc, fill;
	double focusError = 0., farCenter = 0., farHalo = 0., flatError = 0.;
	constexpr int mid = side / 2;
	for ( int phase = -2; phase <= 16; ++phase ) {
		const bool flat = phase == 16;
		const auto far = [=]( int x, int y ) {
			return ( !besideEdge || phase < 0 || x >= mid ) && distant( x, y, phase );
		};
		const Pixel center = fixture.project( [=]( int x, int y ) {
			return signalAt( flat ? high : cellSource( x, y ), far( x, y ) ? farCm : focusCm );
		} );
		const double peak = image[( mid + 1 ) * ( side + 1 )].g;
		if ( phase == -1 ) {
			farCenter = peak;
			farHalo = image[mid - 1 + mid * side].g;
		}
		for ( int y = 0; y < side; ++y )
			for ( int x = 0; x < side; ++x ) {
				const int i = x + y * side;
				const double g = image[i].g;
				need( std::isfinite( g ), "Non-finite projected pixel" );
				if ( flat )
					flatError = std::max( flatError, std::abs( g - high ) );
				else if ( phase == -2 )
					focusError = std::max( focusError, std::abs( g - cellSource( x, y ) ) );
				else if ( phase >= 0 )
					held[2 * i + int( far( x, y ) )].include( g );
			}
		if ( phase >= 0 && !flat ) {
			coc.include( center.a );
			fill.include( center.g );
		}
	}
	double nearSwing = 0., farSwing = 0., energy = 0.;
	for ( int i = 0; i < side * side; ++i ) {
		if ( besideEdge && i % side < mid ) continue;
		nearSwing = std::max( nearSwing, held[2 * i].spread() );
		farSwing = std::max( farSwing, held[2 * i + 1].spread() );
		energy += std::pow( held[2 * i + 1].spread(), 2 );
	}
	std::printf( "Depth 16 phases. Sharp/flat error %.8g/%.8g far center/halo %.8g/%.8g "
				 "color/CoC swing %.8g/%.8g px held sharp/far peak %.8g/%.8g far RMS %.8g\n",
				 focusError, flatError, farCenter, farHalo, fill.spread(), coc.spread(), nearSwing, farSwing,
				 std::sqrt( energy / ( side * ( besideEdge ? mid : side ) ) ) );
	need( focusError <= .001 && flatError <= .001 && farCenter < high && farHalo > low,
		  "Sharp, far or flat control failed" );
	need( fill.spread() <= .001 && coc.spread() <= .001, "Matched cell changed in the prefilter" );
	// Permit one packed green significand step at the full source level.
	need( std::max( nearSwing, farSwing ) <= high / 64., "Depth phase moves light on unchanged surfaces" );
}

// One frontoparallel window. The two-pixel opaque bars cross every eight
// samples. Every measured interior contains 12 complete periods per axis.
constexpr int margin = 16, span = side - 2 * margin;
static_assert( span % 8 == 0 );
float windowSource( int x, int y ) {
	return ( x + 8 ) % 8 < 2 || ( y + 8 ) % 8 < 2 ? low : high;
}

void checkWindow( Fixture& fixture ) {
	constexpr float focusCm = 350.f;
	need( fixture.width >= margin + span + 3 && fixture.height >= margin + span + 3,
		  "Aligned window does not fit the sensor" );
	fixture.setFocus( focusCm );
	const auto& image = fixture.image;
	constexpr int pixels = span * span;
	struct Report {
		Range mean, rmsContrast, michelson, coc;
		double peakSwing = 0., rmsSwing = 0., errorFromInput = 0.;
	} results[2];
	for ( int layer = 0; layer < 2; ++layer ) {
		auto& summary = results[layer];
		const float depth = layer ? farCm : focusCm;
		const char* label = layer ? "far" : "focused";
		std::vector<Range> tracked( pixels );
		for ( int phase = 0; phase < 16; ++phase ) {
			const int dx = phase % 4, dy = phase / 4;
			const Pixel center = fixture.project( [=]( int x, int y ) {
				return signalAt( windowSource( x - dx, y - dy ), depth );
			} );
			summary.coc.include( center.a );
			Range intensities;
			double sum = 0., squares = 0.;
			// Inverse-map the motion by integer address, without interpolation.
			for ( int y = 0; y < span; ++y )
				for ( int x = 0; x < span; ++x ) {
					const int u = x + margin, v = y + margin;
					const auto p = image[( u + dx ) + ( v + dy ) * fixture.width];
					need( std::isfinite( float( p.r ) ) && std::isfinite( float( p.b ) ),
						  "Non-finite window color" );
					const double g = p.g;
					intensities.include( g );
					tracked[x + y * span].include( g );
					sum += g;
					squares += g * g;
					summary.errorFromInput = std::max( summary.errorFromInput, std::abs( g - windowSource( u, v ) ) );
				}
			const double mean = sum / pixels;
			need( mean > 0 && intensities.lo >= 0, "Window lost positive radiance" );
			const double rms = std::sqrt( std::max( 0., squares / pixels - mean * mean ) ) / mean;
			const double modulation = intensities.spread() / ( intensities.hi + intensities.lo );
			summary.mean.include( mean );
			summary.rmsContrast.include( rms );
			summary.michelson.include( modulation );
		}
		double energy = 0.;
		for ( const auto& point : tracked ) {
			summary.peakSwing = std::max( summary.peakSwing, point.spread() );
			energy += point.spread() * point.spread();
		}
		summary.rmsSwing = std::sqrt( energy / pixels );
		std::printf( "Window %s 16 phases. CoC %.8g..%.8g px mean %.8g..%.8g RMS contrast %.8g..%.8g "
					 "Michelson %.8g..%.8g swing peak/RMS %.8g/%.8g input error %.8g\n",
					 label, summary.coc.lo, summary.coc.hi, summary.mean.lo, summary.mean.hi,
					 summary.rmsContrast.lo, summary.rmsContrast.hi, summary.michelson.lo,
					 summary.michelson.hi, summary.peakSwing, summary.rmsSwing, summary.errorFromInput );
	}
	const auto& sharp = results[0];
	const auto& far = results[1];
	need( sharp.errorFromInput < .001 && sharp.peakSwing < .001 && sharp.coc.spread() < .001 &&
			  std::abs( sharp.coc.lo ) < .001, "Focused window changed" );
	need( far.coc.lo >= 1. && far.coc.hi <= 2. && far.coc.spread() < .001,
		  "Expected a stationary one-to-two pixel circle of confusion" );
	need( far.rmsContrast.lo > 0 && far.rmsContrast.hi < sharp.rmsContrast.lo && far.errorFromInput > .001,
		  "Defocused window must soften and retain the bars" );
	// One green quantization step of the packed bokeh target at source peak.
	need( far.peakSwing <= high / 64., "A translated fixed-depth window shimmers after alignment" );
}

// A change of depth representation cannot change the optical image. Render
// the identical scene three ways, preserving physical distances and varying
// only the storage format. No reference to a particular bokeh kernel or
// foreground selection rule is needed.
struct Exposure {
	std::vector<Pixel> rgb, cells;
};

struct Error {
	double rgb = 0., edge = 0., cell = 0., coc = 0., worst = 0.;
	unsigned failed = 0;
	void observe( double a, double b, double& peak, bool exact ) {
		need( std::isfinite( a ) && std::isfinite( b ), "Non-finite Frontier sample" );
		const double diff = std::abs( a - b );
		peak = std::max( peak, diff );
		// One binary16 relative precision interval with a floor near black.
		// Changing only the sign of a nonzero travel must be exact.
		const double scaled = diff / std::max( { 1., std::abs( a ), std::abs( b ) } );
		worst = std::max( worst, scaled );
		failed += exact ? diff != 0. : scaled > 1. / 1024.;
	}
	void compare( const Fixture& f, const Exposure& expected, bool exact ) {
		for ( int y = 0; y < f.height; ++y ) {
			for ( int x = 0; x < f.width; ++x ) {
				const int i = y * f.width + x;
				const Pixel a = expected.rgb[i], b = f.image[i];
				double& peak = x == 0 || y == 0 || x == f.width - 1 || y == f.height - 1 ? edge : rgb;
				observe( a.r, b.r, peak, exact );
				observe( a.g, b.g, peak, exact );
				observe( a.b, b.b, peak, exact );
			}
		}
		for ( size_t i = 0; i < expected.cells.size(); ++i ) {
			const Pixel a = expected.cells[i], b = f.packed[i];
			observe( a.r, b.r, cell, exact );
			observe( a.g, b.g, cell, exact );
			observe( a.b, b.b, cell, exact );
			observe( a.a, b.a, coc, exact );
		}
	}
	void print( const char* label ) const {
		std::printf( "  %s peak interior %.8g edge %.8g quarter RGB %.8g CoC %.8g px normalized %.8g "
					 "failed samples %u\n", label, rgb, edge, cell, coc, worst, failed );
	}
};

void checkOddDepth( Fixture& f ) {
	need( f.width % 2 && f.height % 2, "Expected two partial sensor dimensions" );
	constexpr float focus = 128.f, unit = 2.f, nearCm = 8.f, skyCm = 2048.f;
	constexpr int phases = 16;
	const auto extent = f.image.size();
	std::vector<float> z( extent );
	std::vector<Exposure> baseline( phases );
	std::vector<Pixel> level;
	Error sign, reverse;
	double tiltChange = 0., motionChange = 0., rampError = 0.;
	int mixed = 0;
	// The left band is a near object, the right edge is sky (zero travel).
	// In between, translate a two-plane silhouette across all sixteen
	// whole-pixel phases of the quarter grid. Keep the source RGB fixed.
	const auto distance = [&]( int x, int y, int phase ) {
		if ( x < 12 ) return 32.f;
		if ( x >= f.width - 12 ) return skyCm;
		return distant( x, y, phase ) ? 1024.f : 32.f;
	};
	enum Encoding { Negative, Positive, Reverse };
	for ( const bool tilted : { false, true } ) {
		for ( const auto encoding : { Negative, Positive, Reverse } ) {
			f.setFocus( focus, encoding == Reverse ? 0.f : unit, tilted );
			for ( int phase = 0; phase < phases; ++phase ) {
				const auto sample = [&]( int x, int y ) {
					const float depth = distance( x, y, phase );
					const float travel = depth == skyCm ? 0.f : depth / unit;
					if ( encoding == Reverse ) {
						// Independent projection from the physical planes. In
						// particular, do not derive Z from the uploaded alpha.
						z[x + y * f.width] = ( 1.f / depth - 1.f / skyCm ) /
											 ( 1.f / nearCm - 1.f / skyCm );
					}
					const float a = encoding == Reverse ? 7.f : ( encoding == Negative ? -travel : travel );
					return Pixel{ _Float16( ( x + 1 ) / 256.f ), _Float16( windowSource( x, y ) ),
								  _Float16( ( y + 1 ) / 256.f ), _Float16( a ) };
				};
				f.project( sample, encoding == Reverse ? &z : nullptr );
				if ( encoding != Negative ) {
					( encoding == Reverse ? reverse : sign ).compare( f, baseline[phase], encoding == Positive );
					continue;
				}
				baseline[phase] = { f.image, f.packed };
				if ( !phase && !tilted ) level = f.image;
				for ( size_t i = 0; i < extent; ++i ) {
					const double g = f.image[i].g;
					need( std::isfinite( g ), "Non-finite signed-depth image" );
					if ( !phase && tilted )
						tiltChange = std::max( tiltChange, std::abs( g - level[i].g ) );
					if ( phase )
						motionChange = std::max( motionChange, std::abs( g - baseline[0].rgb[i].g ) );
				}
				// A linear ramp survives a centered symmetric footprint. Its
				// two coordinates expose offsets at partial last rows/columns.
				for ( int y = 0; y < f.qh; ++y ) {
					for ( int x = 0; x < f.qw; ++x ) {
						const Pixel p = f.packed[x + y * f.qw];
						const double r = ( ( x + .5 ) * f.width / f.qw + .5 ) / 256.;
						const double b = ( ( y + .5 ) * f.height / f.qh + .5 ) / 256.;
						rampError = std::max( { rampError, std::abs( r - p.r ), std::abs( b - p.b ) } );
						if ( !x ) need( p.a < -.5f, "Nearest foreground edge lost defocus" );
						if ( x == f.qw - 1 ) need( p.a > .5f, "Zero travel failed to map to the far plane" );
						if ( x >= 4 && x < f.qw - 4 ) ++mixed;
					}
				}
			}
		}
	}
	std::printf( "Depth parity %dx%d, %dx%d cells, %d interior mixed cells over 16 phases, "
				 "tilt effect %.8g silhouette effect %.8g ramp error %.8g\n",
				 f.width, f.height, f.qw, f.qh, mixed, tiltChange, motionChange, rampError );
	sign.print( "Negative vs positive travel" );
	reverse.print( "Negative travel vs reverse Z" );
	need( mixed > 0 && rampError <= 1. / 1024., "Partial sensor footprint moved the RGB centroid" );
	need( tiltChange > .01 && motionChange > .01, "Tilt or scene depth failed to reach the projected image" );
	need( !sign.failed && !reverse.failed, "Physical depth encoding changed the projected image or prefilter" );
}

int run( const char* installed ) {
	auto gpu = MTLCreateSystemDefaultDevice();
	need( gpu != nil, "Missing Metal device" );
	engine::core::ConfigRegistry registry( "OrraMetal" );
	const auto cache = engine::streaming::ShaderStreamerConfig::loadDefaultConfig( registry );
	need( bool( cache ), "Missing shader streamer profile" );
	id<MTLLibrary> library = nil;
	if ( installed ) {
		NSError* error = nil;
		auto url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:installed]];
		library = [gpu newLibraryWithURL:url error:&error];
		need( library != nil, error ? error.localizedDescription.UTF8String : "Missing installed lens shader" );
	} else {
		library = shaders( gpu );
	}
	engine::streaming::ResidentPrograms programs( gpu, library, *cache.value(), "footprint" );
	Cost cost;
	Fixture fixture( programs, cost );
	// Keep collecting independent failure signals on each engine revision.
	int failed = 0;
	const auto exercise = [&]( const char* name, Fixture& target, void ( *operation )( Fixture& ) ) {
		const auto before = cost.submitted;
		const auto start = cost.totalMs;
		try {
			operation( target );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "FrontierFootprintTest %s %dx%d failed. %s\n",
						  name, target.width, target.height, e.what() );
			++failed;
		}
		std::printf( "%s %dx%d %u submissions %.6f ms GPU\n", name, target.width, target.height,
					 cost.submitted - before, cost.totalMs - start );
	};
	exercise( "Depth", fixture, []( Fixture& f ) { checkDepthPhase( f, false ); } );
	exercise( "Depth edge", fixture, []( Fixture& f ) { checkDepthPhase( f, true ); } );
	exercise( "Window", fixture, checkWindow );
	for ( const auto& [w, h] : { std::pair{ 131, 127 }, std::pair{ 125, 129 } } ) {
		Fixture odd( programs, cost, w, h );
		exercise( "Window", odd, checkWindow );
		exercise( "Parity", odd, checkOddDepth );
	}
	std::printf( "%u GPU submissions including readbacks %.6f ms\n", cost.submitted, cost.totalMs );
	return failed ? 1 : 0;
}
} // namespace

int main( int argc, char** argv ) {
	@autoreleasepool {
		try {
			need( argc == 1 || argc == 2, "Expected optional path to the installed Metal library" );
			return run( argc == 2 ? argv[1] : nullptr );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "FrontierFootprintTest failed. %s\n", e.what() );
			return 1;
		}
	}
}
