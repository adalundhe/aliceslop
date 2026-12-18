#pragma once

// A GPU for a binding whose subsystem only runs on one. The file is Objective-C++, so it ends in .mm, and a call
// asks for a Gpu by type like for anything else:
//
//   .make( []( Gpu& gpu, const SkyConfig& config ) { ... engine.initialize( gpu.device(), gpu.library( path ), config ) ... } )
//   .answer( []( Gpu& gpu, const Sky& sky, const SkyState& state ) {
//       gpu.run( [&]( id<MTLCommandBuffer> commands ) { sky.encodeUpdate( commands, state ); } );
//       return gpu.picture( sky.skyViewLut() );
//   } )
//
// It is the engine's own kernel that runs, made from the engine's own source the way the engine's tests make it,
// off the screen and at a small size. Where a header also has the same work in plain C++, bind that: it is what
// a person can sweep. A machine without a GPU, and a kernel that does not compile, say so and leave the other
// bindings standing.

#ifndef __OBJC__
#error "A binding that asks for a Gpu is Objective-C++: end the name of its file in .mm"
#endif

#include "Bind.hpp"

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <sys/stat.h>

#include <algorithm>
#include <array>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace orra::bench {

class Gpu {
public:
	// What the binding is said to need, on its card.
	static constexpr const char* needs = "gpu";

	[[nodiscard]] static Gpu& ready() {
		static Gpu one;
		return one;
	}
	Gpu( const Gpu& ) = delete;
	Gpu& operator=( const Gpu& ) = delete;

	[[nodiscard]] id<MTLDevice> device() const noexcept { return device_; }
	[[nodiscard]] id<MTLCommandQueue> queue() const noexcept { return queue_; }

	// The kernels of one of the engine's .metal files, by its path from the repository's root. The headers it
	// includes are put into it, as the engine's tests do, and it is compiled with the options of the engine's
	// own build. It is kept until a file it was made from changes.
	[[nodiscard]] id<MTLLibrary> library( const std::string& path ) {
		Source source = flattened( path );
		const auto known = libraries_.find( path );
		if ( known != libraries_.end() && known->second.first == source.newest )
			return known->second.second;
		busy( "compiling " + path );
		@autoreleasepool {
			MTLCompileOptions* options = [MTLCompileOptions new];
			options.mathMode = MTLMathModeSafe;
			options.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
			NSError* problem = nil;
			id<MTLLibrary> made = [device_ newLibraryWithSource:[NSString stringWithUTF8String:source.text.c_str()]
														options:options
														  error:&problem];
			if ( made == nil )
				throw std::runtime_error( path + " does not compile: " + firstError( problem ) );
			libraries_[path] = { source.newest, made };
			return made;
		}
	}

	// Runs what `encode` puts into a command buffer, and waits for it.
	template <class F> void run( F encode ) {
		@autoreleasepool {
			id<MTLCommandBuffer> commands = [queue_ commandBuffer];
			if ( commands == nil )
				throw std::runtime_error( "The GPU gave no command buffer" );
			encode( commands );
			[commands commit];
			[commands waitUntilCompleted];
			if ( commands.status != MTLCommandBufferStatusCompleted )
				throw std::runtime_error( "The GPU stopped: " + firstError( commands.error ) );
		}
	}

	// What a texture of any usual format holds, as a picture of at most 256 by 256. Every value is multiplied by
	// `exposure`. A larger texture is read at evenly spaced places.
	[[nodiscard]] Picture picture( id<MTLTexture> texture, float exposure = 1.f ) {
		if ( texture == nil )
			throw std::runtime_error( "There is no texture to show" );
		const uint32_t width = uint32_t( texture.width ), height = uint32_t( texture.height );
		Picture out;
		out.width = std::min( width, largestPicture );
		out.height = std::min( height, largestPicture );
		out.pixels.resize( size_t( out.width ) * out.height );
		@autoreleasepool {
			MTLTextureDescriptor* plain =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
																   width:out.width
																  height:out.height
															   mipmapped:NO];
			plain.usage = MTLTextureUsageShaderWrite | MTLTextureUsageShaderRead;
			plain.storageMode = MTLStorageModeShared;
			id<MTLTexture> copy = [device_ newTextureWithDescriptor:plain];
			if ( copy == nil )
				throw std::runtime_error( "There is no room on the GPU for the picture" );
			id<MTLComputePipelineState> reader = this->reader();
			run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				[encoder setComputePipelineState:reader];
				[encoder setTexture:texture atIndex:0];
				[encoder setTexture:copy atIndex:1];
				[encoder setBytes:&exposure length:sizeof( exposure ) atIndex:0];
				[encoder dispatchThreads:MTLSizeMake( out.width, out.height, 1 )
					threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
				[encoder endEncoding];
			} );
			[copy getBytes:out.pixels.data()
				bytesPerRow:out.width * sizeof( simd_float4 )
				 fromRegion:MTLRegionMake2D( 0, 0, out.width, out.height )
				mipmapLevel:0];
		}
		return out;
	}

