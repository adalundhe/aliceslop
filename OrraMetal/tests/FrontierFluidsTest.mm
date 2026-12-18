#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp"
#include "Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.hpp"
#include "Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace engine::physics::fluids::frontier;
using namespace engine::physics::fluids::frontier::detail;

void require( bool ok, const char* msg ) {
	if ( !ok )
		throw std::runtime_error( std::string( "FrontierFluidsTest FAILED: " ) + msg );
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

id<MTLLibrary> compileMetal( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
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

simd_float4x4 makeLookAtMatrix( simd_float3 eye, simd_float3 target, simd_float3 up ) {
	const simd_float3 f = simd_normalize( target - eye );
	const simd_float3 s = simd_normalize( simd_cross( f, up ) );
	const simd_float3 u = simd_cross( s, f );
	simd_float4x4 m = matrix_identity_float4x4;
	m.columns[0] = simd_make_float4( s.x, u.x, -f.x, 0.f );
	m.columns[1] = simd_make_float4( s.y, u.y, -f.y, 0.f );
	m.columns[2] = simd_make_float4( s.z, u.z, -f.z, 0.f );
	m.columns[3] = simd_make_float4( -simd_dot( s, eye ), -simd_dot( u, eye ), simd_dot( f, eye ), 1.f );
	return m;
}

simd_float4x4 makePerspectiveMatrix( float fovYRad, float aspect, float nearZ, float farZ ) {
	const float f = 1.f / std::tan( 0.5f * fovYRad );
	simd_float4x4 m{};
	m.columns[0] = simd_make_float4( f / aspect, 0.f, 0.f, 0.f );
	m.columns[1] = simd_make_float4( 0.f, f, 0.f, 0.f );
	m.columns[2] = simd_make_float4( 0.f, 0.f, farZ / ( nearZ - farZ ), -1.f );
	m.columns[3] = simd_make_float4( 0.f, 0.f, ( farZ * nearZ ) / ( nearZ - farZ ), 0.f );
	return m;
}

// ===========================================================================
// 1. Sparse VDB Gas & Reactive Combustion GPU Runner
// ===========================================================================
struct SparseVdbGpuRunner {
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLComputePipelineState> pResetTable = nil;
	id<MTLComputePipelineState> pZeroPools = nil;
	id<MTLComputePipelineState> pAllocEmitters = nil;
	id<MTLComputePipelineState> pInject = nil;
	id<MTLComputePipelineState> pAdvectFwd = nil;
	id<MTLComputePipelineState> pAdvectBfecc = nil;
	id<MTLComputePipelineState> pCombustion = nil;
	id<MTLComputePipelineState> pDiv = nil;
	id<MTLComputePipelineState> pRbPressureTiled = nil;
	id<MTLComputePipelineState> pProjectExpand = nil;
	id<MTLComputePipelineState> pEvictIdle = nil;
	id<MTLComputePipelineState> pRadiant = nil;

	id<MTLBuffer> bufBrickTable = nil;
	id<MTLBuffer> bufActiveBricks = nil;
	id<MTLBuffer> bufIndirect = nil;
	id<MTLBuffer> bufVelDivA = nil;
	id<MTLBuffer> bufChemA = nil;
	id<MTLBuffer> bufVelDivB = nil;
	id<MTLBuffer> bufChemB = nil;
	id<MTLBuffer> bufScratchA = nil;
	id<MTLBuffer> bufScratchB = nil;
	id<MTLBuffer> bufEmitters = nil;
	id<MTLBuffer> bufProbes = nil;
	id<MTLBuffer> bufSamples = nil;

	SparseFluidVdbConfig cfg{};

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib, const SparseFluidVdbConfig& c ) {
		gpu = dev;
		queue = q;
		cfg = c;
		pResetTable = makePipe( gpu, lib, "vdbResetPageTable" );
		pZeroPools = makePipe( gpu, lib, "vdbZeroBrickPools" );
		pAllocEmitters = makePipe( gpu, lib, "vdbAllocateEmitterBricks" );
		pInject = makePipe( gpu, lib, "vdbInjectEmitters" );
		pAdvectFwd = makePipe( gpu, lib, "vdbAdvectDualForward" );
		pAdvectBfecc = makePipe( gpu, lib, "vdbAdvectDualBfeccCorrect" );
		pCombustion = makePipe( gpu, lib, "vdbCombustionBuoyancyVorticity" );
		pDiv = makePipe( gpu, lib, "vdbComputeDivergence" );
		pRbPressureTiled = makePipe( gpu, lib, "vdbRedBlackPressureTiled" );
		pProjectExpand = makePipe( gpu, lib, "vdbProjectAndExpandHalo" );
		pEvictIdle = makePipe( gpu, lib, "vdbEvictIdleBricks" );
		pRadiant = makePipe( gpu, lib, "vdbSampleRadiantHeat" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		const size_t totalCoarse = size_t( cfg.brickDimX ) * cfg.brickDimY * cfg.brickDimZ;
		const size_t poolVoxels = size_t( cfg.maxActiveBricks ) * kVdbBrickVoxelCount;

		bufBrickTable = [gpu newBufferWithLength:totalCoarse * sizeof( uint32_t ) options:shrd];
		bufActiveBricks = [gpu newBufferWithLength:cfg.maxActiveBricks * sizeof( VdbActiveBrickInfo )
										   options:shrd];
		bufIndirect = [gpu newBufferWithLength:sizeof( VdbIndirectDispatch ) options:shrd];
		bufVelDivA = [gpu newBufferWithLength:poolVoxels * sizeof( VdbHalf4 ) options:shrd];
		bufChemA = [gpu newBufferWithLength:poolVoxels * sizeof( VdbHalf4 ) options:shrd];
		bufVelDivB = [gpu newBufferWithLength:poolVoxels * sizeof( VdbHalf4 ) options:priv];
		bufChemB = [gpu newBufferWithLength:poolVoxels * sizeof( VdbHalf4 ) options:priv];
		bufScratchA = [gpu newBufferWithLength:poolVoxels * sizeof( VdbVec2 ) options:priv];
		bufScratchB = [gpu newBufferWithLength:poolVoxels * sizeof( VdbHalf4 ) options:priv];
		bufEmitters = [gpu newBufferWithLength:cfg.maxEmitters * sizeof( VdbEmitterGpu ) options:shrd];
		bufProbes = [gpu newBufferWithLength:cfg.maxRadiantProbes * sizeof( VdbRadiantProbeGpu ) options:shrd];
		bufSamples = [gpu newBufferWithLength:cfg.maxRadiantProbes * sizeof( VdbRadiantHeatSample )
									  options:shrd];
		require( bufBrickTable && bufActiveBricks && bufIndirect && bufVelDivA && bufChemA && bufVelDivB &&
					 bufChemB && bufScratchA && bufScratchB && bufEmitters && bufProbes && bufSamples,
				 "SparseVdb buffer allocation failed" );
	}

	void reset( const VdbSimParams& params ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];

		const uint32_t totalCoarse = params.brickDimX * params.brickDimY * params.brickDimZ;
		[enc setComputePipelineState:pResetTable];
		[enc setBuffer:bufBrickTable offset:0 atIndex:0];
		[enc setBuffer:bufIndirect offset:0 atIndex:1];
		[enc setBytes:&params length:sizeof( params ) atIndex:2];
		[enc dispatchThreads:MTLSizeMake( totalCoarse, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

		const uint32_t poolVoxels = params.maxActiveBricks * kVdbBrickVoxelCount;
		[enc setComputePipelineState:pZeroPools];
		[enc setBuffer:bufVelDivA offset:0 atIndex:0];
		[enc setBuffer:bufChemA offset:0 atIndex:1];
		[enc setBuffer:bufVelDivB offset:0 atIndex:2];
		[enc setBuffer:bufChemB offset:0 atIndex:3];
		[enc setBuffer:bufScratchA offset:0 atIndex:4];
		[enc setBuffer:bufScratchB offset:0 atIndex:5];
		[enc setBytes:&params length:sizeof( params ) atIndex:6];
		[enc dispatchThreads:MTLSizeMake( poolVoxels, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];

		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	void evictIdleBricks( const VdbSimParams& params, uint32_t maxIdleFrames ) {
		const VdbEvictParams ev{ maxIdleFrames, 0u, 0u, 0u };
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pEvictIdle];
		[enc setBuffer:bufBrickTable offset:0 atIndex:0];
		[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
		[enc setBuffer:bufIndirect offset:0 atIndex:2];
		[enc setBuffer:bufVelDivA offset:0 atIndex:3];
		[enc setBuffer:bufChemA offset:0 atIndex:4];
		[enc setBuffer:bufVelDivB offset:0 atIndex:5];
		[enc setBuffer:bufChemB offset:0 atIndex:6];
		[enc setBuffer:bufScratchA offset:0 atIndex:7];
		[enc setBuffer:bufScratchB offset:0 atIndex:8];
		[enc setBytes:&params length:sizeof( params ) atIndex:9];
		[enc setBytes:&ev length:sizeof( ev ) atIndex:10];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "vdbEvictIdleBricks failed", cmd.error );
	}

	id<MTLCommandBuffer> stepAsync( VdbSimParams params, const std::vector<VdbEmitterGpu>& emitters,
									const std::vector<VdbRadiantProbeGpu>& probes = {}, bool doInject = true,
									bool doPressure = true, bool doExpand = true, bool doAllocEmitters = false,
									bool doUploadBuffers = true ) {
		params.emitterCount = uint32_t( emitters.size() );
		params.probeCount = uint32_t( probes.size() );
		if ( doUploadBuffers ) {
			if ( !emitters.empty() )
				std::memcpy( bufEmitters.contents, emitters.data(), emitters.size() * sizeof( VdbEmitterGpu ) );
			if ( !probes.empty() )
				std::memcpy( bufProbes.contents, probes.data(), probes.size() * sizeof( VdbRadiantProbeGpu ) );
		}

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		const MTLSize tgBrick = MTLSizeMake( 8, 8, 4 ); // 256 threads/brick

		// 1. Allocate coarse bricks overlapping newly placed / moved emitters.
		if ( !emitters.empty() && ( doAllocEmitters || params.stepIndex == 0u ) ) {
			[enc setComputePipelineState:pAllocEmitters];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufEmitters offset:0 atIndex:3];
			[enc setBytes:&params length:sizeof( params ) atIndex:4];
			[enc dispatchThreads:MTLSizeMake( params.brickDimX, params.brickDimY, params.brickDimZ )
				threadsPerThreadgroup:MTLSizeMake( 4, 4, 4 )];
		}

		// 2. Inject emitters into active bricks via indirect GPU dispatch.
		if ( doInject && !emitters.empty() ) {
			[enc setComputePipelineState:pInject];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:0];
			[enc setBuffer:bufIndirect offset:0 atIndex:1];
			[enc setBuffer:bufEmitters offset:0 atIndex:2];
			[enc setBuffer:bufVelDivA offset:0 atIndex:3];
			[enc setBuffer:bufChemA offset:0 atIndex:4];
			[enc setBytes:&params length:sizeof( params ) atIndex:5];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgBrick];
		}

		// 3. Fused Dual-Field Advection (Velocity + Chemistry in 1-2 passes instead of 4!).
		if ( params.useBfecc > 0u ) {
			[enc setComputePipelineState:pAdvectFwd];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufVelDivA offset:0 atIndex:3];
			[enc setBuffer:bufChemA offset:0 atIndex:4];
			[enc setBuffer:bufScratchA offset:0 atIndex:5];
			[enc setBuffer:bufScratchB offset:0 atIndex:6];
			[enc setBytes:&params length:sizeof( params ) atIndex:7];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgBrick];

			[enc setComputePipelineState:pAdvectBfecc];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufVelDivA offset:0 atIndex:3];
			[enc setBuffer:bufChemA offset:0 atIndex:4];
			[enc setBuffer:bufScratchA offset:0 atIndex:5];
			[enc setBuffer:bufScratchB offset:0 atIndex:6];
			[enc setBuffer:bufVelDivB offset:0 atIndex:7];
			[enc setBuffer:bufChemB offset:0 atIndex:8];
			[enc setBytes:&params length:sizeof( params ) atIndex:9];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgBrick];
		} else {
			[enc setComputePipelineState:pAdvectFwd];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufVelDivA offset:0 atIndex:3];
			[enc setBuffer:bufChemA offset:0 atIndex:4];
			[enc setBuffer:bufVelDivB offset:0 atIndex:5];
			[enc setBuffer:bufChemB offset:0 atIndex:6];
			[enc setBytes:&params length:sizeof( params ) atIndex:7];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgBrick];
		}

		// 4. Arrhenius Combustion + Water-to-Steam Quenching + Buoyancy + Vorticity (B -> A).
		[enc setComputePipelineState:pCombustion];
		[enc setBuffer:bufBrickTable offset:0 atIndex:0];
		[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
		[enc setBuffer:bufIndirect offset:0 atIndex:2];
		[enc setBuffer:bufEmitters offset:0 atIndex:3];
		[enc setBuffer:bufVelDivB offset:0 atIndex:4];
		[enc setBuffer:bufChemB offset:0 atIndex:5];
		[enc setBuffer:bufVelDivA offset:0 atIndex:6];
		[enc setBuffer:bufChemA offset:0 atIndex:7];
		[enc setBuffer:bufScratchA offset:0 atIndex:8];
		[enc setBytes:&params length:sizeof( params ) atIndex:9];
		[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
							   indirectBufferOffset:0
							  threadsPerThreadgroup:tgBrick];

		// 5. Threadgroup-SRAM Tiled Multi-Sweep Red-Black SOR Pressure Projection!
		// 3 outer sync dispatches x 4 inner SRAM RB sweeps = 12 full SOR sweeps with 8x fewer barriers!
		id<MTLBuffer> pressureSrc = bufScratchA;
		if ( doPressure && params.pressureIters > 0u ) {
			[enc setComputePipelineState:pDiv];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:bufVelDivA offset:0 atIndex:3];
			[enc setBuffer:bufScratchA offset:0 atIndex:4];
			[enc setBytes:&params length:sizeof( params ) atIndex:5];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgBrick];

			const uint32_t innerSweeps = 4u;
			const uint32_t outerPasses =
				std::max( 1u, ( params.pressureIters + innerSweeps - 1u ) / innerSweeps );
			VdbSimParams rbParams = params;
			rbParams.parity = innerSweeps;
			// Reuse dead bufScratchB (same 8 B/voxel pool size) for deterministic ping-pong pressure solve.
			id<MTLBuffer> pressureDst = bufScratchB;
			[enc setComputePipelineState:pRbPressureTiled];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBytes:&rbParams length:sizeof( rbParams ) atIndex:4];
			for ( uint32_t pass = 0u; pass < outerPasses; ++pass ) {
				[enc setBuffer:pressureSrc offset:0 atIndex:3];
				[enc setBuffer:pressureDst offset:0 atIndex:5];
				[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
									   indirectBufferOffset:0
									  threadsPerThreadgroup:tgBrick];
				std::swap( pressureSrc, pressureDst );
			}
		}

		// 6. Fused Velocity Projection + Dynamic Open-World Active Halo Expansion!
		if ( doPressure || doExpand ) {
			VdbSimParams projParams = params;
			if ( !doPressure )
				projParams.pressureIters = 0u;
			[enc setComputePipelineState:pProjectExpand];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufActiveBricks offset:0 atIndex:1];
			[enc setBuffer:bufIndirect offset:0 atIndex:2];
			[enc setBuffer:pressureSrc offset:0 atIndex:3];
			[enc setBuffer:bufVelDivA offset:0 atIndex:4];
			[enc setBuffer:bufChemA offset:0 atIndex:5];
			[enc setBytes:&projParams length:sizeof( projParams ) atIndex:6];
			[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
								   indirectBufferOffset:0
								  threadsPerThreadgroup:tgBrick];
		}

		// 7. Radiant heat probe export (ThermomechanicalPhase bridge).
		if ( !probes.empty() ) {
			[enc setComputePipelineState:pRadiant];
			[enc setBuffer:bufBrickTable offset:0 atIndex:0];
			[enc setBuffer:bufVelDivA offset:0 atIndex:1];
			[enc setBuffer:bufChemA offset:0 atIndex:2];
			[enc setBuffer:bufProbes offset:0 atIndex:3];
			[enc setBuffer:bufSamples offset:0 atIndex:4];
			[enc setBytes:&params length:sizeof( params ) atIndex:5];
			[enc dispatchThreads:MTLSizeMake( probes.size(), 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( std::min<size_t>( 64, probes.size() ), 1, 1 )];
		}

		[enc endEncoding];
		[cmd commit];
		return cmd;
	}

	double step( VdbSimParams params, const std::vector<VdbEmitterGpu>& emitters,
				 const std::vector<VdbRadiantProbeGpu>& probes = {}, bool doInject = true,
				 bool doPressure = true, bool doExpand = true, bool doAllocEmitters = false ) {
		id<MTLCommandBuffer> cmd =
			stepAsync( params, emitters, probes, doInject, doPressure, doExpand, doAllocEmitters );
		[cmd waitUntilCompleted];
		return gpuElapsedMs( cmd );
	}
};

