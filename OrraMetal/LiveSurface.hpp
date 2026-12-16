#pragma once
#include "Nell.hpp"
#include "FacialSurface.hpp"
#include "TrimAnchor.h"
#include "LidContact.h"
#include "Combat/ReceivingSkin.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <unordered_map>
#include <type_traits>

#import <Metal/Metal.h>
namespace orra {
// Pose queries must sample the same immutable fields as the compute
// pass. Retain both Metal allocations after releasing upload vectors.
inline auto bindReceivingSkin( const Nell& hero, id<MTLBuffer> take, id<MTLBuffer> fields ) {
	auto data = []<class T>( id<MTLBuffer> buffer, const std::vector<T>& source ) {
		if ( !buffer || buffer.storageMode != MTLStorageModeShared || !buffer.contents ||
			 source.empty() || buffer.length != source.size() * sizeof( T ) )
			throw std::runtime_error( "Unreadable or incomplete contact data" );
		return std::shared_ptr<const T>( static_cast<const T*>( buffer.contents ),
										 [owner = buffer]( const T* ) { (void)owner; } );
	};
	return combat::ReceivingSkin::fit( hero, data( take, hero.samples ), data( fields, hero.fields ) );
}

// One ring per actual animated site. The same position can be split
// across UVs, pigments and seams. Match the animation row as well as
// the position so the two margins never weld at closure.
struct SurfaceFan {
	struct Row {
		V4 rest;
		uint32_t site, first, count, material;
	};
	struct Pair {
		uint32_t a, b;
	};
	static_assert( sizeof( Row ) == 32 && sizeof( Pair ) == 8 );
	std::vector<Row> rows;
	std::vector<Pair> edges;
	explicit SurfaceFan( const Nell& hero ) {
		auto& m = hero.mesh;
		if ( m.vertices.size() != hero.faceMap.size() || m.indices.empty() )
			throw std::runtime_error( "Pose topology must precede GPU upload" );
		using Key = std::array<uint32_t, 5>;
		struct Hash {
			size_t operator()( const Key& k ) const {
				size_t v = 0;
				for ( auto word : k )
					v = ( v ^ word ) * 1099511628211ull;
				return v;
			}
		};
		std::unordered_map<Key, unsigned, Hash> sites;
		std::vector<unsigned> cluster( m.vertices.size(), UINT32_MAX );
		if ( !hero.dress || hero.dress->pins.empty() )
			throw std::logic_error( "Missing ORR2 cloth pins" );
		hero.dress->validate( m );
		std::vector<unsigned> cloth( m.vertices.size() );
		for ( const auto& pin : hero.dress->pins ) {
			if ( cloth.at( pin.site ) )
				throw std::runtime_error( "Duplicate garment influence" );
			cloth[pin.site] = pin.tap( 0 ) + 1;
		}
		for ( unsigned i = 0; i < m.vertices.size(); ++i ) {
			auto& v = m.vertices[i];
			if ( !cloth[i] && ( ( v.uv.w != 4 && !( v.uv.w < 0 && v.p.w == 11 ) ) ||
								( v.p.w != 11 && v.p.w != 13 && v.p.w != 14 && v.p.w != 15 ) ) )
				continue;
			const auto bits = []( float x ) { return std::bit_cast<uint32_t>( x + 0.f ); };
			Key key{ bits( v.p.x ), bits( v.p.y ), bits( v.p.z ), bits( v.uv.z ),
					 cloth[i] ? 0x80000000u | cloth[i] : hero.faceMap[i] };
			cluster[i] = sites.try_emplace( key, unsigned( sites.size() ) ).first->second;
		}
		std::vector<unsigned> offsets( sites.size() + 1 );
		for ( auto id : m.indices )
			if ( cluster[id] != UINT32_MAX )
				++offsets[cluster[id] + 1];
		for ( size_t i = 1; i < offsets.size(); ++i )
			offsets[i] += offsets[i - 1];
		std::vector<Pair> fan( offsets.back() );
		auto cursor = offsets;
		for ( size_t i = 0; i < m.indices.size(); i += 3 ) {
			for ( int j = 0; j < 3; ++j ) {
				auto k = cluster[m.indices[i + j]];
				if ( k != UINT32_MAX ) {
					fan[cursor[k]++] = { m.indices[i + ( j + 1 ) % 3], m.indices[i + ( j + 2 ) % 3] };
				}
			}
		}
		// Orient a triangle once with the authored normal. A thin lash
		// can have two opposite sides at an identical rest position.
		unsigned lidSites = 0;
		for ( unsigned i = 0; i < m.vertices.size(); ++i ) {
			const auto k = cluster[i];
			if ( k == UINT32_MAX )
				continue;
			const auto& v = m.vertices[i];
			V3 sum{};
			V3 axis = v.n.xyz;
			if ( cloth[i] && ( v.uv.w == 1 || v.uv.w == 2 ) ) {
				// A thin return can meet a broad panel at a shared site. Each
				// split keeps its own authored normal. Rotate them through a
				// common carrier determined by the largest incident rest face.
				V3 support{};
				for ( auto j = offsets[k]; j < offsets[k + 1]; ++j ) {
					auto t = fan[j];
					auto a = simd_cross( m.vertices[t.a].p.xyz - v.p.xyz, m.vertices[t.b].p.xyz - v.p.xyz );
					if ( simd_length_squared( a ) > simd_length_squared( support ) )
						support = a;
				}
				axis = support;
			}
			const auto start = unsigned( edges.size() );
			for ( auto j = offsets[k]; j < offsets[k + 1]; ++j ) {
				auto t = fan[j];
				auto area = simd_cross( m.vertices[t.a].p.xyz - v.p.xyz, m.vertices[t.b].p.xyz - v.p.xyz );
				if ( simd_length_squared( area ) < 1.e-22f )
					continue;
				if ( simd_dot( area, axis ) < 0.f ) {
					area = -area;
					std::swap( t.a, t.b );
				}
				sum += area;
				edges.push_back( t );
			}
			const auto span = simd_length( sum );
			if ( span < 1.e-10f )
				continue;
			rows.push_back( { simd_make_float4( sum / span, span ), i, start, unsigned( edges.size() ) - start,
							  unsigned( v.p.w ) } );
			if ( v.p.w == 11 && v.p.x > 5 && std::abs( v.p.z - 155 ) < .8f &&
				 std::abs( std::abs( v.p.y ) - 3.f ) < 1.2f )
				++lidSites;
		}
		if ( rows.size() < 100000 || edges.size() < 400000 || lidSites < 100 )
			throw std::runtime_error( "Missing posed portrait topology" );
	}
};
struct LiveSurface {
	id<MTLComputePipelineState> solve, settle, dress, attach, sew;
	id<MTLBuffer> fibrePins;
	id<MTLBuffer> furrowSupport, furrowShift;
	id<MTLComputePipelineState> measureFurrow, moveFurrow;
	size_t furrowCount = 0;
	size_t fibreCount = 0;
	id<MTLBuffer> dressPins, ties, copies, bridges, bridgeIndex;
 size_t tieCount=0;
	size_t dressCount = 0, frameSize = 0;
	id<MTLBuffer> field[3];
	dispatch_semaphore_t ready[3];
	mutable unsigned staging = 0;
	id<MTLBuffer> solved, rows, pairs;
	id<MTLComputePipelineState> articulate, gather;
	id<MTLBuffer> handMap, handFields, handLines, handRaw, handPaint;
	struct Range {
		unsigned first, skin;
	} range{};
	size_t handCount = 0;
	size_t vertices = 0, rowCount = 0;
    size_t ornamentCount=0;
    id<MTLBuffer> anchors;
    id<MTLComputePipelineState> fitOrnaments;
	void setup( id<MTLDevice> gpu, id<MTLLibrary> library, const Nell& h, bool shared = false,
				const ReliefSet& relief = {} ) {
		const SurfaceFan fan( h );
		vertices = h.mesh.vertices.size();
		rowCount = fan.rows.size();
		auto pipeline = [&]( NSString* name ) {
			NSError* err = nil;
			auto f = [library newFunctionWithName:name];
			if ( !f )
				throw std::runtime_error( "Missing Nell pose kernel" );
			auto pass = [gpu newComputePipelineStateWithFunction:f error:&err];
			if ( !pass )
				throw std::runtime_error( err ? err.localizedDescription.UTF8String
											  : "Invalid Nell pose kernel" );
			return pass;
		};
		solve = pipeline( @"solveNell" );
		settle = pipeline( @"settlePortrait" );
		articulate = pipeline( @"solveGloves" );
		gather = pipeline( @"gatherKnuckles" );
		range = { h.hands.first, unsigned( h.hands.skin.size() ) };
		handCount = h.hands.bind.size();
		if ( !range.first || !range.skin || range.first + handCount != vertices ||
			 range.skin != h.hands.paint.size() || range.skin >= handCount )
			throw std::runtime_error( "Incomplete articulated hand range" );
		auto data = [&]( const auto& rows, NSString* label ) {
			if ( rows.empty() )
				throw std::runtime_error( "Missing glove binding" );
			auto b = [gpu newBufferWithBytes:rows.data()
									  length:rows.size() * sizeof( rows.front() )
									 options:MTLResourceStorageModeShared];
			if ( !b )
				throw std::runtime_error( "Glove binding allocation" );
			b.label = label;
			return b;
		};
		h.labial.validate( h.mesh );
		furrowCount = h.labial.rows.size();
		furrowSupport = data( h.labial.rows, @"Transverse lip tissue gauges" );
		furrowShift =
			[gpu newBufferWithLength:furrowCount * 2 * sizeof( V3 ) options:MTLResourceStorageModePrivate];
		if ( !furrowShift )
			throw std::runtime_error( "Missing posed lip histories" );
		furrowShift.label = @"Current and preceding furrow response";
		measureFurrow = pipeline( @"measureTissue" );
		moveFurrow = pipeline( @"moveTissue" );
		relief.validate( vertices );
		ornamentCount = relief.principal.size();
		if ( ornamentCount ) {
			const auto baseBytes = ornamentCount * sizeof( ReliefMount );
			const auto extraBytes = relief.adjoining.size() * sizeof( ReliefMount );
			anchors = [gpu newBufferWithLength:baseBytes + extraBytes options:MTLResourceStorageModeShared];
			if ( !anchors )
				throw std::runtime_error( "Cannot allocate fitted ornament charts" );
			anchors.label = @"Collar lace and earring frames";
			auto* records = static_cast<ReliefMount*>( anchors.contents );
			std::memcpy( records, relief.principal.data(), baseBytes );
			if ( extraBytes )
				std::memcpy( records + ornamentCount, relief.adjoining.data(), extraBytes );
			fitOrnaments = pipeline( @"fitOrnaments" );
		}
		attach = pipeline( @"mountFibres" );
		const auto pins = mountBrows( h.mesh );
		fibrePins = data( pins, @"Fitted brow roots" );
		fibreCount = pins.size();
		fprintf( stderr, "Brow bindings %zu sites, %zu bytes\n", fibreCount, size_t( fibrePins.length ) );
		dress = pipeline( @"cutCloth" );
        sew=pipeline(@"sewTrim");
        ties=data(h.dress->ties.rows, @"Fitted stitch supports");
        copies=data(h.dress->ties.copies,@"Stitch chart copies");
        bridgeIndex=data(h.dress->ties.bridgeIndex,@"Raised span index");
        bridges=data(h.dress->ties.bridges,@"Raised span supports");
        tieCount=h.dress->ties.rows.size();
        fprintf(stderr,"Sewn trim %zu ties, %zu vertices, %zu bytes\n",tieCount,h.dress->ties.copies.size(),size_t(ties.length+copies.length+bridges.length+bridgeIndex.length));
		dressPins = data( h.dress->pins, @"Nell material and seam weights" );
		dressCount = h.dress->pins.size();
		frameSize = h.dress->panel.guide.size() * sizeof( ClothFrames::Pair );
		for ( int i = 0; i < 3; i++ ) {
			ready[i] = dispatch_semaphore_create( 1 );
			field[i] = [gpu newBufferWithLength:frameSize options:MTLResourceStorageModeShared];
			if ( !field[i] || !ready[i] )
				throw std::runtime_error( "Cloth upload reservation" );
			field[i].label = @"Nell fabric histories";
		}
		handMap = data( h.hands.bind, @"NG01 fitted corner weights" );
		handFields = data( h.hands.fields, @"NG01 shape and normal fields" );
		handLines = data( h.hands.skin, @"NF01 signed groove profiles" );
		handPaint = data( h.hands.paint, @"HC01 material and NW01 oil" );
		handRaw = [gpu newBufferWithLength:range.skin * 4 * sizeof( V4 ) options:MTLResourceStorageModePrivate];
		if ( !handRaw )
			throw std::runtime_error( "Glove crease scratch allocation" );
		handRaw.label = @"Nell immutable digital skin";
		fprintf(
			stderr,
			"Nell fitted hands %zu corners, %u skin and nail corners, %zu static and %zu scratch GPU bytes\n",
			handCount, range.skin,
			size_t( handMap.length + handFields.length + handLines.length + handPaint.length ),
			size_t( handRaw.length ) );
		solved =
			[gpu newBufferWithLength:(vertices+ornamentCount) * 3 * sizeof( V4 )
							 options:shared ? MTLResourceStorageModeShared : MTLResourceStorageModePrivate];
		rows = [gpu newBufferWithBytes:fan.rows.data()
								length:fan.rows.size() * sizeof( SurfaceFan::Row )
							   options:MTLResourceStorageModeShared];
		pairs = [gpu newBufferWithBytes:fan.edges.data()
								 length:fan.edges.size() * sizeof( SurfaceFan::Pair )
								options:MTLResourceStorageModeShared];
		if ( !solved || !rows || !pairs )
			throw std::runtime_error( "Missing Nell posed surface allocation" );
		solved.label = @"Submitted Nell";
		rows.label = @"Portrait sites";
		pairs.label = @"Oriented edges";
		fprintf( stderr, "Nell poses %zu sites and reorients %zu using %zu indexed edges\n", vertices, rowCount,
				 fan.edges.size() );
	}
	void encode( id<MTLCommandBuffer> cmd, const View& v, const NeckFrames& chain, const LidHistory& lids,
				 id<MTLBuffer> mesh, id<MTLBuffer> performance, id<MTLBuffer> neck, id<MTLBuffer> links,
				 id<MTLBuffer> fields, const SettingHistory& settings, const HandHistory& hands,
				 const ClothFrames& cloth ) const {
		auto e = [cmd computeCommandEncoder];
		if ( !e )
			throw std::runtime_error( "Missing pose encoder" );
		e.label = @"Current and prior Nell";
		[e setComputePipelineState:solve];
		[e setBuffer:mesh offset:0 atIndex:0];
		[e setBytes:&v length:sizeof v atIndex:1];
		[e setBuffer:solved offset:0 atIndex:2];
		[e setBuffer:performance offset:0 atIndex:3];
		[e setBytes:&chain length:sizeof chain atIndex:4];
		[e setBuffer:neck offset:0 atIndex:5];
		[e setBytes:&lids length:sizeof lids atIndex:6];
		[e setBuffer:links offset:0 atIndex:7];
		[e setBuffer:fields offset:0 atIndex:8];
		if ( !( simd_length_squared( settings.now.item[137].q ) > .99f &&
				simd_length_squared( settings.previous.item[137].q ) > .99f ) )
			throw std::runtime_error( "Missing Nell hardware frame" );
		// Keep each setBytes binding below 4 KiB. The later glove
		// dispatch rebinds 11 after the full-body dispatch has ended.
		auto batch = [&]( auto& group, unsigned base, unsigned index ) {
			constexpr size_t count = std::extent_v<decltype( group.now )>;
			std::copy_n( settings.now.item + base, count, group.now );
			std::copy_n( settings.previous.item + base, count, group.prior );
			[e setBytes:&group length:sizeof group atIndex:index];
		};
		SettingBand band;
		SettingEnd last;
		batch( band, 0, 9 );
		batch( band, 56, 10 );
		batch( last, 112, 11 );

		[e dispatchThreads:MTLSizeMake( range.first, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		[e setComputePipelineState:articulate];
		[e setBytes:&hands length:sizeof hands atIndex:11];
		[e setBuffer:handMap offset:0 atIndex:12];
		[e setBuffer:handFields offset:0 atIndex:13];
		[e setBuffer:handRaw offset:0 atIndex:14];
		[e setBytes:&range length:sizeof range atIndex:15];
		[e dispatchThreads:MTLSizeMake( handCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		[e memoryBarrierWithScope:MTLBarrierScopeBuffers];
		[e setComputePipelineState:measureFurrow];
		[e setBuffer:furrowSupport offset:0 atIndex:3];
		[e setBuffer:furrowShift offset:0 atIndex:4];
		[e dispatchThreads:MTLSizeMake( furrowCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		[e memoryBarrierWithScope:MTLBarrierScopeBuffers];
		[e setComputePipelineState:moveFurrow];
		[e dispatchThreads:MTLSizeMake( furrowCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		[e memoryBarrierWithScope:MTLBarrierScopeBuffers];
		[e setComputePipelineState:attach];
		[e setBuffer:fibrePins offset:0 atIndex:3];
		[e dispatchThreads:MTLSizeMake( fibreCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		[e setComputePipelineState:gather];
		[e setBuffer:handLines offset:0 atIndex:16];
		[e dispatchThreads:MTLSizeMake( range.skin, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		if ( cloth.data.size() * sizeof( ClothFrames::Pair ) != frameSize )
			throw std::runtime_error( "No matching cloth history for this draw" );
		const unsigned slot = staging++ % 3u;
		const auto open = ready[slot];
		if ( dispatch_semaphore_wait( open, dispatch_time( DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC ) ) )
			throw std::runtime_error( "Timed out awaiting previous cloth history" );
		[cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
		  dispatch_semaphore_signal( open );
		}];
		std::memcpy( field[slot].contents, cloth.data.data(), frameSize );
		[e setComputePipelineState:dress];
		[e setBuffer:dressPins offset:0 atIndex:17];
		[e setBuffer:field[slot] offset:0 atIndex:18];
		[e dispatchThreads:MTLSizeMake( dressCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
		[e memoryBarrierWithScope:MTLBarrierScopeBuffers];
		// Every support reads only backing vertices and its own section.
        // Current and previous positions must both precede the fan pass.
        [e setComputePipelineState:sew];
        [e setBuffer:ties offset:0 atIndex:3];
        [e setBuffer:copies offset:0 atIndex:4];
        [e setBuffer:bridges offset:0 atIndex:5];
        [e setBuffer:bridgeIndex offset:0 atIndex:6];
        [e dispatchThreads:MTLSizeMake(tieCount,1,1) threadsPerThreadgroup:MTLSizeMake(64,1,1)];
        [e memoryBarrierWithScope:MTLBarrierScopeBuffers];
        [e setComputePipelineState:settle];
		[e setBuffer:rows offset:0 atIndex:3];
		[e setBuffer:pairs offset:0 atIndex:4];
		[e dispatchThreads:MTLSizeMake( rowCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 128, 1, 1 )];
        if(ornamentCount){
            [e memoryBarrierWithScope:MTLBarrierScopeBuffers];
            [e setComputePipelineState:fitOrnaments];
            [e setBuffer:anchors offset:0 atIndex:3];
            [e dispatchThreads:MTLSizeMake(ornamentCount,1,1) threadsPerThreadgroup:MTLSizeMake(128,1,1)];
        }
		[e endEncoding];
	}
};
} // namespace orra
