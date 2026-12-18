// Render: whether the GPU does what the CPU says it should, and what it reports when it does not.

#include "Studio/Bench/Gpu.hpp"
#include "Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.hpp"

#include <cmath>
#include <cstring>
#include <deque>

using namespace engine::render::diag;
using orra::bench::Gpu;

namespace {

const char* const kernels = "OrraMetal/Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.metal";

// One kernel of the kit, compiled by the kit's own helper, which keeps the line numbers of the file for its traps.
[[nodiscard]] id<MTLComputePipelineState> kernelOf( Gpu& gpu, NSString* name ) {
	orra::bench::busy( std::string( "compiling " ) + kernels );
	std::string problem;
	id<MTLLibrary> library = compileDiagnosticsMetalLibrary( gpu.device(), problem );
	if ( library == nil )
		throw std::runtime_error( problem );
	NSError* failed = nil;
	id<MTLFunction> function = [library newFunctionWithName:name];
	id<MTLComputePipelineState> made = function == nil ? nil : [gpu.device() newComputePipelineStateWithFunction:function error:&failed];
	if ( made == nil )
		throw std::runtime_error( std::string( "There is no kernel " ) + name.UTF8String );
	return made;
}

// --- The same arithmetic on both sides ---------------------------------------------------------------------

// What is compared: the members of what the kernel answers, in their order.
enum class Channel { EdgeAB, EdgeBA, Sin, Cos, Exp, Log, Sqrt, Acos, Atan2, Pow };

inline constexpr struct {
	const char* name;
	float SharedMathParityOutput::* member;
} scalars[] = { { "edgeAB", &SharedMathParityOutput::edgeAB },	   { "edgeBA", &SharedMathParityOutput::edgeBA },
				{ "sinVal", &SharedMathParityOutput::sinVal },	   { "cosVal", &SharedMathParityOutput::cosVal },
				{ "expVal", &SharedMathParityOutput::expVal },	   { "logVal", &SharedMathParityOutput::logVal },
				{ "sqrtVal", &SharedMathParityOutput::sqrtVal },   { "acosVal", &SharedMathParityOutput::acosVal },
				{ "atan2Val", &SharedMathParityOutput::atan2Val }, { "powVal", &SharedMathParityOutput::powVal } };

// The arguments of the engine's own test, with their ranges to choose. Exponentials run from 0.02 to 55 there, so
// that both tolerances of the config have a say in which of them pass.
struct Samples {
	Channel channel = Channel::Exp;
	uint32_t count = 4096;
	// Sines and cosines of angles from minus this to this, and exponentials likewise.
	float trigArgMaxRad = 6.f, expArgMax = 4.f;
	// Logarithms, roots and powers of 1.5 of values from 0.05 to this.
	float powBaseMax = 10.f;
	// What every thread adds to one 64-bit sum.
	uint32_t atomicDelta = 1100000;
	// How many representable numbers apart the two may be. With 0 only the config's tolerances are held to.
	uint32_t maxUlp = 0;
};

struct ParityKernel {
	id<MTLComputePipelineState> pipeline = nil;
};

struct Verdict {
	std::string channel;
	bool passed = false;
	uint64_t failureCount = 0, nonFiniteCount = 0;
	double maxAbsErr = 0., maxRelErr = 0., rmsErr = 0.;
	uint64_t maxUlpDiff = 0;
};

struct Parity {
	// Of the channel chosen, in the harness's own words and numbers.
	bool passed = false;
	uint64_t elementsScanned = 0, failureCount = 0, nonFiniteCount = 0;
	double maxAbsErr = 0., maxRelErr = 0., rmsErr = 0.;
	uint64_t maxUlpDiff = 0;
	std::string summary;
	// What the threads added up to on the GPU, and the same additions made one after another on the CPU.
	uint64_t gpuAtomicSum = 0, cpuAtomicSum = 0;
	std::vector<Verdict> channels;
	// The chosen channel from the first sample to the last, and how far apart the two sides are at each.
	std::vector<float> cpu, gpu;
	std::vector<double> ulpDistance;
};

[[nodiscard]] Verdict verdictOf( const char* channel, const ParityReport& report ) {
	return { channel, report.passed, report.failureCount, report.nonFiniteCount, report.maxAbsErr, report.maxRelErr, report.rmsErr,
			 report.maxUlpDiff };
}

// --- Traps -------------------------------------------------------------------------------------------------

// A grid of threads, one of which meets a NaN and one of which reads past the end of a buffer.
struct Trap {
	uint32_t width = 16, height = 8;
	uint32_t nanThreadX = 7, nanThreadY = 3, assertThreadX = 11, assertThreadY = 2;
	// Every thread whose own index is not under this fails the assertion as well.
	uint32_t bufferLimit = 128;
	uint32_t frameIndex = 42;
};

struct TrapKernel {
	id<MTLComputePipelineState> pipeline = nil;
};

struct Event {
	GpuDiagKind kind = GpuDiagKind::Trace;
	uint32_t line = 0, code = 0, threadX = 0, threadY = 0;
	std::string formatted;
};

struct Trapped {
	bool hasErrors = false;
	uint32_t recordedCount = 0, overflowCount = 0;
	uint32_t assertCount = 0, nonFiniteCount = 0, outOfBoundsCount = 0, writeIndex = 0, capacity = 0;
	uint64_t gpuAllocatedBytes = 0;
	// By the place of the thread. The ring keeps them as they came, which is not the same twice.
	std::vector<Event> events;
};

// --- A budget ----------------------------------------------------------------------------------------------

// Blocks asked of the allocator one a step, each given back when this many have been asked for after it.
struct Demand {
	float requestMiB = 16.f;
	uint32_t heldSteps = 24;
};

struct Pool {
	OrraBudgetedGpuAllocator allocator;
	std::deque<GpuAllocHandle> held;