// ===========================================================================
// 3. Multi-Cascade GPU FFT JONSWAP Ocean & SWE Coupler GPU Runner
// ===========================================================================
struct OceanFftGpuRunner {
	id<MTLDevice> gpu = nil;
	id<MTLCommandQueue> queue = nil;
	id<MTLComputePipelineState> pInitJonswap = nil;
	id<MTLComputePipelineState> pEvolve = nil;
	id<MTLComputePipelineState> pFftRows = nil;
	id<MTLComputePipelineState> pFftColsRaw = nil;
	id<MTLComputePipelineState> pFftColsAssemble = nil;
	id<MTLComputePipelineState> pSweCouple = nil;

	id<MTLBuffer> bufH0 = nil;
	id<MTLBuffer> bufFftWorkA = nil;
	id<MTLBuffer> bufFftWorkB = nil;
	id<MTLBuffer> bufDispFoam = nil;
	id<MTLBuffer> bufNormalJac = nil;
	id<MTLBuffer> bufBathy = nil;
	id<MTLBuffer> bufSweOut = nil;

	OceanSpectrumCouplerConfig cfg{};

	void init( id<MTLDevice> dev, id<MTLCommandQueue> q, id<MTLLibrary> lib,
			   const OceanSpectrumCouplerConfig& c ) {
		gpu = dev;
		queue = q;
		cfg = c;
		pInitJonswap = makePipe( gpu, lib, "oceanInitJonswapSpectrum" );
		pEvolve = makePipe( gpu, lib, "oceanEvolveSpectrum" );
		pFftRows = makePipe( gpu, lib, "oceanStockhamFftRows" );
		pFftColsRaw = makePipe( gpu, lib, "oceanStockhamFftColsRaw" );
		pFftColsAssemble = makePipe( gpu, lib, "oceanStockhamColsAndAssemble" );
		pSweCouple = makePipe( gpu, lib, "oceanCoupleToSweBoundary" );

		const MTLResourceOptions shrd = MTLResourceStorageModeShared;
		const MTLResourceOptions priv = MTLResourceStorageModePrivate;
		const size_t n2 = size_t( cfg.fftDim ) * cfg.fftDim;
		const size_t nCasc = std::max<size_t>( 1u, cfg.cascadeCount );
		const size_t sweN = size_t( cfg.sweStripWidth ) * cfg.sweStripHeight;

		bufH0 = [gpu newBufferWithLength:nCasc * n2 * sizeof( OceanVec4 ) options:priv];
		bufFftWorkA = [gpu newBufferWithLength:kOceanPackedChannels * n2 * sizeof( OceanVec2 ) options:shrd];
		bufFftWorkB = [gpu newBufferWithLength:kOceanPackedChannels * n2 * sizeof( OceanVec2 ) options:shrd];
		bufDispFoam = [gpu newBufferWithLength:nCasc * n2 * sizeof( OceanHalf4 ) options:shrd];
		bufNormalJac = [gpu newBufferWithLength:nCasc * n2 * sizeof( OceanHalf4 ) options:shrd];
		bufBathy = [gpu newBufferWithLength:sweN * sizeof( float ) options:shrd];
		bufSweOut = [gpu newBufferWithLength:sweN * sizeof( OceanSweBoundaryCell ) options:shrd];
		require( bufH0 && bufFftWorkA && bufFftWorkB && bufDispFoam && bufNormalJac && bufBathy && bufSweOut,
				 "OceanSpectrumCoupler buffer allocation failed" );
	}

