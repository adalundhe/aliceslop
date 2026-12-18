// Headless. Compile the production traversal with two small consumers.
// No frame renderer, window, user state or gameplay timing is involved.
#import <Foundation/Foundation.h>
#include "Game/Runtime/MetalPipelines.hpp"
#include "Game/Runtime/ProjectConfig.hpp"
#include "Game/Lighting/Rays/StreetRays.hpp"
#include "Game/Environment/HungIron.hpp"
#include <cstdio>

namespace {
using namespace orra;
struct Batch {
	id<MTLBuffer> vertices = nil, indices = nil;
	uint32_t count = 0;
};
using Streets = std::array<Batch, City::capacity>;
struct Request {
	V4 origin, direction;
	V4 interfaceZ{ INFINITY, 0, 0, 0 };
};
struct Result {
	V4 position, normal, geometric, base, emission, uv;
	bool valid() const { return uv.z != 0; }
};
struct Probe {
	id<MTLComputePipelineState> compute = nil;
	id<MTLRenderPipelineState> render = nil;
	StreetRays rays;
};

void check( bool test, const char* label, NSError* error = nil ) {
	if ( !test )
		throw std::runtime_error( std::string( label ) +
								  ( error ? error.localizedDescription.UTF8String : "" ) );
}
template <class F> void reject( F test ) {
	try {
		test();
	} catch ( const std::exception& ) {
		return;
	}
	throw std::runtime_error( "Invalid ray setup accepted" );
}

constexpr auto consumers = R"METAL(
struct Request { float4 eye, direction, interfaceZ; };
struct Result { float4 position, normal, geometric, base, emission, uv; };
kernel void rayRead(ORRA_RAY_ARGUMENTS,constant Request* requests[[buffer(0)]],
                    device Result* output[[buffer(1)]],uint i[[thread_position_in_grid]]) {
    Request r=requests[i];
    if(r.interfaceZ.z>0.f){
        float2 leg=orra_ray::bedInterval(r.interfaceZ.y,-r.direction.z,r.direction.w);
        r.eye.w=leg.x;
        r.direction.w=leg.y;
    }
    OrraRayHit h=orraTrace(ORRA_RAY_SCENE,r.eye.xyz,r.direction.xyz,r.eye.w,r.direction.w,r.interfaceZ.x);
    // Exercise the same hardware blocker specialization as the directional light.
    // Only the unmodified static fixture is meaningful for this comparison.
    bool blocked = false;
    if(r.interfaceZ.w > 0.f && orraRaysEnabled){
        float3 d=normalize(r.direction.xyz);
        if(orraHardwareRays)blocked=engine::render::rays::occluded(orraStructures,r.eye.xyz,d,r.eye.w,r.direction.w);
        else blocked=engine::render::rays::closest(orraDistrict.parcels,orraDistrict.count,r.eye.xyz,d,r.eye.w,r.direction.w).hit;
    }
    output[i]={float4(h.position,h.distanceCm),float4(h.normal,h.front?1.f:0.f),
               float4(h.geometric,h.roughness),float4(h.base,float(h.material)),
               float4(h.emission,float(h.emitter)),float4(h.uv,h.valid?1.f:0.f,blocked?1.f:0.f)};
}
vertex float4 rayTriangle(uint id[[vertex_id]]) {
    return float4(id==1?3:-1,id==2?3:-1,0,1);
}
fragment float4 rayPixel(ORRA_RAY_ARGUMENTS,constant Request* requests[[buffer(0)]],float4 px[[position]]) {
    Request r=requests[uint(px.x)];
    if(r.interfaceZ.z>0.f){
        float2 leg=orra_ray::bedInterval(r.interfaceZ.y,-r.direction.z,r.direction.w);
        r.eye.w=leg.x;
        r.direction.w=leg.y;
    }
    OrraRayHit h=orraTrace(ORRA_RAY_SCENE,r.eye.xyz,r.direction.xyz,r.eye.w,r.direction.w,r.interfaceZ.x);
    return float4(h.normal,h.distanceCm);
}
)METAL";

