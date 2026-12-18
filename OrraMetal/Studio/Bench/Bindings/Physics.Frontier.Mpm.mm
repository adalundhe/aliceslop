// Physics: ground that keeps the shape that is pressed into it, by the engine's own material point kernels.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Physics/Frontier/MpmContinuum.hpp"

using namespace engine::physics::frontier;
using orra::bench::Gpu;

namespace {

enum class Ground { Mud, Snow, DrySand, Clay, Water };

// A capsule that comes down on a bed of ground, stands in it and is lifted out again.
struct Press {
	Ground ground = Ground::Mud;
	float wetness01 = .65f, bedDepthM = .28f;
	float footRadiusM = .16f, footHeightM = .58f;
};

struct Bed {
	std::array<id<MTLBuffer>, 3> particles{ nil, nil, nil };
	id<MTLBuffer> grid = nil, materials = nil, colliders = nil, feedback = nil;
	id<MTLComputePipelineState> clear = nil, scatter = nil, move = nil, gather = nil;
	MpmGridParams params{};
	MpmParticleBatch batch;
	float lastFootHeightM = 0.f;

	// Everything where it is now, unpacked by the engine.
	void read() {
		MpmUint4* const streams[] = { batch.stream0.data(), batch.stream1.data(), batch.stream2.data() };
		for ( size_t i = 0; i < 3; ++i )
			std::memcpy( streams[i], particles[i].contents, batch.size() * sizeof( MpmUint4 ) );
	}
};

// The count of grid nodes the foot touches comes first, so that the first chart is the foot going in and out:
// the sideways part of the reaction is only rounding.
struct Pressed {
	int32_t contactNodeCount = 0;
	simd_float3 reactionImpulseNs{};
	// The ground under the middle of the foot, and where it was not stepped on.
	float jpUnderFoot = 1.f, speedUnderFootMps = 0.f;
	std::vector<simd_float3> posM;
};

[[nodiscard]] id<MTLComputePipelineState> kernel( Gpu& gpu, id<MTLLibrary> library, const char* name ) {
	NSError* problem = nil;
	id<MTLFunction> function = [library newFunctionWithName:@( name )];
	id<MTLComputePipelineState> made = function == nil ? nil : [gpu.device() newComputePipelineStateWithFunction:function error:&problem];
	if ( made == nil )
		throw std::runtime_error( std::string( "The kernel " ) + name + " does not run here" );
	return made;
}

[[nodiscard]] MpmMaterialGpu materialOf( const Press& in, const MpmContinuumConfig& config ) {
	const auto& library = engine::materials::MaterialLibrary::defaultTable();
	switch ( in.ground ) {
		case Ground::Snow:
			return makeMpmMaterialFromStock( library, engine::materials::StockSilt, MpmModelSnowGranular, config, in.wetness01, false );
		case Ground::DrySand:
			return makeMpmMaterialFromStock( library, engine::materials::StockSand, MpmModelSnowGranular, config, in.wetness01, true );
		case Ground::Clay:
			return makeMpmMaterialFromStock( library, engine::materials::StockClay, MpmModelElastic, config, in.wetness01, false );
		case Ground::Water:
			return makeMpmMaterialFromStock( library, engine::materials::StockSilt, MpmModelLiquid, config, in.wetness01, false );
		default:
			return makeMpmMaterialFromStock( library, engine::materials::StockClay, MpmModelSnowGranular, config, in.wetness01, true );
	}
}

const orra::bench::Bound mpm{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Frontier/MpmContinuum.hpp", "Footprint pressed into mud, snow, sand or water" )
		.config<MpmContinuumConfig>()
		.input<Press>()
		.limit( "bedDepthM", .05, .6 )
		.limit( "footRadiusM", .05, .3 )
		.limit( "footHeightM", .2, 2. )
		.make( []( Gpu& gpu, const MpmContinuumConfig& config, const Press& in ) {
			id<MTLLibrary> library = gpu.library( "OrraMetal/Engine/Physics/Frontier/MpmContinuum.metal" );
			Bed made;
			made.clear = kernel( gpu, library, "mpmClearGrid" );
			made.scatter = kernel( gpu, library, "mpmP2G" );
			made.move = kernel( gpu, library, "mpmGridUpdate" );
			made.gather = kernel( gpu, library, "mpmG2P" );
			const MpmMaterialGpu material = materialOf( in, config );
			made.params = makeMpmGridParams( config, MpmVec3{ 0.f, 0.f, 0.f }, 0u, 1u, 1u );
			const float floorM = float( config.boundaryMarginCells ) * config.gridDxM + .04f;
			made.batch.addBlock( MpmVec3{ 1.05f, 1.05f, floorM }, MpmVec3{ 1.95f, 1.95f, floorM + in.bedDepthM }, .03f, 0u,
								 MpmVec3{ 0.f, 0.f, 0.f }, made.params, material.subModeFlags ? MpmParticleGranularDp : 0u, 1.f );
			made.params.particleCount = uint32_t( std::min<size_t>( made.batch.size(), config.maxParticles ) );
			const auto room = [&]( size_t bytes, const void* with ) {
				id<MTLBuffer> buffer = [gpu.device() newBufferWithLength:bytes options:MTLResourceStorageModeShared];
				if ( with )
					std::memcpy( buffer.contents, with, bytes );
				return buffer;
			};
			const size_t bytes = made.batch.size() * sizeof( MpmUint4 );
			made.particles = { room( bytes, made.batch.stream0.data() ), room( bytes, made.batch.stream1.data() ),
							   room( bytes, made.batch.stream2.data() ) };
			made.grid = room( computeMpmMemoryFootprint( config ).gridBytes, nullptr );
			made.materials = room( sizeof( material ), &material );
			made.colliders = room( sizeof( MpmColliderGpu ), nullptr );
			made.feedback = room( sizeof( MpmColliderFeedbackGpu ), nullptr );
			made.lastFootHeightM = in.footHeightM;
			return made;
		} )
		.step( []( Gpu& gpu, Bed& bed, const MpmContinuumConfig& config, const Press& in, float dt ) {
			const MpmVec3 foot{ 1.5f, 1.5f, in.footHeightM };
			const MpmColliderGpu capsule =
				makeCapsuleCollider( foot, foot + MpmVec3{ 0.f, 0.f, .55f }, in.footRadiusM,
									 MpmVec3{ 0.f, 0.f, ( in.footHeightM - bed.lastFootHeightM ) / dt }, .55f, 0.f );
			bed.lastFootHeightM = in.footHeightM;
			std::memcpy( bed.colliders.contents, &capsule, sizeof( capsule ) );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				const auto with = [&]( id<MTLComputePipelineState> kernel, std::initializer_list<id<MTLBuffer>> buffers ) {
					[encoder setComputePipelineState:kernel];
					NSUInteger at = 0;
					for ( id<MTLBuffer> each : buffers )
						[encoder setBuffer:each offset:0 atIndex:at++];
					[encoder setBytes:&bed.params length:sizeof( bed.params ) atIndex:at];
				};
				const MTLSize row = MTLSizeMake( 256, 1, 1 ), parts = MTLSizeMake( bed.params.particleCount, 1, 1 );
				// The kernels count the substeps of one frame, and begin the reaction anew with the first.
				const uint32_t substeps = uint32_t( std::max( 1l, std::lround( dt / config.substepDtS ) ) );
				for ( bed.params.stepIndex = 0; bed.params.stepIndex < substeps; ++bed.params.stepIndex ) {
					with( bed.clear, { bed.grid, bed.feedback } );
					[encoder dispatchThreads:MTLSizeMake( size_t( bed.params.dimX ) * bed.params.dimY * bed.params.dimZ, 1, 1 )
						threadsPerThreadgroup:row];
					with( bed.scatter, { bed.particles[0], bed.particles[1], bed.particles[2], bed.grid, bed.materials } );
					[encoder dispatchThreads:parts threadsPerThreadgroup:row];
					with( bed.move, { bed.grid, bed.colliders, bed.feedback } );
					[encoder dispatchThreads:MTLSizeMake( bed.params.dimX, bed.params.dimY, bed.params.dimZ )
						threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];
					with( bed.gather, { bed.particles[0], bed.particles[1], bed.particles[2], bed.grid, bed.materials } );
					[encoder dispatchThreads:parts threadsPerThreadgroup:row];
				}
				[encoder endEncoding];
			} );
			bed.read();
		} )
		.answer( []( const Bed& bed ) {
			const auto& feedback = *static_cast<const MpmColliderFeedbackGpu*>( bed.feedback.contents );
			Pressed out{ feedback.contactNodeCount, reactionImpulseNs( feedback ), 1.f, 0.f, {} };
			// The particle that was in the middle of the top of the bed.
			const size_t side = size_t( std::lround( .9f / .03f ) ), middle = bed.batch.size() - side * side / 2 - side / 2;
			const MpmParticleUnpacked under = bed.batch.unpack( middle, bed.params );
			out.jpUnderFoot = under.jpOrDamage;
			out.speedUnderFootMps = simd_length( under.vel );
			for ( size_t i = 0; i < bed.batch.size(); ++i )
				out.posM.push_back( bed.batch.unpack( i, bed.params ).pos );
			return out;
		} )
		.over( "footHeightM", { { 0., .62 }, { .16, .36 }, { .26, .36 }, { .42, 1. } } )
		.during( .5, 250. );
} };

} // namespace