	void initSpectrum( const std::vector<OceanSpectrumParams>& cascades ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		const size_t n2 = size_t( cfg.fftDim ) * cfg.fftDim;
		[enc setComputePipelineState:pInitJonswap];
		for ( size_t c = 0u; c < cascades.size(); ++c ) {
			[enc setBuffer:bufH0 offset:c * n2 * sizeof( OceanVec4 ) atIndex:0];
			[enc setBytes:&cascades[c] length:sizeof( OceanSpectrumParams ) atIndex:1];
			[enc dispatchThreads:MTLSizeMake( cfg.fftDim, cfg.fftDim, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		}
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
	}

	id<MTLCommandBuffer> stepDualCascadesAndCoupleAsync( const std::vector<OceanSpectrumParams>& cascades,
														 const OceanCouplerParams& cp, bool runCoupler ) {
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		const uint32_t N = cfg.fftDim;
		const size_t n2 = size_t( N ) * N;
		const MTLSize tg1d = MTLSizeMake( N / 2u, 1, 1 );
		const NSUInteger tgMemBytes = 2u * N * sizeof( OceanVec2 );

		for ( size_t c = 0u; c < cascades.size(); ++c ) {
			const OceanSpectrumParams& sp = cascades[c];
			[enc setComputePipelineState:pEvolve];
			[enc setBuffer:bufH0 offset:c * n2 * sizeof( OceanVec4 ) atIndex:0];
			[enc setBuffer:bufFftWorkA offset:0 atIndex:1];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:2];
			[enc dispatchThreads:MTLSizeMake( N, N, 1 ) threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];

			[enc setComputePipelineState:pFftRows];
			[enc setBuffer:bufFftWorkA offset:0 atIndex:0];
			[enc setBuffer:bufFftWorkB offset:0 atIndex:1];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:2];
			[enc setThreadgroupMemoryLength:tgMemBytes atIndex:0];
			[enc dispatchThreadgroups:MTLSizeMake( N, kOceanPackedChannels, 1 ) threadsPerThreadgroup:tg1d];

			[enc setComputePipelineState:pFftColsAssemble];
			[enc setBuffer:bufFftWorkB offset:0 atIndex:0];
			[enc setBuffer:bufDispFoam offset:c * n2 * sizeof( OceanHalf4 ) atIndex:1];
			[enc setBuffer:bufNormalJac offset:c * n2 * sizeof( OceanHalf4 ) atIndex:2];
			[enc setBytes:&sp length:sizeof( sp ) atIndex:3];
			[enc setThreadgroupMemoryLength:tgMemBytes atIndex:0];
			[enc dispatchThreadgroups:MTLSizeMake( N, 1, 1 ) threadsPerThreadgroup:tg1d];
		}

		if ( runCoupler ) {
			[enc setComputePipelineState:pSweCouple];
			[enc setBuffer:bufDispFoam offset:0 atIndex:0];
			[enc setBuffer:bufNormalJac offset:0 atIndex:1];
			[enc setBuffer:bufBathy offset:0 atIndex:2];
			[enc setBuffer:bufSweOut offset:0 atIndex:3];
			[enc setBytes:&cp length:sizeof( cp ) atIndex:4];
			[enc dispatchThreads:MTLSizeMake( cp.sweWidth, cp.sweHeight, 1 )
				threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		}

		[enc endEncoding];
		[cmd commit];
		return cmd;
	}

	double stepDualCascadesAndCouple( const std::vector<OceanSpectrumParams>& cascades,
									  const OceanCouplerParams& cp, bool runCoupler ) {
		id<MTLCommandBuffer> cmd = stepDualCascadesAndCoupleAsync( cascades, cp, runCoupler );
		[cmd waitUntilCompleted];
		return gpuElapsedMs( cmd );
	}
};

// ===========================================================================
// PROOF 0: Strict Config Mirror Loading & Rejection Verification
// ===========================================================================
void verifyConfigs( SparseFluidVdbConfig& outVdb, ApicFlipLiquidConfig& outApic,
					OceanSpectrumCouplerConfig& outOcean ) {
	engine::core::ConfigRegistry reg( "OrraMetal" );

	auto rVdb = SparseFluidVdbConfig::loadDefaultConfig( reg );
	require( bool( rVdb ), "Failed loading sparse_fluid_vdb_config.json" );
	outVdb = *rVdb.value();

	auto rApic = ApicFlipLiquidConfig::loadDefaultConfig( reg );
	require( bool( rApic ), "Failed loading apic_flip_liquid_config.json" );
	outApic = *rApic.value();

	auto rOcean = OceanSpectrumCouplerConfig::loadDefaultConfig( reg );
	require( bool( rOcean ), "Failed loading ocean_spectrum_coupler_config.json" );
	outOcean = *rOcean.value();

	// Reject malformed / wrong schema version / unknown key loudly (zero silent fallback).
	auto parsedBad = engine::core::parseConfigJson(
		R"({"schema_version": 2, "fft_dim": 256, "unknown_param": 1.0})", "bad_test.json" );
	require( bool( parsedBad ), "Test JSON should parse syntactically" );
	auto badOcean = OceanSpectrumCouplerConfig::fromConfig( parsedBad.value().asObject(), "bad_test.json" );
	require( !badOcean, "ConfigReader MUST reject wrong schema_version & unknown keys" );

	// Verify external callers can override capacities cleanly upward without arbitrary tight caps!
	{
		auto loadAndReplace = []( const char* path,
								  const std::vector<std::pair<std::string, std::string>>& reps ) {
			std::ifstream f( path );
			require( f.good(), path );
			std::string s( ( std::istreambuf_iterator<char>( f ) ), std::istreambuf_iterator<char>() );
			for ( const auto& [from, to] : reps ) {
				const size_t pos = s.find( from );
				require( pos != std::string::npos, "Expected key in config JSON for upward override test" );
				s.replace( pos, from.size(), to );
			}
			return s;
		};

		const std::string vdbUpText =
			loadAndReplace( "OrraMetal/Engine/Config/Physics/Fluids/Frontier/sparse_fluid_vdb_config.json",
							{ { "\"brick_dim_x\": 32", "\"brick_dim_x\": 1024" },
							  { "\"max_active_bricks\": 512", "\"max_active_bricks\": 262144" } } );
		auto vdbUpDoc = engine::core::parseConfigJson( vdbUpText, "vdb_up.json" );
		require( bool( vdbUpDoc ), "Upward VDB JSON failed to parse" );
		auto vdbUp = SparseFluidVdbConfig::fromConfig( vdbUpDoc.value().asObject(), "vdb_up.json" );
		require( bool( vdbUp ) && vdbUp.value().brickDimX == 1024u && vdbUp.value().maxActiveBricks == 262144u,
				 "VDB config must allow clean upward override to brick_dim_x=1024, max_active_bricks=262144!" );

		const std::string apicUpText =
			loadAndReplace( "OrraMetal/Engine/Config/Physics/Fluids/Frontier/apic_flip_liquid_config.json",
							{ { "\"max_particles\": 65536", "\"max_particles\": 16777216" },
							  { "\"max_phases\": 16", "\"max_phases\": 64" } } );
		auto apicUpDoc = engine::core::parseConfigJson( apicUpText, "apic_up.json" );
		require( bool( apicUpDoc ), "Upward APIC JSON failed to parse" );
		auto apicUp = ApicFlipLiquidConfig::fromConfig( apicUpDoc.value().asObject(), "apic_up.json" );
		require( bool( apicUp ) && apicUp.value().maxParticles == 16777216u && apicUp.value().maxPhases == 64u,
				 "APIC config must allow clean upward override to max_particles=16M, max_phases=64!" );

		const std::string oceanUpText = loadAndReplace(
			"OrraMetal/Engine/Config/Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json",
			{ { "\"fft_dim\": 256", "\"fft_dim\": 1024" },
			  { "\"cascade_count\": 2", "\"cascade_count\": 6" } } );
		auto docUp = engine::core::parseConfigJson( oceanUpText, "ocean_upward_override.json" );
		require( bool( docUp ), "Upward-overridden ocean JSON failed to parse" );
		auto cfgUp =
			OceanSpectrumCouplerConfig::fromConfig( docUp.value().asObject(), "ocean_upward_override.json" );
		require( bool( cfgUp ) && cfgUp.value().fftDim == 1024u && cfgUp.value().cascadeCount == 6u,
				 "Ocean config must allow clean upward override to fft_dim=1024, cascade_count=6!" );
		require( makeOceanCascadeParams( cfgUp.value(), 0.f ).size() == 6u,
				 "makeOceanCascadeParams must scale dynamically to cascade_count=6!" );
	}

	std::printf( "[PASS] Configs: all 3 mirrored Frontier Fluid JSON schemas loaded, strict rejection & upward "
				 "capacity overrides verified.\n" );
}

// ===========================================================================
// PROOF 1: Sparse VDB BFECC Sharpness, 0-Brick Empty Space, Combustion & Water-to-Steam Quenching
// ===========================================================================
struct VdbBenchResult {
	double gpuP50Ms = 0.0;
	double gpuP99Ms = 0.0;
	uint32_t activeBricks = 0u;
	double activeRatioVsDenseHalf = 0.0;
	double bfeccGradRatio = 0.0;
};

VdbBenchResult runSparseVdbProofs( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
								   const SparseFluidVdbConfig& cfg ) {
	const std::string src = loadMergedMetalSource(
		"OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.h",
		"OrraMetal/Engine/Physics/Fluids/Frontier/SparseFluidVdb.metal", "SparseFluidVdb.h" );
	id<MTLLibrary> lib = compileMetal( gpu, src, "SparseFluidVdb.metal" );

	SparseVdbGpuRunner runner;
	runner.init( gpu, queue, lib, cfg );

	// -----------------------------------------------------------------------
	// 1A. BFECC vs 1st-Order Semi-Lagrangian Peak Gradient Sharpness (20 steps)
	// -----------------------------------------------------------------------
	auto measureAdvectionGrad = [&]( bool useBfecc ) -> std::pair<float, float> {
		SparseFluidVdbConfig advCfg = cfg;
		advCfg.useBfecc = useBfecc;
		advCfg.enableCombustion = false;
		advCfg.enableVorticity = false;
		advCfg.velocityDamping = 1.f;
		advCfg.scalarDamping = 1.f;
		advCfg.dtS = 0.02f;

		VdbSimParams p = makeVdbSimParams( advCfg, VdbVec3{ 0.f, 0.f, 0.f }, 1u, 0u, 0u );
		runner.reset( p );

		// Inject a crisp Gaussian soot pulse moving diagonally at (3.2, 2.4, 1.8) m/s over 20 steps.
		const VdbEmitterGpu pulse =
			makeScalarPulseEmitter( VdbVec3{ 10.f, 10.f, 4.f }, 1.25f, VdbVec3{ 3.2f, 2.4f, 1.8f }, 4.f, 0.f );
		// Allocate bricks covering trajectory so neither run clips boundaries.
		std::vector<VdbEmitterGpu> allocPath = {
			pulse,
			makeScalarPulseEmitter( VdbVec3{ 11.f, 10.8f, 4.6f }, 2.2f, VdbVec3{ 3.2f, 2.4f, 1.8f }, 0.f, 0.f ),
			makeScalarPulseEmitter( VdbVec3{ 12.2f, 11.6f, 5.2f }, 2.2f, VdbVec3{ 3.2f, 2.4f, 1.8f }, 0.f,
									0.f ),
		};
		// Step 0: allocate trajectory bricks and seed pulse + uniform velocity field.
		runner.step( p, allocPath, {}, true, false, true );

		// Re-stamp crisp uniform velocity across active bricks and advect for 20 pure steps without
		// re-injecting pulse!
		auto* velPtr = static_cast<VdbHalf4*>( runner.bufVelDivA.contents );
		const auto* ind = static_cast<const VdbIndirectDispatch*>( runner.bufIndirect.contents );
		const uint32_t nBricks = ind->activeBrickCount;
		for ( uint32_t b = 0u; b < nBricks; ++b ) {
			const uint32_t base = b * kVdbBrickVoxelCount;
			for ( uint32_t v = 0u; v < kVdbBrickVoxelCount; ++v )
				velPtr[base + v] = vdbPackHalf4( VdbVec4{ 3.2f, 2.4f, 1.8f, 0.f } );
		}

		std::vector<VdbEmitterGpu> emptyEmitters;
		for ( uint32_t s = 0u; s < 20u; ++s ) {
			p.stepIndex = s + 1u;
			runner.step( p, emptyEmitters, {}, false, false, true );
		}

		const auto* table = static_cast<const uint32_t*>( runner.bufBrickTable.contents );
		const auto* chem = static_cast<const VdbHalf4*>( runner.bufChemA.contents );
		const auto* active = static_cast<const VdbActiveBrickInfo*>( runner.bufActiveBricks.contents );
		const uint32_t finalBricks = ind->activeBrickCount;

		float peakVal = 0.f;
		float peakGrad = 0.f;
		for ( uint32_t b = 0u; b < finalBricks; ++b ) {
			const int32_t bx0 = int32_t( active[b].bx ) * 8;
			const int32_t by0 = int32_t( active[b].by ) * 8;
			const int32_t bz0 = int32_t( active[b].bz ) * 8;
			for ( int32_t lz = 0; lz < 8; ++lz ) {
				for ( int32_t ly = 0; ly < 8; ++ly ) {
					for ( int32_t lx = 0; lx < 8; ++lx ) {
						const int32_t x = bx0 + lx;
						const int32_t y = by0 + ly;
						const int32_t z = bz0 + lz;
						const float c = sampleVdbVoxelHost( table, chem, p, x, y, z ).z;
						require( std::isfinite( c ) && c >= -1.e-4f, "VDB advection produced invalid scalar" );
						peakVal = std::max( peakVal, c );
						const float gx = ( sampleVdbVoxelHost( table, chem, p, x + 1, y, z ).z -
										   sampleVdbVoxelHost( table, chem, p, x - 1, y, z ).z ) *
										 ( 0.5f * p.invVoxelDxM );
						const float gy = ( sampleVdbVoxelHost( table, chem, p, x, y + 1, z ).z -
										   sampleVdbVoxelHost( table, chem, p, x, y - 1, z ).z ) *
										 ( 0.5f * p.invVoxelDxM );
						const float gz = ( sampleVdbVoxelHost( table, chem, p, x, y, z + 1 ).z -
										   sampleVdbVoxelHost( table, chem, p, x, y, z - 1 ).z ) *
										 ( 0.5f * p.invVoxelDxM );
						peakGrad = std::max( peakGrad, std::sqrt( gx * gx + gy * gy + gz * gz ) );
					}
				}
			}
		}
		return { peakVal, peakGrad };
	};

	const auto [slPeak, slGrad] = measureAdvectionGrad( false );
	const auto [bfPeak, bfGrad] = measureAdvectionGrad( true );
	const double gradRatio = slGrad > 1.e-6f ? double( bfGrad ) / double( slGrad ) : 0.0;
	std::printf( "  [VDB BFECC] 20-step peak val: SL=%.3f -> BFECC=%.3f | peak |grad|: SL=%.3f -> BFECC=%.3f "
				 "(%.2fx sharper!)\n",
				 slPeak, bfPeak, slGrad, bfGrad, gradRatio );
	require( bfPeak > slPeak * 1.25f, "BFECC peak amplitude must significantly exceed 1st-order SL" );
	require( gradRatio >= 1.5, "BFECC must preserve peak scalar gradient >= 1.5x sharper than 1st-order SL" );

	// -----------------------------------------------------------------------
	// 1B & 1C. Sparse Brick Allocation + Arrhenius Combustion + Water Quench -> Steam
	// -----------------------------------------------------------------------
	VdbSimParams p = makeVdbSimParams( cfg, VdbVec3{ 0.f, 0.f, 0.f }, 1u, 1u, 0u );
	runner.reset( p );

	const VdbVec3 fireCenter{ 32.f, 32.f, 3.f };
	std::vector<VdbEmitterGpu> burnEmitters = {
		makeFuelFireEmitter( fireCenter, 1.2f, VdbVec3{ 0.f, 0.f, 0.2f }, 6.5f, 380.f, 0.35f ),
	};
	std::vector<VdbRadiantProbeGpu> probes = {
		makeRadiantProbe( VdbVec3{ 32.f, 32.f, 3.6f }, 0.5f, VdbVec3{ 0.f, 0.f, -1.f }, 0.9f ),
	};

	// Pipelined GPU submission prevents Apple Silicon idle-sleep DVFS downclocking between steps!
	std::vector<id<MTLCommandBuffer>> burnCmds;
	burnCmds.reserve( 35u );
	for ( uint32_t s = 0u; s < 35u; ++s ) {
		p.stepIndex = s;
		burnCmds.push_back( runner.stepAsync( p, burnEmitters, probes, true, true, true, s == 0u, s == 0u ) );
	}
	[burnCmds.back() waitUntilCompleted];
	std::vector<double> stepTimesMs;
	stepTimesMs.reserve( 25u );
	for ( uint32_t s = 10u; s < 35u; ++s )
		stepTimesMs.push_back( gpuElapsedMs( burnCmds[s] ) );

	const auto* ind = static_cast<const VdbIndirectDispatch*>( runner.bufIndirect.contents );
	const auto* table = static_cast<const uint32_t*>( runner.bufBrickTable.contents );
	const auto* active = static_cast<const VdbActiveBrickInfo*>( runner.bufActiveBricks.contents );
	const auto* velPool = static_cast<const VdbHalf4*>( runner.bufVelDivA.contents );
	const auto* chemPool = static_cast<const VdbHalf4*>( runner.bufChemA.contents );
	const auto* probeSample = static_cast<const VdbRadiantHeatSample*>( runner.bufSamples.contents );

	const uint32_t activeBricksBurn = ind->activeBrickCount;
	const SparseVdbMemoryFootprint memBurn = computeSparseVdbMemoryFootprint( cfg, activeBricksBurn );

	// Verify empty regions allocate literally 0 bricks!
	require( table[vdbCoarseIndex( 0u, 0u, 0u, cfg.brickDimX, cfg.brickDimY )] == kVdbEmptyBrick,
			 "Empty corner (0,0,0) must have 0 allocated bricks" );
	require( table[vdbCoarseIndex( cfg.brickDimX - 1u, cfg.brickDimY - 1u, cfg.brickDimZ - 1u, cfg.brickDimX,
								   cfg.brickDimY )] == kVdbEmptyBrick,
			 "Empty far corner must have 0 allocated bricks" );
	require( ind->overflowCount == 0u, "Sparse VDB pool unexpectedly overflowed" );
	require( memBurn.activeRatioVsDenseHalf < 0.05, "Sparse active VRAM must be < 5% of dense equivalent" );

	auto gatherStats = [&]() {
		struct Stats {
			float maxTempEx = 0.f;
			float maxVelZ = 0.f;
			float totalSoot = 0.f;
			float totalSteam = 0.f;
			float maxSteam = 0.f;
			float coreMeanTemp = 0.f;
			uint32_t coreCount = 0u;
		} st{};
		const uint32_t nb = ind->activeBrickCount;
		for ( uint32_t b = 0u; b < nb; ++b ) {
			const uint32_t slot = active[b].brickSlot;
			const float bxM = float( active[b].bx * 8u ) * p.voxelDxM;
			const float byM = float( active[b].by * 8u ) * p.voxelDxM;
			const float bzM = float( active[b].bz * 8u ) * p.voxelDxM;
			for ( uint32_t lz = 0u; lz < 8u; ++lz ) {
				for ( uint32_t ly = 0u; ly < 8u; ++ly ) {
					for ( uint32_t lx = 0u; lx < 8u; ++lx ) {
						const uint32_t off = vdbPoolVoxelOffset( slot, lx, ly, lz );
						const VdbVec4 v = vdbUnpackHalf4( velPool[off] );
						const VdbVec4 ch = vdbUnpackHalf4( chemPool[off] );
						st.maxTempEx = std::max( st.maxTempEx, ch.y );
						st.maxVelZ = std::max( st.maxVelZ, v.z );
						st.totalSoot += ch.z;
						st.totalSteam += ch.w;
						st.maxSteam = std::max( st.maxSteam, ch.w );
						const float wx = bxM + ( float( lx ) + 0.5f ) * p.voxelDxM;
						const float wy = byM + ( float( ly ) + 0.5f ) * p.voxelDxM;
						const float wz = bzM + ( float( lz ) + 0.5f ) * p.voxelDxM;
						const float dx = wx - fireCenter.x;
						const float dy = wy - fireCenter.y;
						const float dz = wz - fireCenter.z;
						if ( dx * dx + dy * dy + dz * dz <= 1.2f * 1.2f ) {
							st.coreMeanTemp += ch.y;
							++st.coreCount;
						}
					}
				}
			}
		}
		if ( st.coreCount > 0u )
			st.coreMeanTemp /= float( st.coreCount );
		return st;
	};

	const auto burnSt = gatherStats();
	const uint32_t hotBricksBurn =
		static_cast<const VdbIndirectDispatch*>( runner.bufIndirect.contents )->activeHotBrickCount;
	const float totalHeatFluxWm2 = probeSample[0].heatFluxAndGasState.x + probeSample[0].heatFluxAndGasState.y;
	std::printf( "  [VDB Burn] activeBricks=%u (hot=%u) / %zu (%.2f%% dense VRAM) | maxTempEx=%.1f K | "
				 "maxUz=%.2f m/s | soot=%.1f | radiant+conv=%.0f W/m^2\n",
				 activeBricksBurn, hotBricksBurn, memBurn.virtualBricks, memBurn.activeRatioVsDenseHalf * 100.0,
				 burnSt.maxTempEx, burnSt.maxVelZ, burnSt.totalSoot, totalHeatFluxWm2 );
	require( hotBricksBurn > 0u && hotBricksBurn <= activeBricksBurn,
			 "activeHotBrickCount must track live burning flame bricks!" );
	require( burnSt.maxTempEx > 650.f,
			 "Arrhenius fuel ignition must elevate flame temp well above pilot temp" );
	require( burnSt.maxVelZ > 1.5f, "Exothermic combustion must drive strong upward thermal buoyancy" );
	require( burnSt.totalSoot > 15.f, "Combustion must generate smoke/soot" );
	require( totalHeatFluxWm2 > 1000.f, "Radiant heat export for ThermomechanicalPhase must be > 1000 W/m^2" );

	// Now inject liquid water quench spray onto the active fire core!
	std::vector<VdbEmitterGpu> quenchEmitters = {
		makeWaterQuenchEmitter( VdbVec3{ 32.f, 32.f, 3.2f }, 1.8f, VdbVec3{ 0.f, 0.f, 0.3f }, 14.f ),
	};
	for ( uint32_t s = 0u; s < 25u; ++s ) {
		p.stepIndex = 35u + s;
		runner.step( p, quenchEmitters, probes, false, true, true, s == 0u );
	}
	const auto quenchSt = gatherStats();
	std::printf( "  [VDB Quench] coreMeanTemp: %.1f K -> %.1f K | totalSteam: %.1f -> %.1f (peakSteam=%.2f, "
				 "maxUz=%.2f m/s)\n",
				 burnSt.coreMeanTemp, quenchSt.coreMeanTemp, burnSt.totalSteam, quenchSt.totalSteam,
				 quenchSt.maxSteam, quenchSt.maxVelZ );
	require( quenchSt.coreMeanTemp < burnSt.coreMeanTemp * 0.55f,
			 "Water injection must strongly quench fire core temperature" );
	require( quenchSt.totalSteam > burnSt.totalSteam + 20.f && quenchSt.maxSteam > 0.5f,
			 "Water quenching must flash into dense expanding steam plume" );

	// 1D. GPU Idle-Brick Tracking (`idleFrames`), Eviction & Slot Compaction (`vdbEvictIdleBricks`) Proof!
	{
		SparseFluidVdbConfig evictCfg = cfg;
		evictCfg.velocityDamping = 0.80f;
		evictCfg.scalarDamping = 0.80f;
		evictCfg.radiativeCoolingRatePerS = 8.0f;
		VdbSimParams pe = makeVdbSimParams( evictCfg, VdbVec3{ 0.f, 0.f, 0.f }, 2u, 0u, 0u );
		runner.reset( pe );
		// Allocate a cold transient pulse at (16,16,8) FIRST (lower slots -> exercises swap-with-last
		// compaction!) and a sustained hot fire at (48,48,6) SECOND (higher slots -> survives & relocates
		// cleanly!).
		const std::vector<VdbEmitterGpu> pulse = {
			makeScalarPulseEmitter( VdbVec3{ 16.f, 16.f, 8.f }, 0.8f, VdbVec3{ 0.f, 0.f, 0.f }, 0.35f, 0.f ),
		};
		const std::vector<VdbEmitterGpu> liveFire = {
			makeFuelFireEmitter( VdbVec3{ 48.f, 48.f, 6.f }, 1.0f, VdbVec3{ 0.f, 0.f, 1.5f }, 4.5f, 800.f,
								 0.25f ),
		};
		runner.step( pe, pulse, {}, true, false, true, true );
		const auto* indPtr = static_cast<const VdbIndirectDispatch*>( runner.bufIndirect.contents );
		const uint32_t coldCount = indPtr->activeBrickCount;
		require( coldCount > 0u && indPtr->activeHotBrickCount == 0u,
				 "Cold scalar pulse must allocate bricks with activeHotBrickCount == 0" );
		pe.stepIndex = 1u;
		runner.step( pe, liveFire, {}, true, false, true, true );
		require( indPtr->activeBrickCount > coldCount && indPtr->activeHotBrickCount > 0u,
				 "Adding sustained hot fire must increment activeBrickCount and activeHotBrickCount!" );
		// Keep ONLY liveFire active for 24 steps so the earlier cold-pulse bricks decay and accumulate
		// idleFrames.
		for ( uint32_t s = 2u; s <= 25u; ++s ) {
			pe.stepIndex = s;
			runner.step( pe, liveFire, {}, true, false, true, false );
		}
		const auto* activeArr = static_cast<const VdbActiveBrickInfo*>( runner.bufActiveBricks.contents );
		uint32_t maxObservedIdle = 0u;
		for ( uint32_t i = 0u; i < indPtr->activeBrickCount; ++i )
			maxObservedIdle = std::max( maxObservedIdle, activeArr[i].idleFrames );
		require( maxObservedIdle >= 4u,
				 "VdbActiveBrickInfo::idleFrames failed to increment on cold idle bricks!" );

		const uint32_t beforeEvictCount = indPtr->activeBrickCount;
		runner.evictIdleBricks( pe, 4u );
		const uint32_t afterEvictCount = indPtr->activeBrickCount;
		const uint32_t evictedTotal = indPtr->evictedBrickCount;
		const uint32_t hotAfterEvict = indPtr->activeHotBrickCount;
		require( afterEvictCount > 0u && afterEvictCount < beforeEvictCount && evictedTotal > 0u &&
					 hotAfterEvict > 0u && indPtr->threadgroupsPerGridX == afterEvictCount,
				 "vdbEvictIdleBricks failed to reclaim idle bricks while compacting live hot survivors!" );
		// Verify contiguous brickSlot == index invariant & page table consistency across compacted survivors!
		const auto* tablePtr = static_cast<const uint32_t*>( runner.bufBrickTable.contents );
		for ( uint32_t i = 0u; i < afterEvictCount; ++i ) {
			require( activeArr[i].brickSlot == i, "vdbEvictIdleBricks broke brickSlot == index invariant!" );
			const uint32_t cIdx =
				vdbCoarseIndex( activeArr[i].bx, activeArr[i].by, activeArr[i].bz, pe.brickDimX, pe.brickDimY );
			require( tablePtr[cIdx] == i,
					 "vdbEvictIdleBricks page table out of sync with compacted activeBricks!" );
		}
		// Re-emit at a third location to prove reclaimed slots re-allocate cleanly without ghosting!
		const std::vector<VdbEmitterGpu> thirdFire = {
			makeFuelFireEmitter( VdbVec3{ 16.f, 48.f, 6.f }, 1.0f, VdbVec3{ 0.f, 0.f, 1.5f }, 4.5f, 800.f,
								 0.25f ),
		};
		pe.stepIndex = 26u;
		runner.step( pe, thirdFire, {}, true, false, true, true );
		require( indPtr->activeBrickCount > afterEvictCount && indPtr->activeHotBrickCount >= hotAfterEvict,
				 "Reclaimed VDB brick slots failed to re-allocate cleanly for a new fire emitter!" );
		std::printf(
			"  [VDB Evict] idleMax=%u frames -> evicted %u idle bricks (%u -> %u, hot=%u), re-alloc=%u!\n",
			maxObservedIdle, evictedTotal, beforeEvictCount, afterEvictCount, hotAfterEvict,
			indPtr->activeBrickCount );
	}

	const double p50 = percentile( stepTimesMs, 0.50 );
	const double p99 = percentile( stepTimesMs, 0.99 );
	std::printf( "[PASS] SparseFluidVdb: M5 Max GPU p50=%.3f ms, p99=%.3f ms (< 0.35 ms target!)\n", p50, p99 );
	require( p50 < 0.35, "Sparse VDB GPU step p50 must be < 0.35 ms on M5 Max" );

	return VdbBenchResult{ p50, p99, activeBricksBurn, memBurn.activeRatioVsDenseHalf, gradRatio };
}

// ===========================================================================
// PROOF 2: 3D APIC/FLIP Liquid + Ledge Waterfall + Vortex Angular Momentum +
//          Surface Tension + Curvature-Flow Smoothing + 65,536-Particle Latency
// ===========================================================================

// Read the recorded grid before the pressure stage reuses its scratch planes.
void readNode( ApicLiquidGpuRunner& runner, const ApicSimParams& g, id<MTLBuffer> observation,
			   uint32_t probeZ ) {
	require( g.dimX > 8u && g.dimY > 8u && g.dimZ > probeZ && observation.length >= 56,
			 "Invalid APIC observation" );
	runner.validateTransfer( g );
	auto cmd = [runner.queue commandBuffer];
	::engine::render::withEncoder( [cmd computeCommandEncoder],
								   [&]( id<MTLComputeCommandEncoder> enc ) { runner.encodeForces( enc, g ); } );
	const size_t cell = ( probeZ * g.dimY + 8u ) * g.dimX + 8u;
	::engine::render::withEncoder( [cmd blitCommandEncoder], [&]( id<MTLBlitCommandEncoder> read ) {
		[read copyFromBuffer:runner.bufGridMassMom
				 sourceOffset:cell * 16
					 toBuffer:observation
			destinationOffset:0
						 size:16];
		[read copyFromBuffer:runner.bufGridPressProps
				 sourceOffset:cell * 8
					 toBuffer:observation
			destinationOffset:16
						 size:8];
		[read copyFromBuffer:runner.bufGridVelPrev
				 sourceOffset:cell * 8
					 toBuffer:observation
			destinationOffset:24
						 size:8];
		[read copyFromBuffer:runner.bufAdhesion
				 sourceOffset:cell * 8
					 toBuffer:observation
			destinationOffset:32
						 size:8];
		[read copyFromBuffer:runner.bufVolume
				 sourceOffset:cell * 8
					 toBuffer:observation
			destinationOffset:40
						 size:8];
	} );
	::engine::render::withEncoder( [cmd computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> check ) {
		runner.encodeDivergence( check, g );
	} );
	::engine::render::withEncoder( [cmd blitCommandEncoder], [&]( id<MTLBlitCommandEncoder> readRhs ) {
		[readRhs copyFromBuffer:runner.bufGridPressProps
				   sourceOffset:cell * 8
					   toBuffer:observation
			  destinationOffset:48
						   size:8];
	} );
	[cmd commit];
	[cmd waitUntilCompleted];
	require( cmd.status == MTLCommandBufferStatusCompleted, "Liquid probe failed" );
}
// Inspect the coefficients actually consumed at node (8,8,z) and its
// post-force velocity before the pressure pass recycles those words.
void checkPhaseTransfer( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
						 ApicFlipLiquidConfig cfg ) {
	cfg.gridDimX = cfg.gridDimY = cfg.gridDimZ = 16;
	cfg.smoothWidth = cfg.smoothHeight = 64;
	cfg.maxParticles = 64;
	cfg.gridDxM = 1.f / 128.f;
	cfg.boundaryMarginCells = 2;
	cfg.substepDtS = .004f;
	ApicLiquidGpuRunner probe;
	probe.init( gpu, queue, lib, cfg );
	id<MTLBuffer> sample = [gpu newBufferWithLength:56 options:MTLResourceStorageModeShared];
	require( sample != nil, "Liquid probe allocation" );
	struct Observation {
		simd_float4 massVelocity;
		simd_float2 properties;
		uint16_t previous[4];
		simd_float2 response, fluid, pressure;
	};
	static_assert( offsetof( Observation, response ) == 32 && offsetof( Observation, pressure ) == 48 );
	using Mix = std::array<unsigned, 6>;
	enum class Trial { Rest, Shear, Floor, Slide };
	auto inspect = [&]( const auto& phases, Mix ids, Trial trial = Trial::Rest, float wallSpeed = 0.f ) {
		const unsigned z = trial == Trial::Floor ? 3u : 8u;
		std::vector<ApicLiquidParticle> input;
		for ( size_t i = 0; i < ids.size(); ++i ) {
			ApicParticleUnpacked p{};
			p.pos = ApicVec3{ 8, 8, float( z ) } * cfg.gridDxM;
			if ( trial == Trial::Floor )
				p.pos.z += .5f * cfg.gridDxM;
			if ( trial == Trial::Shear && i % 2 )
				p.pos.x += cfg.gridDxM;
			else if ( trial != Trial::Rest )
				p.vel.x = 1;
			p.phaseId = ids[i];
			p.flags = ApicParticleActive;
			input.push_back( packApicParticle32( p ) );
		}
		const bool slide = trial == Trial::Slide;
		if ( slide )
			probe.uploadColliders(
				{ makeApicSphereCollider( ApicVec3{ 8, 8, 7.75f } * cfg.gridDxM, .25f * cfg.gridDxM,
										  ApicVec3{ wallSpeed, 0, 0 }, 0.f, 0.f, true ) } );
		probe.uploadParticles( input );
		probe.uploadPhases( phases );
		auto g = makeApicSimParams( cfg, ApicVec3{ 0, 0, 0 }, uint32_t( input.size() ), uint32_t( slide ), 0u,
									uint32_t( phases.size() ) );
		g.enableGravity = g.enablePressure = 0;
		g.enableSurfaceTension = trial == Trial::Floor;
		g.velocityDamping = 1;
		readNode( probe, g, sample, z );
		Observation result{};
		std::memcpy( &result, sample.contents, 56 );
		return result;
	};
	auto table = makeDefaultLiquidPhases( cfg );
	require( table.size() == ApicPhaseCount, "Four stock rows required for this composition proof" );
	auto loaded = table;
	if ( cfg.maxPhases > table.size() ) {
		auto other = table.back();
		other.densityKgM3 = 1190.f;
		other.kinematicViscosityM2S = 3.5e-7f;
		other.surfaceTensionNpm = .023f;
		other.contactAngleCos = -.65f;
		other.adhesionStrength = .59f;
		other.dragCoeff = 3.25f;
		loaded.resize( cfg.maxPhases, other );
	}
	bool badId = false;
	try {
		ApicParticleUnpacked bad{};
		bad.phaseId = 256u;
		(void)packApicParticle32( bad );
	} catch ( const std::out_of_range& ) {
		badId = true;
	}
	require( badId, "An out-of-range slot aliased phase zero" );
	const auto authored = inspect( table, Mix{} );
	unsigned cases = 0;
	for ( float count : { 1.f, 2.f, 8.f, 32.f } ) {
		cfg.particlesPerCellRef = count;
		Observation mixture{};
		for ( unsigned t = 0; t < 7; ++t ) {
			Mix ids{ 0, 1, 1, 2, 3, unsigned( loaded.size() - 1 ) };
			if ( t < 4 )
				ids.fill( t );
			if ( t == 5 )
				std::reverse( ids.begin(), ids.end() );
			if ( t == 6 )
				ids.fill( unsigned( loaded.size() - 1 ) );
			auto data = inspect( loaded, ids );
			if ( t == 4 )
				mixture = data;
			if ( t == 5 )
				require( !std::memcmp( &mixture, &data, 56 ), "Particle order changed the joined grid" );
			double rho = 0., nu = 0., sigma = 0., wet = 0., drag = 0.;
			for ( auto index : ids ) {
				const auto& p = loaded[index];
				rho += p.densityKgM3;
				nu += double( p.densityKgM3 ) * p.kinematicViscosityM2S;
				sigma += double( p.densityKgM3 ) * p.surfaceTensionNpm;
				wet += double( p.densityKgM3 ) * p.adhesionStrength * p.contactAngleCos;
				drag += double( p.densityKgM3 ) * p.dragCoeff;
			}
			const double fill = .421875 * ids.size() / count;
			const double kg = .421875 * rho * cfg.gridDxM * cfg.gridDxM * cfg.gridDxM / count;
			auto close = []( double x, double ref ) {
				return std::abs( x - ref ) <= .0004 * std::abs( ref ) + 1.e-11;
			};
			require( close( data.massVelocity.x, kg ), "Mixed density lost mass" );
			require( close( data.fluid.x, fill ) && close( data.fluid.y, rho / ids.size() ),
					 "Density and occupied volume were conflated" );
			const double rhs = -cfg.gridDxM * cfg.gridDxM * cfg.densityCorrectionK / cfg.substepDtS *
							   std::max( 0., fill - 1. );
			require( close( data.pressure.y, rhs ),
					 "Liquid pressure used reference mass in place of occupied volume" );
			require( std::abs( apicHalfBitsToF32( data.previous[3] ) - std::min( 1., fill ) ) < .00055,
					 "Volume depends on density" );
			require( close( data.properties.x, nu / rho ) && close( data.properties.y, sigma / rho ),
					 "Grid lost liquid properties" );
			require( std::abs( data.response.x - wet / rho ) < .0002 && close( data.response.y, drag / rho ),
					 "Grid lost contact work parameters" );
			++cases;
		}
	}
	bool missing = false;
	try {
		(void)inspect( table, Mix{ 0, 0, 1, 2, 3, 4 } );
	} catch ( const std::runtime_error& ex ) {
		missing = std::string( ex.what() ).find( "Missing active APIC phase" ) != std::string::npos;
	}
	require( missing, "Missing phase silently became the first liquid" );
	bool rejected = false;
	try {
		(void)probe.stepAsync( ApicVec3{ 0, 0, 0 }, 0u );
	} catch ( const std::runtime_error& e ) {
		rejected = std::string( e.what() ).find( "Missing active APIC phase" ) != std::string::npos;
	}
	require( rejected, "Live step accepted a particle without a loaded phase" );
	rejected = false;
	try {
		(void)probe.runSplatOnly( LiquidSmoothParams{} );
	} catch ( const std::runtime_error& e ) {
		rejected = std::string( e.what() ).find( "Invalid liquid screen extent" ) != std::string::npos;
	}
	require( rejected, "Liquid surface accepted zero extent" );
	// Force a second failure after acquisition on a real Metal command buffer.
	// Opening the next pass on the same buffer requires the failed one to end.
	@autoreleasepool {
		auto interrupted = [queue commandBuffer];
		bool caught = false;
		try {
			::engine::render::withEncoder(
				[interrupted computeCommandEncoder], [&]( id<MTLComputeCommandEncoder> enc ) {
					probe.encodeForces(
						enc, makeApicSimParams( cfg, ApicVec3{ 0, 0, 0 }, 6, 0, 0, uint32_t( table.size() ) ) );
				} );
		} catch ( const std::runtime_error& e ) {
			caught = std::string( e.what() ).find( "Missing active APIC phase" ) != std::string::npos;
		}
		require( caught, "Phase rejection was lost during encoder cleanup" );
		::engine::render::withEncoder( [interrupted blitCommandEncoder],
									   [&]( id<MTLBlitCommandEncoder> clear ) {
										   [clear fillBuffer:sample range:NSMakeRange( 0, 56 ) value:0x59];
									   } );
		[interrupted commit];
		[interrupted waitUntilCompleted];
		require( interrupted.status == MTLCommandBufferStatusCompleted &&
					 static_cast<const unsigned char*>( sample.contents )[55] == 0x59,
				 "Encoder cleanup poisoned later work" );
	}
	(void)inspect( table, Mix{} );
	auto recovered = probe.stepAsync( ApicVec3{ 0, 0, 0 }, 0u );
	[recovered waitUntilCompleted];
	require( recovered.status == MTLCommandBufferStatusCompleted,
			 "Valid step after rejected APIC phase failed" );
	std::puts( "[PASS] APIC recovery: invalid phase before and after acquisition, next blit and valid step "
			   "completed" );
	cfg.particlesPerCellRef = 8;
	auto speed = [&]( float nu ) {
		auto phases = table;
		phases[0].kinematicViscosityM2S = nu;
		return inspect( phases, Mix{}, Trial::Shear ).massVelocity.y;
	};
	const auto free = speed( 0.f ), water = speed( 1.e-6f ), viscous = speed( 1.e-4f );
	require( free > water && water > viscous && viscous > 0, "Liquid viscosity did not damp grid shear" );
	const auto actual = inspect( table, Mix{}, Trial::Shear );
	const auto slide = inspect( table, Mix{}, Trial::Slide );
	const auto* feedback = static_cast<const ApicRigidFeedbackGpu*>( probe.bufFeedback.contents );
	const float reaction = float( feedback->dragImpulseMicroNsX ) * 1.e-6f;
	require( feedback->buoyancyForceMilliNZ == 0, "Buoyancy survived with gravity disabled" );
	auto smoothTable = table;
	smoothTable.front().dragCoeff = 0;
	const auto noDrag = inspect( smoothTable, Mix{}, Trial::Slide );
	const auto entrained = inspect( table, Mix{}, Trial::Slide, noDrag.massVelocity.y );
	const auto loss = noDrag.massVelocity.y - slide.massVelocity.y;
	const auto paid = loss * slide.massVelocity.x;
	require( loss >= 0.f && std::abs( entrained.massVelocity.y - noDrag.massVelocity.y ) < 1.e-6f &&
				 std::abs( paid - reaction ) <= 5.1e-7f,
			 "Moving wall drag did not balance the fluid change" );
	cfg.adhesionRangeDx = 2.f;
	cfg.surfaceTensionScale = 1.f;
	cfg.colorGradThreshold = 0.f;
	const Mix last{ 3, 3, 3, 3, 3, 3 };
	auto floor = [&]( float cosine ) {
		auto phases = table;
		phases[3].adhesionStrength = 1.f;
		phases[3].surfaceTensionNpm = .001f;
		phases[3].contactAngleCos = cosine;
		return inspect( phases, last, Trial::Floor ).massVelocity.w;
	};
	const float down = floor( .75f ), neutral = floor( 0 ), up = floor( -.75f );
	require( std::abs( neutral - down - .0015f ) < 1e-5f && std::abs( up - neutral - .0015f ) < 1e-5f,
			 "Floor used a different phase" );
	const auto floorActual = inspect( table, last, Trial::Floor );
	std::printf( "[PASS] APIC phase transfer: %u cases through phase %zu, shear %.8f > %.8f > %.8f m/s, "
				 "adhesion %.9g %.9g %.9g\n",
				 cases, loaded.size() - 1, free, water, viscous, down, neutral, up );
	std::printf(
		"CONFIG_APIC fill=%.10g nu=%.10g shear=%.10g slip=%.10g reaction=%.10g floor=%.10g signed=%.10g\n",
		authored.fluid.x, actual.properties.x, actual.massVelocity.y, slide.massVelocity.y, reaction,
		floorActual.massVelocity.w, floorActual.response.x );
}

struct ApicBenchResult {
	double gpu65kP50Ms = 0.0;
	double gpu65kP99Ms = 0.0;
	double smoothGpuMs = 0.0;
	double angMomRetention = 0.0;
	double bumpReductionRatio = 0.0;
};

ApicBenchResult runApicLiquidProofs( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
									 const ApicFlipLiquidConfig& cfg ) {
	const std::string src = loadMergedMetalSource(
		"OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.h",
		"OrraMetal/Engine/Physics/Fluids/Frontier/ApicFlipLiquid.metal", "ApicFlipLiquid.h" );
	id<MTLLibrary> lib = compileMetal( gpu, src, "ApicFlipLiquid.metal" );

	// 2A. Exact 32 B/particle packing + rotation affine precision check
	{
		ApicParticleUnpacked u{};
		u.pos = ApicVec3{ 1.234f, 2.345f, 3.456f };
		u.vel = ApicVec3{ -4.5f, 3.25f, 1.75f };
		u.C.r0 = ApicVec3{ 0.f, -12.f, 0.f };
		u.C.r1 = ApicVec3{ 12.f, 0.f, 0.f };
		u.C.r2 = ApicVec3{ 0.f, 0.f, 0.f };
		u.phaseId = ApicPhaseHoney;
		u.flags = ApicParticleActive | ApicParticleSurface;
		const ApicLiquidParticle packed = packApicParticle32( u );
		const ApicParticleUnpacked back = unpackApicParticle32( packed );
		require( sizeof( ApicLiquidParticle ) == 32u, "Particle layout must be strictly 32 bytes" );
		require( back.phaseId == ApicPhaseHoney && back.flags == u.flags, "Phase/flags pack mismatch" );
		require( std::abs( back.C.r0.y - ( -12.f ) ) < 0.02f && std::abs( back.C.r1.x - 12.f ) < 0.02f,
				 "Affine pure-rotation matrix round-trip error too large" );
	}

	checkPhaseTransfer( gpu, queue, lib, cfg );
	ApicLiquidGpuRunner runner;
	runner.init( gpu, queue, lib, cfg );
	const auto phases = makeDefaultLiquidPhases( cfg );
	runner.uploadPhases( phases );
	// The screen resolves in place on reusable workspace after G2P.
	// Check allocation bytes against the same engine layout used at run time.
	const auto actualBytes = runner.bufGridMassMom.length + runner.bufGridPressProps.length +
							 runner.bufGridVelPrev.length + runner.bufVolume.length +
							 runner.bufAdhesion.length + runner.bufDrag.length +
							 runner.bufGridColorSmooth.length;
	const auto allocation = computeApicLiquidMemoryFootprint( cfg );
	require( actualBytes == allocation.gridBytes + allocation.smootherBytes, "Unreported APIC working set" );

	// -----------------------------------------------------------------------
	// 2B. Pouring Cascade Over a 3D Step Ledge + Two-Way Buoyant Rigid Sphere
	// -----------------------------------------------------------------------
	{
		std::vector<ApicLiquidParticle> parts;
		parts.reserve( 6000u );
		// Spawn water column atop a raised step ledge (x in [0.6..1.75], y in [1.5..2.3], z in [1.85..2.55])
		// moving +X so it pours over the ledge lip at x = 1.80 m into a lower basin (z = 0.2..1.0 m)!
		for ( int iz = 0; iz < 16; ++iz ) {
			for ( int iy = 0; iy < 16; ++iy ) {
				for ( int ix = 0; ix < 22; ++ix ) {
					ApicParticleUnpacked u{};
					u.pos = ApicVec3{ 0.65f + float( ix ) * 0.052f, 1.50f + float( iy ) * 0.052f,
									  1.90f + float( iz ) * 0.045f };
					u.vel = ApicVec3{ 2.1f, 0.f, 0.f };
					u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
									ApicVec3{ 0.f, 0.f, 0.f } };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					parts.push_back( packApicParticle32( u ) );
				}
			}
		}
		// Add a lower catch pool around the dynamic rigid sphere at (2.45, 1.90, 0.55) to verify two-way
		// buoyancy!
		for ( int iz = 0; iz < 10; ++iz ) {
			for ( int iy = 0; iy < 14; ++iy ) {
				for ( int ix = 0; ix < 16; ++ix ) {
					ApicParticleUnpacked u{};
					u.pos = ApicVec3{ 2.00f + float( ix ) * 0.055f, 1.52f + float( iy ) * 0.055f,
									  0.22f + float( iz ) * 0.052f };
					u.vel = ApicVec3{ 0.f, 0.f, 0.f };
					u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
									ApicVec3{ 0.f, 0.f, 0.f } };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					parts.push_back( packApicParticle32( u ) );
				}
			}
		}

