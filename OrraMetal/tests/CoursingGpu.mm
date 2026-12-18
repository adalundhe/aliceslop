#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <string>
#include <stdexcept>
#include "Game/Environment/Paviors.hpp"
#include "Game/Environment/Laid.h"
#include <chrono>
#include <map>
using namespace orra;
using namespace orra::street;
// Use individual submitted corners on opposite sides of a piece. A
// picture of a broken joint can pass a colour comparison on a flat road.
static bool surveyedCorners() {
	struct Span {
		float lo = 20, hi = -20;
		void add( float x ) {
			lo = std::min( lo, x );
			hi = std::max( hi, x );
		}
	};
	using Key = std::pair<unsigned, unsigned>;
	std::map<Key, Span> pieces;
	size_t samples = 0, protectedCount = 0, flat = 0, wrong = 0;
	unsigned wide = 0, narrow = 0, chamfer = 0, slant = 0;
	unsigned socketSeat = 0, socketFragment = 0, slumped = 0;
	unsigned positive = 0, negative = 0, exposed = 0, bed = 0, fork = 0, fine = 0, rubble = 0, road = 0,
			 bank = 0;
	float peak = 0, atMost = -100.f, atLeast = 100.f;
	for ( V2 block : { V2{ 0, 0 }, V2{ 10000, 0 }, V2{ -15000, 5000 }, V2{ -15000, -10000 }, V2{ 0, 5000 },
					   V2{ 5000, -15000 }, V2{ 10000, 15000 }, V2{ 35000, -50000 } } ) {
		for ( int j = -8; j <= 9; j += 1 )
			for ( int i = 12; i < 25; i += 1 ) {
				const V2 low = block + V2{ float( i ), float( j ) } * 50.f;
				paviors::visit( low, [&]( V3 a, V3 b, V3 c ) {
					for ( V3 vertex : { a, b, c } ) {
						const V2 p = low + vertex.xy;
						const auto s = course::at( p );
						const float old = course::height( profile( p ).heightCm, s.liftCm );
						const float z = vertex.z;
						++samples;
						if ( !std::isfinite( z ) || std::abs( z ) > 2.98001f )
							++wrong;
						if ( s.kind != course::Setts ) {
							++protectedCount;
							if ( z != old )
								++wrong;
							continue;
						}
						const auto stock = fabrication::lot( p, s ).stock;
						float pad = 1.f - course::ease( 336.f, 383.f, s.edge );
						float broad = course::displaced( old, pad * course::cambers( p ) );
						if ( stock == fabrication::Macadam || stock == fabrication::Asphalt ) {
							++flat;
							if ( std::abs( z - course::displaced( course::height( profile( p ).heightCm, 0.f ),
																  pad * course::cambers( p ) ) ) > 1.e-5f )
								++wrong;
							continue;
						}
						const auto cut = course::wear( s );
						const auto face = course::margin( s );
						if ( !( face.fill >= 0.f && face.fill <= 1.f && face.chip >= 0.f && face.chip <= 1.f &&
								face.radiusCm > 0 && face.halfGapCm >= 0 ) )
							++wrong;
						const float legacy = s.distCm - ( .29f + .19f * fabrication::grain( s.id, 8 ) );
						if ( std::abs( face.distanceCm - legacy ) > .00002f )
							++wrong;
						if ( face.distanceCm < -.16f && face.fill < .999f )
							++wrong;
						if ( face.distanceCm > .18f && face.fill > .001f )
							++wrong;
						if ( face.distanceCm < 0.f ) {
							wide += face.halfGapCm > 1.35f;
							narrow += face.halfGapCm < .36f;
						}
						chamfer += face.chip > .58f;
						slant += simd_reduce_max( simd_abs( face.negativeCm - face.positiveCm ) ) > 1.1f;
						const auto tracks = course::tracks( p );
						for ( float weight :
							  { cut.broken, cut.open, cut.fines, cut.rubble, tracks.contact, tracks.shoulder } )
							if ( !( weight >= 0.f && weight <= 1.f ) )
								++wrong;
						if ( !( cut.recessCm >= 0.f ) )
							++wrong;
						road += tracks.contact > .5f;
						bank += tracks.shoulder > .5f;
						if ( fabrication::missing( s ) ) {
							if ( stock != fabrication::Sand ||
								 std::abs( z - course::displaced( old, pad * ( course::cambers( p ) +
																			   course::bedLoss( s ) ) ) ) >
									 2e-5f )
								++wrong;
							const auto hole = course::socket( s );
							for ( float w : { hole.chip, hole.bank, hole.hollow } )
								if ( !( w >= 0.f && w <= 1.f ) )
									++wrong;
							if ( !( hole.depthCm > 0.f && hole.depthCm < 4.5f ) )
								++wrong;
							socketSeat += hole.hollow > .41f && hole.depthCm > 1.6f;
							socketFragment += hole.chip > .57f && hole.depthCm < 1.f;
							slumped += hole.bank > .66f;
							bed += s.joint < .01f;
							continue;
						}
						exposed += cut.open > .7f;
						rubble += cut.rubble > .27f;
						fine += cut.fines > .5f;
						fork += course::forkStrength( s.id ) > .38f && s.fracture > .5f &&
								course::spur( s.id, s.offsetCm.y ) > 1.5f;
						if ( s.joint > .15f || s.fracture > .25f || s.edge > 336.f )
							continue;
						const float offset = z - broad;
						pieces[{ s.address.first, s.address.second }].add( offset );
						positive += offset > 1.f;
						negative += offset < -.5f;
						atMost = std::max( atMost, offset );
						atLeast = std::min( atLeast, offset );
					}
				} );
			}
	}
	unsigned tipped = 0, still = 0;
	for ( const auto& entry : pieces ) {
		const float angle = entry.second.hi - entry.second.lo;
		peak = std::max( peak, angle );
		tipped += angle > 1.f;
		still += angle < .01f;
	}
	printf( "Corners %zu protected %zu bound %zu wrong %zu, uplift %u sunk %u over %.3f..%.3f cm, %u/%zu "
			"tipped, %u still, peak %.3f cm\n",
			samples, protectedCount, flat, wrong, positive, negative, atLeast, atMost, tipped, pieces.size(),
			still, peak );
	printf( "Joints open %u bedding %u split %u fines %u rubble %u ruts %u banks %u\n", exposed, bed, fork,
			fine, rubble, road, bank );
	printf( "Socket low %u remnant %u slipped %u\n", socketSeat, socketFragment, slumped );
	printf( "Signed gap wide %u narrow %u clipped %u unequal %u\n", wide, narrow, chamfer, slant );
	return !wrong && wide && narrow && chamfer && slant && socketSeat && socketFragment && slumped && exposed &&
		   bed && fork && fine && rubble && road && bank && flat && protectedCount && positive && negative &&
		   tipped && still;
}

