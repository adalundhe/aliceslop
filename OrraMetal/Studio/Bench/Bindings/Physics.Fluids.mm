// Physics: water on a street and in a tank, the sea, and burning gas, each by the engine's own kernels.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Units.hpp"
#include "Engine/Physics/Fluids/FluidGasCompute.hpp"
#include "Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp"
#include "Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp"

using namespace engine::physics::fluids;
using namespace engine::physics::fluids::frontier;
using orra::bench::Gpu;
using orra::bench::Picture;

namespace {

// --- Kernels and what they read --------------------------------------------------------------------------

using Kernel = id<MTLComputePipelineState>;
using Encoder = id<MTLComputeCommandEncoder>;
using Buffer = id<MTLBuffer>;

[[nodiscard]] Kernel kernel( Gpu& gpu, id<MTLLibrary> library, const char* name ) {
	NSError* problem = nil;
	id<MTLFunction> function = [library newFunctionWithName:@( name )];
	Kernel made = function == nil ? nil : [gpu.device() newComputePipelineStateWithFunction:function error:&problem];
	if ( made == nil )
		throw std::runtime_error( std::string( "The kernel " ) + name + " does not run here" );
	return made;
}

[[nodiscard]] Buffer room( Gpu& gpu, size_t bytes ) {
	Buffer made = [gpu.device() newBufferWithLength:bytes options:MTLResourceStorageModeShared];
	if ( made == nil )
		throw std::runtime_error( "There is no room on the GPU for " + std::to_string( bytes ) + " bytes" );
	return made;
}
template <class T> [[nodiscard]] Buffer filled( Gpu& gpu, const std::vector<T>& with ) {
	Buffer made = room( gpu, with.size() * sizeof( T ) );
	std::memcpy( made.contents, with.data(), with.size() * sizeof( T ) );
	return made;
}

// A kernel and its buffers, in the order it takes them, with its uniforms after them.
template <class T> void bound( Encoder encoder, Kernel with, std::initializer_list<Buffer> buffers, const T& uniforms ) {
	[encoder setComputePipelineState:with];
	NSUInteger at = 0;
	for ( Buffer each : buffers )
		[encoder setBuffer:each offset:0 atIndex:at++];
	[encoder setBytes:&uniforms length:sizeof( uniforms ) atIndex:at];
}

template <class F> void encoded( Gpu& gpu, F encode ) {
	gpu.run( [&]( id<MTLCommandBuffer> commands ) {
		Encoder encoder = [commands computeCommandEncoder];
		encode( encoder );
		[encoder endEncoding];
	} );
}

// --- A sheet of water ------------------------------------------------------------------------------------

constexpr uint32_t streetCells = 64;

// A column of water let go on a wet street that falls a little towards the right.
struct Street {
	float columnDepthM = .3f, columnRadiusM = 1.8f, filmDepthM = .01f;
	float fallM = .25f, manningN = .015f;
	float rainRateMps = 0.f, gravityMps2 = float( engine::units::kStandardGravityMps2 );
};

// A bench frame may contain several solver steps, or only part of one.
// Use the engine's rational clock. Carry forcing across the unsolved tail
// so a short pulse between two solver boundaries is charged exactly once.
struct FluidClock {
	using Ns = engine::tick::SimTimeNs;
	engine::tick::TickRate cadence{};
	Ns observed = 0, solved = 0;
	uint64_t ticks = 0;

	void begin( float dt ) {
		using namespace engine::tick;
		const auto hz = uint32_t( std::round( 1. / double( dt ) ) );
		cadence = hz && float( 1. / hz ) == dt
					  ? TickRate::hz( hz )
					  : TickRate::rational( uint32_t( kSecondNs ), uint32_t( std::round( double( dt ) * kSecondNs ) ) );
	}
	Ns until( orra::bench::Moment frame ) const {
		const double end = ( frame.seconds + frame.dt ) * engine::tick::kSecondNs;
		if ( !( end >= double( observed ) - 1. && end < double( engine::tick::kNeverNs ) ) )
			throw std::runtime_error( "Fluid sample is outside the engine clock" );
		return std::max( observed, Ns( end + .5 ) );
	}
	double seconds() const { return double( solved ) / engine::tick::kSecondNs; }
	bool due( Ns end ) const { return cadence.timeForTick( ticks + 1 ) <= end; }
	void advance( Ns end, auto solve ) {
		while ( due( end ) ) {
			const Ns next = cadence.timeForTick( ticks + 1 );
			solve( next - observed, next - solved );
			observed = solved = next;
			++ticks;
		}
	}
};

struct Flood {
	FluidClock clock;
	double pendingRainM = 0., gravityImpulse = 0.;

