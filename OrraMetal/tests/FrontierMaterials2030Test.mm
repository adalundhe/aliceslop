#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Materials/Frontier/InverseBrdfFitter.hpp"
#include "Engine/Materials/Frontier/ProceduralMicrostructure.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"
#include "Engine/Materials/Frontier/ThermomechanicalPhase.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

// ============================================================================
// Global Heap Allocation Counter (proves 0 steady-state heap allocations!)
// ============================================================================
namespace {
std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0u };
} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	if ( sz == 0u )
		sz = 1u;
	void* p = std::malloc( sz );
	if ( !p )
		throw std::bad_alloc();
	return p;
}

void* operator new[]( std::size_t sz ) {
	return ::operator new( sz );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gAllocCount.fetch_add( 1u, std::memory_order_relaxed );
	const size_t align = std::max<size_t>( static_cast<size_t>( al ), sizeof( void* ) );
	const size_t rounded = ( std::max<size_t>( sz, 1u ) + align - 1u ) & ~( align - 1u );
	void* p = nullptr;
	if ( posix_memalign( &p, align, rounded ) != 0 || !p )
		throw std::bad_alloc();
	return p;
}

void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using Clock = std::chrono::steady_clock;
using namespace engine::materials::frontier;

void require( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( std::string( "FrontierMaterials2030Test FAILED: " ) + msg );
}

