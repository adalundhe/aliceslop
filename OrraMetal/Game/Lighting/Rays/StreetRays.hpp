#pragma once
#import <Metal/Metal.h>
#include "Game/City/City.hpp"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Lighting/Rays/StreetTree.hpp"
#include <cstring>
#include <memory>

namespace orra {
enum class RayMode { Off, Software, Hardware };

namespace rays {
using Buffer = id<MTLBuffer>;
using Acceleration = id<MTLAccelerationStructure>;

struct Source {
	Buffer vertices = nil, indices = nil;
	uint32_t count = 0;

	bool same( const Source& b ) const {
		return vertices == b.vertices && indices == b.indices && count == b.count;
	}
	Geometry geometry( id<MTLDevice> gpu ) const {
		if ( !vertices || !indices || vertices.device != gpu || indices.device != gpu ||
			 vertices.storageMode != MTLStorageModeShared || indices.storageMode != MTLStorageModeShared ||
			 vertices.length % sizeof( Vertex ) || indices.length < size_t( count ) * sizeof( uint32_t ) )
			throw std::invalid_argument( "Street rays require complete shared street buffers" );
		return { { static_cast<const Vertex*>( vertices.contents ), vertices.length / sizeof( Vertex ) },
				 { static_cast<const uint32_t*>( indices.contents ), count } };
	}
};

// Metal 3 tier-2 argument buffer. Use the exact same buffers as raster
// draws. Only software needs the final two pointers (one shared slab).
struct Packet {
	V4 offset; // xyz origin delta, w first resident lamp
	MTLGPUAddress vertices, indices, nodes, primitives;
	// Retain each software root in constant memory. Rejected parcels
	// need no reads from the device-resident node array.
	Node root;
};
struct RigidPacket {
	Packet local;
	std::array<V3, 3> localToDistrict;
};
struct District {
	uint32_t count = 0, rigidCount = 0;
	std::array<Packet, maxParcels> parcels{};
	std::array<RigidPacket, maxParcels> rigid{};
};
static_assert( sizeof( Packet ) == 80 && sizeof( RigidPacket ) == 128 && offsetof( District, rigid ) == 1296 &&
			   sizeof( District ) == 3344 );
static_assert( offsetof( Packet, vertices ) == 16 && offsetof( District, parcels ) == 16 );

struct Page {
	Source source;
	V3 offset{};
	uint32_t firstLamp = 0;
	Buffer tree = nil;
	size_t nodeBytes = 0;
	Acceleration blas = nil;

	Packet packet() const {
		return { simd_make_float4( offset, float( firstLamp ) ),
				 source.vertices.gpuAddress,
				 source.indices.gpuAddress,
				 tree.gpuAddress,
				 tree.gpuAddress + nodeBytes,
				 tree ? *static_cast<const Node*>( tree.contents ) : Node{} };
	}
	size_t bytes() const { return tree.allocatedSize + blas.allocatedSize; }

	void softwareFromStaged( id<MTLDevice> gpu, const StreetTree::Staged& st ) {
		const auto [totalNodes, totalPrims] = StreetTree::stagedCounts( st );
		nodeBytes = totalNodes * sizeof( Node );
		const size_t orderBytes = totalPrims * sizeof( uint32_t );
		tree = [gpu newBufferWithLength:nodeBytes + orderBytes options:MTLResourceStorageModeShared];
		if ( !tree )
			throw std::runtime_error( "Could not allocate street BVH" );
		tree.label = @"Street ray BVH";
		auto* bytes = static_cast<uint8_t*>( tree.contents );
		uint32_t nc = 0u, pc = 0u;
		StreetTree::stitchDirect( 0u, st.entries, st.outputs, reinterpret_cast<Node*>( bytes ),
								  reinterpret_cast<uint32_t*>( bytes + nodeBytes ), nc, pc );
	}

	void software( id<MTLDevice> gpu, StreetTree& builder, bool allowParallel = true ) {
		builder.build( source.geometry( gpu ), allowParallel );
		nodeBytes = builder.nodes.size() * sizeof( Node );
		const size_t orderBytes = builder.primitives.size() * sizeof( uint32_t );
		tree = [gpu newBufferWithLength:nodeBytes + orderBytes options:MTLResourceStorageModeShared];
		if ( !tree )
			throw std::runtime_error( "Could not allocate street BVH" );
		tree.label = @"Street ray BVH";
		auto* bytes = static_cast<uint8_t*>( tree.contents );
		std::memcpy( bytes, builder.nodes.data(), nodeBytes );
		std::memcpy( bytes + nodeBytes, builder.primitives.data(), orderBytes );
	}
};

struct Window {
	std::array<Page, maxParcels> pages{};
	uint32_t count = 0, triangles = 0;
	V3 origin{};