	void receive( const Street& in, FluidClock::Ns duration ) {
		const double seconds = double( duration ) / engine::tick::kSecondNs;
		pendingRainM += in.rainRateMps * seconds;
		gravityImpulse += in.gravityMps2 * seconds;
	}
	Kernel step = nil;
	// What the next step reads and what it writes, turned about after each.
	std::array<Buffer, 2> depth{}, flowX{}, flowY{};
	Buffer bed = nil, pore = nil, mask = nil, list = nil, splashes = nil, splashCount = nil;
	SweParams params{};
};

struct Sheet {
	double integratedSeconds = 0., pendingRainM = 0., waterVolumeM3 = 0.;
	float cellPitchM = 0.f, streetLengthM = 0.f;
	float centreDepthM = 0.f, lowSideDepthM = 0.f;
	uint32_t splashEvents = 0;
	std::vector<float> depthM;
	Picture surface;
};

struct Film {
	float depthM = .002f, dischargeM2S = .01f, manningN = .015f, viscosityM2S = 1.e-6f, dtS = 1.f / 60.f;
	float gravityMps2 = float( engine::units::kStandardGravityMps2 );
};

// --- The sea ---------------------------------------------------------------------------------------------

struct Buoy {
	simd_float2 posM{ 0.f, 0.f };
	float bathymetryDepthM = 60.f, pixelFootprintM = 0.f, shownM = 160.f;
};

struct Sea {
	Kernel evolve = nil, rows = nil, columns = nil;
	Buffer spectrum = nil, workA = nil, workB = nil, displacement = nil, normal = nil;
	OceanCouplerParams coupler{};

	[[nodiscard]] OceanSurfaceSample at( simd_float2 placeM, const Buoy& in ) const {
		return sampleOceanSurface( static_cast<const OceanHalf4*>( displacement.contents ),
								   static_cast<const OceanHalf4*>( normal.contents ), coupler, placeM.x, placeM.y,
								   in.bathymetryDepthM, OceanVec2{ 0.f, 0.f }, in.pixelFootprintM );
	}
};

struct Swell : OceanSurfaceSample {
	std::vector<float> heightM;
	Picture surface;
};

struct Forecast {
	float significantHeightM = 0.f;
	OceanMemoryFootprint footprint{};
	std::vector<OceanSpectrumParams> cascades;
};

// --- Fire ------------------------------------------------------------------------------------------------

// The engine test's fuel fire, and the water that puts it out.
struct Fire {
	float fuelRatePerS = 4.f, radiusM = .7f, targetTempExcessK = 380.f, sootRatePerS = .35f;
	float waterFluxKgM3S = 0.f, waterRadiusM = 1.4f;
	simd_float3 probePosM{ 32.f, 32.f, 3.6f };
};
constexpr VdbVec3 firePosM{ 32.f, 32.f, 3.f };

struct Flame {
	Kernel allocate = nil, inject = nil, forward = nil, correct = nil, react = nil, diverge = nil, relax = nil, project = nil,
		   probe = nil, evict = nil;
	Buffer table = nil, bricks = nil, indirect = nil, velocityA = nil, velocityB = nil, gasA = nil, gasB = nil, scratchA = nil,
		   scratchB = nil, emitters = nil, probes = nil, samples = nil;
	VdbSimParams params{};
	size_t lastEmitters = 0;

