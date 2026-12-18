// Physics: ground that a foot sinks into and slowly gives back, run on the GPU by the engine's own kernels.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Physics/Deformation/DeformationField.hpp"

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace engine::physics::deformation;
using orra::bench::Gpu;
using orra::bench::Moment;

namespace {

// A foot on wet mud, as the engine's test presses it: 950 N with 320 N of shear forward for 0.12 s, over a print
// 60 by 36 cm. It lands at `landAtS`, once.
struct Footstep {
	float landAtS = .5f;
	float normalForceN = 950.f, liftVelMps = 0.f;
	SubstrateKind substrate = SubstrateSoilMud;
	float saturation01 = .88f, layerThicknessMm = 60.f;
	float youngsModulusPa = 1.2e6f, yieldStressPa = 3.5e3f;
	float porosity = .35f, hydraulicConductivityMps = 2.5e-5f;
};

// Where the test puts the print, in a window whose first cell is at the origin, and what it keeps fixed.
constexpr float footXCm = 1205.f, footYCm = 805.f;
constexpr float shearForwardN = 320.f, contactS = .12f, halfLengthCm = 30.f, halfWidthCm = 18.f;
// A metre behind the middle of the print to a metre ahead of it, every 10 cm.
constexpr int alongSamples = 21;
constexpr float alongFirstCm = -100.f, alongStepCm = 10.f;

// The field's two pairs of textures, of which `now` holds it, their tile masks and the kernels that work them.
struct Field {
	id<MTLComputePipelineState> stamp = nil, buildIndirect = nil, relax = nil, scroll = nil;
	id<MTLTexture> state[2] = { nil, nil }, aux[2] = { nil, nil };
	id<MTLBuffer> active[2] = { nil, nil }, sync[2] = { nil, nil };
	id<MTLBuffer> tiles = nil, indirect = nil, stamps = nil, stateRow = nil, auxRow = nil;
	int now = 0;
};

// What the field holds under the middle of the print, and along its length.
struct Print {
	float plasticDepthMm = 0.f, elasticDeflectionMm = 0.f, compaction01 = 0.f, porePressureKPa = 0.f;
	float rimHeightMm = 0.f, squeezedWaterMm = 0.f, netDisplacementMm = 0.f;
	// Tiles of 16 by 16 cells the last relaxation worked on. A field at rest works on none.
	uint32_t activeTileCount = 0;
	std::vector<float> netAlongMm;
};

[[nodiscard]] id<MTLComputePipelineState> kernel( id<MTLDevice> device, id<MTLLibrary> library, NSString* name ) {
	id<MTLFunction> function = [library newFunctionWithName:name];
	NSError* problem = nil;
	id<MTLComputePipelineState> made =
		function == nil ? nil : [device newComputePipelineStateWithFunction:function error:&problem];
	if ( made == nil )
		throw std::runtime_error( std::string( "Deformation.metal has no kernel " ) + name.UTF8String );
	return made;
}

[[nodiscard]] id<MTLBuffer> zeroed( id<MTLDevice> device, size_t bytes ) {
	id<MTLBuffer> made = [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for the field" );
	std::memset( made.contents, 0, bytes );
	return made;
}

// The field's parameters from its config, for a step of `dt` seconds with the window still.
[[nodiscard]] DeformationParams paramsFor( const DeformationFieldConfig& config, float dt ) {
	DeformationParams params{};
	config.applyToParams( params );
	params.dt = dt;
	prepareDeformationParams( params, config.relaxSubsteps, config.useActiveTiles );
	return params;
}

// The texel of the window that holds this place.
[[nodiscard]] uint32_t texelAt( float worldCm, float pitchCm ) {
	return cellToTexel( worldCmToCell( worldCm, pitchCm ) );
}

const orra::bench::Bound deformation{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Deformation/DeformationField.hpp",
			 "Footprint indentation, elastic rebound, pore drainage and rim" )
		.config<DeformationFieldConfig>()
		.input<Footstep>()
		.limit( "landAtS", 0., 4. )
		.limit( "normalForceN", 0., 20000. )
		.limit( "liftVelMps", 0., 5. )
		.limit( "saturation01", 0., 1. )
		.limit( "layerThicknessMm", 1., 500. )
		.limit( "youngsModulusPa", 1.e4, 1.e9 )
		.limit( "yieldStressPa", 1.e3, 1.e7 )
		.limit( "porosity", 0., .9 )
		.limit( "hydraulicConductivityMps", 0., 1.e-2 )
		.make( []( Gpu& gpu, const DeformationFieldConfig& config ) {
			id<MTLDevice> device = gpu.device();
			id<MTLLibrary> library = gpu.library( "OrraMetal/Engine/Physics/Deformation/Deformation.metal" );
			auto made = std::make_unique<Field>();
			made->stamp = kernel( device, library, @"stampDeformation" );
			made->buildIndirect = kernel( device, library, @"deformationBuildIndirect" );
			made->relax = kernel( device, library, @"relaxPoroelasticStep" );
			made->scroll = kernel( device, library, @"scrollDeformationOrigin" );
			MTLTextureDescriptor* cells = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																							 width:GridSize
																							height:GridSize
																						 mipmapped:NO];
			cells.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			cells.storageMode = MTLStorageModePrivate;
			for ( int i = 0; i < 2; ++i ) {
				made->state[i] = [device newTextureWithDescriptor:cells];
				made->aux[i] = [device newTextureWithDescriptor:cells];
				if ( made->state[i] == nil || made->aux[i] == nil )
					throw std::runtime_error( "There is no room on the GPU for the field" );
				made->active[i] = zeroed( device, ActiveMaskWords * sizeof( uint32_t ) );
				made->sync[i] = zeroed( device, ActiveMaskWords * sizeof( uint32_t ) );
			}
			made->tiles = zeroed( device, TotalTiles * sizeof( uint32_t ) );
			made->indirect = zeroed( device, sizeof( DeformationIndirectArgs ) );
			made->stamps = zeroed( device, sizeof( DeformationStamp ) );
			made->stateRow = zeroed( device, GridSize * 8u );
			made->auxRow = zeroed( device, GridSize * 8u );
			// Empty ground, as the engine's test clears it: every cell lies outside a window far away.
			DeformationParams clear = paramsFor( config, config.dtS );
			clear.oldOriginCellX = clear.oldOriginCellY = -10000;
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				[encoder setComputePipelineState:made->scroll];
				[encoder setBytes:&clear length:sizeof( clear ) atIndex:0];
				for ( int i = 0; i < 2; ++i ) {
					[encoder setTexture:made->state[i] atIndex:0];
					[encoder setTexture:made->aux[i] atIndex:1];
					[encoder dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
						threadsPerThreadgroup:MTLSizeMake( TileSize, TileSize, 1 )];
				}
				[encoder endEncoding];
			} );
			return made;
		} )
		// One relaxation a step, of as long as the step, through the list of active tiles; the stamp before it in
		// the step the foot lands. Then the row through the middle of the print is read back.
		.step( []( Gpu& gpu, Field& field, const Footstep& in, const DeformationFieldConfig& config,
				   const Moment& moment ) {
			DeformationParams params = paramsFor( config, float( moment.dt ) );
			const bool lands = moment.seconds <= in.landAtS && in.landAtS < moment.seconds + moment.dt;
			if ( lands ) {
				const FootstepContactEvent foot{ Vec4{ footXCm, footYCm, 0.f, contactS },
												 Vec4{ 1.f, 0.f, halfLengthCm, halfWidthCm },
												 Vec4{ in.normalForceN, shearForwardN, 0.f, in.liftVelMps },
												 uint32_t( in.substrate ),
												 0u,
												 in.saturation01,
												 in.layerThicknessMm,
												 in.youngsModulusPa,
												 in.yieldStressPa,
												 in.porosity,
												 in.hydraulicConductivityMps };
				*static_cast<DeformationStamp*>( field.stamps.contents ) = stampFromFootstep( foot );
				params.stampCount = 1u;
			}
			const int now = field.now, next = 1 - now;
			const uint32_t row = texelAt( footYCm, config.pitchCm );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				if ( lands ) {
					[encoder setComputePipelineState:field.stamp];
					[encoder setTexture:field.state[now] atIndex:0];
					[encoder setTexture:field.aux[now] atIndex:1];
					[encoder setBytes:&params length:sizeof( params ) atIndex:0];
					[encoder setBuffer:field.stamps offset:0 atIndex:1];
					[encoder setBuffer:field.active[now] offset:0 atIndex:2];
					[encoder setBuffer:field.sync[now] offset:0 atIndex:3];
					[encoder dispatchThreads:MTLSizeMake( GridSize, GridSize, 1 )
						threadsPerThreadgroup:MTLSizeMake( TileSize, TileSize, 1 )];
				}
				[encoder setComputePipelineState:field.buildIndirect];
				[encoder setBuffer:field.active[now] offset:0 atIndex:0];
				[encoder setBuffer:field.sync[now] offset:0 atIndex:1];
				[encoder setBuffer:field.active[next] offset:0 atIndex:2];
				[encoder setBuffer:field.sync[next] offset:0 atIndex:3];
				[encoder setBuffer:field.tiles offset:0 atIndex:4];
				[encoder setBuffer:field.indirect offset:0 atIndex:5];
				[encoder dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
				[encoder setComputePipelineState:field.relax];
				[encoder setTexture:field.state[now] atIndex:0];
				[encoder setTexture:field.aux[now] atIndex:1];
				[encoder setTexture:field.state[next] atIndex:2];
				[encoder setTexture:field.aux[next] atIndex:3];
				[encoder setBytes:&params length:sizeof( params ) atIndex:0];
				[encoder setBuffer:field.tiles offset:0 atIndex:1];
				[encoder setBuffer:field.active[next] offset:0 atIndex:2];
				[encoder setBuffer:field.sync[next] offset:0 atIndex:3];
				if ( config.useActiveTiles )
					[encoder dispatchThreadgroupsWithIndirectBuffer:field.indirect
											   indirectBufferOffset:0
											  threadsPerThreadgroup:MTLSizeMake( TileSize, TileSize, 1 )];
				else
					[encoder dispatchThreadgroups:MTLSizeMake( TilesPerAxis, TilesPerAxis, 1 )
							threadsPerThreadgroup:MTLSizeMake( TileSize, TileSize, 1 )];
				[encoder endEncoding];
				id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
				const auto read = [&]( id<MTLTexture> from, id<MTLBuffer> to ) {
					[copy copyFromTexture:from
								 sourceSlice:0
								 sourceLevel:0
								sourceOrigin:MTLOriginMake( 0, row, 0 )
								  sourceSize:MTLSizeMake( GridSize, 1, 1 )
									toBuffer:to
						   destinationOffset:0
					  destinationBytesPerRow:GridSize * 8u
					destinationBytesPerImage:GridSize * 8u];
				};
				read( field.state[next], field.stateRow );
				read( field.aux[next], field.auxRow );
				[copy endEncoding];
			} );
			field.now = next;

			const auto* states = static_cast<const __fp16*>( field.stateRow.contents );
			const auto* auxes = static_cast<const __fp16*>( field.auxRow.contents );
			const auto texel = [&]( const __fp16* row, uint32_t x ) {
				return Vec4{ float( row[x * 4u] ), float( row[x * 4u + 1u] ), float( row[x * 4u + 2u] ),
							 float( row[x * 4u + 3u] ) };
			};
			const uint32_t middle = texelAt( footXCm, config.pitchCm );
			const Vec4 state = texel( states, middle ), aux = texel( auxes, middle );
			Print out{ state.x,
					   state.y,
					   state.z,
					   state.w,
					   aux.x,
					   aux.y,
					   netDisplacementMm( state, aux ),
					   static_cast<const DeformationIndirectArgs*>( field.indirect.contents )->activeTileCount,
					   {} };
			for ( int i = 0; i < alongSamples; ++i ) {
				const uint32_t x = texelAt( footXCm + alongFirstCm + alongStepCm * float( i ), config.pitchCm );
				out.netAlongMm.push_back( netDisplacementMm( texel( states, x ), texel( auxes, x ) ) );
			}
			return out;
		} )
		.line( "netAlongMm", "alongCm", -100., 100. )
		.during( 4., 30. );
} };

} // namespace