		// Ledge box: x in [0.1, 1.8], y in [0.1, 3.7], z in [0.0, 1.78] (center=(0.95, 1.9, 0.89),
		// half=(0.85, 1.8, 0.89)). Dynamic buoyant sphere resting in lower catch basin under waterfall!
		std::vector<ApicColliderGpu> cols = {
			makeApicBoxCollider( ApicVec3{ 0.95f, 1.90f, 0.89f }, ApicVec3{ 0.85f, 1.80f, 0.89f },
								 ApicVec3{ 0.f, 0.f, 0.f }, 0.05f, 0.05f, false ),
			makeApicSphereCollider( ApicVec3{ 2.35f, 1.90f, 0.34f }, 0.22f, ApicVec3{ 0.f, 0.f, -0.5f }, 0.2f,
									0.1f, true ),
		};

		runner.uploadParticles( parts );
		runner.uploadColliders( cols );

		ApicSimParams g = makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( parts.size() ),
											 uint32_t( cols.size() ), 0u );
		g.dtS = 0.006f;
		g.surfaceTensionScale = 0.f;
		for ( uint32_t s = 0u; s < 70u; ++s ) {
			g.stepIndex = s;
			runner.step( g, 8u );
		}

		const auto* outP = static_cast<const ApicLiquidParticle*>( runner.bufParticles.contents );
		const auto* fb = static_cast<const ApicRigidFeedbackGpu*>( runner.bufFeedback.contents );

		uint32_t onUpperLedge = 0u;
		uint32_t cascadingMidAir = 0u;
		uint32_t fellPastLedge = 0u;
		const uint32_t pourCount = 16u * 16u * 22u;
		for ( uint32_t i = 0u; i < pourCount; ++i ) {
			const float px = outP[i].posX;
			const float pz = outP[i].posZ;
			require( std::isfinite( px ) && std::isfinite( pz ), "APIC waterfall produced NaN/Inf" );
			if ( px <= 1.82f && pz >= 1.72f )
				++onUpperLedge;
			if ( px > 1.82f && pz < 1.72f && pz > 0.75f )
				++cascadingMidAir;
			if ( px > 1.82f && pz < 1.55f )
				++fellPastLedge;
		}
		const ApicVec3 buoyN = rigidFeedbackBuoyancyN( fb[1] );
		const ApicVec3 dragNs = rigidFeedbackDragImpulseNs( fb[1] );
		std::printf( "  [APIC Waterfall] upperLedge=%u, midAirCascade=%u, fellOverLedge=%u | Sphere buoyZ=%.2f "
					 "N (submergedCells=%d, dragZ=%.4f N*s)\n",
					 onUpperLedge, cascadingMidAir, fellPastLedge, buoyN.z, fb[1].submergedCellCount,
					 dragNs.z );
		require( onUpperLedge > 100u && fellPastLedge > 200u,
				 "Liquid must simultaneously remain on ledge and pour/cascade over the 3D step lip!" );
		require( buoyN.z > 2.f && fb[1].submergedCellCount > 10,
				 "Submerged dynamic rigid sphere must receive positive Archimedes upward buoyancy!" );
	}

	// -----------------------------------------------------------------------

	// Keep a higher, draining control and a truly confined pool as separate fixtures.
	// 2B. Pouring Cascade Over a 3D Step Ledge + Two-Way Buoyant Rigid Sphere
	// -----------------------------------------------------------------------
	{
		std::vector<ApicLiquidParticle> parts;
		parts.reserve( 6000u );
		// Spawn water column atop a raised step ledge (x in [0.6..1.75], y in [1.5..2.3], z in [1.85..2.55])
		// moving +X so it pours over the ledge lip at x = 1.80 m into a lower basin (z = 0.2..1.0 m)!
		for ( int iz = 0; iz < 16; ++iz ) {
			for ( int iy = 0; iy < 16; ++iy ) {
				for ( int ix = 0; ix < 22; ++ix ) {
					ApicParticleUnpacked u{};
					u.pos = ApicVec3{ 0.65f + float( ix ) * 0.052f, 1.50f + float( iy ) * 0.052f,
									  1.90f + float( iz ) * 0.045f };
					u.vel = ApicVec3{ 2.1f, 0.f, 0.f };
					u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
									ApicVec3{ 0.f, 0.f, 0.f } };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					parts.push_back( packApicParticle32( u ) );
				}
			}
		}
		// Add a lower catch pool around the dynamic rigid sphere at (2.45, 1.90, 0.55) to verify two-way
		// buoyancy!
		for ( int iz = 0; iz < 10; ++iz ) {
			for ( int iy = 0; iy < 14; ++iy ) {
				for ( int ix = 0; ix < 16; ++ix ) {
					ApicParticleUnpacked u{};
					u.pos = ApicVec3{ 2.00f + float( ix ) * 0.055f, 1.52f + float( iy ) * 0.055f,
									  0.22f + float( iz ) * 0.052f };
					u.vel = ApicVec3{ 0.f, 0.f, 0.f };
					u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
									ApicVec3{ 0.f, 0.f, 0.f } };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					parts.push_back( packApicParticle32( u ) );
				}
			}
		}

		// Ledge box: x in [0.1, 1.8], y in [0.1, 3.7], z in [0.0, 1.78] (center=(0.95, 1.9, 0.89),
		// half=(0.85, 1.8, 0.89)) Dynamic buoyant sphere in lower basin: center=(2.42, 1.90, 0.52), radius=0.22
		// m
		std::vector<ApicColliderGpu> cols = {
			makeApicBoxCollider( ApicVec3{ 0.95f, 1.90f, 0.89f }, ApicVec3{ 0.85f, 1.80f, 0.89f },
								 ApicVec3{ 0.f, 0.f, 0.f }, 0.05f, 0.05f, false ),
			makeApicSphereCollider( ApicVec3{ 2.42f, 1.90f, 0.52f }, 0.22f, ApicVec3{ 0.f, 0.f, -0.5f }, 0.2f,
									0.1f, true ),
		};

		runner.uploadParticles( parts );
		runner.uploadColliders( cols );

		ApicSimParams g = makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( parts.size() ),
											 uint32_t( cols.size() ), 0u );
		g.dtS = 0.006f;
		g.surfaceTensionScale = 0.f;
		float initialLift = 0;
		for ( uint32_t s = 0u; s < 70u; ++s ) {
			g.stepIndex = s;
			runner.step( g, 8u );
			if ( !s )
				initialLift = rigidFeedbackBuoyancyN(
								  static_cast<const ApicRigidFeedbackGpu*>( runner.bufFeedback.contents )[1] )
								  .z;
		}

		const auto* outP = static_cast<const ApicLiquidParticle*>( runner.bufParticles.contents );
		const auto* fb = static_cast<const ApicRigidFeedbackGpu*>( runner.bufFeedback.contents );

		uint32_t onUpperLedge = 0u;
		uint32_t cascadingMidAir = 0u;
		uint32_t fellPastLedge = 0u;
		const uint32_t pourCount = 16u * 16u * 22u;
		for ( uint32_t i = 0u; i < pourCount; ++i ) {
			const float px = outP[i].posX;
			const float pz = outP[i].posZ;
			require( std::isfinite( px ) && std::isfinite( pz ), "APIC waterfall produced NaN/Inf" );
			if ( px <= 1.82f && pz >= 1.72f )
				++onUpperLedge;
			if ( px > 1.82f && pz < 1.72f && pz > 0.75f )
				++cascadingMidAir;
			if ( px > 1.82f && pz < 1.55f )
				++fellPastLedge;
		}
		const ApicVec3 buoyN = rigidFeedbackBuoyancyN( fb[1] );
		const ApicVec3 dragNs = rigidFeedbackDragImpulseNs( fb[1] );
		std::printf( "  [APIC Waterfall] upperLedge=%u, midAirCascade=%u, fellOverLedge=%u | Sphere buoyZ=%.2f "
					 "N (submergedCells=%d, dragZ=%.4f N*s)\n",
					 onUpperLedge, cascadingMidAir, fellPastLedge, buoyN.z, fb[1].submergedCellCount,
					 dragNs.z );
		require( onUpperLedge > 100u && fellPastLedge > 200u,
				 "Liquid must simultaneously remain on ledge and pour/cascade over the 3D step lip!" );
		// The lower pour is open. Record its departure, then keep
		// a separate, supported body submerged for the entire trial.
		require( buoyN.z >= 0.f && buoyN.z < initialLift && initialLift > 5.f,
				 "Open pool did not lose support as its water drained" );
		const ApicVec3 centre{ 1.92f, 1.92f, .60f };
		const float radius = .22f;
		const float spacing = cfg.gridDxM / std::cbrt( cfg.particlesPerCellRef );
		const float bottom = cfg.boundaryMarginCells * cfg.gridDxM;
		const float half = .48f, wall = .06f;
		std::vector<ApicLiquidParticle> basin;
		for ( int z = 0; z < 32; ++z )
			for ( int y = 0; y < 32; ++y )
				for ( int x = 0; x < 32; ++x ) {
					ApicParticleUnpacked p{};
					p.pos = { centre.x + ( x - 15.5f ) * spacing, centre.y + ( y - 15.5f ) * spacing,
							  bottom + ( z + .5f ) * spacing };
					if ( simd_length( p.pos - centre ) < radius )
						continue;
					p.flags = ApicParticleActive;
					p.phaseId = ApicPhaseWater;
					basin.push_back( packApicParticle32( p ) );
				}
		std::vector<ApicColliderGpu> walls{
			makeApicSphereCollider( centre, radius, ApicVec3{ 0, 0, 0 }, .2f, 0.f, true ) };
		for ( float sign : { -1.f, 1.f } ) {
			walls.push_back( makeApicBoxCollider( centre + ApicVec3{ sign * ( half + wall ), 0, 0 },
												  ApicVec3{ wall, half + wall, .75f } ) );
			walls.push_back( makeApicBoxCollider( centre + ApicVec3{ 0, sign * ( half + wall ), 0 },
												  ApicVec3{ half + wall, wall, .75f } ) );
		}
		auto held = makeApicSimParams( cfg, ApicVec3{}, uint32_t( basin.size() ), uint32_t( walls.size() ) );
		held.dtS = g.dtS;
		held.enableSurfaceTension = 0;
		runner.uploadColliders( walls );
		std::vector<ApicLiquidParticle> reference;
		for ( int repeat = 0; repeat < 2; ++repeat ) {
			runner.uploadParticles( basin );
			float minimum = std::numeric_limits<float>::max(), maximum = 0;
			int leastCells = INT_MAX;
			for ( uint32_t j = 0; j < 70; ++j ) {
				held.stepIndex = j;
				runner.step( held, cfg.pressureIterations );
				const auto load = rigidFeedbackBuoyancyN( fb[0] ).z;
				require( std::isfinite( load ), "Non-finite sphere load" );
				minimum = std::min( minimum, load );
				maximum = std::max( maximum, load );
				leastCells = std::min( leastCells, int( fb[0].submergedCellCount ) );
			}
			std::printf(
				"  [APIC Reservoir] particles=%zu support=%.5f..%.5f N minimum cells=%d, final %.5f N\n",
				basin.size(), minimum, maximum, leastCells, rigidFeedbackBuoyancyN( fb[0] ).z );
			require( minimum > 5.f && leastCells > 10,
					 "Submerged dynamic rigid sphere must receive positive upward buoyancy" );
			if ( !repeat )
				reference.assign( outP, outP + basin.size() );
			else
				require(
					!std::memcmp( reference.data(), outP, reference.size() * sizeof( ApicLiquidParticle ) ),
					"Pressure projection is not repeatable across tile boundaries" );
		}
		held.enableGravity = 0;
		runner.step( held, cfg.pressureIterations );
		require( rigidFeedbackBuoyancyN( fb[0] ).z == 0.f,
				 "Displaced volume created buoyancy in zero gravity" );
	}

	// -----------------------------------------------------------------------
	// 2C. APIC Angular Momentum Conservation in 3D Vortex Swirl (flipBlend = 0)
	// -----------------------------------------------------------------------
	double angMomRetention = 0.0;
	{
		const ApicVec3 center{ 1.92f, 1.92f, 1.92f };
		const float omegaZ = 6.0f; // rad/s solid-body vortex swirl
		std::vector<ApicLiquidParticle> parts;
		const float rad = 0.42f;
		const float sp = 0.032f;
		for ( float z = -rad; z <= rad; z += sp ) {
			for ( float y = -rad; y <= rad; y += sp ) {
				for ( float x = -rad; x <= rad; x += sp ) {
					if ( x * x + y * y + z * z > rad * rad )
						continue;
					ApicParticleUnpacked u{};
					u.pos = center + ApicVec3{ x, y, z };
					u.vel = ApicVec3{ -omegaZ * y, omegaZ * x, 0.f };
					u.C.r0 = ApicVec3{ 0.f, -omegaZ, 0.f };
					u.C.r1 = ApicVec3{ omegaZ, 0.f, 0.f };
					u.C.r2 = ApicVec3{ 0.f, 0.f, 0.f };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					parts.push_back( packApicParticle32( u ) );
				}
			}
		}

		auto computeTotalLz = [&]( const ApicLiquidParticle* arr, size_t n, float dxM ) {
			double Lz = 0.0;
			const double dp = 0.25 * double( dxM ) * double( dxM );
			for ( size_t i = 0u; i < n; ++i ) {
				const ApicParticleUnpacked u = unpackApicParticle32( arr[i] );
				const double rx = double( u.pos.x - center.x );
				const double ry = double( u.pos.y - center.y );
				// Total APIC angular momentum = orbital (r x v) + affine spin D_p * (C_10 - C_01).
				Lz += ( rx * double( u.vel.y ) - ry * double( u.vel.x ) ) + dp * double( u.C.r1.x - u.C.r0.y );
			}
			return Lz;
		};

		const double LzBefore = computeTotalLz( parts.data(), parts.size(), cfg.gridDxM );
		runner.uploadParticles( parts );

		ApicSimParams g = makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( parts.size() ), 0u, 0u );
		g.enableGravity = 0u;
		g.enableSurfaceTension = 0u;
		g.enablePressure = 0u;
		g.flipBlend = 0.f; // Pure APIC
		g.velocityDamping = 1.f;
		g.dtS = 0.002f;
		// Zero-viscosity test phase so only pure APIC P2G/G2P transport acts on angular momentum!
		auto inviscidPhases = phases;
		inviscidPhases[ApicPhaseWater].kinematicViscosityM2S = 0.f;
		runner.uploadPhases( inviscidPhases );

		for ( uint32_t s = 0u; s < 20u; ++s ) {
			g.stepIndex = s;
			runner.step( g, 0u );
		}
		const auto* outP = static_cast<const ApicLiquidParticle*>( runner.bufParticles.contents );
		const double LzAfter = computeTotalLz( outP, parts.size(), cfg.gridDxM );
		angMomRetention = LzBefore > 1.e-9 ? ( LzAfter / LzBefore ) : 0.0;
		std::printf( "  [APIC Vortex] 20-step angular momentum L_z: %.4f -> %.4f (%.2f%% conserved!)\n",
					 LzBefore, LzAfter, angMomRetention * 100.0 );
		require( angMomRetention > 0.95 && angMomRetention < 1.05,
				 "APIC vortex swirl must conserve > 95% total angular momentum!" );
		runner.uploadPhases( phases ); // Restore physical phases
	}

	// -----------------------------------------------------------------------
	// 2D. Physical Surface Tension: Elongated Droplet -> Minimal-Area Sphere
	// -----------------------------------------------------------------------
	{
		const ApicVec3 center{ 1.92f, 1.92f, 1.92f };
		const float rx = 0.44f;
		const float ryz = 0.17f;
		const float sp = 0.028f;
		std::vector<ApicLiquidParticle> parts;
		for ( float z = -ryz; z <= ryz; z += sp ) {
			for ( float y = -ryz; y <= ryz; y += sp ) {
				for ( float x = -rx; x <= rx; x += sp ) {
					const float q = ( x * x ) / ( rx * rx ) + ( y * y + z * z ) / ( ryz * ryz );
					if ( q > 1.f )
						continue;
					ApicParticleUnpacked u{};
					u.pos = center + ApicVec3{ x, y, z };
					u.vel = ApicVec3{ 0.f, 0.f, 0.f };
					u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
									ApicVec3{ 0.f, 0.f, 0.f } };
					u.phaseId = ApicPhaseWater;
					u.flags = ApicParticleActive;
					parts.push_back( packApicParticle32( u ) );
				}
			}
		}

		auto measureAspect = [&]( const ApicLiquidParticle* arr, size_t n ) {
			double mx = 0.0, my = 0.0, mz = 0.0;
			for ( size_t i = 0u; i < n; ++i ) {
				mx += arr[i].posX;
				my += arr[i].posY;
				mz += arr[i].posZ;
			}
			mx /= double( n );
			my /= double( n );
			mz /= double( n );
			double vx = 0.0, vy = 0.0, vz = 0.0;
			for ( size_t i = 0u; i < n; ++i ) {
				const double dx = arr[i].posX - mx;
				const double dy = arr[i].posY - my;
				const double dz = arr[i].posZ - mz;
				vx += dx * dx;
				vy += dy * dy;
				vz += dz * dz;
			}
			const double sx = std::sqrt( vx / double( n ) );
			const double syz = std::sqrt( 0.5 * ( vy + vz ) / double( n ) );
			return sx / std::max( 1.e-6, syz );
		};

		const double aspectInit = measureAspect( parts.data(), parts.size() );
		runner.uploadParticles( parts );

		ApicSimParams g = makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( parts.size() ), 0u, 0u );
		g.enableGravity = 0u;
		g.enableSurfaceTension = 1u;
		g.enablePressure = 1u;
		g.flipBlend = 0.25f;
		g.velocityDamping = 0.994f;
		g.surfaceTensionScale = 160.f; // Matched to Rayleigh capillary quarter-period over 150 steps
		g.dtS = 0.006f;
		for ( uint32_t s = 0u; s < 150u; ++s ) {
			g.stepIndex = s;
			runner.step( g, 10u );
		}
		const auto* outP = static_cast<const ApicLiquidParticle*>( runner.bufParticles.contents );
		const double aspectFinal = measureAspect( outP, parts.size() );
		std::printf( "  [APIC Surface Tension] Elongated droplet aspect ratio: %.3f -> %.3f (pulled toward "
					 "sphere 1.0!)\n",
					 aspectInit, aspectFinal );
		require(
			aspectFinal < aspectInit * 0.80,
			"Physical CSF surface tension must pull elongated droplet significantly toward spherical shape!" );

		// Variable Viscosity Proof (Kolmogorov sinusoidal shear): Honey (nu = 6e-3 m^2/s) damps shear
		// dramatically faster than Water (1e-6 m^2/s)!
		auto measureShearRemaining = [&]( ApicLiquidPhaseId phase ) -> double {
			std::vector<ApicLiquidParticle> shearParts;
			shearParts.reserve( 2400u );
			const float waveLen = 4.f * cfg.gridDxM;
			for ( int iz = 0; iz < 12; ++iz ) {
				for ( int iy = 0; iy < 12; ++iy ) {
					for ( int ix = 0; ix < 12; ++ix ) {
						const float zOff = float( iz ) * 0.055f;
						ApicParticleUnpacked u{};
						u.pos =
							ApicVec3{ 1.5f + float( ix ) * 0.055f, 1.5f + float( iy ) * 0.055f, 1.5f + zOff };
						const float shearVelX = 0.6f * std::sin( 6.2831853f * zOff / waveLen );
						u.vel = ApicVec3{ shearVelX, 0.f, 0.f };
						u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
										ApicVec3{ 0.f, 0.f, 0.f } };
						u.phaseId = phase;
						u.flags = ApicParticleActive;
						shearParts.push_back( packApicParticle32( u ) );
					}
				}
			}
			runner.uploadParticles( shearParts );
			ApicSimParams vg =
				makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( shearParts.size() ), 0u, 0u );
			vg.enableGravity = 0u;
			vg.enableSurfaceTension = 0u;
			vg.enablePressure = 0u;
			vg.flipBlend = 0.90f;
			vg.velocityDamping = 1.f;
			vg.dtS = 0.01f;
			for ( uint32_t s = 0u; s < 30u; ++s ) {
				vg.stepIndex = s;
				runner.step( vg, 0u );
			}
			const auto* resP = static_cast<const ApicLiquidParticle*>( runner.bufParticles.contents );
			double sumAbsVx = 0.0;
			for ( size_t i = 0u; i < shearParts.size(); ++i ) {
				const ApicParticleUnpacked u = unpackApicParticle32( resP[i] );
				sumAbsVx += std::abs( double( u.vel.x ) );
			}
			return sumAbsVx / double( shearParts.size() );
		};
		const double waterShear = measureShearRemaining( ApicPhaseWater );
		const double honeyShear = measureShearRemaining( ApicPhaseHoney );
		std::printf( "  [APIC Variable Viscosity] 30-step Kolmogorov shear: Water=%.3f m/s vs Honey=%.3f m/s "
					 "(Honey damps %.2fx more!)\n",
					 waterShear, honeyShear, waterShear / std::max( 1.e-6, honeyShear ) );
		require( honeyShear < waterShear * 0.65,
				 "High-viscosity Honey must damp shear significantly faster than Water!" );
	}

	// -----------------------------------------------------------------------

	{
		// Variable Viscosity Proof: Honey (nu = 6e-3 m^2/s) damps shear velocity dramatically faster than Water
		// (1e-6 m^2/s)!
		auto measureShearRemaining = [&]( ApicLiquidPhaseId phase, float lengthScale ) -> double {
			auto scaled = cfg;
			scaled.gridDxM *= lengthScale;
			std::vector<ApicLiquidParticle> shearParts;
			shearParts.reserve( 2000u );
			for ( int iz = 0; iz < 10; ++iz ) {
				for ( int iy = 0; iy < 12; ++iy ) {
					for ( int ix = 0; ix < 12; ++ix ) {
						ApicParticleUnpacked u{};
						u.pos = ApicVec3{ 1.5f + float( ix ) * 0.055f, 1.5f + float( iy ) * 0.055f,
										  1.5f + float( iz ) * 0.055f };
						const float shearVelX = ( iz >= 5 ) ? 3.f : -3.f;
						u.pos *= lengthScale;
						u.vel = ApicVec3{ shearVelX * lengthScale, 0.f, 0.f };
						u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f },
										ApicVec3{ 0.f, 0.f, 0.f } };
						u.phaseId = phase;
						u.flags = ApicParticleActive;
						shearParts.push_back( packApicParticle32( u ) );
					}
				}
			}
			runner.uploadParticles( shearParts );
			ApicSimParams vg =
				makeApicSimParams( scaled, ApicVec3{ 0.f, 0.f, 0.f }, uint32_t( shearParts.size() ), 0u, 0u );
			vg.enableGravity = 0u;
			vg.enableSurfaceTension = 0u;
			vg.enablePressure = 0u;
			vg.flipBlend = 0.f;
			vg.velocityDamping = 1.f;
			vg.dtS = 0.005f;
			for ( uint32_t s = 0u; s < 15u; ++s ) {
				vg.stepIndex = s;
				runner.step( vg, 0u );
			}
			const auto* resP = static_cast<const ApicLiquidParticle*>( runner.bufParticles.contents );
			double sumAbsVx = 0.0;
			for ( size_t i = 0u; i < shearParts.size(); ++i ) {
				const ApicParticleUnpacked u = unpackApicParticle32( resP[i] );
				sumAbsVx += std::abs( double( u.vel.x ) );
			}
			return sumAbsVx / double( shearParts.size() );
		};
		// Keep the broad slab and resolve the diffusion length in a
		// geometrically similar smaller specimen over the same 75 ms.
		// Speeds scale with length to hold the transport Courant number.
		const double wideWater = measureShearRemaining( ApicPhaseWater, 1.f );
		const double wideHoney = measureShearRemaining( ApicPhaseHoney, 1.f );
		const float lengthScale = 1.f / 6.f;
		const double waterShear = measureShearRemaining( ApicPhaseWater, lengthScale );
		const double honeyShear = measureShearRemaining( ApicPhaseHoney, lengthScale );
		std::printf(
			"  [APIC Variable Viscosity] broad water=%.7f honey=%.7f, short water=%.7f honey=%.7f m/s\n",
			wideWater, wideHoney, waterShear, honeyShear );
		// Compare with the same grid motion at the water viscosity. At fixed
		// time and Courant number, reducing length increases nu*dt/dx^2.
		// No universal retained-speed percentage follows from the box size.
		require( wideHoney > 0 && wideHoney < wideWater && waterShear > 0 && honeyShear > 0 &&
					 honeyShear / waterShear < wideHoney / wideWater,
				 "Shorter wavelengths did not increase relative viscous damping" );
	}

	// -----------------------------------------------------------------------
	// 2E. Screen-Space Narrow-Band Bilateral Curvature-Flow Smoother (> 3x reduction!)
	// -----------------------------------------------------------------------
	double bumpReductionRatio = 0.0;
	double smoothGpuMs = 0.0;
	{
		// Build a dense slightly noisy 3D liquid surface slab of individual particle spheres facing the camera.
		std::vector<ApicLiquidParticle> parts;
		parts.reserve( 4096u );
		for ( int iy = 0; iy < 32; ++iy ) {
			for ( int ix = 0; ix < 32; ++ix ) {
				const float jitterZ = ( ( ( ix * 37 + iy * 17 ) & 7 ) - 3.5f ) * 0.0045f;
				ApicParticleUnpacked u{};
				u.pos = ApicVec3{ 1.0f + float( ix ) * 0.048f, 1.0f + float( iy ) * 0.048f, 1.50f + jitterZ };
				u.vel = ApicVec3{ 0.f, 0.f, 0.f };
				u.C =
					ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f } };
				u.phaseId = ApicPhaseWater;
				u.flags = ApicParticleActive;
				parts.push_back( packApicParticle32( u ) );
			}
		}
		runner.uploadParticles( parts );

		const simd_float3 eye = simd_make_float3( 1.75f, 1.75f, 4.1f );
		const simd_float3 tgt = simd_make_float3( 1.75f, 1.75f, 1.5f );
		const simd_float4x4 view = makeLookAtMatrix( eye, tgt, simd_make_float3( 0.f, 1.f, 0.f ) );
		const float fovY = 50.f * 0.0174532925f;
		const simd_float4x4 proj =
			makePerspectiveMatrix( fovY, float( cfg.smoothWidth ) / float( cfg.smoothHeight ), 0.1f, 30.f );
		const float focalPx = 0.5f * float( cfg.smoothHeight ) / std::tan( 0.5f * fovY );

		LiquidSmoothParams sp{};
		sp.viewProj = simd_mul( proj, view );
		sp.viewMat = view;
		sp.width = cfg.smoothWidth;
		sp.height = cfg.smoothHeight;
		sp.particleCount = uint32_t( parts.size() );
		sp.iterationIndex = 0u;
		sp.particleRadiusM = cfg.splatParticleRadiusM;
		sp.focalLengthPxX = focalPx;
		sp.focalLengthPxY = focalPx;
		sp.nearPlaneM = 0.1f;
		sp.farPlaneM = 30.f;
		sp.curvatureFlowDt = cfg.curvatureFlowDt;
		sp.bilateralDepthSigmaM = cfg.bilateralDepthSigmaM;
		sp.thicknessScaleM = cfg.thicknessScaleM;
		sp.beerLambertSigmaRgb =
			ApicVec4{ cfg.beerLambertAbsR, cfg.beerLambertAbsG, cfg.beerLambertAbsB, kApicWaterIor };

		const double splatMs = runner.runSplatOnly( sp );

		auto measureHighFreqBumpiness = [&]( const float* depth ) -> std::pair<double, uint32_t> {
			double sumLap2 = 0.0;
			uint32_t cnt = 0u;
			const float bgCut = sp.farPlaneM * 0.95f;
			for ( uint32_t y = 2u; y + 2u < sp.height; ++y ) {
				for ( uint32_t x = 2u; x + 2u < sp.width; ++x ) {
					const float zc = depth[y * sp.width + x];
					const float zL = depth[y * sp.width + ( x - 1u )];
					const float zR = depth[y * sp.width + ( x + 1u )];
					const float zD = depth[( y - 1u ) * sp.width + x];
					const float zU = depth[( y + 1u ) * sp.width + x];
					if ( zc >= bgCut || zL >= bgCut || zR >= bgCut || zD >= bgCut || zU >= bgCut )
						continue;
					// Interior liquid pixel away from silhouette jump
					if ( std::abs( zL - zc ) > sp.bilateralDepthSigmaM ||
						 std::abs( zR - zc ) > sp.bilateralDepthSigmaM ||
						 std::abs( zD - zc ) > sp.bilateralDepthSigmaM ||
						 std::abs( zU - zc ) > sp.bilateralDepthSigmaM ) {
						continue;
					}
					const double lap = double( zL + zR + zD + zU - 4.f * zc );
					sumLap2 += lap * lap;
					++cnt;
				}
			}
			return { cnt > 0u ? std::sqrt( sumLap2 / double( cnt ) ) : 0.0, cnt };
		};

		const auto [bumpBefore, pxBefore] =
			measureHighFreqBumpiness( static_cast<const float*>( runner.bufDepthA.contents ) );
		id<MTLBuffer> finalDepthBuf = nil;
		smoothGpuMs =
			splatMs + runner.runCurvatureSmoothAndResolve( sp, cfg.curvatureSmoothIterations, finalDepthBuf );
		const auto [bumpAfter, pxAfter] =
			measureHighFreqBumpiness( static_cast<const float*>( finalDepthBuf.contents ) );
		bumpReductionRatio = bumpAfter > 1.e-9 ? ( bumpBefore / bumpAfter ) : 0.0;

		// Verify optics output (refractive unit normals & physical Beer-Lambert transmittance R < G < B).
		const auto* normThick = static_cast<const ApicHalf4*>( runner.bufNormalThick.contents );
		const auto* transDepth = static_cast<const ApicHalf4*>( runner.bufTransDepth.contents );
		const uint32_t midIdx = ( sp.height / 2u ) * sp.width + ( sp.width / 2u );
		const float nx = apicHalfBitsToF32( normThick[midIdx].x );
		const float ny = apicHalfBitsToF32( normThick[midIdx].y );
		const float nz = apicHalfBitsToF32( normThick[midIdx].z );
		const float nLen = std::sqrt( nx * nx + ny * ny + nz * nz );
		const float tr = apicHalfBitsToF32( transDepth[midIdx].x );
		const float tg = apicHalfBitsToF32( transDepth[midIdx].y );
		const float tb = apicHalfBitsToF32( transDepth[midIdx].z );

		std::printf( "  [APIC Curvature-Flow] interiorPx=%u/%u | RMS bumpiness: %.5f -> %.5f (%.2fx smoother!) "
					 "| center N=(%.2f,%.2f,%.2f) T_rgb=(%.3f,%.3f,%.3f) | gpu=%.3f ms\n",
					 pxBefore, pxAfter, bumpBefore, bumpAfter, bumpReductionRatio, nx, ny, nz, tr, tg, tb,
					 smoothGpuMs );
		require( pxBefore > 5000u && pxAfter > 5000u, "Liquid splat must cover sufficient interior pixels" );
		require( bumpReductionRatio > 3.0, "Curvature-flow smoother must reduce particle bumpiness by > 3x!" );
		require( nLen > 0.95f && nLen < 1.05f, "Resolved refractive liquid normal must be unit length" );
		require( tr > 0.f && tr < tg && tg < tb && tb <= 1.f,
				 "Beer-Lambert transmittance in water must attenuate Red > Green > Blue" );
	}

	// -----------------------------------------------------------------------
	// 2F. Full 65,536-Particle M5 Max 40-Core GPU Step Latency Benchmark
	// -----------------------------------------------------------------------
	std::vector<ApicLiquidParticle> benchParts( cfg.maxParticles );
	for ( uint32_t i = 0u; i < cfg.maxParticles; ++i ) {
		const uint32_t ix = i & 63u;
		const uint32_t iy = ( i >> 6u ) & 63u;
		const uint32_t iz = ( i >> 12u ) & 15u;
		ApicParticleUnpacked u{};
		u.pos = ApicVec3{ 0.35f + float( ix ) * 0.048f, 0.35f + float( iy ) * 0.048f,
						  0.35f + float( iz ) * 0.048f };
		u.vel = ApicVec3{ 0.2f * std::sin( float( iy ) * 0.1f ), -0.2f * std::cos( float( ix ) * 0.1f ), 0.f };
		u.C = ApicMat3{ ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f }, ApicVec3{ 0.f, 0.f, 0.f } };
		u.phaseId = i & 3u; // Mix all 4 phases (Water, Oil, Honey, Mud) simultaneously!
		u.flags = ApicParticleActive;
		benchParts[i] = packApicParticle32( u );
	}
	runner.uploadParticles( benchParts );
	std::vector<ApicColliderGpu> benchCols = {
		makeApicSphereCollider( ApicVec3{ 1.9f, 1.9f, 0.7f }, 0.25f, ApicVec3{ 0.f, 0.f, 0.f }, 0.2f, 0.1f,
								true ),
	};
	runner.uploadColliders( benchCols );

	ApicSimParams bg =
		makeApicSimParams( cfg, ApicVec3{ 0.f, 0.f, 0.f }, cfg.maxParticles, uint32_t( benchCols.size() ), 0u );
	std::vector<id<MTLCommandBuffer>> benchCmds;
	benchCmds.reserve( 30u );
	for ( uint32_t s = 0u; s < 30u; ++s ) {
		bg.stepIndex = s;
		benchCmds.push_back( runner.stepAsync( bg, cfg.pressureIterations ) );
	}
	[benchCmds.back() waitUntilCompleted];
	std::vector<double> timesMs;
	timesMs.reserve( 20u );
	for ( uint32_t s = 10u; s < 30u; ++s )
		timesMs.push_back( gpuElapsedMs( benchCmds[s] ) );
	const double p50 = percentile( timesMs, 0.50 );
	const double p99 = percentile( timesMs, 0.99 );
	std::printf( "[PASS] ApicFlipLiquid (65,536 x 32B particles): M5 Max GPU p50=%.3f ms, p99=%.3f ms | "
				 "smooth=%.3f ms\n",
				 p50, p99, smoothGpuMs );

	return ApicBenchResult{ p50, p99, smoothGpuMs, angMomRetention, bumpReductionRatio };
}

