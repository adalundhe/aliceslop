#pragma once
#include "Game/Characters/Garments/ThreadBinding.hpp"
#include <cstdio>

namespace orra::threadChecks {
inline void demand( bool ok, const char* what ) {
	if ( !ok )
		throw std::invalid_argument( what );
}
inline void validate( const Mesh& mesh, const Vertex* uploaded ) {
	for ( float base : { .125f, .31f, .54f, .999998f } ) {
		demand( !threadSurface::read( base ).rail, "Unstitched material tagged" );
		for ( unsigned j = 1; j <= 8; ++j )
			for ( unsigned k = 0; k <= 2; ++k ) {
				auto coded = threadSurface::pack( base, j, k );
				auto v = threadSurface::read( coded );
				demand( std::isnormal( coded ) && v.roughness == base && v.rail == j && v.band == k,
						"Thread packing collision" );
			}
	}
	unsigned selected = 0;
	for ( size_t i = 0; i < mesh.vertices.size(); ++i ) {
		const Vertex& v = mesh.vertices[i];
		demand( v.n.w == uploaded[i].n.w, "Thread word changed on upload" );
		if ( v.n.w >= 0.f )
			continue;
		const auto word = threadSurface::read( v.n.w );
		bool upper = v.uv.w >= 1.f && v.uv.w <= 3.f && ( v.p.w == 2.f || v.p.w == 3.f );
		bool ankle = v.uv.w == 7.f && ( v.p.w == 3.f || v.p.w == 4.f );
		demand( ( upper || ankle ) && word.rail &&
					word.roughness == ( v.p.w == 2.f   ? .54f
										: v.p.w == 3.f ? .31f
													   : .66f ),
				"Thread payload aliases other art" );
		++selected;
	}
	demand( selected > 0, "Empty thread direction field" );
	std::printf( "Cord directions %u sites, all roughness words recovered exactly\n", selected );
}
inline void checkSide( const threadSurface::Sample ( &c )[3], unsigned sides, bool cap ) {
	for ( const auto& a : c )
		demand( a.rail && a.rail <= sides, "Lost raised yarn coordinate" );
	const bool flat = c[0].band == c[1].band && c[0].band == c[2].band;
	demand( flat == cap, "Misclassified cap or thread side" );
	if ( !cap )
		demand( c[0].rail != c[1].rail || c[0].rail != c[2].rail, "Collapsed thread rail" );
}
inline void negative() {
	using namespace threadSurface;
	Sample original = read( pack( .31f, 1, 0 ) ), across = read( pack( .31f, 2, 0 ) ),
		   along = read( pack( .31f, 1, 1 ) );
	Sample tri[3] = { original, across, along };
	checkSide( tri, 3, false );
	for ( auto cut : { read( .31f ), across } ) {
		tri[2] = cut;
		bool stopped = false;
		try {
			checkSide( tri, 3, false );
		} catch ( const std::invalid_argument& ) {
			stopped = true;
		}
		demand( stopped, "Unbound or frozen rail survived" );
	}
}
struct Report {
	unsigned sides = 0, caps = 0;
	double area = 0, prior = 0, aligned = 0;
	// Compare the broad lobe direction to the perpendicular of the
	// displaced centreline. The shader uses the side rails, not centres.
	void row( const Mesh& mesh, const auto& position, const auto& normal, auto span, unsigned n ) {
		const auto rings = tailoring::couching::rings( span, n, position );
		for ( unsigned i = 0; i < span.size(); i += 3 ) {
			threadSurface::Sample c[3];
			V3 p[3], mean{};
			V2 uv[3];
			for ( unsigned j = 0; j < 3; ++j ) {
				auto id = span[i + j];
				const auto& v = mesh.vertices.at( id );
				c[j] = threadSurface::read( v.n.w );
				p[j] = position( id );
				mean += normal( id );
				uv[j] = v.uv.xy;
			}
			const unsigned interval = i / ( 6 * n );
			const bool cap = interval >= rings.size() - 1;
			checkSide( c, n, cap );
			if ( cap ) {
				++caps;
				continue;
			}
			const V3 a = p[1] - p[0], b = p[2] - p[0];
			const V3 face = simd_cross( a, b );
			const V3 up = simd_normalize( simd_length_squared( mean ) > 1.e-8f ? mean : face );
			const V3 centre = rings[interval + 1].center - rings[interval].center;
			const V3 target = simd_normalize( simd_cross( up, centre ) );
			auto degrees = [&]( V3 x ) {
				V3 axis = simd_normalize( simd_cross( up, x ) );
				return 57.2957795 * std::acos( std::min( std::abs( double( simd_dot( axis, target ) ) ), 1. ) );
			};
			auto tangent = [&]( float x, float y, float z ) { return ( z - x ) * a - ( y - x ) * b; };
			const V3 rail = tangent( c[0].rail, c[1].rail, c[2].rail );
			const V3 weave = tangent( uv[0].y, uv[1].y, uv[2].y );
			const double w = simd_length( face );
			const auto actual = degrees( rail ), old = degrees( weave );
			demand( std::isfinite( actual + old + w ) && w > 0, "Vanished posed thread tangent" );
			++sides;
			area += w;
			prior += w * old;
			aligned += w * actual;
		}
	}
	void inspect( const Mesh& mesh, const auto& position, const auto& normal ) {
		auto strip = [&]( auto span, unsigned n ) { row( mesh, position, normal, span, n ); };
		nellCouching::panels( mesh, [&]( auto panel ) {
			nellCouching::cords( panel, [&]( auto, auto span, unsigned n, unsigned ) { strip( span, n ); } );
		} );
		auto before = *this;
		nellBraid::visit( mesh, strip );
		demand( sides - before.sides == 26972 && caps - before.caps == 678 && area > before.area &&
					aligned - before.aligned < 3. * ( area - before.area ) &&
					aligned - before.aligned < .15 * ( prior - before.prior ),
				"Immobile overskirt yarn" );
	}
	void finish( const char* name, unsigned samples ) const {
		demand( sides == 81496 * samples && caps == 3158 * samples && area > 0, "Incomplete cord surface" );
		std::printf( "Thread %s %u sides %u caps. Area-weighted broad-axis error %.4f to %.4f degrees\n", name,
					 sides, caps, prior / area, aligned / area );
		demand( aligned / area < 3 && aligned < .15 * prior, "Dressed thread follows the backing chart" );
	}
};
} // namespace orra::threadChecks

