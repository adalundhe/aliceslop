// VFX: particles that live on the GPU, the grid they find their neighbours in, and the laws they cool and dry by.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/VFX/Frontier/CoupledOitGpuVfx.hpp"

#include <random>

using namespace engine::vfx::frontier;
using orra::bench::Gpu;
using orra::bench::Moment;

namespace {

// --- A pool of particles -------------------------------------------------------------------------------

// A fountain of sparks a metre over the floor, which is switched off half-way through.
struct Emitter {
	uint32_t spawnPerStep = 48;
	float maxLifeS = 1.2f, lifeJitterFrac = .25f;
	float upSpeedMps = 6.f, velocitySpreadMps = 2.f;
	uint32_t seed = 7;
};

// How many particles there is room for. The config's own pool is a quarter of a million.
struct Room {
	uint32_t maxParticles = 4096;
};

struct Pool {
	uint32_t aliveCount = 0, spawnedCount = 0, overflowCount = 0;
	// What the free list holds, and what the next draw is told to draw.
	int32_t freeCount = 0;
	uint32_t deadCount = 0, drawnInstances = 0;
};

// One particle that is alive, as the pool packs it.
struct Spark {
	simd_float3 positionM{}, velocityMps{};
	float radiusM = 0.f, ageNorm = 0.f;
};

// --- The grid of neighbours ----------------------------------------------------------------------------

// Grains scattered evenly through a box, a metre over the floor.
struct Cloud {
	uint32_t particleCount = 4000;
	float boxHalfM = 1.f;
	float cellSizeM = .08f;
	uint32_t tableSize = 65536;
	uint32_t seed = 1;
};

struct Query {
	simd_float3 queryM{ 0.f, 0.f, 1.f };
};

struct Grid {
	MortonSpatialHashGridCpu grid;
	std::vector<simd_float3> positions;
	simd_float3 originM{};
	float cellSizeM = 0.f;
};

struct Neighbour {
	simd_float3 positionM{};
	uint32_t index = 0;
};

struct Found {
	// The table as the grid made it: a power of two.
	uint32_t tableSize = 0;
	// Everything in the 27 cells around the query.
	std::vector<Neighbour> neighbours;
};

// Where the query falls: its cell, and the Morton code of that.
struct Cell {
	uint32_t x = 0, y = 0, z = 0;
	uint32_t morton30 = 0;
};

// --- Cooling and drying --------------------------------------------------------------------------------

// A glowing ember of charcoal, as the engine's own ember module has it, in air that moves at a metre a second.
struct Ember {
	float startTempK = 1450.f, radiusM = .002f, densityKgM3 = 650.f;
	float specificHeatJkgK = 1100.f, emissivity = .9f, hConvWm2K = 30.f;
};

// A drop of water that dries by the d-squared law.
struct Droplet {
	float startRadiusM = .002f, evapRateM2PerS = 2e-6f;
};

struct Thermo {
	float emberTempK = 0.f, dropletRadiusM = 0.f;
};

const orra::bench::Bound frontier{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/VFX/Frontier/CoupledOitGpuVfx.hpp";

	bind.at( header, "GPU particle emission, lifetime and pool recycling" )
		.config<CoupledOitGpuVfxConfig>()
		.input<Emitter>()
		.input<Room>()
		.limit( "spawnPerStep", 0, 4096 )
		.limit( "maxLifeS", .05, 10. )
		.limit( "lifeJitterFrac", 0., 1. )
		.limit( "upSpeedMps", 0., 40. )
		.limit( "velocitySpreadMps", 0., 20. )
		.limit( "maxParticles", 64, 65536 )
		.make( []( Gpu& gpu, const CoupledOitGpuVfxConfig& config, const Room& room ) {
			// A small pool and small targets of its own, with everything else as the config has it.
			CoupledOitGpuVfxConfig small = config;
			small.defaultMaxParticles = room.maxParticles;
			small.wboitWidth = small.wboitHeight = small.domResolution = 64u;
			auto made = std::make_unique<CoupledOitGpuVfxPipeline>();
			std::string problem;
			if ( !made->initialize( gpu.device(), gpu.library( "OrraMetal/Engine/VFX/Frontier/CoupledOitGpuVfx.metal" ), small, &problem ) )
				throw std::runtime_error( problem );
			FrontierModuleDescriptor sparks = makeDefaultSparkModule();
			sparks.stageMask = kFrontierModGravity | kFrontierModDrag | kFrontierModColorLifeCurve;
			made->uploadModules( std::span<const FrontierModuleDescriptor>( &sparks, 1u ) );
			made->reset( gpu.queue() );
			return made;
		} )
		.step( []( Gpu& gpu, CoupledOitGpuVfxPipeline& pipeline, const Emitter& in, const Moment& moment ) {
			FrontierVfxEmitter emitter{};
			emitter.originRadiusM = simd_make_float4( 0.f, 0.f, 1.f, .05f );
			emitter.baseVelSpread = simd_make_float4( 0.f, 0.f, in.upSpeedMps, in.velocitySpreadMps );
			emitter.colorRgba = simd_make_float4( 1.f, .9f, .6f, 1.f );
			emitter.lifeSizeRotPad = simd_make_float4( in.maxLifeS, .01f, 0.f, in.lifeJitterFrac );
			emitter.spawnCount = in.spawnPerStep;
			emitter.seed = in.seed + uint32_t( moment.step );
			FrontierStepInputs step = pipeline.makeDefaultStepInputs();
			step.dtS = float( moment.dt );
			step.simTimeS = float( moment.seconds );
			step.frameIndex = uint32_t( moment.step );
			step.activeStageMask = kFrontierModGravity | kFrontierModDrag | kFrontierModColorLifeCurve;
			if ( in.spawnPerStep > 0u )
				step.emitters = std::span<const FrontierVfxEmitter>( &emitter, 1u );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) { pipeline.encodeStep( commands, step ); } );
			const FrontierSimStats stats = pipeline.readStats();
			const FrontierFreeListHeader list = pipeline.readFreeListHeader();
			return Pool{ stats.aliveCount, stats.spawnedCount, stats.overflowCount, list.freeCount, list.deadCount,
						 pipeline.readDrawArgs().instanceCount };
		} )
		.answer( "sparks", []( Gpu& gpu, const CoupledOitGpuVfxPipeline& pipeline ) {
			std::vector<Spark> out;
			for ( const FrontierVfxParticle& particle : pipeline.readbackLiveParticles( gpu.queue() ) )
				out.push_back( { detail::unpackParticlePos( particle ), detail::unpackParticleVel( particle ), detail::unpackParticleSize( particle ),
								 detail::unpackAgeNorm( particle.ageLifePack ) } );
			return out;
		} )
		.over( "spawnPerStep", { { 0., 48. }, { 2.5, 48. }, { 2.5, 0. } } )
		.during( 5., 60. );

	bind.at( header, "Morton spatial hash grid and neighbour query", "Hash grid" )
		.input<Cloud>()
		.input<Query>()
		.limit( "particleCount", 0, 20000 )
		.limit( "boxHalfM", .05, 8. )
		.limit( "cellSizeM", .01, 1. )
		.limit( "tableSize", 256, 1048576 )
		.limit( "queryM", -8., 8. )
		.make( []( const Cloud& in ) {
			Grid made;
			made.originM = simd_make_float3( -16.f, -16.f, -4.f );
			made.cellSizeM = in.cellSizeM;
			std::mt19937 random( in.seed );
			std::uniform_real_distribution<float> share( -1.f, 1.f );
			for ( uint32_t i = 0; i < in.particleCount; ++i )
				made.positions.push_back( simd_make_float3( share( random ), share( random ), share( random ) ) * in.boxHalfM + simd_make_float3( 0.f, 0.f, 1.f ) );
			made.grid.configure( in.tableSize, in.cellSizeM, made.originM );
			made.grid.build( made.positions );
			return made;
		} )
		.answer( []( const Grid& made, const Query& in ) {
			Found out;
			out.tableSize = made.grid.tableSize();
			made.grid.forEachNeighbor27( in.queryM, [&]( uint32_t index ) { out.neighbours.push_back( { made.positions[index], index } ); } );
			return out;
		} )
		.answer( "cell", []( const Grid& made, const Query& in ) {
			const simd_int3 cell = detail::mortonPosToCell( in.queryM, made.originM, 1.f / made.cellSizeM );
			return Cell{ uint32_t( cell.x ), uint32_t( cell.y ), uint32_t( cell.z ),
						 detail::mortonEncode3D10( uint32_t( cell.x ), uint32_t( cell.y ), uint32_t( cell.z ) ) };
		} )
		.sweep( "cellSizeM", .02, .5 );

	bind.at( header, "Ember radiative cooling and droplet d-squared evaporation", "Thermo" )
		.config<CoupledOitGpuVfxConfig>()
		.input<Ember>( [] {
			const FrontierPhysicsModuleDescriptor module = makeDefaultEmberPhysicsModule();
			Ember start;
			start.emissivity = module.thermoEmber.x;
			start.specificHeatJkgK = module.thermoEmber.y;
			start.startTempK = module.thermoEmber.w;
			start.densityKgM3 = module.orientTorque.w;
			return start;
		}() )
		.input<Droplet>( [] {
			Droplet start;
			start.evapRateM2PerS = makeDefaultDropletPhysicsModule().thermoEvap.x;
			return start;
		}() )
		.limit( "startTempK", 300., 3000. )
		.limit( "radiusM", .0002, .05 )
		.limit( "densityKgM3", 100., 8000. )
		.limit( "specificHeatJkgK", 200., 5000. )
		.limit( "emissivity", .01, 1. )
		.limit( "hConvWm2K", 0., 500. )
		.limit( "startRadiusM", .00001, .01 )
		.limit( "evapRateM2PerS", 0., 1e-4 )
		.make( []( const Ember& ember, const Droplet& droplet ) { return Thermo{ ember.startTempK, droplet.startRadiusM }; } )
		.step( []( Thermo& now, const Ember& ember, const Droplet& droplet, const CoupledOitGpuVfxConfig& config, float dt ) {
			now.emberTempK = detail::evalEmberStefanBoltzmannTempK( now.emberTempK, config.ambientTemperatureK, ember.radiusM, ember.densityKgM3,
																	ember.specificHeatJkgK, ember.emissivity, ember.hConvWm2K, dt );
			now.dropletRadiusM = detail::evalDropletD2EvapRadius( now.dropletRadiusM, droplet.evapRateM2PerS, dt );
			return now;
		} )
		.during( 10., 60. );
} };

} // namespace