// Follow the same piece across the sheared head joint, then cross the bed
// joint. Neighbouring courses have to meet from either side of a page.
static bool laidJoints() {
	float greatest = 0.f, smallest = 100.f, largest = 0.f;
	unsigned rightward = 0, leftward = 0;
	unsigned count = 0, wider = 0, narrower = 0, rakeLeft = 0, rakeRight = 0, bendRight = 0, bendLeft = 0;
	for ( V2 page : { V2{ 0, 0 }, V2{ -15000, 5000 }, V2{ 35000, -50000 }, V2{ -10000, -10000 } } ) {
		for ( bool swap : { true, false } ) {
			auto axial = [&]( float along, float across ) {
				return swap ? V2{ across, along } : V2{ along, across };
			};
			for ( int j = -184; j <= 184; j++ ) {
				if ( std::abs( j ) < 34 )
					continue;
				for ( int i = -12; i <= 12; ++i ) {
					auto s = course::at( page + axial( float( i ) * 25.f, float( j ) * 12.5f ) );
					if ( s.kind != course::Setts || s.swap != swap )
						return false;
					V2 p = s.centreCm;
					const auto first = course::at( p + axial( 0.f, -3.f ) ),
							   last = course::at( p + axial( 0.f, 3.f ) );
					for ( auto side : { first, last } ) {
						if ( side.address.first != s.address.first || side.address.second != s.address.second ||
							 simd_length( side.centreCm - p ) > .002f )
							return false;
					}
					count++;
					wider += s.spanCm.y > 12.5f;
					narrower += s.spanCm.y < 12.5f;
					rakeLeft += last.offsetCm.x < first.offsetCm.x;
					rakeRight += last.offsetCm.x > first.offsetCm.x;
					// Compare the very same edge, at both ends of the stone.
					const auto centre = course::at( p );
					if ( centre.id != s.id )
						return false;
					for ( float slide : { -2.f, 0.f, 2.f } ) {
						const auto q = p + axial( slide, 0.f );
						const auto low = course::at( q );
						if ( low.id != s.id )
							return false;
						const float toEdge = .5f * low.spanCm.y - low.offsetCm.y;
						const V2 over = q + axial( 0.f, toEdge + .03125f );
						const auto plus = course::at( over );
						const float gap = ( swap ? over.x - q.x : over.y - q.y ) - toEdge -
										  ( .5f * plus.spanCm.y + plus.offsetCm.y );
						greatest = std::max( greatest, std::abs( gap ) );
						smallest = std::min( smallest, low.spanCm.y );
						largest = std::max( largest, low.spanCm.y );
						if ( plus.id == low.id || !( std::abs( gap ) <= .002f && plus.spanCm.y > 0.f ) ) {
							printf( "gap %.9g at %.6g %.6g\n", gap, q.x, q.y );
							return false;
						}
						if ( slide > 0 ) {
							const float wander = toEdge - ( .5f * centre.spanCm.y - centre.offsetCm.y );
							rightward += wander > .04f;
							leftward += wander < -.04f;
						}
					}
					if ( course::unit( s.id, 67 ) > .775f ) {
						const float slope = course::fissure( s.id, s.spanCm.x, 3.f ) -
											course::fissure( s.id, s.spanCm.x, -3.f );
						bendLeft += slope < 0;
						bendRight += slope > 0;
					}
				}
			}
		}
	}
	printf( "Joints %u wider/narrower %u/%u rake %u/%u split %u/%u\n", count, wider, narrower, rakeLeft,
			rakeRight, bendLeft, bendRight );
	printf( "Measured width %.6g..%.6g cm, shared boundary error %.9g cm drift both directions %u %u\n",
			smallest, largest, greatest, leftward, rightward );
	return leftward && rightward && count && wider && narrower && rakeLeft && rakeRight && bendLeft &&
		   bendRight;
}