	explicit Pool( const OrraGpuParityAndSafetyKitConfig& config ) { allocator.initialize( config ); }
};

struct Budget {
	bool granted = false;
	uint64_t budgetBytes = 0, liveAllocatedBytes = 0, peakAllocatedBytes = 0, remainingBytes = 0;
	uint32_t liveAllocationCount = 0;
	uint64_t totalAllocationCount = 0, rejectedAllocationCount = 0;
	// Why the block of this step was not given, in the allocator's words.
	std::string refused;
};

const orra::bench::Bound diagnostics{ []( orra::bench::Bindings& bind ) {
	const char* const header = "OrraMetal/Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.hpp";

	bind.at( header, "CPU against GPU parity of shared math kernels" )
		.also( "OrraMetal/Engine/Render/Diagnostics/OrraSharedMath.h" )
		.config<OrraGpuParityAndSafetyKitConfig>()
		.input<Samples>()
		.limit( "count", 2, 16384 )
		.limit( "trigArgMaxRad", 0., 1.e6 )
		.limit( "expArgMax", 0., 100. )
		.limit( "powBaseMax", .05, 1.e30 )
		.limit( "maxUlp", 0, 1024 )
		.make( []( Gpu& gpu ) { return ParityKernel{ kernelOf( gpu, @"orraSharedMathParityKernel" ) }; } )
		.answer( []( Gpu& gpu, const ParityKernel& kernel, const OrraGpuParityAndSafetyKitConfig& config, const Samples& in ) {
			const uint32_t count = in.count;
			std::vector<SharedMathParityInput> inputs( count );
			std::vector<SharedMathParityOutput> cpuOut( count );
			uint32_t low = 0, high = 0;
			for ( uint32_t i = 0; i < count; ++i ) {
				const float t = float( i ) / float( count - 1u ), angle = in.trigArgMaxRad * ( 2.f * t - 1.f );
				// The diagonals of the engine's test: some upright, with the sample on the edge or a hair off it.
				simd_float2 a = simd_make_float2( -123.456f + 247.123f * t, 45.678f - 91.234f * std::sin( angle ) );
				simd_float2 b = simd_make_float2( 89.101f - 178.321f * std::cos( angle ), -67.89f + 135.432f * t );
				if ( i % 16u == 0u )
					b.x = a.x;
				simd_float2 p = a + ( float( ( i * 37u ) % 101u ) / 100.f ) * ( b - a );
				if ( i % 3u == 1u )
					p.x += 1.e-5f;
				else if ( i % 3u == 2u )
					p.y -= 1.e-5f;
				// Normals all over the sphere, with both poles and the equator first.
				simd_float3 normal = simd_make_float3( 0.f, 0.f, 1.f );
				if ( i == 1u ) {
					normal = simd_make_float3( 0.f, 0.f, -1.f );
				} else if ( i == 2u ) {
					normal = simd_make_float3( 1.f, 0.f, 0.f );
				} else if ( i == 3u ) {
					normal = simd_make_float3( 1.f, 0.f, -0.f );
				} else if ( i > 3u ) {
					const float z = 1.f - 2.f * ( float( i ) + .5f ) / float( count );
					const float r = std::sqrt( std::max( 0.f, 1.f - z * z ) ), phi = float( i ) * 2.39996323f;
					normal = simd_normalize( simd_make_float3( r * std::cos( phi ), r * std::sin( phi ), z ) );
				}
				SharedMathParityInput& one = inputs[i];
				one.edgeAB = simd_make_float4( a.x, a.y, b.x, b.y );
				one.sampleTrig = simd_make_float4( p.x, p.y, angle, in.expArgMax * ( 2.f * t - 1.f ) );
				one.normalPow = simd_make_float4( normal, .05f + ( in.powBaseMax - .05f ) * t );
				// A little beyond what an arc cosine takes, which the wrapper clamps.
				one.acosArg = -1.0005f + 2.001f * t;
				one.atanY = i == 4u ? 0.f : std::sin( angle * 1.3f );
				one.atanX = i == 4u ? 0.f : std::cos( angle * .7f );
				one.atomicDelta = in.atomicDelta;
				cpuOut[i] = orraEvalSharedMathParity( one );
				orraAtomicAddU64( &low, &high, uint64_t( in.atomicDelta ) );
			}

			id<MTLBuffer> asked = [gpu.device() newBufferWithBytes:inputs.data()
															length:inputs.size() * sizeof( SharedMathParityInput )
														   options:MTLResourceStorageModeShared];
			id<MTLBuffer> answered = [gpu.device() newBufferWithLength:size_t( count ) * sizeof( SharedMathParityOutput )
															 options:MTLResourceStorageModeShared];
			id<MTLBuffer> sum = [gpu.device() newBufferWithLength:sizeof( GpuAtomicU64Result ) options:MTLResourceStorageModeShared];
			if ( asked == nil || answered == nil || sum == nil )
				throw std::runtime_error( "There is no room on the GPU for the samples" );
			std::memset( sum.contents, 0, sizeof( GpuAtomicU64Result ) );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				[encoder setComputePipelineState:kernel.pipeline];
				[encoder setBuffer:asked offset:0 atIndex:0];
				[encoder setBuffer:answered offset:0 atIndex:1];
				[encoder setBuffer:sum offset:0 atIndex:2];
				[encoder setBytes:&count length:sizeof( count ) atIndex:3];
				[encoder dispatchThreads:MTLSizeMake( count, 1, 1 )
					threadsPerThreadgroup:MTLSizeMake( std::min<NSUInteger>( 256, kernel.pipeline.maxTotalThreadsPerThreadgroup ), 1, 1 )];
				[encoder endEncoding];
			} );
			const std::span<const SharedMathParityOutput> gpuOut( static_cast<const SharedMathParityOutput*>( answered.contents ), count );

			ParityTolerance tolerance = OrraParityHarness::toleranceFromConfig( config );
			tolerance.maxUlp = in.maxUlp;
			Parity out;
			GpuAtomicU64Result total{};
			std::memcpy( &total, sum.contents, sizeof( total ) );
			out.gpuAtomicSum = orraCombineU64( total.lo, total.hi );
			out.cpuAtomicSum = orraCombineU64( low, high );
			for ( size_t at = 0; at < std::size( scalars ); ++at ) {
				std::vector<float> cpu( count ), told( count );
				for ( uint32_t i = 0; i < count; ++i ) {
					cpu[i] = cpuOut[i].*scalars[at].member;
					told[i] = gpuOut[i].*scalars[at].member;
				}
				const ParityReport report = OrraParityHarness::compareSpans( cpu, told, tolerance );
				out.channels.push_back( verdictOf( scalars[at].name, report ) );
				if ( at != size_t( in.channel ) )
					continue;
				out.passed = report.passed;
				out.elementsScanned = report.elementsScanned;
				out.failureCount = report.failureCount;
				out.nonFiniteCount = report.nonFiniteCount;
				out.maxAbsErr = report.maxAbsErr;
				out.maxRelErr = report.maxRelErr;
				out.rmsErr = report.rmsErr;
				out.maxUlpDiff = report.maxUlpDiff;
				out.summary = report.summary( scalars[at].name );
				for ( uint32_t i = 0; i < count; ++i )
					out.ulpDistance.push_back( double( ulpDistanceFloat( cpu[i], told[i] ) ) );
				out.cpu = std::move( cpu );
				out.gpu = std::move( told );
			}
			// The two axes that the kernel builds about each normal.
			std::vector<simd_float3> cpuAxis( count ), gpuAxis( count );
			for ( const bool tangent : { true, false } ) {
				for ( uint32_t i = 0; i < count; ++i ) {
					cpuAxis[i] = ( tangent ? cpuOut[i].tangentPad : cpuOut[i].bitangentPad ).xyz;
					gpuAxis[i] = ( tangent ? gpuOut[i].tangentPad : gpuOut[i].bitangentPad ).xyz;
				}
				out.channels.push_back( verdictOf( tangent ? "tangent" : "bitangent", OrraParityHarness::compareSpans( cpuAxis, gpuAxis, tolerance ) ) );
			}
			return out;
		} )
		.line( "cpu", "share", 0., 1. )
		.line( "gpu", "share", 0., 1. )
		.line( "ulpDistance", "share", 0., 1. )
		// One representable number apart is 1.2e-7 of a value, which is where the relative tolerance begins to pass all.
		.sweep( "config.default_parity_rel_tol", 0., 4.e-7 );

