// Read back the actual actorPoint result and its previously submitted pose.
// No transform, load or time is supplied by the evidence renderer.
#import <Metal/Metal.h>
#include "Game/Characters/Nell/ActorHistory.hpp"
#include "Game/Characters/Nell/ActorPose.hpp"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

namespace {
using namespace orra;
struct Sample {
	V4 point, normal, prior;
};
void require( bool ok, const char* message ) {
	if ( !ok )
		throw std::runtime_error( message );
}
struct Range {
	uint32_t first, size;
	std::vector<uint32_t> indices;
	Range( const Mesh& m, const Actor& a ) {
		const auto begin = m.indices.begin() + a.start, end = begin + a.count;
		require( a.count > 0 && a.count % 3 == 0, "Empty subject" );
		const auto extremes = std::minmax_element( begin, end );
		first = *extremes.first;
		size = *extremes.second + 1 - first;
		require( first + size <= m.vertices.size(), "Index outside subject" );
		indices.reserve( a.count );
		for ( auto it = begin; it != end; ++it )
			indices.push_back( *it - first );
	}
};
class Probe {
	id<MTLDevice> gpu;
	id<MTLCommandQueue> queue;
	id<MTLComputePipelineState> kernel;
	id<MTLBuffer> src, output;
	size_t count = 0;

public:
	Probe() {
		gpu = MTLCreateSystemDefaultDevice();
		require( gpu != nil, "Metal device required for tissue checks" );
		queue = [gpu newCommandQueue];
		NSError* error = nil;
		NSURL* url = [NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"];
		auto library = [gpu newLibraryWithURL:url error:&error];
		require( library != nil, "Missing Metal library" );
		auto fn = [library newFunctionWithName:@"sampleActor"];
		require( fn != nil, "Missing actorPoint probe" );
		kernel = [gpu newComputePipelineStateWithFunction:fn error:&error];
		require( kernel != nil, "Cannot create probe" );
	}
	void bind( const Mesh& model, const Range& range ) {
		count = range.size;
		src = [gpu newBufferWithBytes:model.vertices.data() + range.first
							   length:count * sizeof( Vertex )
							  options:MTLResourceStorageModeShared];
		output = [gpu newBufferWithLength:count * sizeof( Sample ) options:MTLResourceStorageModeShared];
		require( src && output, "Allocation failed" );
	}
	const Sample* run( const Object& obj, const FingerHistory& fingers, const GalleryHistory& locks ) {
		@autoreleasepool {
			auto command = [queue commandBuffer];
			auto encoder = [command computeCommandEncoder];
			[encoder setComputePipelineState:kernel];
			[encoder setBuffer:src offset:0 atIndex:0];
			[encoder setBuffer:output offset:0 atIndex:1];
			[encoder setBytes:&obj length:sizeof obj atIndex:2];
			[encoder setBytes:&fingers length:sizeof fingers atIndex:3];
			[encoder setBytes:&locks length:sizeof locks atIndex:4];
			[encoder dispatchThreads:MTLSizeMake( count, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
			[encoder endEncoding];
			[command commit];
			[command waitUntilCompleted];
			require( command.status == MTLCommandBufferStatusCompleted, "Probe command failed" );
		}
		return static_cast<const Sample*>( output.contents );
	}
};
V3 point( M4 m, V3 p ) {
	return simd_mul( m, simd_make_float4( p, 1.f ) ).xyz;
}
V3 posed( const Vertex& v, const Actor& actor, const Fingers& fingers, const GalleryLocks& locks,
		  const Joints& draw ) {
	const auto& uv = v.uv;
	const auto action = actor.action;
	const int id = int( uv.w ) - 1;
	const auto load = actor.load;
	V3 p = v.p.xyz;
	if ( action == 4 ) {
		V3 unused{};
		return ashPoint( p, uv, v.c.w, fingers, false, unused );
	}
	const auto drive = draw.tissue, response = draw.response;
	if ( action == 3 )
		return vowPoint( p, uv, fingers, false );
	if ( action == 2 )
		return pillarPoint( p, uv, fingers, false );
	if ( action == 12 )
		return kilnPoint( p, uv, fingers, false );
	if ( action == 30 )
		return ferryPoint( p, uv, fingers, false );
	if ( action == 31 )
		return rookPoint( p, v.n.xyz, uv, fingers, false );
	if ( action == 22 )
		return courtPoint( p, uv, fingers, false );
	if ( action == 23 ) {
		return galleryPoint( p, uv, fingers, locks, false );
	} else if ( uv.z != 0.f && action != 21 )
		p += tissueOffset( p, v.p.w, uv.w, uv.z, action, drive, false );
	if ( action == 21 )
		p += responseOffset( v.p, uv, action, drive, response );
	if ( action == 21 ) {
		if ( id == 2 )
			p += listenerLoad( p, p, uv, load, drive.y, false );
		else if ( uv.y >= 200.f ) {
			p = foldPoint( p, v.n.xyz, v.uv, v.c.w, id, fingers, false );
			p += palmLoad( p, p, id, load, fingers, false );
			p = fingerPoint( p, uv, fingers, false );
		}
	}
	if ( id >= 0 )
		p = point( draw.now[id], p );
	return p;
}
struct Bounds {
	V2 low{ 1.e6f, 1.e6f }, high{ -1.e6f, -1.e6f };
	void add( V2 q ) {
		low = simd_min( low, q );
		high = simd_max( high, q );
	}
	V2 extent() const { return high - low; }
};
V2 project( V3 p, float yaw ) {
	return { p.x * sinf( yaw ) - p.y * cosf( yaw ), p.z };
}
struct Sculpture {
	std::vector<V3> p, n;
	std::vector<uint32_t> triangles;
	Bounds bounds( float yaw ) const {
		Bounds b;
		for ( auto i : triangles )
			b.add( project( p[i], yaw ) );
		return b;
	}
};
// A flat orthographic proof. Surface coordinates and normals above came
// from the GPU. Use identical world axes, no camera perspective or paint.
void sheet( const std::vector<Sculpture>& cast, int columns, bool outlines, float yaw,
			const std::string& path ) {
	constexpr int width = 550, height = 455;
	const int W = width * columns, H = height * int( ( cast.size() + columns - 1 ) / columns );
	std::vector<unsigned char> frame( size_t( W ) * H, outlines ? 244 : 29 );
	std::vector<float> z( size_t( W ) * H, -1.e6f );
	const V3 view{ cosf( yaw ), sinf( yaw ), 0 };
	const V3 light = simd_normalize( V3{ .76f, .61f, .85f } );
	float scale = 1000, normalized = height - 66.f;
	for ( const auto& s : cast ) {
		V2 span = s.bounds( yaw ).extent();
		normalized = std::min( normalized, ( width - 36 ) * span.y / span.x );
		scale =
			std::min( scale, std::min( ( width - 36 ) / span.x, ( height - 62 ) / s.bounds( yaw ).high.y ) );
	}
	for ( size_t i = 0; i < cast.size(); i++ ) {
		const auto& s = cast[i];
		auto box = s.bounds( yaw );
		const int ox = int( i % columns ) * width, oy = int( i / columns ) * height;
		const float zoom = outlines ? normalized / box.extent().y : scale;
		const float mid = ( box.low.x + box.high.x ) * .5f;
		auto screen = [&]( uint32_t id ) {
			const V2 q = project( s.p[id], yaw );
			return V2{ ox + width * .5f + ( q.x - mid ) * zoom,
					   oy + height - 34.f - ( q.y - ( outlines ? box.low.y : 0.f ) ) * zoom };
		};
		for ( size_t k = 0; k < s.triangles.size(); k += 3 ) {
			const auto a = s.triangles[k], b = s.triangles[k + 1], c = s.triangles[k + 2];
			const auto u = screen( a ), v = screen( b ), w = screen( c );
			const auto ab = v - u, ac = w - u;
			const float det = ab.x * ac.y - ab.y * ac.x;
			if ( fabsf( det ) < .000001f )
				continue;
			const V2 lo = simd_min( u, simd_min( v, w ) ), hi = simd_max( u, simd_max( v, w ) );
			for ( int y = std::max( oy, int( floorf( lo.y ) ) );
				  y < std::min( oy + height, int( ceilf( hi.y ) ) ); ++y ) {
				for ( int x = std::max( ox, int( floorf( lo.x ) ) );
					  x < std::min( ox + width, int( ceilf( hi.x ) ) ); ++x ) {
					const V2 d = V2{ float( x ) + .5f, float( y ) + .5f } - u;
					const float j = ( d.x * ac.y - ac.x * d.y ) / det, l = ( ab.x * d.y - d.x * ab.y ) / det,
								m = 1.f - j - l;
					if ( j < 0 || l < 0 || m < 0 )
						continue;
					const auto pix = size_t( y ) * W + x;
					if ( outlines ) {
						frame[pix] = 18;
						continue;
					}
					const float depth = simd_dot( view, s.p[a] * m + s.p[b] * j + s.p[c] * l );
					if ( z[pix] > depth )
						continue;
					z[pix] = depth;
					V3 n = s.n[a] * m + s.n[b] * j + s.n[c] * l;
					const float lambert = std::max( 0.f, simd_dot( light, n ) );
					frame[pix] = static_cast<unsigned char>(
						std::clamp( 66.f + 165 * lambert + 18 * n.z, 29.f, 249.f ) );
				}
			}
		}
	}
	require( !std::filesystem::exists( path ), "Refusing to replace another review" );
	std::ofstream f( path, std::ios::binary );
	f << "P5\n" << W << ' ' << H << "\n255\n";
	f.write( reinterpret_cast<const char*>( frame.data() ), frame.size() );
	require( f.good(), "Review plate unavailable" );
}

Sculpture sculpt( const Sample* result, const Range& range, bool retained = false ) {
	Sculpture s;
	s.p.reserve( range.size );
	s.n.reserve( range.size );
	if ( !retained )
		s.triangles = range.indices;
	else
		for ( size_t i = 0; i < range.indices.size(); i += 3 ) {
			const bool visible = result[range.indices[i]].point.w > 0;
			for ( size_t k = i; k < i + 3; ++k ) {
				const auto index = range.indices[k];
				require( ( result[index].point.w > 0 ) == visible,
						 "Mixed visibility on one fracture triangle" );
				if ( visible )
					s.triangles.push_back( index );
			}
		}
	for ( unsigned j = 0; j < range.size; ++j ) {
		s.p.push_back( result[j].point.xyz );
		s.n.push_back( result[j].normal.xyz );
	}
	return s;
}
void check( Probe& gpu, Procession& sim, int type, std::vector<Sculpture>* stills, bool target = false ) {
	sim.review( type );
	sim.step( 0, Procession::reviewStart( type ) );
	require( sim.visible.size() == 1, "Review must select exactly one apparition" );
	Range range( sim.mesh, sim.visible.front() );
	gpu.bind( sim.mesh, range );
	std::vector<bool> used( range.size );
	for ( auto i : range.indices )
		used[i] = true;
	ActorHistory history;
	GallerySubmission drifts;
	float hairLost = 0;
	std::vector<V3> old( range.size );
	float floor = 1.e6f, offset = 0, error = 0, normalError = 0, priorError = 0, travel = 0;
	int frames = 0;
	Receiver body{};
	if ( target || type == 30 ) {
		for ( auto& bone : body.frame )
			bone = matrix_identity_float4x4;
		body.gloves.body.put( applause::Receipt::Head, V3{ 8, 0, 139 }, 11.f, anatomy::Head );
		if ( type == 30 ) {
			body.gloves.near = { V3{ 37, 0, 83 }, V3{ 1, 0, 0 } };
			body.gloves.far = { V3{ -6, -27, 91 }, V3{ 0, -1, 0 } };
			body.parryTarget = sim.visible.front().instance;
		}
	}
	int arrivals = 0;
	const int period = type == 3				  ? 660
					   : type == 2				  ? 672
					   : type == 4				  ? 300
					   : type == 21				  ? 342
					   : type == 22				  ? 378
					   : type == 23				  ? 402
					   : type == 12				  ? 480
					   : type == 30 || type == 31 ? 624
												  : 252;
	const int calls = type == 3 || type == 21 || type == 31 ? 2 : 1;
	const float dt = 1.f / 120.f;
	const std::set<int> keys{ 0,   1,	3,	 17,  39,  40,	41,	 62,  73,  74,	92,	 108, 122, 124, 126,
							  127, 128, 129, 130, 142, 153, 155, 157, 167, 174, 175, 176, 190, 204, 214,
							  222, 233, 234, 235, 244, 257, 270, 291, 309, 331, 340, 341, 342 };
	for ( int frame = 0; frame <= period * calls; ++frame ) {
		if ( type == 3 && frame ) {
			// Walk into the first reply, then let the knight spend the
			// second on an empty lane. This exercises both call variants.
			const V3 step{ 66.f * vow::step( float( frame ), 326.f, 426.f ), 0, 0 };
			sim.step( dt, step );
			if ( frame == 439 )
				require( sim.interact( step ), "Handclasp first reply failed" );
			if ( frame == period + 150 )
				require( sim.visible.front().phase > 1.f, "Handclasp second call missing" );
		} else if ( frame && type == 30 ) {
			sim.step( dt, Procession::reviewStart( type ), body );
			arrivals += int( sim.enemyEvents().size() );
		} else if ( frame && type == 2 ) {
			sim.step( dt, {}, body );
			arrivals += int( sim.incoming().count );
		} else if ( frame )
			sim.step( dt, {}, ( type == 31 || type == 4 ) ? Receiver{ V3{ 0.f, 0.f, 164.f } } : Receiver{} );
		int ordinal = frame % period;
		const bool landing =
			( type == 12 && ( ( ordinal >= 180 && ordinal <= 206 ) || ( ordinal >= 258 && ordinal <= 290 ) ||
							  ( ordinal >= 310 && ordinal % 8 == 0 ) ) ) ||
			( type == 31 && ( ( ordinal >= 383 && ordinal <= 406 ) || ordinal == 415 || ordinal == 458 ||
							  ordinal == 496 || ordinal == 539 || ( ordinal >= 569 && ordinal <= 590 ) ) );
		const bool offer =
			type == 3 &&
			( ( ordinal >= 395 && ordinal <= 412 ) || ordinal == 368 || ordinal == 438 || ordinal == 439 ||
			  ordinal == 440 || ordinal == 468 || ordinal == 520 || ordinal == 572 || ordinal == 620 );
		const bool ferry = type == 30 && ( ( ordinal >= 327 && ordinal <= 342 ) || ordinal == 359 ||
										   ordinal == 402 || ordinal == 417 || ordinal == 421 ||
										   ordinal == 446 || ordinal == 512 || ordinal == 593 );
		bool examine = ferry || offer ||
					   ( type == 2 &&
						 ( ordinal % 27 == 0 || ( ordinal >= 375 && ordinal <= 500 && ordinal % 4 == 0 ) ) ) ||
					   keys.contains( ordinal ) || ordinal >= period - 2 || landing;
		if ( !examine )
			continue;
		const auto& a = sim.visible.front();
		require( a.action == type, "Wrong action" );
		bool cut = frame == 0 || ordinal == 124;
		history.begin( cut );
		auto prev = history.record( a.instance, a.start, a.count, matrix_identity_float4x4, a.phase, 0,
									type == 21 ? &a.aim : nullptr, a.load );
		require( prev.valid != cut, "Incorrect submission history" );
		Object obj{};
		if ( type == 12 )
			obj.state.x = 2;
		bindActor( obj.joints, a, 0, true, prev.phase, 0, prev.aim, prev.load );
		auto fingers = bindFingers( a, prev.aim, obj.joints, prev.phase, true ).value();
		const auto locks = type == 23 ? drifts.bind( sim, a, fingers, true, prev.valid ) : GalleryHistory{};
		const auto* result = gpu.run( obj, fingers, locks );
		for ( unsigned i = 0; i < range.size; ++i )
			if ( used[i] ) {
				auto& v = sim.mesh.vertices[range.first + i];
				const auto& r = result[i];
				const auto p = r.point.xyz;
				if ( type == 12 ) {
					auto expected = kilnPoint( v.n.xyz, v.uv, fingers.now, true );
					normalError = std::max( normalError, simd_distance( r.normal.xyz, expected ) );
					require( r.point.w == kilnRetainedCm( v.uv, fingers.now ), "Kiln live contour mismatch" );
				}
				if ( type == 30 ) {
					auto expected = ferryPoint( v.n.xyz, v.uv, fingers.now, true );
					normalError = std::max( normalError, simd_distance( r.normal.xyz, expected ) );
				}
				if ( type == 3 ) {
					auto expected = vowPoint( v.n.xyz, v.uv, fingers.now, true );
					normalError = std::max( normalError, simd_distance( r.normal.xyz, expected ) );
				}
				if ( type == 2 ) {
					auto expected = pillarPoint( v.n.xyz, v.uv, fingers.now, true );
					normalError = std::max( normalError, simd_distance( r.normal.xyz, expected ) );
				}
				require( std::isfinite( simd_length_squared( r.point ) + simd_length_squared( r.normal ) +
										simd_length_squared( r.prior ) ),
						 "Non-finite rendered state" );
				require( r.normal.w == v.uv.w && ( type == 12 || r.point.w > 0.f ) &&
							 fabsf( r.prior.w - 1.f ) < .0001f,
						 "Group, coverage or projection mismatch" );
				normalError = std::max( normalError, fabsf( simd_length( r.normal.xyz ) - 1.f ) );
				priorError = std::max( priorError, simd_distance( r.prior.xyz, cut ? p : old[i] ) );
				floor = std::min( floor, p.z );
				if ( frame )
					travel = std::max( travel, simd_distance( p, old[i] ) );
				old[i] = p;
				if ( ordinal == 0 || ordinal == 128 || ordinal == 175 || ordinal == 234 || landing || offer ||
					 ferry || i % 173 == 0 )
					error = std::max( error,
									  simd_distance( p, posed( v, a, fingers.now, locks.now, obj.joints ) ) );
			}
		if ( stills && frame == 0 )
			stills->push_back( sculpt( result, range, type == 12 ) );
		history.commit();
		drifts.commit();
		if ( type == 12 && ordinal == 270 ) {
			// Remove just the left upper canine. Its old end must disappear
			// while the new root seal becomes visible. Adjacent crowns stay.
			auto broken = obj;
			broken.joints.load.loss.x = broken.joints.load.loss.y = 1.f;
			auto split = bindFingers( a, prev.aim, broken.joints, prev.phase, true ).value();
			const auto* fracture = gpu.run( broken, split, locks );
			unsigned closed = 0, hidden = 0;
			for ( unsigned j = 0; j < range.size; ++j ) {
				const auto uv = sim.mesh.vertices[range.first + j].uv;
				const float visible = fracture[j].point.w;
				require( visible == kilnRetainedCm( uv, split.now ), "Kiln damaged contour mismatch" );
				if ( kilnSite( uv ) == 0 ) {
					closed += kilnSlice( uv ) == 2 && visible > 0;
					hidden += kilnSlice( uv ) == 1 && visible < 0;
				}
			}
			require( closed == 45 && hidden > 45, "Missing porcelain fracture face" );
		}
		if ( type == 23 && ( ordinal == 128 || ordinal == 175 || ordinal == 234 ) ) {
			auto loss = locks;
			loss.now = galleryRest( fingers.now );
			const auto* reset = gpu.run( obj, fingers, loss );
			for ( unsigned i = 0; i < range.size; ++i )
				if ( used[i] && sim.mesh.vertices[range.first + i].uv.y >= 1000.f )
					hairLost = std::max( hairLost, simd_distance( old[i], reset[i].point.xyz ) );
		}
		if ( ( type == 30 && ordinal == 340 ) || ( type == 3 && ordinal == 468 ) || ordinal == 73 ||
			 ordinal == 128 || ordinal == 175 || ordinal == 234 ) {
			// Deliberately keep links and remove load from the same GPU draw.
			obj.joints.load = {};
			fingers = bindFingers( a, prev.aim, obj.joints, prev.phase, true ).value();
			const auto* slack = gpu.run( obj, fingers, locks );
			for ( unsigned i = 0; i < range.size; ++i )
				if ( used[i] )
					offset = std::max( offset, simd_distance( old[i], slack[i].point.xyz ) );
		}
		++frames;
	}
	printf( "Actor %d %u vertices, %d poses. CPU %.7f prior %.7f floor %.4f displacement %.4f cm. Normal error "
			"%.6f missing load %.4f cm\n",
			type, range.size, frames, error, priorError, floor, travel, normalError, offset );
	fflush( stdout );
	if ( type == 2 )
		require( arrivals == int( target ), "Pillar receipt disagrees with target" );
	require( error < .002f, "GPU differs from independent point path" );
	require( priorError < .0005f, "Prior does not match submitted draw" );
	require( normalError < .002f, "Final normals have changed length" );
	require( travel > 2.f, "Rigid pose" );
	require( offset > .05f, "No detectable response to removing physiological state" );
	if ( type == 23 ) {
		printf( "Restoring the inert comb shifted the final hair by %.4f cm\n", hairLost );
		require( hairLost > .31f, "Inverted loose hair failed to react" );
	}
	if ( type == 30 ) {
		require( arrivals == 1, "Missing or repeated water return" );
		require( floor > -94.f && floor < -86.f, "Pole missed basin bed" );
	} else
		require( floor > -.25f, "Under pavement" );
}
void compare( Probe& gpu, Procession& sim, const std::string& tag ) {
	std::vector<Sculpture> all;
	for ( int type = 0; type < Procession::types; ++type ) {
		sim.review( type );
		sim.step( 0, Procession::reviewStart( type ) );
		const auto& a = sim.visible.front();
		Range range( sim.mesh, a );
		gpu.bind( sim.mesh, range );
		Object obj{};
		if ( type == 12 )
			obj.state.x = 2;
		bindActor( obj.joints, a, 0, true, a.phase, 0, a.aim, a.load );
		auto fingers = bindFingers( a, a.aim, obj.joints, a.phase, true ).value_or( FingerHistory{} );
		GallerySubmission drifts;
		const auto locks = type == 23 ? drifts.bind( sim, a, fingers, true, false ) : GalleryHistory{};
		all.push_back( sculpt( gpu.run( obj, fingers, locks ), range, type == 12 ) );
	}
	sheet( all, 6, false, .4f, "Saved/OrraMetal/Procession-" + tag + ".pgm" );
	sheet( all, 6, true, .4f, "Saved/OrraMetal/Shapes-" + tag + ".pgm" );
}
} // namespace
int main( int argc, const char* argv[] ) {
	@autoreleasepool {
		try {
			require( argc == 1 || argc == 2, "TissueTest [comparison-tag]" );
			std::string tag = argc == 1 ? "" : argv[1];
			require(
				tag.find_first_not_of( "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-" ) ==
					std::string::npos,
				"Invalid tag" );
			Probe gpu;
			Procession sim;
			sim.load();
			std::vector<Sculpture> stills;
			int failed = 0;
			constexpr int subjects[] = { 2, 3, 4, 12, 21, 22, 23, 30, 31 };
			for ( int type : subjects ) {
				try {
					check( gpu, sim, type, tag.empty() ? nullptr : &stills );
					if ( type == 2 )
						check( gpu, sim, type, nullptr, true );
				} catch ( const std::exception& ex ) {
					fprintf( stderr, "Actor %d: %s\n", type, ex.what() );
					++failed;
				}
			}
			if ( !tag.empty() )
				compare( gpu, sim, tag );
			if ( !tag.empty() && stills.size() == std::size( subjects ) ) {
				sheet( stills, 3, false, .38f, "Saved/OrraMetal/Whole-" + tag + ".pgm" );
				sheet( stills, 3, true, .38f, "Saved/OrraMetal/Outline-" + tag + ".pgm" );
			}
			return failed ? 1 : 0;
		} catch ( const std::exception& e ) {
			fprintf( stderr, "%s\n", e.what() );
			return 1;
		}
	}
}