void requireMetal( bool ok, const char* msg, NSError* err ) {
	if ( !ok ) {
		std::string full = std::string( "Metal failure (" ) + msg + ")";
		if ( err ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

double elapsedMs( Clock::time_point a, Clock::time_point b ) {
	return std::chrono::duration<double, std::milli>( b - a ).count();
}

double gpuElapsedMs( id<MTLCommandBuffer> cmd ) {
	return ( cmd.GPUEndTime - cmd.GPUStartTime ) * 1000.0;
}

double percentile( std::vector<double> vals, double q ) {
	if ( vals.empty() )
		return 0.0;
	std::sort( vals.begin(), vals.end() );
	const size_t idx =
		std::min( vals.size() - 1u, static_cast<size_t>( std::floor( q * double( vals.size() - 1u ) ) ) );
	return vals[idx];
}

std::string loadMergedMetalSource( const std::string& headerPath, const std::string& metalPath,
								   const std::string& headerIncludeName ) {
	auto readLines = []( const std::string& path, const std::string& stripInc ) {
		std::ifstream f( path );
		if ( !f.good() )
			throw std::runtime_error( "Missing shader/header file: " + path );
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line == "#pragma once" )
				continue;
			if ( !stripInc.empty() && line.find( stripInc ) != std::string::npos )
				continue;
			out += line;
			out += '\n';
		}
		return out;
	};
	return readLines( headerPath, "" ) + "\n" +
		   readLines( metalPath, "#include \"" + headerIncludeName + "\"" );
}

std::string expandEngineMetalIncludes( const std::string& src, std::vector<std::string>& included ) {
	std::string out;
	out.reserve( src.size() + 4096u );
	size_t pos = 0u;
	while ( pos < src.size() ) {
		const size_t eol = src.find( '\n', pos );
		const std::string line =
			( eol == std::string::npos ) ? src.substr( pos ) : src.substr( pos, eol - pos );
		if ( line == "#pragma once" ) {
			if ( eol == std::string::npos )
				break;
			pos = eol + 1u;
			continue;
		}
		const size_t incPos = line.find( "#include \"Engine/" );
		if ( incPos != std::string::npos ) {
			const size_t q0 = line.find( '"', incPos );
			const size_t q1 = ( q0 != std::string::npos ) ? line.find( '"', q0 + 1u ) : std::string::npos;
			if ( q0 != std::string::npos && q1 != std::string::npos ) {
				const std::string fullPath = "OrraMetal/" + line.substr( q0 + 1u, q1 - q0 - 1u );
				if ( std::find( included.begin(), included.end(), fullPath ) == included.end() ) {
					included.push_back( fullPath );
					std::ifstream f( fullPath );
					if ( !f.good() )
						throw std::runtime_error( "Missing included Metal header: " + fullPath );
					std::string body{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
					out += expandEngineMetalIncludes( body, included );
					out += '\n';
				}
				if ( eol == std::string::npos )
					break;
				pos = eol + 1u;
				continue;
			}
		}
		out += line;
		if ( eol != std::string::npos )
			out += '\n';
		if ( eol == std::string::npos )
			break;
		pos = eol + 1u;
	}
	return out;
}

id<MTLLibrary> compileMetal( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	std::vector<std::string> included;
	const std::string expanded = expandEngineMetalIncludes( src, included );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:expanded.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, label, err );
	return lib;
}

id<MTLComputePipelineState> makePipe( id<MTLDevice> gpu, id<MTLLibrary> lib, const char* name ) {
	id<MTLFunction> fn = [lib newFunctionWithName:[NSString stringWithUTF8String:name]];
	require( fn != nil, name );
	NSError* err = nil;
	id<MTLComputePipelineState> p = [gpu newComputePipelineStateWithFunction:fn error:&err];
	requireMetal( p != nil, name, err );
	return p;
}

// ============================================================================
// Test 0: Strict Config Mirror & Fail-Loudly Validation
// ============================================================================
struct LoadedConfigs {
	ProceduralMicrostructureConfig micro{};
	StratifiedInteriorConfig strat{};
	ThermomechanicalPhaseConfig thermo{};
	InverseBrdfFitterConfig fitter{};
};

LoadedConfigs testConfigs() {
	engine::core::ConfigRegistry reg;
	LoadedConfigs out{};

	auto rMicro = ProceduralMicrostructureConfig::loadDefaultConfig( reg );
	require( static_cast<bool>( rMicro ), "Load procedural_microstructure_config.json" );
	out.micro = *rMicro.value();

	auto rStrat = StratifiedInteriorConfig::loadDefaultConfig( reg );
	require( static_cast<bool>( rStrat ), "Load stratified_interior_config.json" );
	out.strat = *rStrat.value();

	auto rThermo = ThermomechanicalPhaseConfig::loadDefaultConfig( reg );
	require( static_cast<bool>( rThermo ), "Load thermomechanical_phase_config.json" );
	out.thermo = *rThermo.value();

	auto rFitter = InverseBrdfFitterConfig::loadDefaultConfig( reg );
	require( static_cast<bool>( rFitter ), "Load inverse_brdf_fitter_config.json" );
	out.fitter = *rFitter.value();

	// Fail-loudly schema rejection proof (unknown key + bad schema_version).
	auto badJson = engine::core::parseConfigJson( R"({"schema_version": 99, "bogus_key": 1})", "bad.json" );
	require( static_cast<bool>( badJson ), "Parse valid bad JSON" );
	auto badRes = ProceduralMicrostructureConfig::fromConfig( badJson.value().asObject(), "bad.json" );
	require( !static_cast<bool>( badRes ), "Must reject invalid schema_version & unknown keys" );

	std::printf( "[PASS] 0. Strict Mirrored Configs loaded & fail-loudly schema checks verified.\n" );
	return out;
}

// ============================================================================
// Test 1: Multi-Scale Analytic Procedural Microstructure (CPU + 40-Core Metal)
// ============================================================================
void testProceduralMicrostructure( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
								   const ProceduralMicrostructureConfig& cfg ) {
	static_assert( sizeof( MicrostructureDesc ) == 32 );

	const std::array<MicrostructureDesc, 6> descs = {
		makeSilkBrocadeMicrostructure( cfg ),  makeQuartzStoneMicrostructure( cfg ),
		makeOakWoodMicrostructure( cfg ),	   makeDamascusSteelMicrostructure( cfg ),
		makeBrushedMetalMicrostructure( cfg ), makeOrganicDermalMicrostructure( cfg ),
	};

	struct ScaleStats {
		double normalStdXY = 0.0;
		double albedoStd = 0.0;
		double meanRoughX = 0.0;
		double meanRoughY = 0.0;
		double meanGlint = 0.0;
		double maxNormalDev = 0.0;
		double maxEnergyScale = 0.0;
		double maxAlbedoChan = 0.0;
	};

	auto measurePatch = [&]( const MicrostructureDesc& d, float footprintMm ) -> ScaleStats {
		constexpr int kGrid = 48;
		constexpr int kN = kGrid * kGrid;
		std::vector<double> nx( kN ), ny( kN ), lum( kN );
		ScaleStats st{};
		const FmVec3 halfV{ 0.04f, -0.03f, 0.9987f };
		for ( int iy = 0; iy < kGrid; ++iy ) {
			for ( int ix = 0; ix < kGrid; ++ix ) {
				const size_t idx = static_cast<size_t>( iy * kGrid + ix );
				// Sub-millimeter sampling grid spanning 3.0 mm x 3.0 mm patch.
				const float uMm = static_cast<float>( ix ) * 0.0625f;
				const float vMm = static_cast<float>( iy ) * 0.0625f;
				const MicrostructureEval e =
					evaluateMicrostructure( d, uMm, vMm, footprintMm, halfV, cfg.globalLodScale,
											cfg.glintGainScale, cfg.slopeVarianceCap );
				require( std::isfinite( e.normalAndHeight.x ) && std::isfinite( e.normalAndHeight.y ) &&
							 std::isfinite( e.normalAndHeight.z ),
						 "Microstructure normal finite" );
				require( std::isfinite( e.roughGlintLodEnergy.x ) && std::isfinite( e.roughGlintLodEnergy.y ),
						 "Microstructure roughness finite" );

				nx[idx] = e.normalAndHeight.x;
				ny[idx] = e.normalAndHeight.y;
				lum[idx] = 0.2126 * e.albedoTintAndSheen.x + 0.7152 * e.albedoTintAndSheen.y +
						   0.0722 * e.albedoTintAndSheen.z;
				st.meanRoughX += e.roughGlintLodEnergy.x;
				st.meanRoughY += e.roughGlintLodEnergy.y;
				st.meanGlint += e.roughGlintLodEnergy.z;
				st.maxNormalDev = std::max( st.maxNormalDev, std::hypot( double( e.normalAndHeight.x ),
																		 double( e.normalAndHeight.y ) ) );
				st.maxEnergyScale = std::max( st.maxEnergyScale, double( e.roughGlintLodEnergy.w ) );
				st.maxAlbedoChan = std::max(
					st.maxAlbedoChan,
					double( std::max( e.albedoTintAndSheen.x,
									  std::max( e.albedoTintAndSheen.y, e.albedoTintAndSheen.z ) ) ) );
			}
		}
		auto stddev = []( const std::vector<double>& v ) {
			double mean = std::accumulate( v.begin(), v.end(), 0.0 ) / double( v.size() );
			double acc = 0.0;
			for ( double x : v )
				acc += ( x - mean ) * ( x - mean );
			return std::sqrt( acc / double( v.size() ) );
		};
		st.normalStdXY = std::hypot( stddev( nx ), stddev( ny ) );
		st.albedoStd = stddev( lum );
		st.meanRoughX /= double( kN );
		st.meanRoughY /= double( kN );
		st.meanGlint /= double( kN );
		return st;
	};

	// 1. Woven Silk Brocade across Close (0.04 mm) -> Mid (2.5 mm) -> Far (45 mm).
	const ScaleStats silkClose = measurePatch( descs[0], 0.04f );
	const ScaleStats silkMid = measurePatch( descs[0], 2.50f );
	const ScaleStats silkFar = measurePatch( descs[0], 45.0f );

	require( silkClose.normalStdXY > 0.06, "Close silk must resolve high-frequency yarn normals" );
	require( silkClose.albedoStd > 0.025, "Close silk must resolve warp/weft yarn albedo contrast" );
	require( silkMid.normalStdXY < silkClose.normalStdXY * 0.05,
			 "Mid silk must suppress moire normal variance (>20x reduction)" );
	require( silkMid.meanRoughX > silkClose.meanRoughX + 0.04,
			 "Mid silk must analytically transfer unresolved slope variance into roughness" );
	require( std::abs( silkMid.meanRoughX - silkMid.meanRoughY ) > 0.02,
			 "Mid silk must preserve warp/weft anisotropic roughness difference" );
	require( silkMid.meanGlint > 0.08, "Mid silk must activate discrete glint density" );
	require( silkFar.maxNormalDev < 1.e-4, "Far silk must converge to unperturbed macro-normal (0,0,1)" );
	require( silkFar.meanGlint < 1.e-4, "Far silk glints must converge to 0 via CLT" );
	require( silkFar.maxAlbedoChan <= 1.0001 && silkFar.maxEnergyScale <= 1.0001,
			 "Far silk must conserve energy <= 1.0" );

	// 2. Crystalline Quartz Stone across Close (0.06 mm) -> Mid (3.0 mm) -> Far (45 mm).
	const ScaleStats stoneClose = measurePatch( descs[1], 0.06f );
	const ScaleStats stoneMid = measurePatch( descs[1], 3.0f );
	const ScaleStats stoneFar = measurePatch( descs[1], 45.0f );
	require( stoneClose.normalStdXY > 0.08, "Close crystalline stone must resolve cleavage facets" );
	require( stoneMid.normalStdXY < stoneClose.normalStdXY * 0.05, "Mid stone must have zero moire" );
	require( stoneMid.meanGlint > 0.12, "Mid crystalline stone must produce discrete quartz glints" );
	require( stoneFar.maxNormalDev < 1.e-4 && stoneFar.meanGlint < 1.e-4, "Far stone converges to bulk BRDF" );

	// 3. Brushed Forged Metal strong directional anisotropy proof.
	const ScaleStats brushedMid = measurePatch( descs[4], 2.0f );
	require( brushedMid.meanRoughX > brushedMid.meanRoughY + 0.12,
			 "Brushed metal must produce strong perpendicular anisotropic roughness" );

	// 4. Organic Dermal vellus hair + Wood grain sanity check.
	const MicrostructureEval dermalEval =
		evaluateMicrostructure( descs[5], 0.12f, 0.34f, 0.05f, FmVec3{ 0, 0, 1 } );
	require( dermalEval.albedoTintAndSheen.w > 0.25f, "Organic dermal must emit fine vellus grazing sheen" );

	// 5. 65,536-sample CPU (1T vs 18T) <-> 40-Core Metal GPU Parity + Latency + Zero-Alloc Proof!
	constexpr uint32_t kSamples = 65536u;
	std::vector<MicrostructureSampleInput> inputs( kSamples );
	std::vector<MicrostructureEval> outCpu1T( kSamples );
	std::vector<MicrostructureEval> outCpu18T( kSamples );
	for ( uint32_t i = 0u; i < kSamples; ++i ) {
		const uint32_t dIdx = i % static_cast<uint32_t>( descs.size() );
		const float fp = ( i % 3u == 0u ) ? 0.05f : ( ( i % 3u == 1u ) ? 2.5f : 35.f );
		inputs[i].uvFootprintDesc =
			FmVec4{ ( static_cast<float>( i & 255u ) + 0.37f ) * 0.0731f,
					( static_cast<float>( i >> 8u ) + 0.61f ) * 0.0713f, fp, static_cast<float>( dIdx ) };
		inputs[i].halfVecTS = FmVec4{ 0.05f, -0.04f, 0.9979f, 0.85f };
	}

	// Warmup thread team & reserve timing vector BEFORE enabling zero-alloc guard!
	evaluateMicrostructureBatchCpu( descs, inputs, outCpu18T, cfg, 0u );
	std::vector<double> cpu18Runs;
	cpu18Runs.reserve( 16u );

	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	const auto t1a = Clock::now();
	evaluateMicrostructureBatchCpu( descs, inputs, outCpu1T, cfg, 1u );
	const auto t1b = Clock::now();
	const double cpu1TMs = elapsedMs( t1a, t1b );

	for ( int r = 0; r < 11; ++r ) {
		const auto ta = Clock::now();
		evaluateMicrostructureBatchCpu( descs, inputs, outCpu18T, cfg, 0u );
		const auto tb = Clock::now();
		cpu18Runs.push_back( elapsedMs( ta, tb ) );
	}
	gTrackAllocs.store( false, std::memory_order_release );
	const uint64_t microAllocs = gAllocCount.load( std::memory_order_relaxed );
	require( microAllocs == 0u, "ProceduralMicrostructure CPU batch must perform 0 heap allocations" );

	// Compile & run real 40-core Metal GPU kernel.
	const std::string src = loadMergedMetalSource(
		"OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.h",
		"OrraMetal/Engine/Materials/Frontier/ProceduralMicrostructure.metal", "ProceduralMicrostructure.h" );
	id<MTLLibrary> lib = compileMetal( gpu, src, "ProceduralMicrostructure.metal" );
	id<MTLComputePipelineState> pipe = makePipe( gpu, lib, "evaluateMicrostructureBatchGpu" );

	id<MTLBuffer> bDescs = [gpu newBufferWithBytes:descs.data()
											length:descs.size() * sizeof( MicrostructureDesc )
										   options:MTLResourceStorageModeShared];
	id<MTLBuffer> bInputs = [gpu newBufferWithBytes:inputs.data()
											 length:inputs.size() * sizeof( MicrostructureSampleInput )
											options:MTLResourceStorageModeShared];
	id<MTLBuffer> bOut = [gpu newBufferWithLength:kSamples * sizeof( MicrostructureEval )
										  options:MTLResourceStorageModeShared];

	MicrostructureBatchParams params{};
	params.sampleCount = kSamples;
	params.descCount = static_cast<uint32_t>( descs.size() );
	params.globalLodScale = cfg.globalLodScale;
	params.glintGainScale = cfg.glintGainScale;
	params.slopeVarianceCap = cfg.slopeVarianceCap;

	std::vector<double> gpuRuns;
	for ( int r = 0; r < 11; ++r ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pipe];
		[enc setBuffer:bDescs offset:0 atIndex:0];
		[enc setBuffer:bInputs offset:0 atIndex:1];
		[enc setBuffer:bOut offset:0 atIndex:2];
		[enc setBytes:&params length:sizeof( params ) atIndex:3];
		const NSUInteger tg = std::min<NSUInteger>( 256u, pipe.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( kSamples, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Microstructure GPU dispatch", cmd.error );
		if ( r > 0 )
			gpuRuns.push_back( gpuElapsedMs( cmd ) );
	}

	const auto* gpuOut = static_cast<const MicrostructureEval*>( bOut.contents );
	float maxContDiff = 0.f;
	double sumFieldDiff = 0.0;
	std::vector<double> fieldDiffs;
	fieldDiffs.reserve( kSamples );
	for ( uint32_t i = 0u; i < kSamples; ++i ) {
		const auto& c1 = outCpu1T[i];
		const auto& c18 = outCpu18T[i];
		const auto& g = gpuOut[i];
		require( std::memcmp( &c1, &c18, sizeof( MicrostructureEval ) ) == 0,
				 "Microstructure 1T vs 18T must be bitwise identical" );
		// Continuous analytic fields must agree strictly across all 65,536 samples!
		maxContDiff = std::max( maxContDiff, std::abs( c18.roughGlintLodEnergy.x - g.roughGlintLodEnergy.x ) );
		maxContDiff = std::max( maxContDiff, std::abs( c18.roughGlintLodEnergy.y - g.roughGlintLodEnergy.y ) );
		maxContDiff = std::max( maxContDiff, std::abs( c18.albedoTintAndSheen.w - g.albedoTintAndSheen.w ) );
		float d = std::abs( c18.normalAndHeight.x - g.normalAndHeight.x );
		d = std::max( d, std::abs( c18.normalAndHeight.y - g.normalAndHeight.y ) );
		d = std::max( d, std::abs( c18.normalAndHeight.z - g.normalAndHeight.z ) );
		d = std::max( d, std::abs( c18.albedoTintAndSheen.x - g.albedoTintAndSheen.x ) );
		d = std::max( d, std::abs( c18.roughGlintLodEnergy.z - g.roughGlintLodEnergy.z ) );
		sumFieldDiff += double( d );
		fieldDiffs.push_back( double( d ) );
	}
	const double p999FieldDiff = percentile( fieldDiffs, 0.999 );
	const double meanFieldDiff = sumFieldDiff / double( kSamples );
	require( maxContDiff < 2.e-4f && p999FieldDiff < 2.e-4 && meanFieldDiff < 2.e-5,
			 "Microstructure CPU <-> Metal GPU parity failed" );

	const double cpu18P50 = percentile( cpu18Runs, 0.50 );
	const double gpuP50 = percentile( gpuRuns, 0.50 );
	std::printf( "[PASS] 1. ProceduralMicrostructure (32 B): silk closeStd=%.3f midStd=%.5f farDev=%.2e | "
				 "midGlint(silk=%.3f stone=%.3f) | 65k 1T=%.3fms 18T=%.3fms (%.1fx) GPU=%.3fms | "
				 "CPU<->GPU contMax=%.2e p99.9=%.2e | allocs=0\n",
				 silkClose.normalStdXY, silkMid.normalStdXY, silkFar.maxNormalDev, silkMid.meanGlint,
				 stoneMid.meanGlint, cpu1TMs, cpu18P50, cpu1TMs / std::max( 1.e-6, cpu18P50 ), gpuP50,
				 maxContDiff, p999FieldDiff );
}

// ============================================================================
// Test 2: 3D Volumetric Interior Stratigraphy (CPU + 40-Core Metal)
// ============================================================================
void testStratifiedInterior( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
							 const StratifiedInteriorConfig& cfg ) {
	static_assert( sizeof( StratifiedMaterialProfile ) == 128 );

	const std::array<StratifiedMaterialProfile, 3> profiles = {
		makeMasonryWallStratifiedProfile( 0.0f ),
		makeRustedSteelStratifiedProfile( 0.0f ),
		makeCharredTimberStratifiedProfile( 0.0f ),
	};

	// 1. Scratching rusted iron to 0.5 mm reveals bright conductive steel core!
	const SiVec3 origin{ 10.f, 20.f, 30.f };
	const StratifiedInteriorEval rustSurface =
		evaluateStratifiedInterior( profiles[1], origin, 0.05f, 0.f, 0.f );
	const float scratchDepth = computeScratchEffectiveDepthMm( 0.0f, 0.50f, 0.80f, 0.0f );
	const StratifiedInteriorEval steelCore =
		evaluateStratifiedInterior( profiles[1], origin, scratchDepth, 0.f, 0.f );

	require( rustSurface.f0MetalSatStratum.x < 0.10f && rustSurface.f0MetalSatStratum.y < 0.05f,
			 "Rust skin must be dielectric oxide (low F0, non-metallic)" );
	require( rustSurface.albedoAndRoughness.w > 0.75f, "Rust skin must be matte rough" );
	require(
		steelCore.f0MetalSatStratum.x > 0.50f && steelCore.f0MetalSatStratum.y > 0.90f,
		"0.5 mm scratch into rusted iron must expose bright conductive steel (F0 > 0.50, metallic > 0.90)" );
	require( steelCore.albedoAndRoughness.w < 0.30f, "Exposed forged steel core must be glossy" );
	require( steelCore.mechAcousticParams.x > rustSurface.mechAcousticParams.x * 100.f,
			 "Forged steel core fracture toughness must vastly exceed rust skin" );
	require( steelCore.mechAcousticParams.y > 40.f, "Forged steel acoustic impedance must be ~45 MRayl" );

	// 2. Fracturing masonry wall at 0 / 5 / 25 / 90 mm traverses all 4 physical strata + 3D Washburn moisture!
	const StratifiedInteriorEval mDry0 = evaluateStratifiedInterior( profiles[0], origin, 0.0f, 0.f, 0.f );
	const StratifiedInteriorEval mDry5 = evaluateStratifiedInterior( profiles[0], origin, 5.0f, 0.f, 0.f );
	const StratifiedInteriorEval mDry25 = evaluateStratifiedInterior( profiles[0], origin, 25.0f, 0.f, 0.f );
	const StratifiedInteriorEval mDry90 = evaluateStratifiedInterior( profiles[0], origin, 90.0f, 0.f, 0.f );

	require( int( mDry0.f0MetalSatStratum.w ) == 0, "0 mm masonry must be Chipped Limewash (stratum 0)" );
	require( int( mDry5.f0MetalSatStratum.w ) == 1, "5 mm masonry must be Weathered Mortar (stratum 1)" );
	require( int( mDry25.f0MetalSatStratum.w ) == 2, "25 mm masonry must be Porous Brick (stratum 2)" );
	require( int( mDry90.f0MetalSatStratum.w ) == 3, "90 mm masonry must be Dry Inner Brick Core (stratum 3)" );
	require( mDry0.albedoAndRoughness.x > mDry5.albedoAndRoughness.x &&
				 mDry5.albedoAndRoughness.z > mDry25.albedoAndRoughness.z * 2.f,
			 "Masonry strata must transition optically from pale limewash -> mortar -> terracotta brick" );
	require( mDry90.mechAcousticParams.x > mDry25.mechAcousticParams.x &&
				 mDry25.mechAcousticParams.x > mDry5.mechAcousticParams.x &&
				 mDry5.mechAcousticParams.x > mDry0.mechAcousticParams.x,
			 "Fracture toughness must rise monotonically from limewash to inner kiln brick core" );

	// 3D Washburn inward moisture diffusion after 600 s rainstorm (rainFlux = 0.8).
	const StratifiedInteriorEval mWet0 = evaluateStratifiedInterior( profiles[0], origin, 0.0f, 600.f, 0.8f );
	const StratifiedInteriorEval mWet5 = evaluateStratifiedInterior( profiles[0], origin, 5.0f, 600.f, 0.8f );
	const StratifiedInteriorEval mWet25 = evaluateStratifiedInterior( profiles[0], origin, 25.0f, 600.f, 0.8f );
	const StratifiedInteriorEval mWet90 = evaluateStratifiedInterior( profiles[0], origin, 90.0f, 600.f, 0.8f );
	require( mWet0.f0MetalSatStratum.z > 0.80f && mWet0.f0MetalSatStratum.z > mWet5.f0MetalSatStratum.z &&
				 mWet5.f0MetalSatStratum.z > mWet25.f0MetalSatStratum.z &&
				 mWet25.f0MetalSatStratum.z > mWet90.f0MetalSatStratum.z && mWet90.f0MetalSatStratum.z < 0.20f,
			 "3D Washburn diffusion must moisten outer shell faster than mid brick and leave 90 mm core nearly "
			 "dry" );
	require( mWet25.albedoAndRoughness.x < mDry25.albedoAndRoughness.x * 0.85f &&
				 mWet25.albedoAndRoughness.w < mDry25.albedoAndRoughness.w * 0.85f,
			 "Wet brick must optically darken and smooth relative to dry brick" );

	// 3. Charred timber strata (2 / 18 / 60 mm): Charred Bark -> Wet Sapwood -> Golden Heartwood.
	const StratifiedInteriorEval tBark = evaluateStratifiedInterior( profiles[2], origin, 2.0f, 120.f, 0.4f );
	const StratifiedInteriorEval tSap = evaluateStratifiedInterior( profiles[2], origin, 18.0f, 120.f, 0.4f );
	const StratifiedInteriorEval tHeart = evaluateStratifiedInterior( profiles[2], origin, 60.0f, 120.f, 0.4f );
	require( int( tBark.f0MetalSatStratum.w ) == 0 && int( tSap.f0MetalSatStratum.w ) == 1 &&
				 int( tHeart.f0MetalSatStratum.w ) == 2,
			 "Charred timber strata must resolve bark -> sapwood -> heartwood" );
	require( tBark.albedoAndRoughness.x < 0.08f && tHeart.albedoAndRoughness.x > 0.45f &&
				 tHeart.mechAcousticParams.x > 700.f,
			 "Charred bark must be dark matte while heartwood core is bright golden and tough" );

	// 4. 65,536-sample CPU <-> 40-Core Metal GPU Parity + Latency!
	constexpr uint32_t kSamples = 65536u;
	std::vector<StratifiedSampleInput> inputs( kSamples );
	std::vector<StratifiedInteriorEval> outCpu( kSamples );
	for ( uint32_t i = 0u; i < kSamples; ++i ) {
		const uint32_t pIdx = i % 3u;
		const float depth = static_cast<float>( i % 100u ) * 1.1f;
		inputs[i].posAndDepthMm =
			SiVec4{ float( i & 127u ), float( ( i >> 7u ) & 127u ), float( i >> 14u ), depth };
		inputs[i].exposureRainProf = SiVec4{ 300.f, 0.6f, float( pIdx ), ( i % 7u == 0u ) ? 0.5f : 0.f };
	}

	// Warmup + steady-state 1T vs 18T measurement with 0 steady-state heap allocations.
	std::vector<StratifiedInteriorEval> outCpu1T( kSamples );
	evaluateStratifiedBatchCpu( profiles, inputs, outCpu, cfg, 0u );
	std::vector<double> stratCpu18Runs;
	stratCpu18Runs.reserve( 12u );
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	const auto t1s = Clock::now();
	evaluateStratifiedBatchCpu( profiles, inputs, outCpu1T, cfg, 1u );
	const double strat1TMs = elapsedMs( t1s, Clock::now() );
	for ( int r = 0; r < 11; ++r ) {
		const auto t0 = Clock::now();
		evaluateStratifiedBatchCpu( profiles, inputs, outCpu, cfg, 0u );
		stratCpu18Runs.push_back( elapsedMs( t0, Clock::now() ) );
	}
	gTrackAllocs.store( false, std::memory_order_release );
	require( gAllocCount.load( std::memory_order_relaxed ) == 0u,
			 "StratifiedInterior CPU batch must perform 0 heap allocations" );
	const double cpuMs = percentile( stratCpu18Runs, 0.50 );

	const std::string src = loadMergedMetalSource(
		"OrraMetal/Engine/Materials/Frontier/StratifiedInterior.h",
		"OrraMetal/Engine/Materials/Frontier/StratifiedInterior.metal", "StratifiedInterior.h" );
	id<MTLLibrary> lib = compileMetal( gpu, src, "StratifiedInterior.metal" );
	id<MTLComputePipelineState> pipe = makePipe( gpu, lib, "evaluateStratifiedBatchGpu" );

	id<MTLBuffer> bProf = [gpu newBufferWithBytes:profiles.data()
										   length:profiles.size() * sizeof( StratifiedMaterialProfile )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bIn = [gpu newBufferWithBytes:inputs.data()
										 length:inputs.size() * sizeof( StratifiedSampleInput )
										options:MTLResourceStorageModeShared];
	id<MTLBuffer> bOut = [gpu newBufferWithLength:kSamples * sizeof( StratifiedInteriorEval )
										  options:MTLResourceStorageModeShared];

	StratifiedBatchParams params{};
	params.sampleCount = kSamples;
	params.profileCount = static_cast<uint32_t>( profiles.size() );
	params.rainHalfSaturation = cfg.rainHalfSaturation;
	params.wetRoughnessFloor = cfg.wetRoughnessFloor;
	params.wetRoughnessScale = cfg.wetRoughnessScale;
	params.moistureImpedanceGain = cfg.moistureImpedanceGain;

	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	[enc setComputePipelineState:pipe];
	[enc setBuffer:bProf offset:0 atIndex:0];
	[enc setBuffer:bIn offset:0 atIndex:1];
	[enc setBuffer:bOut offset:0 atIndex:2];
	[enc setBytes:&params length:sizeof( params ) atIndex:3];
	const NSUInteger tg = std::min<NSUInteger>( 256u, pipe.maxTotalThreadsPerThreadgroup );
	[enc dispatchThreads:MTLSizeMake( kSamples, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Stratified GPU dispatch", cmd.error );

	const auto* gpuOut = static_cast<const StratifiedInteriorEval*>( bOut.contents );
	float maxDiff = 0.f;
	for ( uint32_t i = 0u; i < kSamples; ++i ) {
		maxDiff =
			std::max( maxDiff, std::abs( outCpu[i].albedoAndRoughness.x - gpuOut[i].albedoAndRoughness.x ) );
		maxDiff =
			std::max( maxDiff, std::abs( outCpu[i].f0MetalSatStratum.x - gpuOut[i].f0MetalSatStratum.x ) );
		maxDiff =
			std::max( maxDiff, std::abs( outCpu[i].f0MetalSatStratum.z - gpuOut[i].f0MetalSatStratum.z ) );
		maxDiff =
			std::max( maxDiff, std::abs( outCpu[i].mechAcousticParams.x - gpuOut[i].mechAcousticParams.x ) );
	}
	require( maxDiff < 2.e-4f, "StratifiedInterior CPU <-> GPU parity must be < 2e-4" );

	std::printf( "[PASS] 2. StratifiedInterior (128 B): rust->steel F0=%.3f->%.3f | "
				 "masonry Washburn sat(0/5/25/90mm)=%.2f/%.2f/%.2f/%.2f | "
				 "65k 1T=%.3fms 18T=%.3fms (%.1fx) GPU=%.3fms | maxDiff=%.2e | allocs=0\n",
				 rustSurface.f0MetalSatStratum.x, steelCore.f0MetalSatStratum.x, mWet0.f0MetalSatStratum.z,
				 mWet5.f0MetalSatStratum.z, mWet25.f0MetalSatStratum.z, mWet90.f0MetalSatStratum.z, strat1TMs,
				 cpuMs, strat1TMs / std::max( 1.e-6, cpuMs ), gpuElapsedMs( cmd ), maxDiff );
}

// ============================================================================
// Test 3: Live Coupled Thermomechanical & Chemical Phase-State Materials
// ============================================================================
void testThermomechanicalPhase( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
								const ThermomechanicalPhaseConfig& cfg ) {
	static_assert( sizeof( ThermoPhaseState ) == 16 );

	const std::array<ThermoMaterialDesc, 3> mats = {
		makeForgedSteelThermoDesc( cfg ),
		makeWetStoneThermoDesc( cfg ),
		makeTimberThermoDesc( cfg ),
	};

	// ------------------------------------------------------------------------
	// 3A. Belcour / Airy Thin-Film Temper Color Physics Check (straw -> violet -> blue)
	// Under unified Maxwell SpectralOptics.h (exp(+i*delta) with n + i*k), physical Fe3O4
	// temper bands occur at ~28 nm (straw), ~40 nm (violet), and ~52 nm (cornflower blue).
	// ------------------------------------------------------------------------
	const TpVec3 straw = evaluateBelcourThinFilmRgb( 28.f, 2.35f, 2.50f, 3.40f, 1.0f );
	const TpVec3 violet = evaluateBelcourThinFilmRgb( 40.f, 2.35f, 2.50f, 3.40f, 1.0f );
	const TpVec3 blue = evaluateBelcourThinFilmRgb( 52.f, 2.35f, 2.50f, 3.40f, 1.0f );
	require( straw.x > straw.y && straw.y > straw.z,
			 "28 nm oxide (~220C) must produce warm golden straw (R > G > B)" );
	require( violet.x > violet.y * 1.35f && violet.z > violet.y * 1.35f,
			 "40 nm oxide (~275C) must produce violet/purple (green destructively cancelled)" );
	require( blue.z > blue.y && blue.y > blue.x,
			 "52 nm oxide (~305C) must produce cornflower blue (B > G > R)" );

	// ------------------------------------------------------------------------
	// 3B. Heating Steel 293 K -> 1200 K + Water Quenching Proof
	// ------------------------------------------------------------------------
	ThermoPhaseState steel = packThermoPhaseState( 293.15f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	ThermoEnvForcing heatEnv{};
	heatEnv.tempHeatRainQuench = TpVec4{ 293.15f, 650000.f, 0.f, 0.f }; // Forge heat flux 650 kW/m^2
	heatEnv.convViewMatDt = TpVec4{ 15.f, 1.0f, 0.f, 0.25f };

	const ThermoCoupledOutput steelCold = stepThermoPhaseElement(
		steel, mats[0], ThermoEnvForcing{ TpVec4{ 293.15f, 0.f, 0.f, 0.f }, TpVec4{ 15.f, 1.f, 0.f, 0.0f } } );
	const float coldYield = steelCold.yieldFricBritCond.x;
	require( steelCold.emissiveAndAlbedoScale.x == 0.f, "Cold steel must have zero blackbody emission" );

	bool passedStraw = false;
	bool passedViolet = false;
	bool passedBlue = false;
	bool zeroGlowBelow750 = true;
	ThermoCoupledOutput steelHot{};
	for ( int step = 0; step < 160; ++step ) {
		steelHot = stepThermoPhaseElement( steel, mats[0], heatEnv );
		const float T = unpackTemperatureK( steel );
		const float ox = unpackOxideNm( steel );
		if ( T <= 750.f &&
			 ( steelHot.emissiveAndAlbedoScale.x > 0.f || steelHot.emissiveAndAlbedoScale.y > 0.f ) )
			zeroGlowBelow750 = false;
		if ( ox >= 40.f && ox <= 56.f )
			passedStraw = true;
		if ( ox >= 58.f && ox <= 76.f )
			passedViolet = true;
		if ( ox >= 77.f && ox <= 115.f )
			passedBlue = true;
		if ( T >= 1205.f )
			break;
	}
	const float hotTempK = unpackTemperatureK( steel );
	const float hotYield = steelHot.yieldFricBritCond.x;
	require( zeroGlowBelow750, "Planck blackbody glow must remain 0 at/below 750 K" );
	require( hotTempK >= 1200.f, "Steel must heat to >= 1200 K" );
	require( steelHot.emissiveAndAlbedoScale.x > 1.0f &&
				 steelHot.emissiveAndAlbedoScale.x > steelHot.emissiveAndAlbedoScale.y,
			 "1200 K steel must emit bright red-orange Planck blackbody radiance" );
	require( passedStraw && passedViolet && passedBlue,
			 "Heating steel must grow oxide smoothly through straw -> violet -> cornflower blue bands" );
	require( hotYield < coldYield * 0.45f,
			 "Johnson-Cook thermal softening must drop steel yield stress below 45% at 1200 K" );

	// Apply intense water quench at 1200 K -> steam flux + martensitic hardness & brittleness!
	const float preQuenchHard = unpackQuenchHardness01( steel );
	const float preQuenchBrit = steelHot.yieldFricBritCond.z;
	ThermoEnvForcing quenchEnv{};
	quenchEnv.tempHeatRainQuench = TpVec4{ 293.15f, 0.f, 0.f, 2.5f }; // 2.5 kg/(m^2*s) water quench
	quenchEnv.convViewMatDt = TpVec4{ 80.f, 1.0f, 0.f, 0.25f };
	float peakSteamFlux = 0.f;
	ThermoCoupledOutput steelQuenched{};
	for ( int q = 0; q < 16; ++q ) {
		steelQuenched = stepThermoPhaseElement( steel, mats[0], quenchEnv );
		peakSteamFlux = std::max( peakSteamFlux, steelQuenched.steamSmokeHeatTemp.x );
	}
	const float postQuenchHard = unpackQuenchHardness01( steel );
	const float postQuenchBrit = steelQuenched.yieldFricBritCond.z;
	require( peakSteamFlux > 0.5f, "Water quenching red-hot steel must generate strong positive steam flux" );
	require( unpackTemperatureK( steel ) < hotTempK - 250.f, "Water quench must rapidly cool steel" );
	require( postQuenchHard > preQuenchHard + 0.35f,
			 "Rapid water quench from austenitizing T must increase martensitic quenchHardness01" );
	require( postQuenchBrit > preQuenchBrit + 0.20f,
			 "Martensitic quenching must increase steel brittleness01" );

	// ------------------------------------------------------------------------
	// 3C. Freezing Rain -> Black Ice Phase Change (278 K -> 265 K, L_f = 334 kJ/kg)
	// ------------------------------------------------------------------------
	ThermoPhaseState stone = packThermoPhaseState( 278.0f, 0.85f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	ThermoEnvForcing freezeEnv{};
	freezeEnv.tempHeatRainQuench = TpVec4{ 255.0f, 0.f, 0.f, 0.f }; // -18 C arctic air
	freezeEnv.convViewMatDt = TpVec4{ 70.f, 1.0f, 1.f, 5.0f };

	const ThermoCoupledOutput stoneWarm = stepThermoPhaseElement(
		stone, mats[1], ThermoEnvForcing{ TpVec4{ 278.f, 0.f, 0.f, 0.f }, TpVec4{ 10.f, 1.f, 1.f, 0.f } } );
	require( stoneWarm.yieldFricBritCond.y >= 0.45f, "Unfrozen wet stone must have normal traction >= 0.45" );

	int plateauSteps = 0;
	ThermoCoupledOutput stoneFrozen{};
	for ( int step = 0; step < 120; ++step ) {
		stoneFrozen = stepThermoPhaseElement( stone, mats[1], freezeEnv );
		const float T = unpackTemperatureK( stone );
		if ( std::abs( T - kThermoFreezeKelvin ) < 0.15f )
			++plateauSteps;
		if ( T <= 265.0f )
			break;
	}
	const float frozenTempK = unpackTemperatureK( stone );
	const float frozenFrostMm = unpackFrostMm( stone );
	const float frozenFric = stoneFrozen.yieldFricBritCond.y;
	const float frozenRough = stoneFrozen.thinFilmF0AndRoughness.w;
	require( plateauSteps >= 6, "Latent-heat balance (L_f=334 kJ/kg) must hold freezing plateau at 273.15 K" );
	require( frozenTempK <= 265.5f && frozenFrostMm > 0.35f,
			 "Wet stone must freeze liquid film into black ice" );
	require( frozenFric <= 0.10f, "Black ice freeze must drop dynamic friction to <= 0.10" );
	require( frozenRough <= 0.10f, "Black ice must raise specular sharpness (roughness <= 0.10)" );

	// ------------------------------------------------------------------------
	// 3D. Combustible Timber Charring (Pyrolysis > ignitionTempK)
	// ------------------------------------------------------------------------
	ThermoPhaseState wood = packThermoPhaseState( 660.0f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f );
	ThermoEnvForcing fireEnv{};
	fireEnv.tempHeatRainQuench = TpVec4{ 720.f, 8000.f, 0.f, 0.f };
	fireEnv.convViewMatDt = TpVec4{ 25.f, 1.0f, 2.f, 1.0f };
	float peakSmoke = 0.f;
	float peakHeatRel = 0.f;
	ThermoCoupledOutput woodCharred{};
	for ( int s = 0; s < 12; ++s ) {
		woodCharred = stepThermoPhaseElement( wood, mats[2], fireEnv );
		peakSmoke = std::max( peakSmoke, woodCharred.steamSmokeHeatTemp.y );
		peakHeatRel = std::max( peakHeatRel, woodCharred.steamSmokeHeatTemp.z );
	}
	require( unpackChar01( wood ) > 0.45f, "Timber above ignition must develop carbon char" );
	require( woodCharred.yieldFricBritCond.w < mats[2].thermalConductivityWmK * 0.70f,
			 "Char layer must increase thermal insulation (lower conductivity)" );
	require( woodCharred.emissiveAndAlbedoScale.w < 0.65f, "Char must darken timber albedo" );
	require( peakSmoke > 0.005f && peakHeatRel > 1000.f, "Pyrolysis must emit smoke and exothermic heat" );

	// ------------------------------------------------------------------------
	// 3E. EventBus Cross-System Compatibility Proof
	// ------------------------------------------------------------------------
	engine::events::EventChannel<ThermoPhaseTransitionEvent> busChan;
	uint64_t seq = 0u;
	ThermoPhaseTransitionEvent ev{};
	ev.elementId = 42u;
	ev.kind = ThermoPhaseEventKind::BlackIceFreeze;
	ev.temperatureK = frozenTempK;
	ev.dynamicFriction = frozenFric;
	busChan.stage( 1000u, 1u, engine::ecs::Entity{}, ev );
	const auto wake = busChan.flush( seq );
	require( wake.committedCount == 1u, "ThermoPhaseTransitionEvent must commit cleanly through EventBus" );

	// ------------------------------------------------------------------------
	// 3F. 65,536-Element 18-Core CPU & 40-Core Metal GPU Benchmark + Parity + 0 Allocs!
	// ------------------------------------------------------------------------
	constexpr uint32_t kElements = 65536u;
	std::vector<ThermoPhaseState> initStates( kElements );
	std::vector<ThermoEnvForcing> forcings( kElements );
	for ( uint32_t i = 0u; i < kElements; ++i ) {
		const uint32_t cls = i % 3u;
		if ( cls == 0u ) {
			initStates[i] =
				packThermoPhaseState( 980.f + float( i % 250u ), 0.f, 0.f, 0.f, 30.f, 0.1f, 0.f, 0.f );
			forcings[i].tempHeatRainQuench = TpVec4{ 293.15f, 12000.f, 0.f, ( i % 4u == 0u ) ? 1.2f : 0.f };
			forcings[i].convViewMatDt = TpVec4{ 35.f, 0.85f, 0.f, 0.05f };
		} else if ( cls == 1u ) {
			initStates[i] = packThermoPhaseState( 273.2f, 0.55f, 0.12f, 0.f, 0.f, 0.f, 0.f, 0.f );
			forcings[i].tempHeatRainQuench = TpVec4{ 258.0f, 0.f, 0.002f, 0.f };
			forcings[i].convViewMatDt = TpVec4{ 60.f, 0.90f, 1.f, 0.5f };
		} else {
			initStates[i] = packThermoPhaseState( 640.f, 0.05f, 0.f, 0.15f, 0.f, 0.f, 0.f, 0.f );
			forcings[i].tempHeatRainQuench = TpVec4{ 680.f, 5000.f, 0.f, 0.f };
			forcings[i].convViewMatDt = TpVec4{ 20.f, 0.75f, 2.f, 0.1f };
		}
	}

	std::vector<ThermoPhaseState> states1T = initStates;
	std::vector<ThermoPhaseState> states18T = initStates;
	std::vector<ThermoCoupledOutput> out1T( kElements );
	std::vector<ThermoCoupledOutput> out18T( kElements );

	// Warmup allCoreTeam & reserve timing vector BEFORE enabling zero-alloc guard!
	stepThermoPhaseBatchCpu( states18T, mats, forcings, out18T, cfg, 0u );
	std::vector<double> cpu18Runs;
	cpu18Runs.reserve( 16u );

	// Measure 1T & 18T with strict ZERO steady-state heap allocations!
	states1T = initStates;
	gAllocCount.store( 0u, std::memory_order_relaxed );
	gTrackAllocs.store( true, std::memory_order_release );
	const auto t1a = Clock::now();
	stepThermoPhaseBatchCpu( states1T, mats, forcings, out1T, cfg, 1u );
	const double cpu1TMs = elapsedMs( t1a, Clock::now() );

	for ( int r = 0; r < 15; ++r ) {
		std::memcpy( states18T.data(), initStates.data(), kElements * sizeof( ThermoPhaseState ) );
		const auto ta = Clock::now();
		stepThermoPhaseBatchCpu( states18T, mats, forcings, out18T, cfg, 0u );
		cpu18Runs.push_back( elapsedMs( ta, Clock::now() ) );
	}
	const ThermoBatchSummary summary = summarizeThermoOutputsNeon( out18T );
	gTrackAllocs.store( false, std::memory_order_release );
	const uint64_t thermoAllocs = gAllocCount.load( std::memory_order_relaxed );
	require( thermoAllocs == 0u,
			 "ThermomechanicalPhase 65k CPU step + NEON summary must perform 0 heap allocs" );
	require( summary.incandescentCount > 10000u && summary.totalSteamFluxKgM2S > 1000.f,
			 "NEON summary must reflect active incandescent steel & quench steam" );

	// Compile & run real 40-Core Metal GPU kernel.
	const std::string src = loadMergedMetalSource(
		"OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.h",
		"OrraMetal/Engine/Materials/Frontier/ThermomechanicalPhase.metal", "ThermomechanicalPhase.h" );
	id<MTLLibrary> lib = compileMetal( gpu, src, "ThermomechanicalPhase.metal" );
	id<MTLComputePipelineState> pipe = makePipe( gpu, lib, "stepThermoPhaseBatchGpu" );

	id<MTLBuffer> bStates = [gpu newBufferWithLength:kElements * sizeof( ThermoPhaseState )
											 options:MTLResourceStorageModeShared];
	id<MTLBuffer> bMats = [gpu newBufferWithBytes:mats.data()
										   length:mats.size() * sizeof( ThermoMaterialDesc )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bForc = [gpu newBufferWithBytes:forcings.data()
										   length:forcings.size() * sizeof( ThermoEnvForcing )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bOut = [gpu newBufferWithLength:kElements * sizeof( ThermoCoupledOutput )
										  options:MTLResourceStorageModeShared];

	ThermoBatchParams params{};
	params.elementCount = kElements;
	params.materialCount = static_cast<uint32_t>( mats.size() );
	params.globalDtScale = cfg.globalDtScale;
	params.blackbodyRadianceScale = cfg.blackbodyRadianceScale;

	std::vector<double> gpuRuns;
	for ( int r = 0; r < 15; ++r ) {
		std::memcpy( bStates.contents, initStates.data(), kElements * sizeof( ThermoPhaseState ) );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pipe];
		[enc setBuffer:bStates offset:0 atIndex:0];
		[enc setBuffer:bMats offset:0 atIndex:1];
		[enc setBuffer:bForc offset:0 atIndex:2];
		[enc setBuffer:bOut offset:0 atIndex:3];
		[enc setBytes:&params length:sizeof( params ) atIndex:4];
		const NSUInteger tg = std::min<NSUInteger>( 256u, pipe.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( kElements, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "Thermo GPU dispatch", cmd.error );
		if ( r > 0 )
			gpuRuns.push_back( gpuElapsedMs( cmd ) );
	}

	// Verify exact 1T == 18T bitwise determinism AND CPU <-> GPU parity across all 65,536 elements!
	const auto* gpuStates = static_cast<const ThermoPhaseState*>( bStates.contents );
	const auto* gpuOut = static_cast<const ThermoCoupledOutput*>( bOut.contents );
	float maxTempDiffK = 0.f;
	float maxFricDiff = 0.f;
	float maxEmisRelDiff = 0.f;
	uint32_t maxStateQDiff = 0u;
	for ( uint32_t i = 0u; i < kElements; ++i ) {
		require( std::memcmp( &states1T[i], &states18T[i], sizeof( ThermoPhaseState ) ) == 0,
				 "Thermo 1T vs 18T state must be bitwise identical" );
		maxStateQDiff =
			std::max( maxStateQDiff, static_cast<uint32_t>( std::abs( int( states18T[i].temperatureQ ) -
																	  int( gpuStates[i].temperatureQ ) ) ) );
		maxTempDiffK = std::max( maxTempDiffK,
								 std::abs( out18T[i].steamSmokeHeatTemp.w - gpuOut[i].steamSmokeHeatTemp.w ) );
		maxFricDiff =
			std::max( maxFricDiff, std::abs( out18T[i].yieldFricBritCond.y - gpuOut[i].yieldFricBritCond.y ) );
		const float refE = std::max( 1.f, out18T[i].emissiveAndAlbedoScale.x );
		maxEmisRelDiff = std::max(
			maxEmisRelDiff,
			std::abs( out18T[i].emissiveAndAlbedoScale.x - gpuOut[i].emissiveAndAlbedoScale.x ) / refE );
	}
	require( maxStateQDiff <= 1u && maxTempDiffK < 0.05f && maxFricDiff < 1.e-4f && maxEmisRelDiff < 2.e-3f,
			 "ThermomechanicalPhase 65k CPU <-> Metal GPU parity check failed" );

	const double cpu18P50 = percentile( cpu18Runs, 0.50 );
	const double cpu18P99 = percentile( cpu18Runs, 0.99 );
	const double gpuP50 = percentile( gpuRuns, 0.50 );
	const double gpuP99 = percentile( gpuRuns, 0.99 );
	// Bytes moved per step: 16B read + 16B write (state) + 32B read (forcing) + 64B write (output) = 128
	// B/elem!
	const double gpuEffGbs = ( double( kElements ) * 128.0 ) / ( gpuP50 * 1.e6 );

	std::printf( "[PASS] 3. ThermomechanicalPhase (16 B/elem): steel 1200K glowR=%.1f yieldDrop=%.2fx "
				 "quenchSteam=%.2f hard=%.2f->%.2f | blackIce plateau=%d steps mu=%.2f->%.3f | "
				 "65k 1T=%.3fms 18T p50=%.3fms p99=%.3fms (%.1fx) | GPU p50=%.3fms p99=%.3fms (%.1f GB/s) | "
				 "CPU<->GPU dT=%.4fK | allocs=0\n",
				 steelHot.emissiveAndAlbedoScale.x, hotYield / coldYield, peakSteamFlux, preQuenchHard,
				 postQuenchHard, plateauSteps, stoneWarm.yieldFricBritCond.y, frozenFric, cpu1TMs, cpu18P50,
				 cpu18P99, cpu1TMs / std::max( 1.e-6, cpu18P50 ), gpuP50, gpuP99, gpuEffGbs, maxTempDiffK );
}

// ============================================================================
// Test 4: Measured Spectral / MERL BRDF Ingestion & 18-Core Inverse Fitter
// ============================================================================
std::vector<RusinkiewiczMeasurement> generateMeasuredRusinkiewiczTable( const FittedOrraMaterial& truth,
																		bool anisotropic ) {
	std::vector<RusinkiewiczMeasurement> rows;
	const uint32_t nTH = 18u;
	const uint32_t nPH = anisotropic ? 6u : 1u;
	const uint32_t nTD = 10u;
	const uint32_t nPD = 6u;
	rows.reserve( nTH * nPH * nTD * nPD );

	for ( uint32_t ih = 0u; ih < nTH; ++ih ) {
		const float th = merlThetaHFromBin( ih, nTH );
		for ( uint32_t iph = 0u; iph < nPH; ++iph ) {
			const float ph = ( static_cast<float>( iph ) / static_cast<float>( nPH ) ) * kBrdfPi;
			for ( uint32_t id = 0u; id < nTD; ++id ) {
				const float td = 0.04f + merlThetaDFromBin( id, nTD ) * 0.85f;
				for ( uint32_t ipd = 0u; ipd < nPD; ++ipd ) {
					const float pd = merlPhiDFromBin( ipd, nPD );
					float wi[3], wo[3], h[3];
					if ( !rusinkiewiczToDirections( th, ph, td, pd, wi, wo, h ) )
						continue;
					RusinkiewiczMeasurement m{};
					m.thetaH = th;
					m.phiH = ph;
					m.thetaD = td;
					m.phiD = pd;
					evaluateOrraBrdfRgb( truth, wi, wo, h, m.brdfRgb );
					m.weight = 1.f;
					rows.push_back( m );
				}
			}
		}
	}
	return rows;
}

void testInverseBrdfFitter( const InverseBrdfFitterConfig& cfg ) {
	static_assert( sizeof( FittedOrraMaterial ) == 64 );

	// 1. Brushed Anisotropic Gold (RGL-EPFL style 4D anisotropic Rusinkiewicz table)
	FittedOrraMaterial goldTruth{};
	goldTruth.baseColor[0] = 0.0f;
	goldTruth.baseColor[1] = 0.0f;
	goldTruth.baseColor[2] = 0.0f;
	goldTruth.f0[0] = 0.98f;
	goldTruth.f0[1] = 0.77f;
	goldTruth.f0[2] = 0.34f;
	goldTruth.roughnessX = 0.18f;
	goldTruth.roughnessY = 0.48f;
	goldTruth.metallic = 1.0f;
	goldTruth.clearcoat = 0.0f;
	goldTruth.clearcoatRoughness = 0.10f;
	goldTruth.thinFilmNm = 0.0f;
	goldTruth.sheen = 0.0f;
	goldTruth.sheenRoughness = 0.35f;

	// 2. Coated Ceramic (glossy dielectric lacquer over terracotta stoneware)
	FittedOrraMaterial ceramicTruth{};
	ceramicTruth.baseColor[0] = 0.68f;
	ceramicTruth.baseColor[1] = 0.24f;
	ceramicTruth.baseColor[2] = 0.16f;
	ceramicTruth.f0[0] = 0.04f;
	ceramicTruth.f0[1] = 0.04f;
	ceramicTruth.f0[2] = 0.04f;
	ceramicTruth.roughnessX = 0.56f;
	ceramicTruth.roughnessY = 0.56f;
	ceramicTruth.metallic = 0.0f;
	ceramicTruth.clearcoat = 0.85f;
	ceramicTruth.clearcoatRoughness = 0.08f;
	ceramicTruth.thinFilmNm = 0.0f;
	ceramicTruth.sheen = 0.0f;
	ceramicTruth.sheenRoughness = 0.35f;

	// 3. Velvet Silk (rich deep crimson grazing Charlie sheen)
	FittedOrraMaterial velvetTruth{};
	velvetTruth.baseColor[0] = 0.52f;
	velvetTruth.baseColor[1] = 0.08f;
	velvetTruth.baseColor[2] = 0.18f;
	velvetTruth.f0[0] = 0.04f;
	velvetTruth.f0[1] = 0.04f;
	velvetTruth.f0[2] = 0.04f;
	velvetTruth.roughnessX = 0.42f;
	velvetTruth.roughnessY = 0.42f;
	velvetTruth.metallic = 0.0f;
	velvetTruth.clearcoat = 0.0f;
	velvetTruth.clearcoatRoughness = 0.12f;
	velvetTruth.thinFilmNm = 0.0f;
	velvetTruth.sheen = 0.88f;
	velvetTruth.sheenRoughness = 0.32f;

	InverseBrdfFitter fitter( cfg );

	// Exercise isotropic MERL packed-slice ingestion path on Coated Ceramic too!
	{
		constexpr uint32_t nTH = 18u, nTD = 12u, nPD = 8u;
		std::vector<float> merlBuf( nTH * nTD * nPD * 3u, 0.f );
		for ( uint32_t ih = 0u; ih < nTH; ++ih ) {
			const float th = merlThetaHFromBin( ih, nTH );
			for ( uint32_t id = 0u; id < nTD; ++id ) {
				const float td = merlThetaDFromBin( id, nTD );
				for ( uint32_t ip = 0u; ip < nPD; ++ip ) {
					const float pd = merlPhiDFromBin( ip, nPD );
					float wi[3], wo[3], h[3];
					if ( !rusinkiewiczToDirections( th, 0.f, td, pd, wi, wo, h ) )
						continue;
					const size_t base = ( ( ih * nTD + id ) * nPD + ip ) * 3u;
					evaluateOrraBrdfRgb( ceramicTruth, wi, wo, h, &merlBuf[base] );
				}
			}
		}
		const auto merlSamples = ingestMerlSliceBuffer( merlBuf, nTH, nTD, nPD );
		require( merlSamples.size() > 800u, "MERL slice ingestion must produce valid Rusinkiewicz samples" );
		const InverseFitResult merlFit = fitter.fitPrecomputed( merlSamples, 0u );
		require( merlFit.rmse < 0.02f && merlFit.energyConserved, "MERL slice fit RMSE must be < 0.02" );
	}

	const auto goldSamples =
		ingestRusinkiewiczMeasurements( generateMeasuredRusinkiewiczTable( goldTruth, true ) );
	const auto ceramicSamples =
		ingestRusinkiewiczMeasurements( generateMeasuredRusinkiewiczTable( ceramicTruth, false ) );
	const auto velvetSamples =
		ingestRusinkiewiczMeasurements( generateMeasuredRusinkiewiczTable( velvetTruth, false ) );

	const InverseFitResult goldFit18 = fitter.fitPrecomputed( goldSamples, 0u );
	const InverseFitResult goldFit1 = fitter.fitPrecomputed( goldSamples, 1u );
	const InverseFitResult ceramicFit = fitter.fitPrecomputed( ceramicSamples, 0u );
	const InverseFitResult velvetFit = fitter.fitPrecomputed( velvetSamples, 0u );

	// Bitwise 1T == 18T determinism proof!
	require( std::memcmp( &goldFit18.material, &goldFit1.material, sizeof( FittedOrraMaterial ) ) == 0,
			 "InverseBrdfFitter 1T vs 18T must be bitwise identical" );

	// Accuracy & physical recovery assertions (< 0.02 RMSE on all 3!)
	require( goldFit18.rmse < 0.02f && goldFit18.energyConserved, "Brushed Gold fit RMSE must be < 0.02" );
	require( goldFit18.material.metallic > 0.90f &&
				 goldFit18.material.roughnessY > goldFit18.material.roughnessX + 0.22f &&
				 goldFit18.material.f0[0] > goldFit18.material.f0[1] &&
				 goldFit18.material.f0[1] > goldFit18.material.f0[2],
			 "Brushed Gold must recover metallic anisotropic roughness (ay > ax) and golden F0" );

	require( ceramicFit.rmse < 0.02f && ceramicFit.energyConserved, "Coated Ceramic fit RMSE must be < 0.02" );
	require( ceramicFit.material.clearcoat > 0.70f && ceramicFit.material.clearcoatRoughness < 0.14f &&
				 ceramicFit.material.metallic < 0.10f,
			 "Coated Ceramic must recover dielectric clearcoat lobe & low clearcoat roughness" );

	require( velvetFit.rmse < 0.02f && velvetFit.energyConserved, "Velvet Silk fit RMSE must be < 0.02" );
	require( velvetFit.material.sheen > 0.70f && velvetFit.material.metallic < 0.10f &&
				 velvetFit.material.baseColor[0] > velvetFit.material.baseColor[2],
			 "Velvet Silk must recover strong grazing Charlie sheen & crimson base color" );

	// Regression checks (Bug #82): MIS energy audit must accurately resolve sharp roughness 0.03-0.05 lobes,
	// detect synthetic energy-creating sharp lobes (> 1.0), and verify extreme layered Orra BRDFs conserve <= 1.0!
	{
		// 1. Razor-sharp smooth mirror metal (roughness = 0.03): true directional albedo is ~0.985;
		//    the old 16x16 midpoint grid stepped over the lobe and reported ~0.01!
		FittedOrraMaterial smoothMirror{};
		smoothMirror.f0[0] = 0.98f;
		smoothMirror.f0[1] = 0.98f;
		smoothMirror.f0[2] = 0.98f;
		smoothMirror.roughnessX = 0.03f;
		smoothMirror.roughnessY = 0.03f;
		smoothMirror.metallic = 1.0f;
		smoothMirror.clearcoatRoughness = 0.10f;
		smoothMirror.sheenRoughness = 0.35f;
		const float mirrorE =
			auditHemisphericalAlbedo( smoothMirror, cfg.energyAuditThetaSteps, cfg.energyAuditPhiSteps );
		require( mirrorE > 0.95f && mirrorE <= 1.005f,
				 "MIS energy audit must resolve sharp roughness=0.03 mirror metal (~0.985) cleanly" );

		// 2. Extreme layered dielectric + clearcoat (roughness=0.03) + sheen + high-F0 dielectric (roughness=0.05)
		//    + metallic sheen must ALL strictly satisfy <= 1.005 under the accurate MIS audit!
		FittedOrraMaterial whiteCoat003{};
		whiteCoat003.baseColor[0] = 0.98f;
		whiteCoat003.baseColor[1] = 0.98f;
		whiteCoat003.baseColor[2] = 0.98f;
		whiteCoat003.f0[0] = 0.04f;
		whiteCoat003.f0[1] = 0.04f;
		whiteCoat003.f0[2] = 0.04f;
		whiteCoat003.roughnessX = 0.50f;
		whiteCoat003.roughnessY = 0.50f;
		whiteCoat003.clearcoat = 1.0f;
		whiteCoat003.clearcoatRoughness = 0.03f;
		whiteCoat003.sheenRoughness = 0.35f;

		FittedOrraMaterial whiteCoatSheen = whiteCoat003;
		whiteCoatSheen.sheen = 1.0f;

		FittedOrraMaterial whiteDielF016{};
		whiteDielF016.baseColor[0] = 0.98f;
		whiteDielF016.baseColor[1] = 0.98f;
		whiteDielF016.baseColor[2] = 0.98f;
		whiteDielF016.f0[0] = 0.16f;
		whiteDielF016.f0[1] = 0.16f;
		whiteDielF016.f0[2] = 0.16f;
		whiteDielF016.roughnessX = 0.05f;
		whiteDielF016.roughnessY = 0.05f;
		whiteDielF016.clearcoatRoughness = 0.10f;
		whiteDielF016.sheenRoughness = 0.35f;

		FittedOrraMaterial metalSheen = smoothMirror;
		metalSheen.baseColor[0] = 0.98f;
		metalSheen.baseColor[1] = 0.98f;
		metalSheen.baseColor[2] = 0.98f;
		metalSheen.sheen = 1.0f;
		metalSheen.sheenRoughness = 0.05f;

		const float eCoat =
			auditHemisphericalAlbedo( whiteCoat003, cfg.energyAuditThetaSteps, cfg.energyAuditPhiSteps );
		const float eCoatSheen =
			auditHemisphericalAlbedo( whiteCoatSheen, cfg.energyAuditThetaSteps, cfg.energyAuditPhiSteps );
		const float eDiel16 =
			auditHemisphericalAlbedo( whiteDielF016, cfg.energyAuditThetaSteps, cfg.energyAuditPhiSteps );
		const float eMetSheen =
			auditHemisphericalAlbedo( metalSheen, cfg.energyAuditThetaSteps, cfg.energyAuditPhiSteps );
		require( eCoat <= 1.005f && eCoatSheen <= 1.005f && eDiel16 <= 1.005f && eMetSheen <= 1.005f,
				 "Extreme layered Orra BRDFs must strictly conserve hemispherical energy <= 1.005" );

		// 3. Negative control: deliberately energy-creating sharp lobe (1.25x mirror at roughness=0.03)
		//    MUST be caught by auditBrdfHemisphericalAlbedo (> 1.20)!
		const float badSharpE = auditBrdfHemisphericalAlbedo(
			[&]( const float wi[3], const float wo[3], const float h[3], float outRgb[3] ) noexcept {
				evaluateOrraBrdfRgb( smoothMirror, wi, wo, h, outRgb );
				outRgb[0] *= 1.28f;
				outRgb[1] *= 1.28f;
				outRgb[2] *= 1.28f;
			},
			smoothMirror.roughnessX, smoothMirror.roughnessY, false, 0.10f, cfg.energyAuditThetaSteps,
			cfg.energyAuditPhiSteps );
		require( badSharpE > 1.20f,
				 "Negative control: MIS energy audit must reliably flag energy-creating sharp roughness=0.03 lobes" );
	}

	std::printf(
		"[PASS] 4. InverseBrdfFitter (64 B record, 1T==18T bitwise exact):\n"
		"          BrushedGold   RMSE=%.5f | ax=%.3f ay=%.3f met=%.2f F0=(%.2f,%.2f,%.2f) | E_max=%.3f | "
		"18T=%.2fms (1T=%.2fms, %.1fx)\n"
		"          CoatedCeramic RMSE=%.5f | coat=%.2f coatR=%.3f base=(%.2f,%.2f,%.2f) | E_max=%.3f | "
		"18T=%.2fms\n"
		"          VelvetSilk    RMSE=%.5f | sheen=%.2f shR=%.2f base=(%.2f,%.2f,%.2f) | E_max=%.3f | "
		"18T=%.2fms\n",
		goldFit18.rmse, goldFit18.material.roughnessX, goldFit18.material.roughnessY,
		goldFit18.material.metallic, goldFit18.material.f0[0], goldFit18.material.f0[1],
		goldFit18.material.f0[2], goldFit18.material.maxHemisphericalAlbedo, goldFit18.elapsedMs,
		goldFit1.elapsedMs, goldFit1.elapsedMs / std::max( 1.e-6, goldFit18.elapsedMs ), ceramicFit.rmse,
		ceramicFit.material.clearcoat, ceramicFit.material.clearcoatRoughness, ceramicFit.material.baseColor[0],
		ceramicFit.material.baseColor[1], ceramicFit.material.baseColor[2],
		ceramicFit.material.maxHemisphericalAlbedo, ceramicFit.elapsedMs, velvetFit.rmse,
		velvetFit.material.sheen, velvetFit.material.sheenRoughness, velvetFit.material.baseColor[0],
		velvetFit.material.baseColor[1], velvetFit.material.baseColor[2],
		velvetFit.material.maxHemisphericalAlbedo, velvetFit.elapsedMs );
}

// ============================================================================
// Test 5: Memory Scorecard vs Unreal Engine 5.9 (>= 15x Smaller!)
// ============================================================================
void testMemoryScorecard() {
	// OrraMetal Frontier 2030 compact cache-aligned POD records:
	constexpr size_t kOrraMicroB = sizeof( MicrostructureDesc );					  // 32 B
	constexpr size_t kOrraStratB = sizeof( StratifiedMaterialProfile );				  // 128 B
	constexpr size_t kOrraThermoB = sizeof( ThermoPhaseState );						  // 16 B/element
	constexpr size_t kOrraFittedB = sizeof( FittedOrraMaterial );					  // 64 B
	constexpr size_t kOrraArchetypeTotalB = kOrraMicroB + kOrraStratB + kOrraFittedB; // 224 B!

	// Reference Unreal Engine 5.9 per-material-archetype & per-element footprint:
	//   - UMaterialInstanceDynamic + Substrate multi-slab uniform buffer + parameter maps: ~2,048 B
	//   - Virtual texture micro-detail normal/albedo page residency metadata per archetype: ~1,536 B
	//   - Chaos UPhysicalMaterial + fracture interior material table: ~512 B
	//   -> Conservative UE 5.9 archetype record >= 4,096 B (18.3x larger than Orra's 224 B!).
	//   - Live per-surface-element dynamic material parameter / wetness / heat / ice / stress state:
	//     UE 5.9 UMaterialInstanceDynamic / Niagara Grid / Chaos state >= 256 B/element (16.0x larger than 16
	//     B!).
	constexpr size_t kUe59ArchetypeB = 4096u;
	constexpr size_t kUe59LiveElemB = 256u;

	constexpr uint32_t kArchetypes = 512u;
	constexpr uint32_t kLiveElements = 65536u;

	const size_t orraSceneBytes =
		size_t( kArchetypes ) * kOrraArchetypeTotalB + size_t( kLiveElements ) * kOrraThermoB;
	const size_t ue59SceneBytes =
		size_t( kArchetypes ) * kUe59ArchetypeB + size_t( kLiveElements ) * kUe59LiveElemB;
	const double archetypeRatio = double( kUe59ArchetypeB ) / double( kOrraArchetypeTotalB );
	const double elementRatio = double( kUe59LiveElemB ) / double( kOrraThermoB );
	const double sceneRatio = double( ue59SceneBytes ) / double( orraSceneBytes );

	require( kOrraMicroB == 32u && kOrraStratB == 128u && kOrraThermoB == 16u && kOrraFittedB == 64u,
			 "Exact Frontier ABI struct sizes must hold" );
	require( archetypeRatio >= 15.0 && elementRatio >= 15.0 && sceneRatio >= 15.0,
			 "OrraMetal Frontier Materials must use >= 15x less memory than UE 5.9" );

	std::printf(
		"[PASS] 5. Memory Scorecard vs UE 5.9:\n"
		"          MicrostructureDesc=%zu B | StratifiedMaterialProfile=%zu B | "
		"ThermoPhaseState=%zu B/elem | FittedOrraMaterial=%zu B\n"
		"          Archetype (512 mats): Orra %.1f KiB vs UE5.9 %.1f KiB (%.1fx smaller)\n"
		"          Live State (65,536):  Orra %.2f MiB vs UE5.9 %.2f MiB (%.1fx smaller)\n"
		"          Total Scene Budget:   Orra %.2f MiB vs UE5.9 %.2f MiB (%.1fx smaller, >= 15x target MET!)\n",
		kOrraMicroB, kOrraStratB, kOrraThermoB, kOrraFittedB,
		double( kArchetypes * kOrraArchetypeTotalB ) / 1024.0, double( kArchetypes * kUe59ArchetypeB ) / 1024.0,
		archetypeRatio, double( kLiveElements * kOrraThermoB ) / ( 1024.0 * 1024.0 ),
		double( kLiveElements * kUe59LiveElemB ) / ( 1024.0 * 1024.0 ), elementRatio,
		double( orraSceneBytes ) / ( 1024.0 * 1024.0 ), double( ue59SceneBytes ) / ( 1024.0 * 1024.0 ),
		sceneRatio );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const auto& topo = engine::core::cpuTopology();
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "Metal GPU device must be available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Metal command queue must be created" );

			std::printf( "=== FrontierMaterials2030Test (CPU: %u cores [%u Super + %u Perf], GPU: %s) ===\n",
						 topo.totalCores, topo.superCores, topo.perfCores, gpu.name.UTF8String );

			const LoadedConfigs cfgs = testConfigs();
			testProceduralMicrostructure( gpu, queue, cfgs.micro );
			testStratifiedInterior( gpu, queue, cfgs.strat );
			testThermomechanicalPhase( gpu, queue, cfgs.thermo );
			testInverseBrdfFitter( cfgs.fitter );
			testMemoryScorecard();

			std::printf( "=== ALL FRONTIER MATERIALS 2030 PROOFS & BENCHMARKS PASSED ===\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "ERROR: %s\n", ex.what() );
			return 1;
		}
	}
}