	template <class T> [[nodiscard]] static const T& first( Buffer from ) { return *static_cast<const T*>( from.contents ); }
};

struct Heat {
	float radiantHeatFluxWm2 = 0.f, convectiveHeatFluxWm2 = 0.f, gasTempK = 0.f, steamDensity = 0.f;
	float soot = 0.f, fuel = 0.f, gasSpeedMps = 0.f;
	uint32_t activeBrickCount = 0, activeHotBrickCount = 0, overflowCount = 0, evictedBrickCount = 0;
	// An upright cut through the fire: heat in red, soot in green, steam in blue.
	Picture heatSootSteam;
};

// --- A tank ----------------------------------------------------------------------------------------------

enum class Phase : uint32_t { Water = ApicPhaseWater, Oil = ApicPhaseOil, Honey = ApicPhaseHoney, Mud = ApicPhaseMud };

// A block of liquid let go against a ball that stands on the floor of a closed tank.
struct Dam {
	Phase liquid = Phase::Water;
	float columnHeightM = 1.2f, columnWidthM = .7f;
	float ballRadiusM = .22f, ballHeightM = .34f;
};

struct Tank {
	FluidClock clock;
	ApicLiquidGpuRunner runner;
	ApicSimParams params{};
	simd_float3 sampleDrag{}, totalDrag{};
};

struct Splash {
	double integratedSeconds = 0.;
	simd_float3 buoyancyN{}, dragImpulseNs{}, totalDragImpulseNs{};
	int32_t submergedCellCount = 0, contactCellCount = 0;
	std::vector<simd_float3> posM;
};

const orra::bench::Bound fluids{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Physics/Fluids/FluidGasCompute.hpp", "Shallow-water flood down a wet street" )
		.config<FluidGasComputeConfig>()
		.input<Street>()
		.limit( "columnDepthM", 0., 1. )
		.limit( "columnRadiusM", .25, 6. )
		.limit( "filmDepthM", 0., .2 )
		.limit( "fallM", 0., 2. )
		.limit( "manningN", 0., .1 )
		.limit( "gravityMps2", 0., 50. )
		.limit( "rainRateMps", 0., .001 )
		.make( []( Gpu& gpu, const FluidGasComputeConfig& config, const Street& in ) {
			constexpr uint32_t cells = streetCells * streetCells;
			Flood made;
			SweParams& p = made.params;
			p = config.makeSweParams( streetCells, streetCells, in.gravityMps2 );
			made.clock.begin( p.dtS );
			const uint32_t tiles = p.tilesX * p.tilesY;
			made.step = kernel( gpu, gpu.library( "OrraMetal/Engine/Physics/Fluids/FluidGasCompute.metal" ), "sweFusedStepKernel" );
			std::vector<float> depth( cells ), still( cells, 0.f );
			std::vector<Vec4> bed( cells );
			for ( uint32_t y = 0; y < streetCells; ++y ) {
				for ( uint32_t x = 0; x < streetCells; ++x ) {
					const float outM = p.dxM * std::hypot( float( x ) - 20.f, float( y ) - streetCells / 2.f );
					depth[y * streetCells + x] = outM < in.columnRadiusM ? std::max( in.columnDepthM, in.filmDepthM ) : in.filmDepthM;
					bed[y * streetCells + x] = { in.fallM * ( 1.f - float( x ) / float( streetCells - 1 ) ), in.manningN, 0.f, 0.f };
				}
			}
			for ( Buffer __strong& each : made.depth )
				each = filled( gpu, depth );
			for ( std::array<Buffer, 2>* flow : { &made.flowX, &made.flowY } )
				for ( Buffer __strong& each : *flow )
					each = filled( gpu, still );
			made.bed = filled( gpu, bed );
			made.pore = filled( gpu, std::vector<Vec4>( cells, Vec4{} ) );
			made.mask = filled( gpu, std::vector<uint32_t>( ( tiles + 31 ) / 32, ~0u ) );
			made.list = filled( gpu, std::vector<uint32_t>( tiles, 0u ) );
			p.maxSplashEvents = 1024;
			made.splashes = room( gpu, p.maxSplashEvents * sizeof( FoamSplashEvent ) );
			made.splashCount = filled( gpu, std::vector<uint32_t>{ 0u } );
			return made;
		} )
		.step( []( Gpu& gpu, Flood& flood, const Street& in, orra::bench::Moment frame ) {
			const auto end = flood.clock.until( frame );
			// The kernels add to the count of splashes, and whoever dispatches them begins it anew.
			*static_cast<uint32_t*>( flood.splashCount.contents ) = 0u;
			if ( !flood.clock.due( end ) ) {
				flood.receive( in, end - flood.clock.observed );
				flood.clock.observed = end;
				return;
			}
			encoded( gpu, [&]( Encoder encoder ) {
				flood.clock.advance( end, [&]( auto interval, auto tick ) {
					flood.receive( in, interval );
					flood.params.rainRateMps = float( flood.pendingRainM / flood.clock.cadence.nominalStepSeconds() );
					flood.params.gravityMps2 = float( flood.gravityImpulse * engine::tick::kSecondNs / double( tick ) );
					flood.pendingRainM = flood.gravityImpulse = 0.;
					[encoder setComputePipelineState:flood.step];
					[encoder setBytes:&flood.params length:sizeof( flood.params ) atIndex:0];
					NSUInteger at = 1;
					for ( Buffer each : { flood.depth[0], flood.flowX[0], flood.flowY[0], flood.bed, flood.depth[1], flood.flowX[1],
										  flood.flowY[1], flood.pore, flood.mask, flood.list, flood.splashes, flood.splashCount } )
						[encoder setBuffer:each offset:0 atIndex:at++];
					[encoder dispatchThreadgroups:MTLSizeMake( flood.params.tilesX, flood.params.tilesY, 1 )
							threadsPerThreadgroup:MTLSizeMake( SweTileSize, SweTileSize, 1 )];
					std::swap( flood.depth[0], flood.depth[1] );
					std::swap( flood.flowX[0], flood.flowX[1] );
					std::swap( flood.flowY[0], flood.flowY[1] );
				} );
			} );
			flood.receive( in, end - flood.clock.observed );
			flood.clock.observed = end;
		} )
		.answer( []( const Flood& flood, const Street& in ) {
			const auto* depth = static_cast<const float*>( flood.depth[0].contents );
			const auto* middle = depth + streetCells / 2 * streetCells;
			Sheet out;
			out.integratedSeconds = flood.clock.seconds();
			out.cellPitchM = flood.params.dxM;
			out.streetLengthM = flood.params.width * out.cellPitchM;
			out.pendingRainM = flood.pendingRainM;
			out.centreDepthM = middle[20];
			out.lowSideDepthM = middle[streetCells - 6];
			out.splashEvents = *static_cast<const uint32_t*>( flood.splashCount.contents );
			out.depthM.assign( middle, middle + streetCells );
			out.surface.width = out.surface.height = streetCells;
			// As bright as it is deep, white where it is as deep as a third of the column was.
			const float white = std::max( in.columnDepthM / 3.f, .01f );
			out.surface.pixels.reserve( streetCells * streetCells );
			double sum = 0.;
			for ( uint32_t i = 0; i < streetCells * streetCells; ++i ) {
				sum += depth[i];
				out.surface.pixels.push_back( simd_float4{ depth[i] / white, depth[i] / white, depth[i] / white, 1.f } );
			}
			out.waterVolumeM3 = sum * out.cellPitchM * out.cellPitchM;
			return out;
		} )
		// The chart axis is static, but a config override can change the pitch.
		// Sample i lies at (i + 0.5) * cellPitchM, not at either boundary.
		.line( "depthM", "cellIndex", 0., streetCells - 1. )
		.during( 8., 60. );

	bind.at( "OrraMetal/Engine/Physics/Fluids/FluidGasCompute.hpp", "Film drag, viscous and by Manning roughness", "Film" )
		.input<Film>()
		.limit( "depthM", 1.e-5, 1. )
		.limit( "dischargeM2S", 0., 10. )
		.limit( "manningN", 0., .1 )
		.limit( "viscosityM2S", 0., .01 )
		.limit( "dtS", .001, .1 )
		.limit( "gravityMps2", 0., 50. )
		.answer( "keptDischargeM2S", []( const Film& in ) {
			return sweResist( in.dischargeM2S, in.dischargeM2S, in.depthM, in.gravityMps2 * in.manningN * in.manningN, in.dtS, in.viscosityM2S );
		} )
		.sweep( "depthM", 2.e-5, .1 );

	bind.at( "OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp", "JONSWAP sea surface by FFT" )
		.config<OceanSpectrumCouplerConfig>()
		.input<Buoy>()
		.limit( "bathymetryDepthM", 0., 200. )
		.limit( "pixelFootprintM", 0., 20. )
		.limit( "shownM", 10., 2000. )
		.make( []( Gpu& gpu, const OceanSpectrumCouplerConfig& config ) {
			id<MTLLibrary> library = gpu.library( "OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.metal" );
			const Kernel begin = kernel( gpu, library, "oceanInitJonswapSpectrum" );
			Sea made;
			made.evolve = kernel( gpu, library, "oceanEvolveSpectrum" );
			made.rows = kernel( gpu, library, "oceanStockhamFftRows" );
			made.columns = kernel( gpu, library, "oceanStockhamColsAndAssemble" );
			const size_t texels = size_t( config.fftDim ) * config.fftDim, cascades = config.cascadeCount;
			made.spectrum = room( gpu, cascades * texels * sizeof( OceanVec4 ) );
			made.workA = room( gpu, kOceanPackedChannels * texels * sizeof( OceanVec2 ) );
			made.workB = room( gpu, kOceanPackedChannels * texels * sizeof( OceanVec2 ) );
			made.displacement = room( gpu, cascades * texels * sizeof( OceanHalf4 ) );
			made.normal = room( gpu, cascades * texels * sizeof( OceanHalf4 ) );
			encoded( gpu, [&]( Encoder encoder ) {
				[encoder setComputePipelineState:begin];
				const auto params = makeOceanCascadeParams( config, 0.f );
				for ( size_t i = 0; i < params.size(); ++i ) {
					[encoder setBuffer:made.spectrum offset:i * texels * sizeof( OceanVec4 ) atIndex:0];
					[encoder setBytes:&params[i] length:sizeof( params[i] ) atIndex:1];
					[encoder dispatchThreads:MTLSizeMake( config.fftDim, config.fftDim, 1 )
						threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
				}
			} );
			return made;
		} )
		.step( []( Gpu& gpu, Sea& sea, const OceanSpectrumCouplerConfig& config, orra::bench::Moment moment ) {
			const float seconds = float( moment.seconds + moment.dt );
			const size_t texels = size_t( config.fftDim ) * config.fftDim;
			const MTLSize lane = MTLSizeMake( config.fftDim / 2, 1, 1 );
			sea.coupler = makeOceanCouplerParams( config, OceanVec2{ 0.f, 0.f }, seconds );
			encoded( gpu, [&]( Encoder encoder ) {
				const auto params = makeOceanCascadeParams( config, seconds );
				for ( size_t i = 0; i < params.size(); ++i ) {
					bound( encoder, sea.evolve, { sea.spectrum, sea.workA }, params[i] );
					[encoder setBufferOffset:i * texels * sizeof( OceanVec4 ) atIndex:0];
					[encoder dispatchThreads:MTLSizeMake( config.fftDim, config.fftDim, 1 )
						threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
					bound( encoder, sea.rows, { sea.workA, sea.workB }, params[i] );
					[encoder setThreadgroupMemoryLength:2 * config.fftDim * sizeof( OceanVec2 ) atIndex:0];
					[encoder dispatchThreadgroups:MTLSizeMake( config.fftDim, kOceanPackedChannels, 1 ) threadsPerThreadgroup:lane];
					bound( encoder, sea.columns, { sea.workB, sea.displacement, sea.normal }, params[i] );
					[encoder setBufferOffset:i * texels * sizeof( OceanHalf4 ) atIndex:1];
					[encoder setBufferOffset:i * texels * sizeof( OceanHalf4 ) atIndex:2];
					[encoder dispatchThreadgroups:MTLSizeMake( config.fftDim, 1, 1 ) threadsPerThreadgroup:lane];
				}
			} );
		} )
		.answer( []( const Sea& sea, const Buoy& in ) {
			constexpr uint32_t wide = 64;
			Swell out{ sea.at( in.posM, in ), {}, {} };
			for ( uint32_t i = 0; i < 2 * wide; ++i )
				out.heightM.push_back( sea.at( in.posM + simd_float2{ in.shownM * float( i ) / float( 2 * wide - 1 ), 0.f }, in ).displacementM.z );
			out.surface.width = out.surface.height = wide;
			// Mid grey is the still sea, and black and white are as far from it as the sea is said to be high.
			const float white = std::max( sea.coupler.refSignificantHeightM, .01f );
			for ( uint32_t i = 0; i < wide * wide; ++i ) {
				const simd_float2 place{ float( i % wide ) / float( wide ), float( i / wide ) / float( wide ) };
				const float light = .5f + .5f * sea.at( in.posM + in.shownM * place, in ).displacementM.z / white;
				out.surface.pixels.push_back( simd_float4{ light, light, light, 1.f } );
			}
			out.surface.ready = true;
			return out;
		} )
		.line( "heightM", "acrossM", 0., 160. )
		.during( 20., 10. );

	bind.at( "OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp",
			 "Significant wave height and cascade bands by wind", "Spectrum" )
		.config<OceanSpectrumCouplerConfig>()
		.answer( []( const OceanSpectrumCouplerConfig& config ) {
			return Forecast{ jonswapAnalyticalHsM( config.windSpeedMps, config.fetchM ), computeOceanMemoryFootprint( config ),
							 makeOceanCascadeParams( config, 0.f ) };
		} )
		.sweep( "config.wind_speed_mps", 1., 40. );

	bind.at( "OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp", "Fuel fire and its quenching to steam" )
		.config<SparseFluidVdbConfig>()
		.input<Fire>()
		.limit( "fuelRatePerS", 0., 30. )
		.limit( "radiusM", .25, 4. )
		.limit( "targetTempExcessK", 0., 1800. )
		.limit( "sootRatePerS", 0., 5. )
		.limit( "waterFluxKgM3S", 0., 60. )
		.limit( "waterRadiusM", .25, 4. )
		.limit( "probePosM", 0., 64. )
		.make( []( Gpu& gpu, const SparseFluidVdbConfig& config ) {
			id<MTLLibrary> library = gpu.library( "OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.metal" );
			Flame made;
			made.allocate = kernel( gpu, library, "vdbAllocateEmitterBricks" );
			made.inject = kernel( gpu, library, "vdbInjectEmitters" );
			made.forward = kernel( gpu, library, "vdbAdvectDualForward" );
			made.correct = kernel( gpu, library, "vdbAdvectDualBfeccCorrect" );
			made.react = kernel( gpu, library, "vdbCombustionBuoyancyVorticity" );
			made.diverge = kernel( gpu, library, "vdbComputeDivergence" );
			made.relax = kernel( gpu, library, "vdbRedBlackPressureTiled" );
			made.project = kernel( gpu, library, "vdbProjectAndExpandHalo" );
			made.probe = kernel( gpu, library, "vdbSampleRadiantHeat" );
			made.evict = kernel( gpu, library, "vdbEvictIdleBricks" );
			const size_t coarse = size_t( config.brickDimX ) * config.brickDimY * config.brickDimZ;
			const size_t voxels = size_t( config.maxActiveBricks ) * kVdbBrickVoxelCount;
			made.table = room( gpu, coarse * sizeof( uint32_t ) );
			made.bricks = room( gpu, config.maxActiveBricks * sizeof( VdbActiveBrickInfo ) );
			made.indirect = room( gpu, sizeof( VdbIndirectDispatch ) );
			for ( Buffer __strong* each : { &made.velocityA, &made.velocityB, &made.gasA, &made.gasB, &made.scratchA, &made.scratchB } )
				*each = room( gpu, voxels * sizeof( VdbHalf4 ) );
			made.emitters = room( gpu, config.maxEmitters * sizeof( VdbEmitterGpu ) );
			made.probes = room( gpu, sizeof( VdbRadiantProbeGpu ) );
			made.samples = room( gpu, sizeof( VdbRadiantHeatSample ) );
			made.params = makeVdbSimParams( config, VdbVec3{ 0.f, 0.f, 0.f }, 1u, 1u, 0u );
			const Kernel clearTable = kernel( gpu, library, "vdbResetPageTable" ), clearPools = kernel( gpu, library, "vdbZeroBrickPools" );
			encoded( gpu, [&]( Encoder encoder ) {
				bound( encoder, clearTable, { made.table, made.indirect }, made.params );
				[encoder dispatchThreads:MTLSizeMake( coarse, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				bound( encoder, clearPools, { made.velocityA, made.gasA, made.velocityB, made.gasB, made.scratchA, made.scratchB }, made.params );
				[encoder dispatchThreads:MTLSizeMake( voxels, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
			} );
			return made;
		} )
		.step( []( Gpu& gpu, Flame& flame, const Fire& in ) {
			std::vector<VdbEmitterGpu> emitters;
			if ( in.fuelRatePerS > 0.f )
				emitters.push_back( makeFuelFireEmitter( firePosM, in.radiusM, VdbVec3{ 0.f, 0.f, .2f }, in.fuelRatePerS,
														 in.targetTempExcessK, in.sootRatePerS ) );
			if ( in.waterFluxKgM3S > 0.f )
				emitters.push_back( makeWaterQuenchEmitter( firePosM + VdbVec3{ 0.f, 0.f, .2f }, in.waterRadiusM,
															VdbVec3{ 0.f, 0.f, .3f }, in.waterFluxKgM3S ) );
			const VdbRadiantProbeGpu probe = makeRadiantProbe( in.probePosM, .5f, VdbVec3{ 0.f, 0.f, -1.f }, .9f );
			std::memcpy( flame.emitters.contents, emitters.data(), emitters.size() * sizeof( VdbEmitterGpu ) );
			std::memcpy( flame.probes.contents, &probe, sizeof( probe ) );
			VdbSimParams& p = flame.params;
			p.emitterCount = uint32_t( emitters.size() );
			const bool placed = emitters.size() != flame.lastEmitters;
			flame.lastEmitters = emitters.size();
			encoded( gpu, [&]( Encoder encoder ) {
				const auto everyBrick = [&] {
					[encoder dispatchThreadgroupsWithIndirectBuffer:flame.indirect
											   indirectBufferOffset:0
											  threadsPerThreadgroup:MTLSizeMake( 8, 8, 4 )];
				};
				if ( placed && p.emitterCount ) {
					bound( encoder, flame.allocate, { flame.table, flame.bricks, flame.indirect, flame.emitters }, p );
					[encoder dispatchThreads:MTLSizeMake( p.brickDimX, p.brickDimY, p.brickDimZ )
						threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
				}
				if ( p.emitterCount ) {
					bound( encoder, flame.inject, { flame.bricks, flame.indirect, flame.emitters, flame.velocityA, flame.gasA }, p );
					everyBrick();
				}
				const bool corrected = p.useBfecc > 0;
				bound( encoder, flame.forward,
					   { flame.table, flame.bricks, flame.indirect, flame.velocityA, flame.gasA, corrected ? flame.scratchA : flame.velocityB,
						 corrected ? flame.scratchB : flame.gasB },
					   p );
				everyBrick();
				if ( corrected ) {
					bound( encoder, flame.correct,
						   { flame.table, flame.bricks, flame.indirect, flame.velocityA, flame.gasA, flame.scratchA, flame.scratchB,
							 flame.velocityB, flame.gasB },
						   p );
					everyBrick();
				}
				bound( encoder, flame.react,
					   { flame.table, flame.bricks, flame.indirect, flame.emitters, flame.velocityB, flame.gasB, flame.velocityA, flame.gasA,
						 flame.scratchA },
					   p );
				everyBrick();
				bound( encoder, flame.diverge, { flame.table, flame.bricks, flame.indirect, flame.velocityA, flame.scratchA }, p );
				everyBrick();
				// Four sweeps to a dispatch, as the engine's test runs them.
				VdbSimParams sweeps = p;
				sweeps.parity = 4;
				Buffer from = flame.scratchA, to = flame.scratchB;
				for ( uint32_t pass = 0; pass < std::max( 1u, ( p.pressureIters + 3 ) / 4 ); ++pass ) {
					bound( encoder, flame.relax, { flame.table, flame.bricks, flame.indirect, from }, sweeps );
					[encoder setBuffer:to offset:0 atIndex:5];
					everyBrick();
					std::swap( from, to );
				}
				bound( encoder, flame.project, { flame.table, flame.bricks, flame.indirect, from, flame.velocityA, flame.gasA }, p );
				everyBrick();
				bound( encoder, flame.probe, { flame.table, flame.velocityA, flame.gasA, flame.probes, flame.samples }, p );
				[encoder dispatchThreads:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 1, 1, 1 )];
				// Bricks with nothing left in them go back to the pool.
				if ( p.stepIndex % 8 == 7 ) {
					bound( encoder, flame.evict,
						   { flame.table, flame.bricks, flame.indirect, flame.velocityA, flame.gasA, flame.velocityB, flame.gasB,
							 flame.scratchA, flame.scratchB },
						   p );
					const VdbEvictParams idle{ 8u, 0u, 0u, 0u };
					[encoder setBytes:&idle length:sizeof( idle ) atIndex:10];
					[encoder dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
				}
			} );
			++p.stepIndex;
		} )
		.answer( []( const Flame& flame ) {
			const auto& sample = Flame::first<VdbRadiantHeatSample>( flame.samples );
			const auto& bricks = Flame::first<VdbIndirectDispatch>( flame.indirect );
			Heat out{ sample.heatFluxAndGasState.x, sample.heatFluxAndGasState.y, sample.heatFluxAndGasState.z, sample.heatFluxAndGasState.w,
					  sample.sootFuelSpeedMask.x, sample.sootFuelSpeedMask.y, sample.sootFuelSpeedMask.z, bricks.activeBrickCount,
					  bricks.activeHotBrickCount, bricks.overflowCount, bricks.evictedBrickCount, {} };
			Picture& cut = out.heatSootSteam;
			cut.width = cut.height = 64;
			const auto* table = static_cast<const uint32_t*>( flame.table.contents );
			const auto* gas = static_cast<const VdbHalf4*>( flame.gasA.contents );
			const int32_t left = int32_t( firePosM.x / flame.params.voxelDxM ) - 32, middle = int32_t( firePosM.y / flame.params.voxelDxM );
			for ( int32_t row = 63; row >= 0; --row )
				for ( int32_t column = 0; column < 64; ++column ) {
					const VdbVec4 at = sampleVdbVoxelHost( table, gas, flame.params, left + column, middle, row );
					cut.pixels.push_back( simd_float4{ at.y / 1000.f, at.z, at.w, 1.f } );
				}
			return out;
		} )
		.over( "fuelRatePerS", { { 0., 4. }, { 1.5, 4. }, { 1.5, 0. } } )
		.over( "waterFluxKgM3S", { { 0., 0. }, { 1.5, 0. }, { 1.5, 14. }, { 2.3, 14. }, { 2.3, 0. } } )
		.during( 3., 60. );

	bind.at( "OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp", "Dam break and buoyancy of a ball in it" )
		.config<ApicFlipLiquidConfig>()
		.input<Dam>()
		.limit( "columnHeightM", .2, 3. )
		.limit( "columnWidthM", .2, 1.5 )
		.limit( "ballRadiusM", .1, .8 )
		.limit( "ballHeightM", .1, 3. )
		.make( []( Gpu& gpu, const ApicFlipLiquidConfig& config, const Dam& in ) {
			auto made = std::make_unique<Tank>();
			made->runner.init( gpu.device(), gpu.queue(), gpu.library( "OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.metal" ), config );
			made->runner.uploadPhases( makeDefaultLiquidPhases( config ) );
			// Eight to a cell, as the config counts them, in a block against one wall.
			const float wall = float( config.boundaryMarginCells ) * config.gridDxM, gap = config.gridDxM / 2.f;
			std::vector<ApicLiquidParticle> parts;
			for ( float z = wall + gap / 2.f; z < wall + in.columnHeightM; z += gap )
				for ( float y = 1.5f; y < 2.3f; y += gap )
					for ( float x = wall + gap / 2.f; x < wall + in.columnWidthM && parts.size() < config.maxParticles; x += gap ) {
						ApicParticleUnpacked part{};
						part.pos = { x, y, z };
						part.phaseId = uint32_t( in.liquid );
						part.flags = ApicParticleActive;
						parts.push_back( engine::physics::fluids::frontier::detail::packApicParticle32( part ) );
					}
			made->runner.uploadParticles( parts );
			made->runner.uploadColliders( { makeApicSphereCollider( ApicVec3{ 1.4f, 1.9f, in.ballHeightM }, in.ballRadiusM ) } );
			made->params = makeApicSimParams( config, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( parts.size() ), 1u );
			made->clock.begin( made->params.dtS );
			return made;
		} )
		.step( []( Tank& tank, const ApicFlipLiquidConfig& config, orra::bench::Moment frame ) {
			// Feedback is cleared by the engine on every dispatch. Accumulate
			// impulses over the actual substeps and emit none for a repeated view.
			tank.sampleDrag = {};
			const auto end = tank.clock.until( frame );
			tank.clock.advance( end, [&]( auto, auto ) {
				(void)tank.runner.step( tank.params, config.pressureIterations );
				++tank.params.stepIndex;
				const auto& ball = *static_cast<const ApicRigidFeedbackGpu*>( tank.runner.bufFeedback.contents );
				const auto drag = rigidFeedbackDragImpulseNs( ball );
				tank.sampleDrag += drag;
				tank.totalDrag += drag;
			} );
			tank.clock.observed = end;
		} )
		.answer( []( const Tank& tank ) {
			const auto ball = tank.clock.ticks ? *static_cast<const ApicRigidFeedbackGpu*>( tank.runner.bufFeedback.contents ) : ApicRigidFeedbackGpu{};
			const auto* parts = static_cast<const ApicLiquidParticle*>( tank.runner.bufParticles.contents );
			Splash out{ tank.clock.seconds(), rigidFeedbackBuoyancyN( ball ), tank.sampleDrag, tank.totalDrag, ball.submergedCellCount, ball.contactCellCount, {} };
			for ( uint32_t i = 0; i < tank.params.particleCount; ++i )
				out.posM.push_back( simd_float3{ parts[i].posX, parts[i].posY, parts[i].posZ } );
			return out;
		} )
		.during( 1.2, 125. );
} };

} // namespace