// ===========================================================================
// PROOF 3: Multi-Cascade GPU Stockham 2D FFT JONSWAP Ocean & Bathymetry Shoreline Coupler
// ===========================================================================
struct OceanBenchResult {
	double gpuDual256P50Ms = 0.0;
	double gpuDual256P99Ms = 0.0;
	double fftMaxErr = 0.0;
	double hs5Mps = 0.0;
	double hs10Mps = 0.0;
	double hs15Mps = 0.0;
};

OceanBenchResult runOceanFftProofs( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
									const OceanSpectrumCouplerConfig& cfg ) {
	const std::string src = loadMergedMetalSource(
		"OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.h",
		"OrraMetal/Engine/Physics/Fluids/Frontier/OceanSpectrumCoupler.metal", "OceanSpectrumCoupler.h" );
	id<MTLLibrary> lib = compileMetal( gpu, src, "OceanSpectrumCoupler.metal" );

	OceanFftGpuRunner runner;
	runner.init( gpu, queue, lib, cfg );

	// -----------------------------------------------------------------------
	// 3A. Exact GPU Stockham 2D IFFT vs Analytical Double-Precision 2D DFT (< 1e-4!)
	// -----------------------------------------------------------------------
	double maxFftErr = 0.0;
	{
		constexpr uint32_t N = 32u;
		constexpr uint32_t N2 = N * N;
		std::vector<OceanVec2> inSpec( N2 );
		for ( uint32_t y = 0u; y < N; ++y ) {
			for ( uint32_t x = 0u; x < N; ++x ) {
				const float rx = std::sin( float( x * 7u + y * 13u ) * 0.37f ) * 0.5f;
				const float iy = std::cos( float( x * 11u + y * 5u ) * 0.29f ) * 0.5f;
				inSpec[y * N + x] = OceanVec2{ rx, iy };
			}
		}

		std::memcpy( runner.bufFftWorkA.contents, inSpec.data(), N2 * sizeof( OceanVec2 ) );
		OceanSpectrumParams sp{};
		sp.fftDim = N;
		sp.fftLog2 = oceanLog2Pow2( N );
		sp.fftDirectionSign = 1.f; // IFFT (+2*pi*i)
		sp.invScaleOut = 1.f;
		sp.channelCount = 1u;

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		const MTLSize tg = MTLSizeMake( N / 2u, 1, 1 );
		const NSUInteger tgMemBytes = 2u * N * sizeof( OceanVec2 );

		[enc setComputePipelineState:runner.pFftRows];
		[enc setBuffer:runner.bufFftWorkA offset:0 atIndex:0];
		[enc setBuffer:runner.bufFftWorkB offset:0 atIndex:1];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:2];
		[enc setThreadgroupMemoryLength:tgMemBytes atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( N, 1, 1 ) threadsPerThreadgroup:tg];

		[enc setComputePipelineState:runner.pFftColsRaw];
		[enc setBuffer:runner.bufFftWorkB offset:0 atIndex:0];
		[enc setBuffer:runner.bufFftWorkA offset:0 atIndex:1];
		[enc setBytes:&sp length:sizeof( sp ) atIndex:2];
		[enc setThreadgroupMemoryLength:tgMemBytes atIndex:0];
		[enc dispatchThreadgroups:MTLSizeMake( N, 1, 1 ) threadsPerThreadgroup:tg];

		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];

		const auto* gpuOut = static_cast<const OceanVec2*>( runner.bufFftWorkA.contents );

		// Analytical double-precision 2D IDFT reference
		const double twoPiOverN = 2.0 * 3.14159265358979323846 / double( N );
		for ( uint32_t ny = 0u; ny < N; ++ny ) {
			for ( uint32_t nx = 0u; nx < N; ++nx ) {
				double sumRe = 0.0;
				double sumIm = 0.0;
				for ( uint32_t ky = 0u; ky < N; ++ky ) {
					for ( uint32_t kx = 0u; kx < N; ++kx ) {
						const double ang = twoPiOverN * double( kx * nx + ky * ny );
						const double c = std::cos( ang );
						const double s = std::sin( ang );
						const OceanVec2 X = inSpec[ky * N + kx];
						sumRe += double( X.x ) * c - double( X.y ) * s;
						sumIm += double( X.x ) * s + double( X.y ) * c;
					}
				}
				const OceanVec2 gVal = gpuOut[ny * N + nx];
				const double errRe = std::abs( double( gVal.x ) - sumRe );
				const double errIm = std::abs( double( gVal.y ) - sumIm );
				maxFftErr = std::max( maxFftErr, std::max( errRe, errIm ) );
			}
		}
		std::printf(
			"  [Ocean Stockham 2D IFFT] 32x32 GPU vs exact double 2D DFT: maxAbsErr=%.3e (< 1e-4 required!)\n",
			maxFftErr );
		require( maxFftErr < 1.e-4, "GPU Stockham 2D IFFT must match analytical 2D DFT within < 1e-4" );
	}

	// -----------------------------------------------------------------------
	// 3B. Monotonic JONSWAP Significant Wave Height H_s(15 m/s) > H_s(10 m/s) > H_s(5 m/s)
	// -----------------------------------------------------------------------
	auto measureHsForWind = [&]( float windMps ) -> double {
		OceanSpectrumCouplerConfig wCfg = cfg;
		wCfg.windSpeedMps = windMps;
		const auto cascades = makeOceanCascadeParams( wCfg, 4.25f );
		const auto cp = makeOceanCouplerParams( wCfg, OceanVec2{ 0.f, 0.f }, 4.25f );
		runner.initSpectrum( cascades );
		(void)runner.stepDualCascadesAndCouple( cascades, cp, false );

		const auto* disp = static_cast<const OceanHalf4*>( runner.bufDispFoam.contents );
		const auto* normJ = static_cast<const OceanHalf4*>( runner.bufNormalJac.contents );
		const size_t n2 = size_t( wCfg.fftDim ) * wCfg.fftDim;
		double mean0 = 0.0, var0 = 0.0;
		double mean1 = 0.0, var1 = 0.0;
		for ( size_t i = 0u; i < n2; ++i ) {
			mean0 += double( oceanHalfBitsToF32( disp[i].z ) );
			mean1 += double( oceanHalfBitsToF32( disp[n2 + i].z ) );
		}
		mean0 /= double( n2 );
		mean1 /= double( n2 );
		for ( size_t i = 0u; i < n2; ++i ) {
			const double h0 = double( oceanHalfBitsToF32( disp[i].z ) ) - mean0;
			const double h1 = double( oceanHalfBitsToF32( disp[n2 + i].z ) ) - mean1;
			var0 += h0 * h0;
			var1 += h1 * h1;
			// Verify analytical normals are unit length and upward-facing.
			const OceanVec4 nVec = oceanUnpackHalf4( normJ[n2 + i] );
			const float nLen = std::sqrt( nVec.x * nVec.x + nVec.y * nVec.y + nVec.z * nVec.z );
			require( nLen > 0.96f && nLen < 1.04f && nVec.z > 0.f,
					 "Ocean analytical normal must be valid unit Z-up" );
		}
		var0 /= double( n2 );
		var1 /= double( n2 );
		// Independent non-overlapping wavenumber bands -> total variance = var0 + var1, H_s = 4 * sqrt(var).
		return 4.0 * std::sqrt( var0 + var1 );
	};

	const double hs5 = measureHsForWind( 5.f );
	const double hs10 = measureHsForWind( 10.f );
	const double hs15 = measureHsForWind( 15.f );
	std::printf(
		"  [Ocean JONSWAP H_s] 5 m/s -> %.3f m | 10 m/s -> %.3f m | 15 m/s -> %.3f m (strictly monotonic!)\n",
		hs5, hs10, hs15 );
	require( hs15 > hs10 && hs10 > hs5 && hs15 > hs5 * 1.8,
			 "JONSWAP significant wave height H_s must increase monotonically with wind speed!" );

	// -----------------------------------------------------------------------
	// 3C. Depth-Aware Shoreline Bathymetry Attenuation & Breaking Foam (J < J_break)
	// -----------------------------------------------------------------------
	OceanSpectrumCouplerConfig shoreCfg = cfg;
	shoreCfg.windSpeedMps = 14.f;
	const auto shoreCascades = makeOceanCascadeParams( shoreCfg, 6.5f );
	const auto shoreCp = makeOceanCouplerParams( shoreCfg, OceanVec2{ 0.f, 0.f }, 6.5f );
	runner.initSpectrum( shoreCascades );

	// Sloping coastal beach bathymetry: x=0 -> deep water (h = 25 m), x=W-1 -> shallow surf (h = 0.2 m)!
	auto* bathy = static_cast<float*>( runner.bufBathy.contents );
	for ( uint32_t y = 0u; y < shoreCp.sweHeight; ++y ) {
		for ( uint32_t x = 0u; x < shoreCp.sweWidth; ++x ) {
			const float u = float( x ) / float( shoreCp.sweWidth - 1u );
			// Smooth depth slope from 25.0 m down to 0.20 m at shoreline.
			bathy[y * shoreCp.sweWidth + x] =
				( u >= 0.85f ) ? 0.20f : ( 25.f * std::pow( 1.f - u / 0.85f, 2.f ) + 0.20f );
		}
	}
	(void)runner.stepDualCascadesAndCouple( shoreCascades, shoreCp, true );

	const auto* sweCells = static_cast<const OceanSweBoundaryCell*>( runner.bufSweOut.contents );
	const auto* dispPtr = static_cast<const OceanHalf4*>( runner.bufDispFoam.contents );
	const auto* normPtr = static_cast<const OceanHalf4*>( runner.bufNormalJac.contents );

	double deepZ2 = 0.0, shallowZ2 = 0.0;
	double deepFoam = 0.0, shallowFoam = 0.0, shallowMaxFoam = 0.0;
	double shallowFluxMag = 0.0;
	uint32_t deepCnt = 0u, shallowCnt = 0u;
	double maxCpuGpuDiff = 0.0;

	for ( uint32_t y = 0u; y < shoreCp.sweHeight; ++y ) {
		// Deep offshore column (x = 2, h ~ 23 m) vs Shallow shoreline surf column (x = W - 2, h = 0.20 m)
		const uint32_t deepIdx = y * shoreCp.sweWidth + 2u;
		const uint32_t shalIdx = y * shoreCp.sweWidth + ( shoreCp.sweWidth - 2u );

		deepZ2 += double( sweCells[deepIdx].dispAndFoam.z ) * double( sweCells[deepIdx].dispAndFoam.z );
		deepFoam += double( sweCells[deepIdx].dispAndFoam.w );
		++deepCnt;

		shallowZ2 += double( sweCells[shalIdx].dispAndFoam.z ) * double( sweCells[shalIdx].dispAndFoam.z );
		shallowFoam += double( sweCells[shalIdx].dispAndFoam.w );
		shallowMaxFoam = std::max( shallowMaxFoam, double( sweCells[shalIdx].dispAndFoam.w ) );
		shallowFluxMag += std::hypot( double( sweCells[shalIdx].fluxDepthBrk.x ),
									  double( sweCells[shalIdx].fluxDepthBrk.y ) );
		++shallowCnt;

		// Verify exact CPU <-> GPU parity of sampleOceanSurface(x, y, h)!
		if ( y == shoreCp.sweHeight / 2u ) {
			const float wx = shoreCp.sweOriginXM + ( float( shoreCp.sweWidth - 2u ) + 0.5f ) * shoreCp.sweDxM;
			const float wy = shoreCp.sweOriginYM + ( float( y ) + 0.5f ) * shoreCp.sweDxM;
			const OceanSurfaceSample cpuS =
				sampleOceanSurface( dispPtr, normPtr, shoreCp, wx, wy, bathy[shalIdx], OceanVec2{ 0.f, 0.f } );
			maxCpuGpuDiff = std::max( maxCpuGpuDiff, std::abs( double( cpuS.displacementM.z ) -
															   double( sweCells[shalIdx].dispAndFoam.z ) ) );
			maxCpuGpuDiff = std::max(
				maxCpuGpuDiff, std::abs( double( cpuS.foam01 ) - double( sweCells[shalIdx].dispAndFoam.w ) ) );
		}
	}
	const double rmsDeepZ = std::sqrt( deepZ2 / double( deepCnt ) );
	const double rmsShalZ = std::sqrt( shallowZ2 / double( shallowCnt ) );
	const double meanDeepFoam = deepFoam / double( deepCnt );
	const double meanShalFoam = shallowFoam / double( shallowCnt );
	const double meanShalFlux = shallowFluxMag / double( shallowCnt );

	std::printf( "  [Ocean Shoreline] deep(23m) rmsZ=%.3f m foam=%.3f -> shallow(0.2m) rmsZ=%.3f m foam=%.3f "
				 "(max=%.3f) | SWE flux=%.3f m^2/s | CPU/GPU diff=%.2e\n",
				 rmsDeepZ, meanDeepFoam, rmsShalZ, meanShalFoam, shallowMaxFoam, meanShalFlux, maxCpuGpuDiff );
	require( rmsShalZ < rmsDeepZ * 0.25,
			 "Shallow bathymetry (h -> 0.2 m) must strongly attenuate deep swell!" );
	require( meanShalFoam > meanDeepFoam + 0.35 && shallowMaxFoam > 0.75,
			 "Shallow bathymetry shoaling must trigger shoreline wave-breaking foam (J < J_break)!" );
	require( meanShalFlux > 0.005, "Shoreline coupler must hand non-zero orbital flux into SWE boundary!" );
	require( maxCpuGpuDiff < 1.e-3, "CPU sampleOceanSurface must match GPU oceanCoupleToSweBoundary!" );

	// Verify sweCoupleMaxDepthM wiring on BOTH GPU (`oceanCoupleToSweBoundary`) and CPU (`sampleOceanSurface`):
	// 1. Deep offshore cells (h ~ 23 m >> sweCoupleMaxDepthM = 4.5 m) MUST zero SWE flux on GPU!
	double deepFluxMag = 0.0;
	for ( uint32_t y = 0u; y < shoreCp.sweHeight; ++y ) {
		const uint32_t deepIdx = y * shoreCp.sweWidth + 2u;
		deepFluxMag = std::max( deepFluxMag, std::hypot( double( sweCells[deepIdx].fluxDepthBrk.x ),
														 double( sweCells[deepIdx].fluxDepthBrk.y ) ) );
	}
	require( deepFluxMag < 1.e-7, "Deep offshore cells beyond sweCoupleMaxDepthM must zero SWE flux!" );
	// 2. Changing sweCoupleMaxDepthM at a mid-depth point (h = 2.0 m) must cleanly modulate SWE flux
	//    (full when maxDepth = 4.5 m, tapered when maxDepth = 2.2 m, zero when maxDepth = 1.5 m)!
	{
		float wxTest = shoreCp.sweOriginXM + 8.5f * shoreCp.sweDxM;
		float wyTest = shoreCp.sweOriginYM + 8.5f * shoreCp.sweDxM;
		// Pick a wave crest location where cappedZ != 0 so orbital flux is clearly non-zero.
		OceanCouplerParams cpFull = shoreCp;
		cpFull.sweCoupleMaxDepthM = 4.5f;
		float bestFlux = 0.f;
		for ( uint32_t py = 0u; py < 32u; ++py ) {
			const float candY = shoreCp.sweOriginYM + ( float( py ) + 0.5f ) * shoreCp.sweDxM;
			const OceanSurfaceSample s =
				sampleOceanSurface( dispPtr, normPtr, cpFull, wxTest, candY, 2.0f, OceanVec2{ 0.f, 0.f } );
			const float fm = std::hypot( s.sweFluxM2S.x, s.sweFluxM2S.y );
			if ( fm > bestFlux ) {
				bestFlux = fm;
				wyTest = candY;
			}
		}
		OceanCouplerParams cpTaper = shoreCp;
		cpTaper.sweCoupleMaxDepthM = 2.2f; // fadeStart = 1.65 m -> h = 2.0 m lies strictly inside taper band!
		OceanCouplerParams cpCut = shoreCp;
		cpCut.sweCoupleMaxDepthM = 1.5f; // h = 2.0 m >= 1.5 m -> strictly zero!
		const auto sFull = sampleOceanSurface( dispPtr, normPtr, cpFull, wxTest, wyTest, 2.0f );
		const auto sTaper = sampleOceanSurface( dispPtr, normPtr, cpTaper, wxTest, wyTest, 2.0f );
		const auto sCut = sampleOceanSurface( dispPtr, normPtr, cpCut, wxTest, wyTest, 2.0f );
		const float fFull = std::hypot( sFull.sweFluxM2S.x, sFull.sweFluxM2S.y );
		const float fTaper = std::hypot( sTaper.sweFluxM2S.x, sTaper.sweFluxM2S.y );
		const float fCut = std::hypot( sCut.sweFluxM2S.x, sCut.sweFluxM2S.y );
		require( fFull > 0.05f && fTaper > 0.05f * fFull && fTaper < 0.90f * fFull && fCut == 0.f,
				 "OceanCouplerParams::sweCoupleMaxDepthM must smoothly taper and zero SWE boundary flux!" );
	}

	// -----------------------------------------------------------------------
	// 3D. Dual-Cascade 256x256 Near + 256x256 Swell GPU FFT Latency (< 0.25 ms!)
	// -----------------------------------------------------------------------
	std::vector<id<MTLCommandBuffer>> fftCmds;
	fftCmds.reserve( 50u );
	for ( uint32_t f = 0u; f < 50u; ++f ) {
		auto frameCascades = shoreCascades;
		const float t = 6.5f + float( f ) * ( 1.f / 60.f );
		for ( auto& sc : frameCascades )
			sc.simTimeS = t;
		auto frameCp = shoreCp;
		frameCp.simTimeS = t;
		fftCmds.push_back( runner.stepDualCascadesAndCoupleAsync( frameCascades, frameCp, true ) );
	}
	[fftCmds.back() waitUntilCompleted];
	std::vector<double> fftTimesMs;
	fftTimesMs.reserve( 40u );
	for ( uint32_t f = 10u; f < 50u; ++f )
		fftTimesMs.push_back( gpuElapsedMs( fftCmds[f] ) );
	const double p50 = percentile( fftTimesMs, 0.50 );
	const double p99 = percentile( fftTimesMs, 0.99 );
	std::printf( "[PASS] OceanSpectrumCoupler (2x 256x256 FFT + SWE): M5 Max GPU p50=%.3f ms, p99=%.3f ms (< "
				 "0.25 ms target!)\n",
				 p50, p99 );
	require( p50 < 0.25, "Dual-cascade 256x256 Stockham GPU FFT + SWE coupler p50 must be < 0.25 ms!" );

	return OceanBenchResult{ p50, p99, maxFftErr, hs5, hs10, hs15 };
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Apple Silicon Metal GPU device found" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Failed creating Metal command queue" );

			std::printf( "===============================================================================\n" );
			std::printf( "OrraMetal Frontier 3D Fluids, Sparse VDB Combustion & FFT Ocean Test Suite\n" );
			std::printf( "GPU: %s\n", gpu.name.UTF8String );
			std::printf( "===============================================================================\n" );

			SparseFluidVdbConfig vdbCfg{};
			ApicFlipLiquidConfig apicCfg{};
			OceanSpectrumCouplerConfig oceanCfg{};
			verifyConfigs( vdbCfg, apicCfg, oceanCfg );

			const VdbBenchResult vdbRes = runSparseVdbProofs( gpu, queue, vdbCfg );
			const ApicBenchResult apicRes = runApicLiquidProofs( gpu, queue, apicCfg );
			const OceanBenchResult oceanRes = runOceanFftProofs( gpu, queue, oceanCfg );

			// -----------------------------------------------------------------
			// PROOF 4: Full M5 Max Latency & >= 10x Less VRAM Scorecard vs UE 5.9
			// -----------------------------------------------------------------
			const SparseVdbMemoryFootprint vdbMem =
				computeSparseVdbMemoryFootprint( vdbCfg, vdbRes.activeBricks );
			const ApicLiquidMemoryFootprint apicMem = computeApicLiquidMemoryFootprint( apicCfg );
			const OceanMemoryFootprint oceanMem = computeOceanMemoryFootprint( oceanCfg );

			const double totalOrraMib =
				double( vdbMem.allocatedPoolBytes + apicMem.totalGpuBytes + oceanMem.totalGpuBytes ) /
				( 1024.0 * 1024.0 );
			const double totalUeMib = double( vdbMem.ueNiagaraDenseFp32Bytes + apicMem.ueNiagaraFlipTotalBytes +
											  oceanMem.ueNiagaraOceanBytes ) /
									  ( 1024.0 * 1024.0 );
			const double combinedSavings = totalUeMib / totalOrraMib;

			std::printf(
				"\n===============================================================================\n" );
			std::printf( "M5 Max 40-Core Metal GPU Frontier Fluids Scorecard vs. UE 5.9 Niagara Fluids\n" );
			std::printf( "===============================================================================\n" );
			std::printf( "1. SparseFluidVdb (256x256x128 virtual, 8 KiB/brick, 0 B empty):\n" );
			std::printf( "   - GPU Latency   : p50 = %.3f ms, p99 = %.3f ms (target < 0.35 ms)\n",
						 vdbRes.gpuP50Ms, vdbRes.gpuP99Ms );
			std::printf(
				"   - Active VRAM   : %.2f MiB (%.2f%% of dense half, pool %.2f MiB vs UE5.9 %.1f MiB -> %.1fx "
				"less VRAM!)\n",
				double( vdbMem.canonicalActiveStateBytes + vdbMem.pageTableBytes ) / ( 1024.0 * 1024.0 ),
				vdbMem.activeRatioVsDenseHalf * 100.0,
				double( vdbMem.allocatedPoolBytes ) / ( 1024.0 * 1024.0 ),
				double( vdbMem.ueNiagaraDenseFp32Bytes ) / ( 1024.0 * 1024.0 ), vdbMem.savingsVsUeNiagara );
			std::printf( "   - BFECC Quality : %.2fx sharper peak gradient vs 1st-order SL over 20 steps\n",
						 vdbRes.bfeccGradRatio );
			std::printf( "2. ApicFlipLiquid (65,536 x 32 B particles + 64^3 grid + 512^2 smoother):\n" );
			std::printf( "   - GPU Latency   : p50 = %.3f ms, p99 = %.3f ms | Curvature-Flow = %.3f ms\n",
						 apicRes.gpu65kP50Ms, apicRes.gpu65kP99Ms, apicRes.smoothGpuMs );
			std::printf(
				"   - Particle VRAM : %.2f MiB (32 B/p) vs UE5.9 %.1f MiB -> %.1fx less particle VRAM!\n",
				double( apicMem.particleBytes ) / ( 1024.0 * 1024.0 ),
				double( apicMem.ueNiagaraFlipParticleBytes ) / ( 1024.0 * 1024.0 ),
				apicMem.particleSavingsVsUe );
			std::printf( "   - Total VRAM    : %.2f MiB vs UE5.9 %.1f MiB -> %.1fx less total VRAM!\n",
						 double( apicMem.totalGpuBytes ) / ( 1024.0 * 1024.0 ),
						 double( apicMem.ueNiagaraFlipTotalBytes ) / ( 1024.0 * 1024.0 ),
						 apicMem.totalSavingsVsUe );
			std::printf(
				"   - Physics Proof : %.2f%% APIC angular momentum conserved | %.2fx smoother surface\n",
				apicRes.angMomRetention * 100.0, apicRes.bumpReductionRatio );
			std::printf( "3. OceanSpectrumCoupler (2x 256x256 Stockham FFT + SWE Shoreline Coupler):\n" );
			std::printf( "   - GPU Latency   : p50 = %.3f ms, p99 = %.3f ms (target < 0.20-0.25 ms)\n",
						 oceanRes.gpuDual256P50Ms, oceanRes.gpuDual256P99Ms );
			std::printf( "   - Total VRAM    : %.2f MiB (2.0 MiB RGBA16F cascades) vs UE5.9 %.1f MiB -> %.1fx "
						 "less VRAM!\n",
						 double( oceanMem.totalGpuBytes ) / ( 1024.0 * 1024.0 ),
						 double( oceanMem.ueNiagaraOceanBytes ) / ( 1024.0 * 1024.0 ), oceanMem.savingsVsUe );
			std::printf( "   - Accuracy/Phys : Stockham 2D IFFT maxErr = %.2e | H_s(5/10/15 m/s) = %.2f / %.2f "
						 "/ %.2f m\n",
						 oceanRes.fftMaxErr, oceanRes.hs5Mps, oceanRes.hs10Mps, oceanRes.hs15Mps );
			std::printf( "-------------------------------------------------------------------------------\n" );
			std::printf(
				"COMBINED FRONTIER FLUIDS VRAM: %.2f MiB vs UE 5.9 %.1f MiB => %.1fx LESS VRAM! (>= 10x!)\n",
				totalOrraMib, totalUeMib, combinedSavings );
			std::printf( "===============================================================================\n" );

			require( apicMem.particleSavingsVsUe >= 15.0 && apicMem.totalSavingsVsUe >= 15.0,
					 "APIC/FLIP liquid must achieve >= 15x less VRAM than UE 5.9 Niagara FLIP!" );
			require(
				combinedSavings >= 10.0,
				"Combined Frontier 3D Fluids suite must achieve >= 10x less VRAM than UE 5.9 Niagara Fluids!" );

			std::printf( "ALL FRONTIER 3D FLUIDS PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "ERROR: %s\n", ex.what() );
			return 1;
		}
	}
}