#ifdef __OBJC__
#include <fstream>
namespace orra::threadChecks {
// Run the actual shared unpacker on the exact vertex buffer uploaded by
// the renderer. Keep the readback entry point outside the production library.
inline void probe( const SurfaceProbe& scene ) {
	std::ifstream file( "OrraMetal/Game/Characters/Garments/ThreadSurface.h" );
	demand( file.good(), "Missing common thread surface header" );
	std::string line, source = "#include <metal_stdlib>\nusing namespace metal;\n";
	while ( std::getline( file, line ) )
		if ( line != "#pragma once" )
			source += line + "\n";
	source += R"msl(
struct Vertex {float4 p,n,c,uv;};
kernel void readThreads(const device Vertex* input [[buffer(0)]],device uint2* result [[buffer(1)]],
                        uint i [[thread_position_in_grid]]){
    const auto site=threadSurface::read(input[i].n.w);
    half2 interpolants=half2(half(site.rail),half(site.band));
    result[i]=uint2(as_type<uint>(site.roughness),uint(interpolants.x)*4u+uint(interpolants.y));
}
)msl";
	auto* options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	NSError* error = nil;
	auto library = [scene.gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
										   options:options
											 error:&error];
	if ( !library )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	auto kernel = [library newFunctionWithName:@"readThreads"];
	auto pipe = [scene.gpu newComputePipelineStateWithFunction:kernel error:&error];
	if ( !pipe )
		throw std::runtime_error( error.localizedDescription.UTF8String );
	const auto& sites = scene.hero.mesh.vertices;
	auto out = [scene.gpu newBufferWithLength:sites.size() * sizeof( simd_uint2 )
									  options:MTLResourceStorageModeShared];
	demand( out != nil, "Missing thread readback" );
	auto command = [scene.queue commandBuffer];
	auto encoder = [command computeCommandEncoder];
	[encoder setComputePipelineState:pipe];
	[encoder setBuffer:scene.vertices offset:0 atIndex:0];
	[encoder setBuffer:out offset:0 atIndex:1];
	[encoder dispatchThreads:MTLSizeMake( sites.size(), 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[encoder endEncoding];
	[command commit];
	[command waitUntilCompleted];
	demand( command.status == MTLCommandBufferStatusCompleted, "Thread probe failed" );
	auto readback = static_cast<const simd_uint2*>( out.contents );
	for ( size_t i = 0; i < sites.size(); ++i ) {
		auto expected = threadSurface::read( sites[i].n.w );
		demand( readback[i].x == std::bit_cast<unsigned>( expected.roughness ) &&
					readback[i].y == 4 * expected.rail + expected.band,
				"Metal changed roughness or thread coordinates" );
	}
	std::printf( "Metal thread values and roughness exact at %zu uploaded sites\n", sites.size() );
}
} // namespace orra::threadChecks
#endif