private:
	struct Source {
		std::string text;
		std::filesystem::file_time_type newest{};
	};

	Gpu() {
		device_ = MTLCreateSystemDefaultDevice();
		queue_ = [device_ newCommandQueue];
		if ( device_ == nil || queue_ == nil )
			throw std::runtime_error( "This machine has no GPU that Metal can use" );
	}

	[[nodiscard]] static std::string firstError( NSError* problem ) {
		if ( problem == nil )
			return "no reason was given";
		std::istringstream lines( problem.localizedDescription.UTF8String );
		std::string line, first;
		while ( std::getline( lines, line ) ) {
			if ( first.empty() )
				first = line;
			if ( line.find( "error:" ) != std::string::npos )
				return line;
		}
		return first;
	}

	// When this file of bindings was compiled. A header that the kernels share with the engine's C++ and that has
	// changed since would lay its structs out another way on each side.
	[[nodiscard]] static std::time_t compiled() {
		static const std::time_t when = [] {
			std::tm at{};
			(void)::strptime( __DATE__ " " __TIME__, "%b %d %Y %H:%M:%S", &at );
			at.tm_isdst = -1;
			return std::mktime( &at );
		}();
		return when;
	}

	[[nodiscard]] static Source flattened( const std::string& path ) {
		Source out;
		std::set<std::filesystem::path> seen;
		take( path, out, seen );
		return out;
	}

	// One open conditional of a file: which side compiles the branch it is in now, +1 only Metal, -1 only C++ and 0
	// either, and whether its other branches are known to be the other side.
	struct Branch {
		int first = 0, now = 0;
		bool exact = false;
	};

	// The first branch of a conditional, from its directive with every space taken out.
	[[nodiscard]] static constexpr Branch opened( std::string_view directive ) noexcept {
		constexpr std::string_view metal = "__METAL_VERSION__", is = "defined(__METAL_VERSION__)",
								   isNot = "!defined(__METAL_VERSION__)", isAnd = "defined(__METAL_VERSION__)&&",
								   isNotAnd = "!defined(__METAL_VERSION__)&&";
		const auto make = []( int side, bool exact ) { return Branch{ side, side, exact }; };
		if ( directive.starts_with( "#ifdef" ) )
			return directive.substr( 6 ) == metal ? make( 1, true ) : Branch{};
		if ( directive.starts_with( "#ifndef" ) )
			return directive.substr( 7 ) == metal ? make( -1, true ) : Branch{};
		const std::string_view condition = directive.substr( 3 );
		if ( condition == isNot )
			return make( -1, true );
		if ( condition.starts_with( isNotAnd ) )
			return make( -1, false );
		if ( condition == is )
			return make( 1, true );
		if ( condition.starts_with( isAnd ) || condition.starts_with( metal ) )
			return make( 1, false );
		return {};
	}

	static void take( const std::filesystem::path& path, Source& out, std::set<std::filesystem::path>& seen ) {
		const std::filesystem::path plain = path.lexically_normal();
		if ( !seen.insert( plain ).second )
			return;
		std::ifstream file( plain );
		if ( !file )
			throw std::runtime_error( plain.string() + " is not there" );
		struct stat about {};
		if ( ::stat( plain.c_str(), &about ) == 0 && plain.extension() == ".h" && about.st_mtime > compiled() )
			throw std::runtime_error( plain.string() + " has changed since this was built. Run OrraMetal/Studio/build.sh." );
		std::error_code ignored;
		out.newest = std::max( out.newest, std::filesystem::last_write_time( plain, ignored ) );
		std::string line;
		// The conditionals open at this line. An include in a branch that only C++ compiles is the engine's C++, which
		// may lie outside the engine altogether: it stays a line for the Metal preprocessor to skip, and it is not
		// counted as seen, which would hide it from a later include that Metal does compile.
		// A fixed stack: the engine's headers nest a handful of conditionals, and one nested deeper is said, not grown.
		std::array<Branch, 32> open{};
		size_t depth = 0;
		// A directive with its spaces taken out, as far as matching it needs; nothing is allocated per line.
		std::array<char, 96> squeezed{};
		while ( std::getline( file, line ) ) {
			const size_t begins = line.find_first_not_of( " \t" );
			const std::string_view code = begins == std::string::npos ? std::string_view() : std::string_view( line ).substr( begins );
			if ( code.starts_with( "#pragma once" ) )
				continue;
			if ( code.starts_with( "#" ) ) {
				size_t length = 0;
				for ( const char c : code.substr( 0, code.find( "//" ) ) )
					if ( c != ' ' && c != '\t' && length < squeezed.size() )
						squeezed[length++] = c;
				const std::string_view directive( squeezed.data(), length );
				if ( directive.starts_with( "#if" ) ) {
					if ( depth == open.size() )
						throw std::runtime_error( plain.string() + " nests its conditionals deeper than the bench reads" );
					open[depth++] = opened( directive );
				} else if ( directive.starts_with( "#elif" ) || directive.starts_with( "#else" ) ) {
					if ( depth )
						open[depth - 1].now = open[depth - 1].exact ? -open[depth - 1].first : 0;
				} else if ( directive.starts_with( "#endif" ) ) {
					if ( depth )
						--depth;
				}
			}
			const bool onlyCpp = std::any_of( open.begin(), open.begin() + depth, []( const Branch& branch ) { return branch.now < 0; } );
			if ( code.starts_with( "#include \"" ) && !onlyCpp ) {
				const size_t from = code.find( '"' ) + 1;
				const std::filesystem::path named( code.substr( from, code.find( '"', from ) - from ) );
				// Beside the file that includes it, or from the engine's root.
				const std::filesystem::path beside = plain.parent_path() / named;
				take( std::filesystem::exists( beside, ignored ) ? beside : std::filesystem::path( "OrraMetal" ) / named,
					  out, seen );
				continue;
			}
			out.text += line;
			out.text += '\n';
		}
	}

	// Reads any texture into plain numbers. It is the only kernel here that is not the engine's, and it copies.
	[[nodiscard]] id<MTLComputePipelineState> reader() {
		if ( reader_ != nil )
			return reader_;
		static const char* source = R"(
#include <metal_stdlib>
using namespace metal;
kernel void bindRead( texture2d<float, access::read> from [[texture( 0 )]],
					  texture2d<float, access::write> to [[texture( 1 )]], constant float& exposure [[buffer( 0 )]],
					  uint2 at [[thread_position_in_grid]] ) {
	const uint2 size( from.get_width(), from.get_height() ), small( to.get_width(), to.get_height() );
	const float4 value = from.read( min( ( at * size + size / 2 ) / small, size - 1 ) );
	to.write( float4( value.rgb * exposure, value.a ), at );
}
)";
		NSError* problem = nil;
		id<MTLLibrary> made = [device_ newLibraryWithSource:[NSString stringWithUTF8String:source] options:nil error:&problem];
		id<MTLFunction> function = [made newFunctionWithName:@"bindRead"];
		reader_ = function == nil ? nil : [device_ newComputePipelineStateWithFunction:function error:&problem];
		if ( reader_ == nil )
			throw std::runtime_error( "A texture cannot be read back here: " + firstError( problem ) );
		return reader_;
	}

	id<MTLDevice> device_ = nil;
	id<MTLCommandQueue> queue_ = nil;
	id<MTLComputePipelineState> reader_ = nil;
	std::map<std::string, std::pair<std::filesystem::file_time_type, id<MTLLibrary>>> libraries_;
};

} // namespace orra::bench