// A shared nominal boundary must still leave a real aperture. Sample
// both sides of each head and flank. Count narrow through wide outcomes
// separately from corners, worn ends and complete losses. These widths
// describe the edge mask, while surveyedCorners checks actual relief.
static bool jointMouths() {
	unsigned across[2] = {}, varied[2] = {}, crooked[2] = {};
	unsigned tight[2] = {}, open[2] = {}, damaged = 0, control = 0;
	for ( V2 origin :
		  { V2{ 0, 0 }, V2{ -15000, 5000 }, V2{ 10000, 0 }, V2{ 10000, 15000 }, V2{ 5000, -15000 } } ) {
		for ( int streetAxis : { 0, 1 } ) {
			const V2 run = streetAxis ? V2{ 1, 0 } : V2{ 0, 1 }, lateral = run.yx;
			for ( int y = 17; y < 67; ++y )
				for ( int x = -9; x <= 9; ++x ) {
					const V2 p = origin + float( y ) * 31.f * run + float( x ) * 26.f * lateral;
					const auto s = course::at( p );
					const auto stock = fabrication::lot( p, s ).stock;
					if ( s.kind != course::Setts || s.swap != bool( streetAxis ) )
						return false;
					if ( stock == fabrication::Macadam || stock == fabrication::Asphalt ) {
						// Removing the continuous surface must produce a difference.
						const float z = profile( p ).heightCm;
						const float expected =
							course::displaced( course::height( z, 0.f ), course::cambers( p ) );
						if ( std::abs( surface( p ) - expected ) > .00002f )
							return false;
						control +=
							std::abs( course::displaced( course::height( z, s.liftCm ), course::cambers( p ) ) -
									  expected ) > .1f;
						continue;
					}
					const auto a = course::at( s.centreCm );
					if ( a.id != s.id || fabrication::missing( a ) )
						continue;
					for ( int side : { 0, 1 } ) {
						const V2 along = side ? run : lateral, acrossFace = side ? lateral : run;
						const auto first = course::at( s.centreCm - 2.f * acrossFace );
						const auto last = course::at( s.centreCm + 2.f * acrossFace );
						if ( first.id != s.id || last.id != s.id )
							continue;
						varied[side] += std::abs( course::margin( first ).positiveCm[side] -
												  course::margin( last ).positiveCm[side] ) > .16f;
						const V2 seam = s.centreCm + along * ( .5f * a.spanCm[side] - a.offsetCm[side] );
						const auto before = course::at( seam - .0625f * along ),
								   after = course::at( seam + .0625f * along );
						if ( before.id != a.id || after.id == a.id )
							continue;
						const auto b = course::margin( before ), c = course::margin( after );
						if ( !( b.distanceCm < 0.f && c.distanceCm < 0.f ) )
							return false;
						const float width = b.positiveCm[side] + c.negativeCm[side];
						if ( !( width > 0.f ) )
							return false;
						across[side]++;
						tight[side] += width < 1.f;
						open[side] += width > 2.f;
						damaged += b.chip > 0.f || c.chip > 0.f;
						crooked[side] += std::abs( b.positiveCm[side] - c.negativeCm[side] ) > .4f;
					}
				}
		}
	}
	for ( int i = 0; i < 2; i++ ) {
		printf( "Apertures axis %d n%u <1cm %u >2cm %u wedge %u unequal %u\n", i, across[i], tight[i], open[i],
				varied[i], crooked[i] );
		if ( !tight[i] || !open[i] || !varied[i] || !crooked[i] )
			return false;
	}
	printf( "Broken arrises %u buried shoulders rejected %u\n", damaged, control );
	return damaged && control;
}