	bool matches( const Window& b ) const {
		if ( count != b.count || !simd_equal( origin, b.origin ) )
			return false;
		for ( size_t i = 0; i < count; ++i )
			if ( !pages[i].source.same( b.pages[i].source ) || pages[i].firstLamp != b.pages[i].firstLamp ||
				 !simd_equal( pages[i].offset, b.pages[i].offset ) )
				return false;
		return true;
	}
	const Page* find( const Source& source ) const {
		for ( size_t i = 0; i < count; ++i )
			if ( pages[i].source.same( source ) )
				return &pages[i];
		return nullptr;
	}
};

struct Build {
	MTLAccelerationStructureDescriptor* descriptor = nil;
	Acceleration target = nil;
	size_t offset = 0;
	size_t allocate( id<MTLDevice> gpu, MTLAccelerationStructureDescriptor* desc, size_t start ) {
		descriptor = desc;
		offset = start;
		auto sizes = [gpu accelerationStructureSizesWithDescriptor:desc];
		target = [gpu newAccelerationStructureWithSize:sizes.accelerationStructureSize];
		if ( !target )
			throw std::runtime_error( "Street ray acceleration structure allocation failed" );
		return start + ( ( sizes.buildScratchBufferSize + 255u ) & ~size_t( 255 ) );
	}
	void encode( id<MTLAccelerationStructureCommandEncoder> e, Buffer scratch ) const {
		[e buildAccelerationStructure:target
						   descriptor:descriptor
						scratchBuffer:scratch
				  scratchBufferOffset:offset];
	}
};

// Immutable after publication. Command buffers retain the resources they
// use. A copied replay keeps its own current/previous pair of snapshots.
struct Frame : Window {
	Buffer bindings = nil;
	Acceleration tlas = nil;
	id<MTLCommandBuffer> submission = nil;
	__unsafe_unretained id<MTLResource> reads[3 * maxParcels]{};
	size_t readCount = 0;

	void validate() const {
		if ( submission && submission.status == MTLCommandBufferStatusError )
			throw std::runtime_error( std::string( "Street acceleration build failed: " ) +
									  submission.error.localizedDescription.UTF8String );
	}

	size_t bytes( const Window* exclude ) const {
		size_t total = bindings.allocatedSize + tlas.allocatedSize;
		for ( size_t i = 0; i < count; ++i )
			if ( !exclude || !exclude->find( pages[i].source ) )
				total += pages[i].bytes();
		return total;
	}