id<MTLLibrary> programs( id<MTLDevice> gpu, NSString* path ) {
	NSError* error = nil;
	auto source = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:&error];
	check( source != nil, "Reading StreetRays.metal ", error );
	auto scene = [NSString stringWithContentsOfFile:@"OrraMetal/Engine/Render/Rays/SceneRay.metal"
										   encoding:NSUTF8StringEncoding
											  error:&error];
	check( scene != nil, "Reading SceneRay.metal ", error );
	source = [[scene stringByAppendingString:@"\n"] stringByAppendingString:source];
	auto options = [MTLCompileOptions new];
	options.mathMode = MTLMathModeSafe;
	options.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	auto all = [source stringByAppendingString:[NSString stringWithUTF8String:consumers]];
	auto library = [gpu newLibraryWithSource:all options:options error:&error];
	check( library != nil, "Ray shaders ", error );
	return library;
}

using Pipelines = ::game::orra::runtime::MetalPipelines;
Probe pipeline( id<MTLDevice> gpu, Pipelines& shaders, RayMode mode ) {
	Probe p;
	const bool fragment = mode != RayMode::Hardware || gpu.supportsRaytracingFromRender;
	p.rays.configure( gpu, mode, fragment );
	Pipelines::Constants values;
	p.rays.constants( values );
	p.compute = shaders.compute( @"rayRead", values );
	if ( fragment )
		p.render = shaders.render( @"rayTriangle", @"rayPixel", { MTLPixelFormatRGBA32Float }, false,
								   Pipelines::FibrePass::None, 1, {}, values );
	return p;
}