int main() {
	if ( !jointMouths() )
		return 10;
	if ( !laidJoints() )
		return 9;
	if ( !surveyedCorners() )
		return 8;
	@autoreleasepool {
		std::string source;
		for ( auto* file : { "OrraMetal/Game/City/StreetBed.h", "OrraMetal/Game/Environment/Fabrication.h",
							 "OrraMetal/Environment/Coursing.h", "OrraMetal/Game/Environment/Laid.h" } ) {
			std::ifstream input( file );
			if ( !input )
				return 2;
			for ( std::string line; std::getline( input, line ); ) {
				if ( line != "#pragma once" )
					source += line + "\n";
			}
		}
		source += R"END(
    using namespace metal;
    kernel void census(device const float2* points[[buffer(0)]],device float4* drawn[[buffer(1)]],device uint4* marks[[buffer(2)]],device float4* recess[[buffer(3)]], device float4* wheels[[buffer(4)]],device float4* cutFace[[buffer(5)]],uint i[[thread_position_in_grid]]){
        auto s=orra::street::course::at(points[i]);
        auto site=orra::fabrication::lot(points[i],s);
        const auto cut=orra::street::course::wear(s);
        const auto paths=orra::street::course::tracks(points[i]);
        const auto edge=orra::street::course::margin(s);
        cutFace[i]=float4(edge.distanceCm,edge.halfGapCm,edge.radiusCm,edge.fill);
        recess[i]=float4(cut.broken,cut.open,cut.fines,cut.rubble);
        if(orra::fabrication::missing(s)) { const auto u=orra::street::course::socket(s);recess[i]=float4(u.chip,u.bank,u.hollow,u.depthCm); }
        wheels[i]=float4(paths.contact,paths.shoulder,paths.displacementCm,cut.recessCm);
        marks[i]=uint4(site.stock,site.fines,s.id,s.grain);
        drawn[i]=float4(orra::street::surface(points[i]),s.joint,s.fracture,as_type<float>(s.id));
    })END";
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		NSError* err = nil;
		float lo = 1.e7f, hi = -1.e7f;
		int outside = 0;
		std::vector<V2> points;
		for ( int r = 0; r < 6; r++ ) {
			const V2 sites[] = { { 0, 0 },		  { 560, -424 },	 { 1849, 412 },
								 { -2500, 2500 }, { 10000, -10000 }, { -569300, 644700 } };
			for ( int j = -330; j <= 330; ++j )
				for ( int i = -500; i < 500; ++i ) {
					V2 p = sites[r] + V2{ float( i ), float( j ) } * V2{ .723f, .859f };
					if ( ( i & 7 ) == 0 && ( j & 1 ) == 0 )
						points.push_back( p );
					float h = surface( p );
					lo = std::min( lo, h );
					hi = std::max( hi, h );
					outside += !( h >= -3.f && h <= 3.f );
				}
		}
		for ( unsigned i = 0; i < 2000000; ++i ) {
			V2 p = V2{ course::unit( i, 9 ) - .5f, course::unit( i, 7 ) - .5f } * 1800000.f;
			if ( !( i % 32 ) )
				points.push_back( p );
			float h = surface( p );
			lo = std::min( lo, h );
			hi = std::max( hi, h );
			outside += !( h >= -3.f && h <= 3.f );
		}
		printf( "range = %.8f,%.8f cm, %d violations of 3cm, invert %.6f paired %.6f\n", lo, hi, outside,
				surface( V2{ 564, 411 } ), surface( V2{ 1852, 411 } ) );
		size_t faces = 0, pages = 0;
		float worstArea = 0;
		unsigned badCells = 0;
		for ( int row = -52; row <= 52; row++ )
			for ( int col = -52; col <= 52; col++ ) {
				V2 low = V2{ float( col ), float( row ) } * 50.f;
				double area = 0.;
				paviors::visit( low, [&]( V3 a, V3 b, V3 c ) {
					float d = paviors::cut::wedge( a, b, c );
					if ( !( d > 0 && std::isfinite( a.z + b.z + c.z ) ) )
						++badCells;
					area += .5 * d;
					++faces;
				} );
				++pages;
				worstArea = std::max( worstArea, float( std::abs( area - 2500. ) ) );
			}
		printf( "sheets %zu faces %zu count/page %.4f bad %u area error %.7f cm^2\n", pages, faces,
				faces / double( pages ), badCells, worstArea );
		for ( float x : { 564.f, 1852.f } ) {
			auto z = [&]( float y ) { return paviors::bed( V2{ x, y } ); };
			if ( std::abs( z( 411.f ) + 2.3f ) > .015f || z( 443.f ) < z( 438.f ) + 2.3f )
				return 4;
		}
		if ( badCells || worstArea > 0 )
			return 5;
		float high = 0;
		unsigned nMiss = 0, nBad = 0, probe = 0;
		for ( int i = 0; i < 4000; i++ ) {
			V2 p = points[( i * 731 ) % points.size()];
			if ( i % 4 < 2 )
				p = V2{ 125.f, 300.f } + V2{ float( i % 51 ), float( i % 47 ) };
			if ( i % 8 == 3 )
				p = V2{ float( i % 39 ) * 1.25f, float( i % 39 ) * 1.25f };
			if ( i % 8 == 7 )
				p = V2{ 1.2f, 3.14f } + V2{ float( i % 71 ) * 1.33f, float( i % 19 ) * 1.52f };
			V2 low = paviors::origin( p ), q = p - low;
			V3 here{ q.x, q.y, 0 };
			float z = paviors::bed( p );
			bool seen = false;
			paviors::visit( low, [&]( V3 a, V3 b, V3 c ) {
				const float x = paviors::cut::wedge( a, b, here ), y = paviors::cut::wedge( b, c, here ),
							w = paviors::cut::wedge( c, a, here );
				if ( x < 0 || y < 0 || w < 0 )
					return;
				float h = ( c.z * x + a.z * y + b.z * w ) / ( x + y + w );
				if ( !( std::abs( h - z ) < .0005f ) ) {
					++nBad;
					if ( nBad < 3 )
						printf( "GAP %.8f %.8f %.8f %.8f\n", p.x, p.y, z, h );
				}
				high = std::max( high, std::abs( h - z ) );
				seen = true;
				++probe;
			} );
			if ( !seen )
				nMiss++;
		}
		auto start = std::chrono::steady_clock::now();
		double sum = 0;
		for ( auto p : points )
			sum += paviors::bed( p );
		printf( "n%u missed %u wrong %u max %.7g cm, %g ns/lookup sum %g\n", probe, nMiss, nBad, high,
				std::chrono::duration<double>( std::chrono::steady_clock::now() - start ).count() * 1e9 /
					points.size(),
				sum );
		if ( nMiss || nBad || !std::isfinite( sum ) )
			return 6;
		for ( int j = -80; j <= 80; j++ )
			for ( int i = 0; i < 30; i++ ) {
				for ( float cut :
					  { 0.f, 12.5f, 383.f, 402.f, 411.f, 421.f, 440.f, 458.f, 568.f, 623.f, 733.f, 2500.f } ) {
					float x = 5000.f * j - 5 * i + 183.f;
					float y = -5000.f * j + cut;
					for ( float v : { std::nextafter( y, -INFINITY ), y, std::nextafter( y, INFINITY ) } ) {
						points.push_back( V2{ x * 1.003f, v } );
						points.push_back( V2{ v, x * .9961f } );
					}
				}
			}
		for ( int mode = 0; mode < 3; mode++ ) {
			MTLCompileOptions* settings = [[MTLCompileOptions alloc] init];
			settings.mathMode = (MTLMathMode)mode;
			auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()]
										 options:settings
										   error:&err];
			if ( !lib ) {
				fprintf( stderr, "%s\n", err.localizedDescription.UTF8String );
				return 2;
			}
			auto run = [gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"census"] error:&err];
			if ( !run ) {
				fprintf( stderr, "%s\n", err.localizedDescription.UTF8String );
				return 2;
			}
			auto read = [gpu newBufferWithBytes:points.data()
										 length:points.size() * sizeof( V2 )
										options:MTLResourceStorageModeShared];
			auto write = [gpu newBufferWithLength:points.size() * sizeof( V4 )
										  options:MTLResourceStorageModeShared];
			auto marks = [gpu newBufferWithLength:points.size() * sizeof( simd_uint4 )
										  options:MTLResourceStorageModeShared];
			auto recess = [gpu newBufferWithLength:points.size() * sizeof( V4 )
										   options:MTLResourceStorageModeShared];
			auto cutFace = [gpu newBufferWithLength:points.size() * sizeof( V4 )
											options:MTLResourceStorageModeShared];
			auto wheels = [gpu newBufferWithLength:points.size() * sizeof( V4 )
										   options:MTLResourceStorageModeShared];
			auto cb = [queue commandBuffer];
			auto enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:run];
			[enc setBuffer:marks offset:0 atIndex:2];
			[enc setBuffer:read offset:0 atIndex:0];
			[enc setBuffer:write offset:0 atIndex:1];
			[enc setBuffer:recess offset:0 atIndex:3];
			[enc setBuffer:wheels offset:0 atIndex:4];
			[enc setBuffer:cutFace offset:0 atIndex:5];
			[enc dispatchThreads:MTLSizeMake( points.size(), 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			if ( cb.status != MTLCommandBufferStatusCompleted )
				return 3;
			const V4* result = static_cast<V4*>( write.contents );
			const auto ids = static_cast<const simd_uint4*>( marks.contents );
			size_t wrong = 0;
			size_t coarse = 0, bad = 0, cracks = 0, identity = 0;
			float maxD = 0, maxC = 0, maxR = 0;
			V2 worst = { 0, 0 };
			for ( size_t i = 0; i < points.size(); i++ ) {
				const V2 p = points[i];
				const auto s = course::at( p );
				const V4 t = result[i];
				const auto cut = course::wear( s );
				const auto wheel = course::tracks( p );
				V4 recessRef = { cut.broken, cut.open, cut.fines, cut.rubble };
				if ( fabrication::missing( s ) ) {
					const auto u = course::socket( s );
					recessRef = V4{ u.chip, u.bank, u.hollow, u.depthCm };
				}
				const V4 da = simd_abs( static_cast<const V4*>( recess.contents )[i] - recessRef );
				const V4 db =
					simd_abs( static_cast<const V4*>( wheels.contents )[i] -
							  V4{ wheel.contact, wheel.shoulder, wheel.displacementCm, cut.recessCm } );
				const auto edge = course::margin( s );
				const V4 dc = simd_abs( static_cast<const V4*>( cutFace.contents )[i] -
										V4{ edge.distanceCm, edge.halfGapCm, edge.radiusCm, edge.fill } );
				const float disparity =
					std::max( { simd_reduce_max( da ), simd_reduce_max( db ), simd_reduce_max( dc ) } );
				if ( !( disparity < .001f ) ) {
					if ( wrong < 3 )
						printf( "wear %.8g %.8g difference %.8g\n", p.x, p.y, disparity );
					++wrong;
				}
				maxR = std::max( maxR, disparity );
				auto mat = orra::fabrication::lot( p, s );
				if ( ids[i].x != mat.stock || ids[i].y != mat.fines || ids[i].w != s.grain ) {
					if ( wrong < 3 )
						printf( "MAT %.10g %.10g %u %u -> %u %u id %08x %08x\n", p.x, p.y, mat.stock, mat.fines,
								ids[i].x, ids[i].y, s.id, ids[i].z );
					wrong++;
				}
				if ( ids[i].z != s.id ) {
					if ( identity < 4 )
						printf( "DIFF %08x vs %08x %.9f %.9f\n", s.id, ids[i].z, p.x, p.y );
					++identity;
				}
				float d = std::abs( t.x - surface( p ) );
				bad += !( d <= .0001f );
				coarse += !( d < .01f );
				float e = std::abs( t.z - s.fracture );
				if ( e > .001f && cracks < 3 )
					printf( "frac %.9f %.9f expected %.8f actual %.8f dxdy %.6f %.6f\n", p.x, p.y, s.fracture,
							t.z, s.offsetCm.x, s.offsetCm.y );
				cracks += !( e < .01f );
				maxC = std::max( maxC, e );
				if ( d > maxD ) {
					maxD = d;
					worst = p;
				}
			}
			printf( "material mismatch %zu peak wear difference %.9g\n", wrong, maxR );
			printf( "mode %d n%zu worst %gcm at %.8f %.8f near %zu far %zu keys %zu cracks %zu maxC %g\n", mode,
					points.size(), maxD, worst.x, worst.y, bad, coarse, identity, cracks, maxC );
			if ( identity || wrong || coarse || cracks || maxD > .0005f || maxC > .001f )
				return 7;
		}
		return outside ? 1 : 0;
	}
}