	void hardware( id<MTLCommandQueue> queue, uint64_t& uploaded ) {
		id<MTLDevice> gpu = queue.device;
		std::array<Build, maxParcels> builds{};
		size_t pending = 0, bottomBytes = 0;
		auto structures = [NSMutableArray<id<MTLAccelerationStructure>> arrayWithCapacity:count];
		std::array<MTLAccelerationStructureInstanceDescriptor, maxParcels> instances{};
		for ( uint32_t i = 0; i < count; ++i ) {
			auto& page = pages[i];
			if ( !page.blas ) {
				page.source.geometry( gpu ).validate();
				auto geometry = [MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
				geometry.vertexBuffer = page.source.vertices;
				geometry.vertexFormat = MTLAttributeFormatFloat3;
				geometry.vertexStride = sizeof( Vertex );
				geometry.indexBuffer = page.source.indices;
				geometry.indexType = MTLIndexTypeUInt32;
				geometry.triangleCount = page.source.count / 3;
				geometry.opaque = YES;
				auto desc = [MTLPrimitiveAccelerationStructureDescriptor descriptor];
				desc.geometryDescriptors = @[ geometry ];
				auto& build = builds[pending++];
				bottomBytes = build.allocate( gpu, desc, bottomBytes );
				page.blas = build.target;
				page.blas.label = @"Street parcel triangles";
			}
			[structures addObject:page.blas];
			auto& instance = instances[i];
			const V3 p = page.offset;
			instance.transformationMatrix =
				MTLPackedFloat4x3( { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { p.x, p.y, p.z } );
			instance.mask = 0xff;
			instance.accelerationStructureIndex = i;
			instance.options = MTLAccelerationStructureInstanceOptionDisableTriangleCulling |
							   MTLAccelerationStructureInstanceOptionOpaque;
		}
		auto top = [MTLInstanceAccelerationStructureDescriptor descriptor];
		top.instancedAccelerationStructures = structures;
		top.instanceCount = count;
		top.instanceDescriptorBuffer = [gpu newBufferWithBytes:instances.data()
														length:sizeof( instances[0] ) * count
													   options:MTLResourceStorageModeShared];
		if ( !top.instanceDescriptorBuffer )
			throw std::runtime_error( "Street ray instance allocation failed" );
		uploaded += top.instanceDescriptorBuffer.length;
		Build district;
		const size_t topBytes = district.allocate( gpu, top, 0 );
		tlas = district.target;
		tlas.label = @"Street ray district";
		// The bottom builds can overlap. Reuse the same scratch allocation
		// only after a pass boundary on this tracked, single queue.
		Buffer scratch =
			[gpu newBufferWithLength:std::max( bottomBytes, topBytes ) options:MTLResourceStorageModePrivate];
		submission = [queue commandBuffer];
		if ( !scratch || !submission )
			throw std::runtime_error( "Street ray scratch allocation failed" );
		submission.label = @"Build streamed street acceleration";
		if ( pending ) {
			auto pass = [submission accelerationStructureCommandEncoder];
			if ( !pass )
				throw std::runtime_error( "Could not encode parcel acceleration" );
			for ( size_t i = 0; i < pending; ++i )
				builds[i].encode( pass, scratch );
			[pass endEncoding];
		}
		auto pass = [submission accelerationStructureCommandEncoder];
		if ( !pass )
			throw std::runtime_error( "Could not encode district acceleration" );
		district.encode( pass, scratch );
		[pass endEncoding];
		[submission commit];
	}

	void publish( id<MTLDevice> gpu ) {
		District district;
		district.count = count;
		for ( size_t i = 0; i < count; ++i ) {
			auto& page = pages[i];
			district.parcels[i] = page.packet();
			reads[readCount++] = page.source.vertices;
			reads[readCount++] = page.source.indices;
			if ( page.tree )
				reads[readCount++] = page.tree;
			else
				reads[readCount++] = page.blas;
		}
		bindings =
			[gpu newBufferWithBytes:&district length:sizeof district options:MTLResourceStorageModeShared];
		if ( !bindings )
			throw std::runtime_error( "Street ray bindings allocation failed" );
		bindings.label = @"Street ray geometry addresses";
	}
};
#include "Game/Lighting/Rays/RigidRays.inl"
} // namespace rays

// Build on the same command queue that will trace the immutable scene.
// Call stream only when City::stream reports a changed neighbourhood.
// Never rebuild or bind on a simulation-only pass.
class StreetRays {
public:
	static bool supportsHardware( id<MTLDevice> gpu, bool fragment = true ) {
		return gpu.argumentBuffersSupport == MTLArgumentBuffersTier2 &&
			   [gpu supportsFamily:MTLGPUFamilyApple9] && gpu.supportsRaytracing &&
			   ( !fragment || gpu.supportsRaytracingFromRender );
	}
	void configure( id<MTLDevice> gpu, RayMode mode, bool fragment = true ) {
		if ( mode != RayMode::Off && mode != RayMode::Software && mode != RayMode::Hardware )
			throw std::invalid_argument( "Unknown street ray mode" );
		if ( mode != RayMode::Off && ( !gpu || gpu.argumentBuffersSupport != MTLArgumentBuffersTier2 ) )
			throw std::runtime_error( "Street rays require Metal 3 tier-2 argument buffers" );
		if ( mode == RayMode::Hardware && !supportsHardware( gpu, fragment ) )
			throw std::runtime_error(
				fragment ? "Hardware street rays require Apple9 or newer with render ray tracing"
						 : "Hardware street rays require Apple9 or newer with ray tracing" );
		*this = StreetRays{};
		device = mode == RayMode::Off ? nil : gpu;
		selected = mode;
	}
	RayMode mode() const { return selected; }
	uint32_t triangles() const { return current ? current->triangles : 0; }
	// Includes both immutable acceleration windows once. Excludes the
	// renderer's own meshes, transient build scratch and in-flight frames.
	size_t bytes() const {
		return assemblies.bytes() + ( current ? current->bytes( nullptr ) : 0 ) +
			   ( previous ? previous->bytes( current.get() ) : 0 );
	}
	uint64_t builds() const { return parcelBuilds; }
	uint64_t rigidBuilds() const { return movingBuilds; }
	size_t rigidCount() const { return assemblies.pieces.size(); }
	void pose( std::span<const rays::Rigid> entries ) {
		if ( selected != RayMode::Off )
			assemblies.pose( ready(), entries, uploads, movingBuilds );
	}
	uint64_t uploadBytes() const { return uploads; }
	void constants( std::vector<::engine::streaming::FunctionConstantSpec>& values ) const {
		using Constant = ::engine::streaming::FunctionConstantSpec;
		values.push_back( Constant::makeBool( 8, selected != RayMode::Off ) );
		values.push_back( Constant::makeBool( 9, selected == RayMode::Hardware ) );
	}

