// The probe calls the renderer's complete ribbon edge on submitted poses.
// Vary the camera, density and cadence independently of the fixed step.
#import <Metal/Metal.h>
#include "SurfaceProbe.hpp"
#include "Groom.hpp"
#include "Graph/Generated/FibreProfile.hpp"
#include "StrandHistory.hpp"
#include "Observe.hpp"
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace {
using namespace orra;
void check( bool ok, const char* issue ) {
	if ( !ok )
		throw std::runtime_error( issue );
}
template <class Try> void rejects( Try test ) {
	try {
		test();
	} catch ( const std::exception& ) {
		return;
	}
	throw std::runtime_error( "Missing guide data went unnoticed" );
}
struct Edge {
	V4 clip, prior, tangent, color, attributes;
};

V3 normalized( V3 v ) {
	return v / std::sqrt( std::max( 1e-12f, simd_length_squared( v ) ) );
}
struct Projections {
	V3 axis;
	V4 clip[2];
	float weight, pixelsPerMm;
};
// Reference calculation deliberately expands the two kinds of constraint.
// It must not call poseFibre, whose dispatch is under test.
Projections project( const Pose& view, const float ( &radii )[8], RibbonMotion mode, const FibreKnot& knot,
					 float group, const TempleState& temple, std::span<const StrandFrame> frames,
					 unsigned link ) {
	const auto word = knot.dyeAndRoot;
	const auto arc = templeArcCm( word );
	const V3 rest{ knot.tangent[0], knot.tangent[1], knot.tangent[2] };
	V3 slope = rest;
	V3 p = followGuide( frames.data(), link, knot.p.xyz, slope );
	if ( mode == RibbonSupport ) {
		p = crownPoint( temple, temple.support, arc, p, slope, nellContactShape(), knot.p.w );
	} else if ( mode == RibbonFree ) {
		V3 t = rest;
		p = templePoint( temple, temple.support, templeBank( word ), arc, knot.p.xyz, t, fibreVariant( word ),
						 nellContactShape(), link != 0, p, slope, knot.p.w );
		slope = t;
	}
	Projections result;
	const auto head = simd_mul( view.model, view.bones[2] );
	const auto position = simd_mul( head, simd_make_float4( p, 1.f ) );
	result.axis = normalized( simd_mul( head, simd_make_float4( slope, 0.f ) ).xyz );
	const auto side = normalized( simd_cross( view.eyes.xyz - position.xyz, result.axis ) );
	const float z = simd_mul( view.clip, position ).w;
	const float r = knot.p.w * radii[unsigned( group )];
	const float extent = std::max( r, ( group == 1.f ? .94f : .68f ) * z / view.eyes.w );
	result.weight = r / extent;
	result.pixelsPerMm = .1f / std::max( .00001f, z / view.eyes.w );
	for ( int edge = 0; edge < 2; ++edge ) {
		const V3 offset = side * ( ( 2 * edge - 1 ) * extent );
		result.clip[edge] = simd_mul( view.clip, position + simd_make_float4( offset, 0.f ) );
	}
	return result;
}

struct Buffer {
	id<MTLBuffer> data = nil;
	template <class A> void upload( id<MTLDevice> gpu, const A& a ) {
		const auto bytes = sizeof( a.front() ) * a.size();
		if ( !data || data.length < bytes )
			data = [gpu newBufferWithLength:bytes options:MTLResourceStorageModeShared];
		check( data, "No room for test buffer" );
		std::memcpy( data.contents, a.data(), bytes );
	}
};

class Inspect {
public:
	SurfaceProbe mesh;
	Groom groom;
	void prepare() {
		groom.load( mesh.hero.mesh );
		check( groom.links.size() == groom.knots.size() && groom.study, "Missing live knots" );
		const auto last = groom.links.back();
		groom.links.pop_back();
		rejects( [&] { groom.validateLinks(); } );
		rejects( [&] { groom.crownDensity(); } );
		groom.links.push_back( last );
		const auto invalid = groom.links[0];
		groom.links[0] = ~0u;
		rejects( [&] { groom.validateLinks(); } );
		groom.links[0] = invalid;
		groom.validateLinks();
		rejects( [&] { field.lengths(); } );
		auto full = groom.crownDensity( true );
		auto missingArea = full;
		missingArea.pop_back();
		rejects( [&] {
			field.prepare( groom.knots, groom.temples, groom.crownDensity(), groom.links,
						   std::move( missingArea ) );
		} );
		field.prepare( groom.knots, groom.temples, groom.crownDensity(), groom.links, std::move( full ) );
		rejects( [&] { field.lengths(); } );
		rejects( [&] { field.sample( {} ); } );
		auto gpu = mesh.gpu;
		NSError* issue = nil;
		auto lib = [gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"]
									error:&issue];
		check( lib, "Missing ribbon library" );
		for ( unsigned i = 0; i < RibbonModes; ++i ) {
			auto constants = [MTLFunctionConstantValues new];
			[constants setConstantValue:&i type:MTLDataTypeUInt atIndex:0];
			auto fn = [lib newFunctionWithName:@"sampleFibre" constantValues:constants error:&issue];
			check( fn, issue ? issue.localizedDescription.UTF8String : "Missing Metal ribbon probe" );
			pipeline[i] = [gpu newComputePipelineStateWithFunction:fn error:&issue];
			check( pipeline[i], issue ? issue.localizedDescription.UTF8String : "Ribbon specialization" );
		}
		std::vector<FibreKnot> knots( groom.knots.size() );
		auto dyes = groom.pack( knots );
		size_t path = 0;
		unsigned code = 0, ordinary = 0, loose = 0;
		uint64_t fingerprint = 14695981039346656037ull;
		std::vector<bool> seen( groom.study->samples.size() );
		for ( unsigned i = 0; i < knots.size(); ++i ) {
			const auto key = groom.links[i];
			const unsigned word = knots[i].dyeAndRoot, bank = templeBank( word );
			const auto& source = groom.knots[i];
			if ( source.t.w == 0.f ) {
				code = groom.paths.at( path++ ).randomCode;
				if ( code ) {
					const bool scattered = source.d.w == 1.f;
					++( scattered ? loose : ordinary );
					fingerprint = ( fingerprint ^ ( code + 131072u * scattered ) ) * 1099511628211ull;
				}
			}
			const auto entry = dyes.at( fibreDye( word ) );
			check( simd_all( entry.xyz == source.d.xyz ) && unsigned( entry.w ) == unsigned( source.d.w ) &&
					   ( entry.w - source.d.w ) * 131072.f == float( code ),
				   "Pigment or random coordinate changed during packing" );
			const unsigned station = ( key >> 2 ) - 1;
			const bool first = key && !( key & 3u ) && !seen.at( station );
			if ( first )
				seen[station] = true;
			// Include every mobile station plus roots, subspans and loose ends.
			if ( !first && i % 179 && ( !( key & 3u ) || i % 83 ) && ( !( bank && bank != 8 ) || i % 23 ) )
				continue;
			const auto mode = bank == 0 ? RibbonRear : bank == 8 ? RibbonSupport : RibbonFree;
			const unsigned slot = unsigned( packed.size() );
			sets[mode].push_back( 2 * slot );
			sets[mode].push_back( 2 * slot + 1 );
			packed.push_back( knots[i] );
			keys.push_back( key );
			dye.push_back( groom.knots[i].d );
			coordinates.push_back( code );
			count[bank]++;
		}
		// Independent Q16 stream from the four exported Cycles objects.
		check( fingerprint == 0x77deee7e609731faull, "Altered ramp or scattered random samples" );
		check( path == groom.paths.size() && ordinary == 81415 && loose == 11227, "Lost Curves Info paths" );
		for ( auto n : count )
			check( n > 0, "Untested mode or curl" );
		for ( auto& set : sets )
			check( !set.empty(), "Empty sample band" );
		fixed[0].upload( gpu, packed );
		fixed[1].upload( gpu, dyes );
		fixed[2].upload( gpu, keys );
		std::vector<uint32_t> none( keys.size() );
		missing.upload( gpu, none );
		output = [gpu newBufferWithLength:2 * packed.size() * sizeof( Edge )
								  options:MTLResourceStorageModeShared];
		check( output, "No ribbon readback buffer" );
		std::printf( "Testing %zu of %zu active knots and %zu optical samples\n", packed.size(), knots.size(),
					 field.samples() );
	}
	void draw( const Rig& rig, unsigned tick, bool cut, bool omit = false ) {
		auto& v = mesh.view;
		if ( !omit ) {
			mesh.update( rig, tick, cut );
			temples.prev = cut ? rig.temple : temples.now;
			temples.now = rig.temple;
			history.update( rig.strandFrames(), cut );
			std::copy_n( v.radius, 8, v.priorRadius );
			for ( unsigned group = 0; group < 8; ++group )
				v.radius[group] = 1.f + .03125f * float( ( group + tick ) % 5 );
			v.now.eyes = { 80.f + float( tick % 23 ), 15.f, 159.f, 2800.f };
			// Pinhole with +Y right and +Z up, looking down -X.
			v.now.clip =
				M4{ { { 0, 0, 0, -1 }, { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { -15, -159, 2, v.now.eyes.x } } };
			if ( cut ) {
				v.prev = v.now;
				std::copy_n( v.radius, 8, v.priorRadius );
			}
			auto samples = mesh.read();
			check( std::isfinite( simd_length( samples[0].pos ) ), "Missing submitted skin" );
			auto grid = field.sample( temples.now, history.current() );
			std::vector<_Float16> loaded( grid.begin(), grid.end() );
			if ( tick >= 990 && tick <= 1180 ) {
				std::vector<StrandFrame> identity( history.current().size(), StrandFrame::identity() );
				auto before = field.lengths();
				std::vector<_Float16> carried( before.begin(), before.end() );
				auto still = field.sample( temples.now, identity );
				auto after = field.lengths();
				constexpr int layer = CrownSide * CrownSide;
				double sum = 0, lost = 0, total = 0;
				for ( unsigned k = 0; k < after.size(); k++ ) {
					auto live = float( carried[k] );
					check( live >= -.001f && std::isfinite( live ), "Invalid long hair density" );
					total += live;
					if ( float( k / layer + 1 ) * float( LengthsCm ) / CrownSide + LengthsBaseCm <
						 CrownBaseCm ) {
						sum += live;
						lost += std::abs( live - float( after[k] ) );
					}
				}
				check( total > 0. && sum > 0., "Missing long hair below the crown" );
				lowerFraction = std::max( lowerFraction, sum / total );
				lowerShift = std::max( lowerShift, lost / sum );
				double area = 0, changed = 0;
				for ( size_t i = 0; i < grid.size(); ++i ) {
					const double live = loaded[i], idle = still[i];
					check( live > -.001 && std::isfinite( live ), "Invalid optical area" );
					area += live;
					changed += std::abs( live - idle );
				}
				check( area > 0, "No optical area" );
				optical = std::max( optical, changed / area );
				grid = field.sample( temples.now, history.current() );
				check( !std::memcmp( field.lengths().data(), carried.data(), after.size_bytes() ),
					   "Long fibre replay changed" );
				check( !std::memcmp( grid.data(), loaded.data(), grid.size_bytes() ),
					   "Optical replay changed" );
			}
		}
		prior.upload( mesh.gpu, history.previous() );
		current.upload( mesh.gpu, history.current() );
		const bool loaded = crownActive( temples.now.support ) || crownActive( temples.prev.support );
		loadedPasses += loaded;
		for ( unsigned band = 0; band < RibbonModes; ++band )
			@autoreleasepool {
				auto mode = ( band == RibbonSupport && !loaded ) ? RibbonRear : RibbonMotion( band );
				auto& ids = sets[band];
				select.upload( mesh.gpu, ids );
				auto cmd = [mesh.queue commandBuffer];
				auto e = [cmd computeCommandEncoder];
				[e setComputePipelineState:pipeline[mode]];
				[e setBuffer:fixed[0].data offset:0 atIndex:0];
				[e setBytes:&v length:sizeof( v ) atIndex:1];
				[e setBuffer:fixed[1].data offset:0 atIndex:2];
				[e setBytes:static_cast<const TemplePose*>( &temples.now )
					 length:sizeof( TemplePose )
					atIndex:3];
				[e setBuffer:(omit ? missing.data : fixed[2].data) offset:0 atIndex:4];
				[e setBytes:static_cast<const TemplePose*>( &temples.prev )
					 length:sizeof( TemplePose )
					atIndex:5];
				[e setBytes:&temples.now.support length:sizeof( CrownPair ) atIndex:6];
				[e setBytes:&temples.prev.support length:sizeof( CrownPair ) atIndex:7];
				[e setBuffer:current.data offset:0 atIndex:8];
				[e setBuffer:prior.data offset:0 atIndex:9];
				[e setBuffer:select.data offset:0 atIndex:10];
				[e setBuffer:output offset:0 atIndex:11];
				[e dispatchThreads:MTLSizeMake( ids.size(), 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
				[e endEncoding];
				[cmd commit];
				[cmd waitUntilCompleted];
				check( cmd.status == MTLCommandBufferStatusCompleted,
					   cmd.error ? cmd.error.localizedDescription.UTF8String : "GPU readback" );
				const Edge* result = static_cast<const Edge*>( output.contents );
				for ( unsigned j = 0; j < ids.size(); j += 2 ) {
					const auto k = ids[j] / 2;
					const auto group = dye[k].w;
					auto a = project( v.now, v.radius, mode, packed[k], group, temples.now, history.current(),
									  keys[k] );
					auto b = project( v.prev, v.priorRadius, mode, packed[k], group, temples.prev,
									  history.previous(), keys[k] );
					for ( unsigned s = 0; s < 2; ++s ) {
						const Edge item = result[j + s];
						float d = simd_distance( item.clip, a.clip[s] );
						float old = simd_distance( item.prior, b.clip[s] );
						float axis = simd_distance( item.tangent.xyz, a.axis );
						check( std::isfinite( d + old + axis ) && simd_all( item.color.xyz == dye[k].xyz ),
							   "Lost site or pigment" );
						if ( omit ) {
							erased = std::max( erased, d );
							if ( !keys[k] )
								stationary = std::max( stationary, d );
							continue;
						}
						const auto code = coordinates[k];
						const auto optic = graph::FibreProfile::evaluate(
							{ a.pixelsPerMm, code ? float( code - 1 ) / 65535.f : .5f,
							  float( code && group == 1.f ) } );
						check( std::abs( item.tangent.w - optic.moment ) < .00001f &&
								   std::abs( item.attributes.z + optic.sigma ) < .00001f,
							   "Metal edge lost axial or radial response" );
						check( std::abs( item.attributes.x - a.weight ) < .0002f &&
								   item.attributes.y == ( s ? 1.f : -1.f ) &&
								   item.color.w == float( group == 1.f ),
							   "Lost radius, group or edge" );
						error = std::max( error, d );
						pastError = std::max( old, pastError );
						angular = std::max( angular, axis );
						edges++;
						if ( cut )
							check( simd_distance( item.clip, item.prior ) < .0001f, "Motion on cut" );
					}
				}
			}
	}
	void report() {
		std::printf( "Ribbon edges %zu max %.7f cm previous %.7f tangent %.7f stripped %.4f pinned %.7f "
					 "optical %.6f loaded %u\n",
					 edges, error, pastError, angular, erased, stationary, optical, loadedPasses );
		std::printf( "Outer optical area below crown %.7f relative guide displacement %.7f\n", lowerFraction,
					 lowerShift );
		check( lowerShift > 0., "Missing lower strand transport did not affect the optical volume" );
		check( loadedPasses && optical > .0001, "No pressure or shadow response" );
		check( error < .0006f && pastError < .0006f && angular < .0006f && stationary < .0006f,
			   "Guide attachment or edge mismatch" );
		check( erased > .2f, "Missing live guides undetected" );
	}

private:
	id<MTLComputePipelineState> pipeline[RibbonModes];
	id<MTLBuffer> output;
	Buffer select, current, prior, fixed[3], missing;
	std::vector<unsigned> sets[RibbonModes];
	std::vector<FibreKnot> packed;
	std::vector<V4> dye;
	std::vector<unsigned> keys, coordinates;
	unsigned count[10]{}, loadedPasses = 0;
	size_t edges = 0;
	float error = 0, pastError = 0, angular = 0, erased = 0, stationary = 0;
	double optical = 0, lowerFraction = 0, lowerShift = 0;
	StrandHistory history;
	TempleFrames temples{};
	CrownField field;
};

void run() {
	Inspect test;
	test.prepare();
	Rig rig;
	rig.attachStrands( test.groom.study );
	rig.attachEyes( test.mesh.study );
	rig.attachDress( test.mesh.hero.dress );
	rig.attachSettings( test.mesh.hero.settings );
	City town;
	town.stream( {} );
	Cast cast;
	test.draw( rig, 0, true );
	for ( unsigned tick = 1; tick <= 1430; ++tick ) {
		const bool travel = tick > 1200 && tick < 1350;
		rig.stepTick( travel ? V2{ .8f, -.6f } : V2{}, travel, town, cast, tick == 1270 );
		if ( tick == 4 || tick == 996 || tick == 1042 || tick == 1046 || tick == 1050 || tick == 1054 ||
			 tick == 1058 || tick == 1062 || tick == 1064 || tick == 1066 || tick == 1082 || tick == 1104 ||
			 tick == 1140 || tick == 1180 || tick == 1286 || tick == 1430 )
			test.draw( rig, tick, tick == 1058 );
		if ( tick == 1064 || tick == 1286 )
			test.draw( rig, tick, false, true );
	}
	test.report();
}
} // namespace
int main() {
	@autoreleasepool {
		try {
			run();
			return 0;
		} catch ( const std::exception& e ) {
			fprintf( stderr, "GuideTest: %s\n", e.what() );
			return 1;
		}
	}
}