std::vector<Result> run( id<MTLCommandQueue> queue, const Probe& p, std::span<const Request> requests ) {
	auto gpu = queue.device;
	auto input = [gpu newBufferWithBytes:requests.data()
								  length:requests.size_bytes()
								 options:MTLResourceStorageModeShared];
	auto readback = [gpu newBufferWithLength:requests.size() * sizeof( Result )
									 options:MTLResourceStorageModeShared];
	auto cmd = [queue commandBuffer];
	auto compute = [cmd computeCommandEncoder];
	[compute setComputePipelineState:p.compute];
	[compute setBuffer:input offset:0 atIndex:0];
	[compute setBuffer:readback offset:0 atIndex:1];
	p.rays.bind( compute );
	[compute dispatchThreads:MTLSizeMake( requests.size(), 1, 1 )
		threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
	[compute endEncoding];
	id<MTLTexture> texture = nil;
	if ( p.render ) {
		auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
																	   width:requests.size()
																	  height:1
																   mipmapped:NO];
		desc.usage = MTLTextureUsageRenderTarget;
		desc.storageMode = MTLStorageModeShared;
		texture = [gpu newTextureWithDescriptor:desc];
		auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
		pass.colorAttachments[0].texture = texture;
		pass.colorAttachments[0].storeAction = MTLStoreActionStore;
		auto render = [cmd renderCommandEncoderWithDescriptor:pass];
		[render setRenderPipelineState:p.render];
		[render setFragmentBuffer:input offset:0 atIndex:0];
		p.rays.bind( render );
		[render drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
		[render endEncoding];
	}
	[cmd commit];
	[cmd waitUntilCompleted];
	check( cmd.status == MTLCommandBufferStatusCompleted, "Tracing ", cmd.error );
	auto ptr = static_cast<const Result*>( readback.contents );
	std::vector<Result> hits( ptr, ptr + requests.size() );
	if ( texture ) {
		std::vector<V4> pixels( hits.size() );
		[texture getBytes:pixels.data()
			  bytesPerRow:pixels.size() * sizeof( V4 )
			   fromRegion:MTLRegionMake2D( 0, 0, pixels.size(), 1 )
			  mipmapLevel:0];
		for ( size_t i = 0; i < hits.size(); ++i ) {
			V4 expected = simd_make_float4( hits[i].normal.xyz, hits[i].position.w );
			check( simd_distance( pixels[i], expected ) < .001f, "Compute and fragment disagree" );
		}
	}
	return hits;
}

void compare( const std::vector<Result>& a, const std::vector<Result>& b ) {
	check( a.size() == b.size(), "Ray count" );
	for ( size_t i = 0; i < a.size(); ++i ) {
		auto& x = a[i];
		auto& y = b[i];
		if ( x.valid() != y.valid() ||
			 !( simd_distance( x.position, y.position ) < .01f && simd_distance( x.normal, y.normal ) < .001f &&
				simd_distance( x.geometric, y.geometric ) < .001f && simd_distance( x.base, y.base ) < .001f &&
				simd_distance( x.emission, y.emission ) < .001f && simd_distance( x.uv, y.uv ) < .002f ) ) {
			std::fprintf( stderr, "Ray %zu differed, distance cm %g/%g material %g/%g\n", i, x.position.w,
						  y.position.w, x.base.w, y.base.w );
			throw std::runtime_error( "Different intersections" );
		}
	}
}

Batch upload( id<MTLDevice> gpu, const Mesh& mesh ) {
	const auto buffer = [&]( const auto& data ) {
		return [gpu newBufferWithBytes:data.data()
								length:data.size() * sizeof( data[0] )
							   options:MTLResourceStorageModeShared];
	};
	return { buffer( mesh.vertices ), buffer( mesh.indices ), uint32_t( mesh.indices.size() ) };
}

Mesh panel( float material ) {
	Mesh m;
	// Triangle seam through the centre. Interpolated UV, colour, normal,
	// emission and roughness let the test discover swapped barycentrics.
	for ( V2 p : { V2{ 0, 0 }, V2{ 10, 0 }, V2{ 10, 10 }, V2{ 0, 10 } } ) {
		V2 uv = p * .1f;
		m.vertices.push_back( { { p.x, p.y, 0, material },
								{ uv.x, uv.y, 1, .2f + .5f * uv.y },
								{ uv.x, uv.y, .5f, 2.f + uv.x },
								{ uv.x, uv.y, 0, 0 } } );
	}
	m.indices = { 0, 1, 2, 0, 2, 3 };
	for ( int i = 0; i < 35; ++i ) {
		auto index = uint32_t( m.vertices.size() );
		for ( int k = 0; k < 3; ++k ) {
			auto v = m.vertices[k];
			v.p.x += 25.f * ( 1 + i );
			m.vertices.push_back( v );
			m.indices.push_back( index + k );
		}
	}
	return m;
}

std::vector<Result> traceFixture( id<MTLCommandQueue> queue, Probe p, Streets streets ) {
	std::array<City::Parcel, 3> cells{};
	for ( size_t i = 0; i < cells.size(); ++i ) {
		cells[i].slot = i;
		cells[i].lod = int( i );
		cells[i].origin = V3{ 0, 0, 10.f * i };
	}
	const Request requests[] = { { { 2, 3, 30, 0 }, { 0, 0, -1, 100 } },  // near panel
								 { { 2, 3, 30, 21 }, { 0, 0, -1, 100 } }, // behind it
								 { { 2, 3, 30, 0 }, { 0, 0, -1, 19 } },	  // before it
								 { { 2, 3, 30, 0 }, { 0, 0, -1, 20 } },	  // exclusive limit
								 { { 2, 3, 30, 20 }, { 0, 0, -1, 99 } },  // exclude exact origin bias
								 { { 2, 3, -3, 0 }, { 0, 0, 1, 5 } },	  // reverse side
								 { { 5, 5, 30, 0 }, { 0, 0, -1, 100 } },  // shared triangle edge
								 { { 2, 3, 30, 0 }, { 0, 0, -7, 100 } },  // input length
								 { { 2, 3, 30, 0 }, { .1f, .2f, -1, 100 } },
								 { { 27, 1, 30, 0 }, { 0, 0, -1, 100 } }, // another BVH leaf
								 { { 0, 40, 30, 0 }, { 0, 0, -1, 100 } }, // misses
								 { { 0, 0, 30, 0 }, { 0, 0, 0, 100 } },
								 { { 2, 3, 30, -1 }, { 0, 0, -1, 100 } },
								 { { 2, 3, 30, 30 }, { 0, 0, -1, 30 } },
								 { { NAN, 0, 30, 0 }, { 0, 0, -1, 100 } },
								 { { 2, 3, 30, 0 }, { 0, 0, -1, INFINITY } },
								 { { 2, 3, 30, 0 }, { 1, 0, 0, INFINITY } },
								 { { 2, 3, 30, 0 }, { 0, 0, 1, 100 } },
								 { { 2, 3, 30, 0 }, { 0, 0, -1, 100 } } };
	auto& r = p.rays;
	if ( r.mode() == RayMode::Off ) {
		r.stream( nil, {}, V3{}, streets );
		auto hits = run( queue, p, requests );
		check( !r.builds() && !r.bytes() && !r.uploadBytes() && !r.triangles(), "Disabled allocation" );
		for ( auto h : hits )
			check( !h.valid(), "Disabled hit" );
		return hits;
	}
	reject( [&] { r.stream( queue, {}, V3{}, streets ); } );
	reject( [&] { r.stream( queue, cells, V3{ NAN, 0, 0 }, streets ); } );
	reject( [&] { r.bind( (id<MTLComputeCommandEncoder>)nil ); } );
	std::array<City::Parcel, 17> overfull{};
	reject( [&] { r.stream( queue, overfull, V3{}, streets ); } );
	r.stream( queue, cells, V3{}, streets );
	check( r.builds() == 2 && r.triangles() == 74 && r.bytes(), "Wrong near parcel count" );

	// Idempotent publication. A repeated district and an excluded
	// distant LOD change must leave packet and tree residency alone.
	const auto initialBytes = r.bytes();
	const auto initialUpload = r.uploadBytes();
	cells[2].origin.x += 2500.f;
	r.stream( queue, cells, V3{}, streets );
	check( r.builds() == 2 && r.uploadBytes() == initialUpload && r.bytes() == initialBytes,
		   "Unchanged district rebuilt" );
	auto otherQueue = [queue.device newCommandQueue];
	reject( [&] { r.stream( otherQueue, cells, V3{}, streets ); } );
	auto hits = run( queue, p, requests );
	// Send the farther face first and the nearer face second. A surface
	// query must report the nearer material, even if either can shadow it.
	std::array<Request, 6> stacked{};
	std::copy_n( requests, stacked.size(), stacked.begin() );
	for ( auto& request : stacked )
		request.interfaceZ.w = 1.f;
	const auto shadows = run( queue, p, stacked );
	for ( size_t i = 0; i < stacked.size(); ++i ) {
		check( shadows[i].uv.w == ( hits[i].valid() ? 1.f : 0.f ), "Sun blocker vs closest face" );
		check( simd_distance( shadows[i].position, hits[i].position ) < .0001f, "Blocker changed nearest" );
	}
	const Result& first = hits.at( 0 );
	check( first.valid() && first.normal.w == 1.f && first.base.w == 45.f, "Closest panel and front face" );
	check( simd_distance( first.position, V4{ 2, 3, 10, 20 } ) < .0001f, "Point and range" );
	check( simd_distance( first.normal.xyz, simd_normalize( V3{ .2f, .3f, 1 } ) ) < .0001f, "Shading normal" );
	check( simd_distance( first.geometric, V4{ 0, 0, 1, .35f } ) < .0001f, "Plane and roughness" );
	check( simd_distance( first.uv.xy, V2{ .2f, .3f } ) < .0001f, "UV" );
	check( simd_distance( first.base.xyz, V3{ .2f, .3f, .5f } ) < .0001f, "Base colour" );
	check( simd_distance( first.emission.xyz, 2.2f * first.base.xyz ) < .0001f, "Emission" );
	check( hits[1].base.w == 43.f && hits[1].position.w == 30.f, "Skip front triangle" );
	check( !hits[2].valid() && !hits[3].valid() && hits[4].base.w == 43.f, "Near/far clipping" );
	check( hits[5].valid() && hits[5].normal.w == 0.f && hits[5].position.w == 3.f, "Back of panel" );
	check( hits[6].valid() && hits[7].valid() && hits[9].valid() && hits.back().valid(), "Coverage" );
	check( hits[8].valid() && simd_distance( hits[8].position.xyz, V3{ 4, 7, 10 } ) < .0001f, "Oblique" );
	for ( size_t i = 10; i + 1 < hits.size(); ++i )
		check( !hits[i].valid(), "Invalid or missing ray hit a face" );

	// Same buffers and order, new render origin. A replay retains its own
	// old transforms, even after this instance leaves the district.
	Probe replay = p;
	V3 shift{ 2500, -2500, 0 };
	r.stream( queue, cells, shift, streets );
	Request moved = requests[0];
	moved.origin.xyz -= shift;
	auto other = run( queue, p, { &moved, 1 } );
	check( simd_distance( other.front().position.xyz + shift, first.position.xyz ) < .001f, "Wrong origin" );
	compare( hits, run( queue, replay, requests ) );
	const auto uploaded = r.uploadBytes();
	const auto bytes = r.bytes();
	for ( int i = 0; i < 4; ++i ) {
		r.stream( queue, cells, V3{}, streets );
		r.stream( queue, cells, shift, streets );
	}
	r.stream( queue, cells, V3{}, streets );
	check( r.builds() == 2 && r.uploadBytes() == uploaded && r.bytes() == bytes, "Rebuilt backtrack" );
	compare( hits, run( queue, p, requests ) );

	// A removed required buffer must fail before the existing data is
	// replaced, even at the same origin and with the same count.
	streets[1].vertices = nil;
	reject( [&] { r.stream( queue, cells, V3{}, streets ); } );
	compare( hits, run( queue, p, requests ) );
	streets[1] = upload( queue.device, panel( 44 ) );
	r.stream( queue, cells, V3{}, streets );
	check( run( queue, p, requests )[0].base.w == 44.f && r.builds() == 3, "Stale same-slot parcel" );

	// Same buffers, shorter active index range. The probe at (2,3)
	// falls outside the first triangle and must see the farther panel.
	streets[1].count = 3;
	r.stream( queue, cells, V3{}, streets );
	check( r.builds() == 4 && r.triangles() == 38 && run( queue, p, requests )[0].base.w == 43.f,
		   "Stale active index range" );
	const auto prior = r.uploadBytes();
	std::swap( cells[0], cells[1] );
	r.stream( queue, cells, V3{}, streets );
	check( r.builds() == 4 && r.uploadBytes() > prior && run( queue, p, requests )[0].base.w == 43.f,
		   "Reordered district must reuse geometry and republish transforms" );
	return hits;
}

std::vector<Result> waterTrace( id<MTLCommandQueue> queue, Probe probe ) {
	Streets streets{};
	std::array<City::Parcel, 4> parcels{};
	// Authored surface, bed, solid above and narrow submerged pier lip.
	for ( unsigned i = 0; i < 4; ++i ) {
		auto mesh = panel( i == 0 ? 48 : i == 1 ? 43 : i == 2 ? 47 : 44 );
		for ( auto& v : mesh.vertices ) {
			v.p.z = i == 0 ? -57.f : i == 1 ? -257.f : i == 2 ? -44.f : -57.003f;
			if ( i == 3 )
				v.p.x += 7.f;
		}
		parcels[i].slot = i;
		parcels[i].origin = { 10000.f, -5000.f, 0 };
		streets[i] = upload( queue.device, mesh );
	}
	std::vector<Result> all;
	for ( float z : { 0.f, 125.f } ) {
		const V3 frame{ 10000.f, -5000.f, z };
		probe.rays.stream( queue, parcels, frame, streets );
		std::vector<Request> rays;
		auto fire = [&]( float x, float y, float h, float d, float end, float rest ) {
			rays.push_back( { { x, y, h - z, .018f }, { 0, 0, d, end }, { rest - z, 0, 0, 0 } } );
		};
		fire( 2, 3, -55, -1, 203, INFINITY );
		fire( 2, 3, -55, -1, 203, -57 );
		fire( 2, 3, -59, 1, 20, -57 );
		fire( 2, 3, -55, -1, 203, -56 );
		fire( 2, 3, -55, 1, 30, -57 );
		fire( 2, 3, -59, -1, 203, -57 );
		fire( 2, 3, -55, -1, 201, -57 );
		fire( 8, 2, -55, -1, 203, -57 );
		fire( 5, 5, -55, -1, 203, -57 );
		fire( 5, 5, -59, 1, 20, -57 );
		fire( 2, 3, -39, -1, 220, -57 );
		fire( 2, 3, -55, -1, 2, -57 );
		auto hits = run( queue, probe, rays );
		constexpr float expected[][2] = { { 48, 2 },   { 43, 202 }, { 47, 15 }, { 48, 2 },
										  { 47, 11 },  { 43, 198 }, { 0, 0 },	{ 44, 2.003f },
										  { 43, 202 }, { 47, 15 },	{ 47, 5 },	{ 0, 0 } };
		for ( unsigned i = 0; i < hits.size(); ++i ) {
			const auto& h = hits[i];
			if ( probe.rays.mode() == RayMode::Off ) {
				check( !h.valid(), "Disabled rays returned water" );
				continue;
			}
			check( h.valid() == ( expected[i][0] != 0 ) && h.base.w == expected[i][0] &&
					   std::abs( h.position.w - expected[i][1] ) < .0002f,
				   "Displaced water blocked a real surface" );
		}
		all.insert( all.end(), hits.begin(), hits.end() );
	}
	return all;
}

// Enter through a real water panel above an actual bed. Keep a second
// receiver in the first few microns and a lowered duplicate plane. The
// old .018 cm cut lost every bed below it and the submerged lip.
std::vector<Result> filmTrace( id<MTLCommandQueue> queue, Probe probe ) {
	std::vector<Result> result;
	size_t oldMiss = 0, wet = 0, dry = 0;
	const bool off = probe.rays.mode() == RayMode::Off;
	for ( float level : { -57.f, -1024.f } ) {
		Streets streets{};
		std::array<City::Parcel, 3> parcels{};
		const V3 anchor{ -35000, 15000, 0 };
		for ( unsigned i = 0; i < 3; i++ ) {
			auto mesh = panel( i == 0 ? 48 : i == 1 ? 41 : 44 );
			for ( auto& v : mesh.vertices ) {
				v.p.z = level + ( i == 0 ? .1f : i == 1 ? 0.f : .003f );
				if ( i == 2 )
					v.p.x += 6.5f;
			}
			parcels[i].slot = i;
			parcels[i].origin = anchor;
			streets[i] = upload( queue.device, mesh );
		}
		for ( float shift : { 0.f, 125.f } ) {
			probe.rays.stream( queue, parcels, anchor + V3{ 0, 0, shift }, streets );
			std::vector<Request> rays;
			std::vector<std::pair<float, float>> expect;
			for ( float fill : { -.002f, 0.f, .001f, .004f, .009f, .015f, .019f, .10f, .104f, .51f, 4.5f } ) {
				for ( float down : { 1.f, .81f } ) {
					for ( bool lip : { false, true } ) {
						const float z = level + fill;
						const float deck = lip && z > level + .003f ? level + .003f : level;
						const float target = fill > 0.f ? ( lip && deck > level ? 44.f : 41.f ) : 0.f;
						const float travel = ( z - deck ) / down;
						for ( bool legacy : { false, true } ) {
							const float side = std::sqrt( 1.f - down * down );
							const V4 start{ lip ? 8.125f : 2.125f, 1.25f, z - shift, .018f };
							const V4 direction{ 0.f, side, -down,
												legacy ? std::max( .018f, fill / down + .018f ) : 3150.f };
							rays.push_back(
								{ start, direction, { level + .1f - shift, fill, legacy ? 0.f : 1.f, 0.f } } );
							expect.emplace_back( legacy ? -1.f : target, travel );
						}
					}
				}
			}
			const auto hits = run( queue, probe, rays );
			for ( unsigned i = 0; i < hits.size(); ++i ) {
				const auto& h = hits[i];
				auto [m, d] = expect[i];
				if ( off ) {
					check( !h.valid(), "Disabled film ray" );
					continue;
				}
				if ( m < 0.f ) {
					if ( expect[i - 1].first > 0.f && ( !h.valid() || h.base.w != expect[i - 1].first ) )
						++oldMiss;
					continue;
				}
				if ( m == 0.f ) {
					++dry;
					check( !h.valid(), "Empty fluid returned a submerged bed" );
					continue;
				}
				if ( !h.valid() || h.base.w != m || std::abs( h.position.w - d ) > .00025f )
					std::fprintf( stderr, "Film mismatch Z %.7g query %u, m %.1f/%.1f t %.7g/%.7g\n", level, i,
								  h.base.w, m, h.position.w, d );
				check( h.valid() && h.base.w == m && std::abs( h.position.w - d ) < .00025f,
					   "Film missed nearest bed or solid" );
				++wet;
				result.push_back( h );
			}
		}
	}
	if ( !off ) {
		std::printf( "Signed bed %zu wet, %zu dry, %zu legacy failures\n", wet, dry, oldMiss );
		check( oldMiss && dry && wet, "Missing signed bed control" );
	}
	return result;
}
#include "tests/MotionTrace.inl"
void cityTrace( id<MTLCommandQueue> queue, Probe software, Probe hardware ) {
	City city;
	Streets streets{};
	auto collect = [&]( const City::Parcel& p, const Mesh& mesh ) {
		streets[p.slot] = {};
		if ( p.lod < 2 && !mesh.indices.empty() )
			streets[p.slot] = upload( queue.device, mesh );
	};
	check( city.stream( V3{}, collect ), "Missing initial city publication" );
	const auto unexpected = []( const City::Parcel&, const Mesh& ) {
		throw std::runtime_error( "Sub-cell motion uploaded geometry" );
	};
	check( !city.stream( V3{ 1249, -1249, 47 }, unexpected ), "Sub-cell motion changed residency" );
	std::vector<Request> requests;
	// Inward rays at original triangles, across all near slots. The
	// camera does not determine whether a reflected surface is present.
	uint32_t total = 0;
	for ( const auto& p : city.parcels() ) {
		if ( p.lod > 1 || !streets[p.slot].count )
			continue;
		auto& b = streets[p.slot];
		total += b.count / 3;
		auto* vertices = static_cast<const Vertex*>( b.vertices.contents );
		auto* indices = static_cast<const uint32_t*>( b.indices.contents );
		for ( uint32_t i = 0; i < b.count; i += 3 ) {
			V3 a = vertices[indices[i]].p.xyz;
			V3 e = vertices[indices[i + 1]].p.xyz - a;
			V3 f = vertices[indices[i + 2]].p.xyz - a;
			V3 normal = simd_cross( e, f );
			if ( simd_length_squared( normal ) < 100.f )
				continue;
			normal = simd_normalize( normal );
			V3 target = a + .32f * e + .24f * f + p.origin;
			requests.push_back(
				{ simd_make_float4( target + .17f * normal, .01f ), simd_make_float4( -normal, .3f ) } );
			break;
		}
	}
	auto count = requests.size();
	check( count > 1, "Insufficient near street probes" );
	for ( int i = 0; i < 32; ++i ) {
		float angle = .1141f + .19635f * i;
		requests.push_back( { { .185f, 1.42f, 175, .015f }, { cosf( angle ), sinf( angle ), .246f, 3300.f } } );
	}
	requests.push_back( { { 7.4f, 30.6f, 200, .001f }, { 0, 0, -1, 420 } } );
	requests.push_back( { { 7.4f, 30.6f, 5000, .001f }, { 0, 0, 1, 420 } } );
	software.rays.stream( queue, city.parcels(), V3{}, streets, &city );
	check( software.rays.triangles() == total, "Omitted city triangles" );
	auto hits = run( queue, software, requests );
	for ( size_t i = 0; i < count; ++i )
		check( hits[i].valid() && hits[i].position.w < .18f, "Missed real parcel triangle" );
	check( hits[hits.size() - 2].valid() && !hits.back().valid(), "Street ground and sky" );
	if ( hardware.compute ) {
		hardware.rays.stream( queue, city.parcels(), V3{}, streets, &city );
		check( hardware.rays.triangles() == total, "Wrong hardware triangle count" );
		compare( hits, run( queue, hardware, requests ) );
	}
	std::printf( "Bell Street %u triangles, %zu parcels, %zu probes, BVH %zu bytes, Metal AS %zu bytes\n",
				 total, count, requests.size(), software.rays.bytes(), hardware.rays.bytes() );

	// Trace actual linked faces, including parcels with a non-zero start.
	// Geometry remains identical when only the lamp publication changes.
	auto verifyLinks = [&]( V3 base ) {
		std::vector<Request> probes;
		std::vector<uint32_t> expected;
		size_t shifted = 0;
		for ( const auto& p : city.parcels() ) {
			if ( p.lod > 1 || !streets[p.slot].count )
				continue;
			const auto& batch = streets[p.slot];
			auto* vs = static_cast<const Vertex*>( batch.vertices.contents );
			auto* ids = static_cast<const uint32_t*>( batch.indices.contents );
			std::vector<bool> visited( city.lightCount( p ), false );
			for ( uint32_t i = 0; i < batch.count; i += 3 ) {
				auto a = vs[ids[i]], b = vs[ids[i + 1]], c = vs[ids[i + 2]];
				if ( a.p.w != 45.f || !( a.uv.w < 0.f ) )
					continue;
				check( a.uv.w == b.uv.w && a.uv.w == c.uv.w && -a.uv.w == std::floor( -a.uv.w ),
					   "Inconsistent lamp face" );
				const uint32_t ref = uint32_t( -a.uv.w );
				check( ref && ref <= visited.size(), "Out-of-parcel lamp" );
				if ( visited[ref - 1] )
					continue;
				const V3 du = b.p.xyz - a.p.xyz, dv = c.p.xyz - a.p.xyz;
				V3 n = simd_cross( du, dv );
				if ( simd_length_squared( n ) < .04f )
					continue;
				n = simd_normalize( n );
				const auto pos = a.p.xyz + .233f * du + .399f * dv + p.origin - base;
				probes.push_back(
					{ simd_make_float4( pos + .015f * n, .004f ), simd_make_float4( -n, .03f ) } );
				expected.push_back( city.lightBegin( p ) + ref );
				shifted += city.lightBegin( p ) > 0;
				visited[ref - 1] = true;
			}
		}
		check( probes.size() > 4 && shifted > 0, "Insufficient linked lamp tests" );
		auto faces = run( queue, software, probes );
		if ( hardware.compute )
			compare( faces, run( queue, hardware, probes ) );
		for ( size_t i = 0; i < faces.size(); ++i )
			check( faces[i].valid() && faces[i].base.w == 45.f && faces[i].emission.w == float( expected[i] ),
				   "Lost reflected lamp owner" );
		std::printf( "Linked lamp queries %zu, %zu nonzero parcel starts at %.1f cm\n", probes.size(), shifted,
					 base.x );
	};
	verifyLinks( V3{} );

	// Actual half-block boundary. This changes both the render origin
	// and some LODs, while retaining the exact central street buffers.
	check( city.stream( V3{ 1251, 0, 0 }, collect ), "Missed forward boundary" );
	const V3 shift{ 2500, 0, 0 };
	auto crossing = [&]( Probe& p ) {
		p.rays.stream( queue, city.parcels(), shift, streets, &city );
		Request ground = requests[requests.size() - 2];
		ground.origin.xyz -= shift;
		const auto result = run( queue, p, { &ground, 1 } ).front();
		const auto& before = hits[hits.size() - 2];
		check( result.valid() && result.base.w == before.base.w &&
				   simd_distance( result.position.xyz + shift, before.position.xyz ) < .005f,
			   "Lost ground across seam" );
	};
	crossing( software );
	if ( hardware.compute )
		crossing( hardware );
	verifyLinks( shift );
	check( city.stream( V3{ 1249, 0, 0 }, collect ), "Missed return boundary" );
	auto backtrack = [&]( Probe& p ) {
		const auto uploads = p.rays.uploadBytes(), built = p.rays.builds();
		p.rays.stream( queue, city.parcels(), V3{}, streets, &city );
		check( p.rays.uploadBytes() == uploads && p.rays.builds() == built, "Real seam rebuilt on return" );
		compare( hits, run( queue, p, requests ) );
	};
	backtrack( software );
	if ( hardware.compute )
		backtrack( hardware );
	verifyLinks( V3{} );
}
} // namespace