	template <class Batches>
	id<MTLCommandBuffer> stream( id<MTLCommandQueue> queue, std::span<const City::Parcel> parcels, V3 origin,
								const Batches& streets, const City* lighting = nullptr ) {
		if ( selected == RayMode::Off )
			return nil;
		if ( !queue || queue.device != device || ( owner && owner != queue ) )
			throw std::invalid_argument( "Use one render queue for street rays" );
		if ( !std::isfinite( simd_length_squared( origin ) ) )
			throw std::invalid_argument( "Invalid ray origin" );
		rays::Window next;
		next.origin = origin;
		for ( const auto& p : parcels ) {
			if ( p.lod > 1 )
				continue;
			if ( p.lod < 0 || !std::isfinite( simd_length_squared( p.origin ) ) )
				throw std::invalid_argument( "Invalid street ray parcel" );
			const auto& b = streets.at( p.slot );
			if ( !b.count ) {
				if ( b.vertices || b.indices || !simd_equal( p.low, p.high ) )
					throw std::invalid_argument( "Missing street ray triangles" );
				continue;
			}
			if ( next.count == rays::maxParcels || b.count / 3 > rays::maxTriangles - next.triangles )
				throw std::length_error( "Street rays exceed the near district budget" );
			auto& page = next.pages[next.count++];
			page.source = { b.vertices, b.indices, b.count };
			page.offset = p.origin - origin;
			page.firstLamp = lighting ? lighting->lightBegin( p ) : 0;
			next.triangles += b.count / 3;
		}
		if ( !next.count )
			throw std::invalid_argument( "Missing near street geometry for rays" );
		if ( current )
			current->validate();
		if ( previous )
			previous->validate();
		if ( current && current->matches( next ) )
			return nil;
		if ( previous && previous->matches( next ) ) {
			current.swap( previous );
			return nil;
		}
		// Only transitions allocate. Reuse exact immutable buffers even
		// when the render origin or the order of active slots changes.
		auto frame = std::make_shared<rays::Frame>();
		static_cast<rays::Window&>( *frame ) = next;
		std::array<size_t, rays::maxParcels> misses{};
		uint64_t built = 0, uploaded = 0;
		for ( size_t i = 0; i < frame->count; ++i ) {
			auto& page = frame->pages[i];
			const auto* cached = current ? current->find( page.source ) : nullptr;
			if ( !cached && previous )
				cached = previous->find( page.source );
			if ( cached ) {
				page.tree = cached->tree;
				page.nodeBytes = cached->nodeBytes;
				page.blas = cached->blas;
				continue;
			}
			misses[built++] = i;
		}
		if ( selected == RayMode::Software && built > 0 ) {
			const auto gpu = device;
			auto& pages = frame->pages;
			// Unified 3-Wave Flat-Subtree 18-Core Builder:
			//   Wave 1: Parallel validate + item-build + top-4-level decomposition across all missing parcels
			//   Wave 2: ONE 18-core dynamic LPT work-stealing wave over ALL subtrees across ALL parcels
			//           (eliminates huge LOD-0 parcel stragglers AND keeps all 18 cores 100% saturated!)
			//   Wave 3: Parallel zero-copy direct stitch straight into each parcel's Metal BVH buffer!
			if ( built == 1 ) {
				@autoreleasepool {
					rays::StreetTree builder;
					pages[misses[0]].software( gpu, builder, true );
				}
			} else {
				std::vector<rays::StreetTree::Staged> staged( built );
				// Wave 1: stage all parcels concurrently across 18 cores
				engine::core::allCoreTeam().parallelForDeterministic( built, [&]( size_t k ) {
					rays::StreetTree::stageParcel( pages[misses[k]].source.geometry( gpu ), staged[k], 4u );
				} );
				// Flatten all subtrees from all parcels and sort largest-first (LPT)
				struct FlatJob {
					uint32_t parcelIdx;
					uint32_t subIdx;
					uint32_t weight;
				};
				std::vector<FlatJob> jobs;
				jobs.reserve( built * 16u );
				for ( size_t k = 0; k < built; ++k ) {
					const auto& tasks = staged[k].tasks;
					for ( size_t s = 0; s < tasks.size(); ++s )
						jobs.push_back( { uint32_t( k ), uint32_t( s ), tasks[s].weight } );
				}
				std::sort( jobs.begin(), jobs.end(),
						   []( const FlatJob& a, const FlatJob& b ) { return a.weight > b.weight; } );
				// Wave 2: saturate all 18 cores across every subtree of every parcel
				engine::core::allCoreTeam().parallelForDeterministic( jobs.size(), [&]( size_t j ) {
					const FlatJob& job = jobs[j];
					rays::StreetTree::runStagedSubtree( staged[job.parcelIdx], job.subIdx );
				} );
				// Wave 3: direct zero-copy stitch into GPU buffers in parallel
				engine::core::allCoreTeam().parallelForDeterministic( built, [&]( size_t k ) {
					@autoreleasepool {
						pages[misses[k]].softwareFromStaged( gpu, staged[k] );
					}
				} );
			}
			for ( size_t k = 0; k < built; k++ )
				uploaded += pages[misses[k]].tree.length;
		}
		if ( selected == RayMode::Hardware )
			frame->hardware( queue, uploaded );
		frame->publish( device );
		owner = queue;
		previous = std::move( current );
		current = std::move( frame );
		uploads += uploaded + current->bindings.length;
		parcelBuilds += built;
		// Return only a newly submitted build. Revisiting either immutable
		// window must never charge the original command a second time.
		return current->submission;
	}