	bind.at( header, "In-shader assert and NaN trap ring", "Traps" )
		.config<OrraGpuParityAndSafetyKitConfig>()
		.input<Trap>()
		.limit( "width", 1, 64 )
		.limit( "height", 1, 64 )
		.limit( "nanThreadX", 0, 63 )
		.limit( "nanThreadY", 0, 63 )
		.limit( "assertThreadX", 0, 63 )
		.limit( "assertThreadY", 0, 63 )
		.limit( "bufferLimit", 0, 4096 )
		.make( []( Gpu& gpu ) { return TrapKernel{ kernelOf( gpu, @"orraGpuDiagTrapKernel" ) }; } )
		.answer( []( Gpu& gpu, const TrapKernel& kernel, const OrraGpuParityAndSafetyKitConfig& config, const Trap& in ) {
			OrraGpuDiagnosticBuffer ring;
			if ( !ring.initializeMetal( gpu.device(), config ) )
				throw std::runtime_error( "There is no room on the GPU for the ring" );
			if ( !ring.isEnabled() )
				throw std::runtime_error( "The kit is switched off, so nothing is trapped: enabled is false" );
			GpuDiagTrapUniforms uniforms{};
			uniforms.width = in.width;
			uniforms.height = in.height;
			uniforms.nanThreadX = in.nanThreadX;
			uniforms.nanThreadY = in.nanThreadY;
			uniforms.assertThreadX = in.assertThreadX;
			uniforms.assertThreadY = in.assertThreadY;
			uniforms.fileId = ring.registerFile( kernels );
			uniforms.bufferLimit = in.bufferLimit;
			id<MTLBuffer> values = [gpu.device() newBufferWithLength:size_t( in.width ) * in.height * sizeof( float )
															 options:MTLResourceStorageModeShared];
			if ( values == nil )
				throw std::runtime_error( "There is no room on the GPU for what the threads write" );
			ring.resetForFrame( in.frameIndex );
			gpu.run( [&]( id<MTLCommandBuffer> commands ) {
				id<MTLComputeCommandEncoder> encoder = [commands computeCommandEncoder];
				[encoder setComputePipelineState:kernel.pipeline];
				[encoder setBytes:&uniforms length:sizeof( uniforms ) atIndex:0];
				ring.bindToComputeEncoder( encoder, 1u, 2u );
				[encoder setBuffer:values offset:0 atIndex:3];
				[encoder dispatchThreads:MTLSizeMake( in.width, in.height, 1 ) threadsPerThreadgroup:MTLSizeMake( 8, 8, 1 )];
				[encoder endEncoding];
			} );
			const GpuDiagDrainReport report = ring.drainGpu();
			Trapped out{ report.hasErrors(),		 report.recordedCount,			 report.overflowCount,	  report.header.assertCount,
						 report.header.nonFiniteCount, report.header.outOfBoundsCount, report.header.writeIndex, report.header.capacity,
						 ring.gpuAllocatedBytes(),	 {} };
			for ( const DecodedGpuDiagEvent& event : report.events )
				out.events.push_back( { event.kind, event.line, event.code, event.threadX, event.threadY, event.formatted } );
			std::sort( out.events.begin(), out.events.end(), []( const Event& a, const Event& b ) {
				return std::tuple( a.threadY, a.threadX, uint32_t( a.kind ) ) < std::tuple( b.threadY, b.threadX, uint32_t( b.kind ) );
			} );
			return out;
		} )
		.sweep( "bufferLimit", 0, 128 );