int main() {
	@autoreleasepool {
		try {
			auto gpu = MTLCreateSystemDefaultDevice();
			check( gpu != nil, "Missing Metal device" );
			auto queue = [gpu newCommandQueue];
			auto lib = programs( gpu, @"OrraMetal/Game/Lighting/Rays/StreetRays.metal" );
			auto registry = ::game::orra::runtime::projectRegistry();
			const auto* config = ::engine::core::requireConfigOrThrow(
				::engine::streaming::ShaderStreamerConfig::loadDefaultConfig( *registry ) );
			Pipelines shaders( gpu, lib, *config, "StreetRays" );
			auto sw = pipeline( gpu, shaders, RayMode::Software );
			auto off = pipeline( gpu, shaders, RayMode::Off );
			Probe hw;
			Streets batch{};
			batch[0] = upload( gpu, panel( 43 ) );
			batch[1] = upload( gpu, panel( 45 ) );
			batch[2] = upload( gpu, panel( 47 ) );
			traceFixture( queue, off, batch );
			waterTrace( queue, off );
			auto tide = waterTrace( queue, sw );
			filmTrace( queue, off );
			auto films = filmTrace( queue, sw );
			auto hits = traceFixture( queue, sw, batch );
			auto poses = movingFixtures( queue, sw, sw );
			if ( StreetRays::supportsHardware( gpu, false ) ) {
				hw = pipeline( gpu, shaders, RayMode::Hardware );
				compare( hits, traceFixture( queue, hw, batch ) );
				compare( tide, waterTrace( queue, hw ) );
				compare( films, filmTrace( queue, hw ) );
				compare( poses, movingFixtures( queue, hw, sw ) );
			} else {
				reject( [&] { hw.rays.configure( gpu, RayMode::Hardware, false ); } );
			}
			cityTrace( queue, sw, hw );
			std::printf( "%s disabled and software passed, hardware compute %s, hardware render %s\n",
						 gpu.name.UTF8String, hw.compute ? "passed" : "unavailable",
						 hw.render ? "passed" : "unavailable" );
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "Street rays: %s\n", e.what() );
			return 1;
		}
	}
}