	void bind( id<MTLRenderCommandEncoder> encoder ) const {
		if ( selected == RayMode::Off )
			return;
		const auto& f = ready();
		[encoder setFragmentBuffer:assemblies.table( f ) offset:0 atIndex:12];
		assemblies.retain( [&]( __unsafe_unretained id<MTLResource>* used, size_t count ) {
			[encoder useResources:used count:count usage:MTLResourceUsageRead stages:MTLRenderStageFragment];
		} );
		if ( f.tlas ) {
			if ( !device.supportsRaytracingFromRender )
				throw std::runtime_error( "Hardware street rays unavailable in a render pass" );
			[encoder setFragmentAccelerationStructure:f.tlas atBufferIndex:13];
		}
		[encoder useResources:f.reads
						count:f.readCount
						usage:MTLResourceUsageRead
					   stages:MTLRenderStageFragment];
	}
	void bind( id<MTLComputeCommandEncoder> encoder ) const {
		if ( selected == RayMode::Off )
			return;
		const auto& f = ready();
		[encoder setBuffer:assemblies.table( f ) offset:0 atIndex:12];
		assemblies.retain( [&]( __unsafe_unretained id<MTLResource>* used, size_t count ) {
			[encoder useResources:used count:count usage:MTLResourceUsageRead];
		} );
		if ( f.tlas )
			[encoder setAccelerationStructure:f.tlas atBufferIndex:13];
		[encoder useResources:f.reads count:f.readCount usage:MTLResourceUsageRead];
	}

private:
	RayMode selected = RayMode::Off;
	id<MTLDevice> device = nil;
	id<MTLCommandQueue> owner = nil;
	std::shared_ptr<const rays::Frame> current, previous;
	uint64_t parcelBuilds = 0, uploads = 0, movingBuilds = 0;
	rays::Rigids assemblies;

	const rays::Frame& ready() const {
		if ( !current )
			throw std::logic_error( "Street rays require a streamed district before binding" );
		current->validate();
		return *current;
	}
};
} // namespace orra