	bind.at( header, "Hard VRAM budget under allocation pressure", "VRAM budget" )
		.config<OrraGpuParityAndSafetyKitConfig>()
		.input<Demand>()
		.limit( "requestMiB", 0., 4096. )
		.limit( "heldSteps", 1, 240 )
		.make( []( const OrraGpuParityAndSafetyKitConfig& config ) { return Pool( config ); } )
		.step( []( Pool& pool, const Demand& in ) {
			while ( pool.held.size() >= in.heldSteps ) {
				(void)pool.allocator.release( pool.held.front() );
				pool.held.pop_front();
			}
			Budget out;
			auto asked = pool.allocator.reserveBytes( uint64_t( double( in.requestMiB ) * 1048576. ), "streamed texture page" );
			out.granted = bool( asked );
			if ( asked )
				pool.held.push_back( asked.value() );
			else
				out.refused = asked.error().message;
			out.budgetBytes = pool.allocator.budgetBytes();
			out.liveAllocatedBytes = pool.allocator.liveAllocatedBytes();
			out.peakAllocatedBytes = pool.allocator.peakAllocatedBytes();
			out.remainingBytes = pool.allocator.remainingBytes();
			out.liveAllocationCount = pool.allocator.liveAllocationCount();
			out.totalAllocationCount = pool.allocator.totalAllocationCount();
			out.rejectedAllocationCount = pool.allocator.rejectedAllocationCount();
			return out;
		} )
		// Pages of 16 MiB fit the budget of the config, pages of 40 MiB do not, and small ones give the room back.
		.over( "requestMiB", { { 0., 16. }, { 1.5, 16. }, { 1.5, 40. }, { 3.5, 40. }, { 3.5, 8. } } )
		.during( 5., 30. );
} };

} // namespace
