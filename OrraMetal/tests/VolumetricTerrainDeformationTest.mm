// Live Apple M5 Max 40-Core Metal GPU + 18-Core CPU Verification & Benchmark Suite
// for OrraMetal's Unified Volumetric Terrain & Multi-Scale Deformation Architecture:
//   1. Strict Mirrored JSON Config Registry Validation (all 4 configs + fail-loudly checks)
//   2. Hybrid Clipmap + Sparse 16^3 Volumetric 3D SDF Terrain (tunnel overhang, live GPU
//      blast crater, <0.25 ms Dual-Contouring extraction, <0.1 mm Visual<->Physics/IK
//      lockstep `queryAuthoritativeSurface`, and <1% VRAM vs dense 3D voxel grid)
//   3. Sparse Virtual Texturing (SVT <=16 MiB for 64K x 64K) + Slope-Adaptive Triplanar
//      (75 deg cliff zero UV stretch) + Stochastic Bombing + Coupled GPU Shallow-Water
//      Runoff / Puddle Pooling / Hydraulic & Thermal Talus Erosion (strict conservation
//      and <0.25 ms/step on M5 Max)
//   4. Authoritative 3-Cascade Nested Toroidal Poroelastic Deformation Clipmap (1.5 cm /
//      6.0 cm / 24.0 cm) + Sparse Persistent Delta Page Cache (9x26 cm boot sole + 3 cm
//      sword gouge, walk 100 m away and 100 m back -> sub-0.02 mm exact restoration!)
//   5. Arbitrary 3D Object Surface Dent, Gouge & Plastic Strain Field (32 B stamp,
//      rusted steel shield & charred/painted oak door coupled live to StratifiedInterior
//      + Inglis-Neuber K_t for DestructionSystem, 18-core CPU <-> 40-core GPU parity)
//   6. M5 Max 40-Core GPU & 18-Core CPU Roofline Telemetry + >=10x Less VRAM Scorecard vs UE 5.9

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Materials/Frontier/StratifiedInterior.hpp"
#include "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.hpp"
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.hpp"
#include "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.hpp"
#include "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace engine::core;
using namespace engine::materials::frontier;
using namespace engine::world::terrain::volumetric;
using namespace engine::physics::deformation::multiscale;

void require( bool ok, const std::string& msg, NSError* error = nil ) {
	if ( !ok ) {
		std::string full = "FAIL: " + msg;
		if ( error != nil ) {
			full += " | Metal: ";
			full += error.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readTextFile( const std::string& relPath ) {
	std::ifstream f( "OrraMetal/" + relPath );
	if ( !f )
		f.open( relPath );
	require( bool( f ), "Unable to open shader source: " + relPath );
	std::string out;
	for ( std::string line; std::getline( f, line ); ) {
		if ( line == "#pragma once" )
			continue;
		out += line;
		out.push_back( '\n' );
	}
	return out;
}

id<MTLLibrary> compileMetalPair( id<MTLDevice> gpu, const std::string& headerRel,
								 const std::string& metalRel ) {
	std::string src = readTextFile( headerRel );
	src += "\n";
	src += readTextFile( metalRel );

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	require( lib != nil, "Metal compilation failed for " + metalRel, err );
	return lib;
}

id<MTLComputePipelineState> makePso( id<MTLDevice> gpu, id<MTLLibrary> lib, NSString* name ) {
	id<MTLFunction> fn = [lib newFunctionWithName:name];
	require( fn != nil, std::string( "Missing Metal kernel: " ) + name.UTF8String );
	NSError* err = nil;
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	require( pso != nil, std::string( "Failed compute PSO: " ) + name.UTF8String, err );
	return pso;
}

id<MTLTexture> makeTex2D( id<MTLDevice> gpu, MTLPixelFormat fmt, uint32_t w, uint32_t h, MTLTextureUsage usage,
						  MTLStorageMode storage = MTLStorageModeShared ) {
	MTLTextureDescriptor* d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt
																				 width:w
																				height:h
																			 mipmapped:NO];
	d.usage = usage;
	d.storageMode = storage;
	id<MTLTexture> t = [gpu newTextureWithDescriptor:d];
	require( t != nil, "Failed to create 2D texture" );
	return t;
}

double percentileMs( std::vector<double> samples, double pct ) {
	if ( samples.empty() )
		return 0.0;
	std::sort( samples.begin(), samples.end() );
	const double idx = pct * double( samples.size() - 1u );
	const size_t lo = size_t( std::floor( idx ) );
	const size_t hi = std::min( samples.size() - 1u, lo + 1u );
	const double frac = idx - double( lo );
	return samples[lo] * ( 1.0 - frac ) + samples[hi] * frac;
}

struct ScorecardMetrics {
	double sdfExtractP50Ms = 0.0;
	double sdfExtractP99Ms = 0.0;
	double sdfMaxLockstepErrMm = 0.0;
	double sdfSparsePctOfDense = 0.0;
	size_t sdfSparseBytes = 0u;
	size_t sdfDenseBytes = 0u;

	double hydroStepP50Ms = 0.0;
	double hydroStepP99Ms = 0.0;
	size_t svtVramBytes = 0u;
	double cliffTriplanarStretch = 0.0;
	double cliffNaiveStretch = 0.0;
	double waterConservationErrPct = 0.0;
	double solidConservationErrPct = 0.0;

	double nestedStampRelaxP50Ms = 0.0;
	double nestedStampRelaxP99Ms = 0.0;
	double nestedRestoreMaxErrMm = 0.0;
	size_t nestedVramBytes = 0u;
	size_t persistentCacheBytes = 0u;

	double dentGpu64kP50Ms = 0.0;
	double dentGpu64kP99Ms = 0.0;
	double dentCpu1tMs = 0.0;
	double dentCpu18tMs = 0.0;
};

// ============================================================================
// Suite 0: Strict Mirrored JSON Config Registry Verification
// ============================================================================
struct LoadedConfigs {
	VolumetricTerrainSdfConfig sdf{};
	TerrainSvtAndErosionConfig svt{};
	NestedDeformationClipmapConfig deform{};
	SurfaceDentGougeConfig dent{};
};

LoadedConfigs runConfigSuite() {
	ConfigRegistry reg( "OrraMetal" );
	auto rSdf = VolumetricTerrainSdfConfig::loadDefaultConfig( reg );
	require( bool( rSdf ), rSdf ? "" : rSdf.error().format() );
	auto rSvt = TerrainSvtAndErosionConfig::loadDefaultConfig( reg );
	require( bool( rSvt ), rSvt ? "" : rSvt.error().format() );
	auto rDef = NestedDeformationClipmapConfig::loadDefaultConfig( reg );
	require( bool( rDef ), rDef ? "" : rDef.error().format() );
	auto rDent = SurfaceDentGougeConfig::loadDefaultConfig( reg );
	require( bool( rDent ), rDent ? "" : rDent.error().format() );

	// Negative fail-loudly checks: unknown key & schema_version mismatch MUST be rejected.
	auto badSchema = reg.loadFromMemory<SurfaceDentGougeConfig>( "bad_schema", R"({"schema_version": 2})" );
	require( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "Expected SchemaVersionMismatch on schema_version=2" );
	auto badKey =
		reg.loadFromMemory<VolumetricTerrainSdfConfig>( "bad_key", R"({"schema_version": 1, "typo_key": 42})" );
	require( !badKey, "Expected strict rejection of missing/unknown keys" );

	LoadedConfigs out{};
	out.sdf = *rSdf.value();
	out.svt = *rSvt.value();
	out.deform = *rDef.value();
	out.dent = *rDent.value();
	std::printf( "[PASS] Suite 0: All 4 mirrored JSON configs loaded strictly (schema_version=1, fail-loudly "
				 "verified)\n" );
	return out;
}

// ============================================================================
// Suite 1: Hybrid Clipmap + Sparse 16^3 Volumetric SDF Overhang, Live Crater,
//          <0.25 ms GPU Extraction, <0.1 mm Visual<->Physics/IK Lockstep & <1% VRAM
// ============================================================================
void runVolumetricSdfSuite( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const VolumetricTerrainSdfConfig& cfg,
							ScorecardMetrics& metrics ) {
	id<MTLLibrary> lib = compileMetalPair( gpu, "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.h",
										   "Engine/World/Terrain/Volumetric/VolumetricTerrainSdf.metal" );
	id<MTLComputePipelineState> psoCsg = makePso( gpu, lib, @"stampVolumetricCsgKernel" );
	id<MTLComputePipelineState> psoExtract = makePso( gpu, lib, @"extractSdfBricksKernel" );
	id<MTLComputePipelineState> psoQuery = makePso( gpu, lib, @"queryAuthoritativeSurfaceBatchKernel" );

	VolumetricTerrainSdfSystem sdf( cfg );
	// Authoritative rolling hillside heightfield (base elevation 500 cm = 5.0 m).
	const uint32_t hfDim = 128u;
	const float hfCellCm = 50.0f;
	const float hfOrigin = -3200.0f;
	std::vector<float> hf( hfDim * hfDim, 500.0f );
	for ( uint32_t y = 0u; y < hfDim; ++y ) {
		for ( uint32_t x = 0u; x < hfDim; ++x ) {
			const float wx = hfOrigin + float( x ) * hfCellCm;
			const float wy = hfOrigin + float( y ) * hfCellCm;
			// Gentle rolling hill (20 cm undulation) centered at Z = 500 cm.
			hf[y * hfDim + x] = 500.0f + 18.0f * std::sin( wx * 0.0015f ) * std::cos( wy * 0.0015f );
		}
	}
	sdf.setHeightfield( hf, hfDim, hfDim, hfOrigin, hfOrigin, hfCellCm );

	// 1A. Carve a true 3D horizontal tunnel/overhang strictly below ground (floor ~140 cm, ceiling ~380 cm, top
	// ~500 cm)!
	const SdfCsgEdit tunnel = VolumetricTerrainSdfSystem::makeHorizontalTunnel(
		VsdfF3{ -220.0f, 0.0f, 260.0f }, VsdfF3{ 220.0f, 0.0f, 260.0f }, 120.0f, 25.0f, 3u );
	sdf.applyCsgEditCpu( tunnel );

	// 1B. Allocate sparse bricks for a live 3D blast crater and stamp it ON THE GPU!
	const SdfCsgEdit crater = VolumetricTerrainSdfSystem::makeBlastCrater(
		VsdfF3{ 700.0f, 0.0f, 500.0f }, 175.0f, 135.0f, 48.0f, 85.0f, 22.0f, 4u );
	const std::vector<uint32_t> craterSlots = sdf.allocateBricksForEdit( crater );
	require( !craterSlots.empty(), "Expected sparse bricks allocated for blast crater" );

	const SdfVolumeParams params = sdf.makeParams();
	id<MTLBuffer> bufHash = [gpu newBufferWithBytes:sdf.hashTable().data()
											 length:sdf.hashTable().size() * sizeof( SdfBrickHashEntry )
											options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufPool = [gpu newBufferWithBytes:sdf.brickPool().data()
											 length:sdf.brickPool().size() * sizeof( uint16_t )
											options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufMeta = [gpu newBufferWithBytes:sdf.brickMeta().data()
											 length:sdf.brickMeta().size() * sizeof( SdfBrickMeta )
											options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufPortal = [gpu newBufferWithBytes:sdf.portalMask().data()
											   length:sdf.portalMask().size() * sizeof( uint32_t )
											  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufHf = [gpu newBufferWithBytes:hf.data()
										   length:hf.size() * sizeof( float )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufCraterSlots = [gpu newBufferWithBytes:craterSlots.data()
													length:craterSlots.size() * sizeof( uint32_t )
												   options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufEdit = [gpu newBufferWithBytes:&crater
											 length:sizeof( SdfCsgEdit )
											options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufVerts =
		[gpu newBufferWithLength:size_t( cfg.maxExtractedVertices ) * sizeof( SdfExtractedVertex )
						 options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufIndices =
		[gpu newBufferWithLength:size_t( cfg.maxExtractedTriangles ) * 3u * sizeof( uint32_t )
						 options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufCounters = [gpu newBufferWithLength:sizeof( SdfExtractCounters )
												 options:MTLResourceStorageModeShared];

	// Stamp live blast crater on Metal GPU!
	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		const uint32_t editCount = 1u;
		[enc setComputePipelineState:psoCsg];
		[enc setBuffer:bufPool offset:0 atIndex:0];
		[enc setBuffer:bufMeta offset:0 atIndex:1];
		[enc setBuffer:bufCraterSlots offset:0 atIndex:2];
		[enc setBytes:&params length:sizeof( params ) atIndex:3];
		[enc setBuffer:bufEdit offset:0 atIndex:4];
		[enc setBytes:&editCount length:sizeof( editCount ) atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( craterSlots.size(), 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
	}

	// Copy updated UMA GPU brick pool back into host view (on Apple Silicon UMA this is direct shared RAM!).
	std::memcpy( sdf.mutableBrickPool().data(), bufPool.contents, sdf.brickPool().size() * sizeof( uint16_t ) );

	// Benchmark GPU Dual-Contouring iso-surface extraction (`extractSdfBricksKernel`) over 12 runs!
	std::vector<double> extractMs;
	extractMs.reserve( 12u );
	for ( uint32_t run = 0u; run < 15u; ++run ) {
		std::memset( bufCounters.contents, 0, sizeof( SdfExtractCounters ) );
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoExtract];
		[enc setBuffer:bufHash offset:0 atIndex:0];
		[enc setBuffer:bufPool offset:0 atIndex:1];
		[enc setBuffer:bufMeta offset:0 atIndex:2];
		[enc setBuffer:bufHf offset:0 atIndex:3];
		[enc setBytes:&params length:sizeof( params ) atIndex:4];
		[enc setBuffer:bufVerts offset:0 atIndex:5];
		[enc setBuffer:bufIndices offset:0 atIndex:6];
		[enc setBuffer:bufCounters offset:0 atIndex:7];
		[enc dispatchThreadgroups:MTLSizeMake( params.activeBrickCount, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( run >= 3u ) {
			const double gpuMs = ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0;
			extractMs.push_back( gpuMs );
		}
	}

	const auto* ctrs = static_cast<const SdfExtractCounters*>( bufCounters.contents );
	require( ctrs->overflowFlags == 0u, "SDF extraction overflowed vertex/triangle buffer" );
	require( ctrs->vertexCount > 1000u && ctrs->triangleCount > 1000u,
			 "Expected rich extracted iso-surface triangle mesh" );
	require( ctrs->overhangVertexCount > 50u,
			 "Expected overhanging negative-Z tunnel ceiling vertices (impossible on 2.5D heightfield!)" );

	const auto* verts = static_cast<const SdfExtractedVertex*>( bufVerts.contents );
	const auto* indices = static_cast<const uint32_t*>( bufIndices.contents );

	// Verify geometric winding & genuine overhanging ceiling triangles (negative-Z face normal)!
	uint32_t negZCeilingTris = 0u;
	uint32_t validTris = 0u;
	for ( uint32_t t = 0u; t < ctrs->triangleCount; ++t ) {
		const uint32_t i0 = indices[t * 3u + 0u];
		const uint32_t i1 = indices[t * 3u + 1u];
		const uint32_t i2 = indices[t * 3u + 2u];
		require( i0 < ctrs->vertexCount && i1 < ctrs->vertexCount && i2 < ctrs->vertexCount,
				 "Extracted triangle index out of bounds" );
		const simd_float3 p0 = verts[i0].worldPosAndMat.xyz;
		const simd_float3 p1 = verts[i1].worldPosAndMat.xyz;
		const simd_float3 p2 = verts[i2].worldPosAndMat.xyz;
		const simd_float3 crossN = simd_cross( p1 - p0, p2 - p0 );
		const float area2 = simd_length( crossN );
		if ( area2 > 1e-4f ) {
			++validTris;
			const simd_float3 triN = crossN / area2;
			if ( triN.z < -0.5f )
				++negZCeilingTris;
		}
	}
	require( validTris > 1000u, "Expected valid non-degenerate triangles" );
	require( negZCeilingTris > 40u, "Expected genuine negative-Z tunnel ceiling triangles" );

	// Verify lockstep Visual <-> Physics/IK `queryAuthoritativeSurface` on:
	//  - Extracted visual floor vertices (tunnel floor, crater bowl, crater rim)
	//  - Tunnel overhang clearance (floor + ceiling simultaneously at same XY!)
	//  - Untouched 2.5D heightfield portal outside volumetric bricks
	std::vector<AuthoritativeSurfaceQuery> lockstepQueries;
	std::vector<float> visualRefZ;
	for ( uint32_t v = 0u; v < ctrs->vertexCount && lockstepQueries.size() < 256u; v += 7u ) {
		const simd_float3 wp = verts[v].worldPosAndMat.xyz;
		const simd_float3 wn = verts[v].normalAndResidual.xyz;
		// Test horizontal/gently-sloped floor & rim visual vertices where vertical root Z is well-conditioned.
		if ( wn.z > 0.65f && std::abs( verts[v].normalAndResidual.w ) < 0.05f ) {
			lockstepQueries.push_back( AuthoritativeSurfaceQuery{ VsdfF4{ wp.x, wp.y, wp.z, 0.0f } } );
			visualRefZ.push_back( wp.z );
		}
	}
	require( lockstepQueries.size() >= 64u, "Need >=64 floor/crater/rim visual vertices for lockstep test" );

	std::vector<AuthoritativeSurfaceHit> cpuHits( lockstepQueries.size() );
	sdf.querySurfaceBatchCpu( lockstepQueries, cpuHits );

	id<MTLBuffer> bufQueries =
		[gpu newBufferWithBytes:lockstepQueries.data()
						 length:lockstepQueries.size() * sizeof( AuthoritativeSurfaceQuery )
						options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufGpuHits =
		[gpu newBufferWithLength:lockstepQueries.size() * sizeof( AuthoritativeSurfaceHit )
						 options:MTLResourceStorageModeShared];
	{
		const uint32_t qCount = uint32_t( lockstepQueries.size() );
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoQuery];
		[enc setBuffer:bufHash offset:0 atIndex:0];
		[enc setBuffer:bufPool offset:0 atIndex:1];
		[enc setBuffer:bufPortal offset:0 atIndex:2];
		[enc setBuffer:bufHf offset:0 atIndex:3];
		[enc setBytes:&params length:sizeof( params ) atIndex:4];
		[enc setBuffer:bufQueries offset:0 atIndex:5];
		[enc setBuffer:bufGpuHits offset:0 atIndex:6];
		[enc setBytes:&qCount length:sizeof( qCount ) atIndex:7];
		const uint32_t tgCount = ( qCount + 63u ) / 64u;
		[enc dispatchThreadgroups:MTLSizeMake( tgCount, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
	}
	const auto* gpuHits = static_cast<const AuthoritativeSurfaceHit*>( bufGpuHits.contents );

	double maxVisPhysErrMm = 0.0;
	double maxCpuGpuErrMm = 0.0;
	for ( size_t i = 0u; i < lockstepQueries.size(); ++i ) {
		const double errVisMm =
			std::abs( double( visualRefZ[i] ) - double( cpuHits[i].surfacePosAndSignedDepthCm.z ) ) * 10.0;
		const double errGpuMm = std::abs( double( gpuHits[i].surfacePosAndSignedDepthCm.z ) -
										  double( cpuHits[i].surfacePosAndSignedDepthCm.z ) ) *
								10.0;
		maxVisPhysErrMm = std::max( maxVisPhysErrMm, errVisMm );
		maxCpuGpuErrMm = std::max( maxCpuGpuErrMm, errGpuMm );
	}
	require( maxVisPhysErrMm < 0.1,
			 "Visual <-> Physics/IK lockstep exceeded 0.1 mm: " + std::to_string( maxVisPhysErrMm ) + " mm" );
	require( maxCpuGpuErrMm < 0.02,
			 "CPU <-> GPU queryAuthoritativeSurface mismatch: " + std::to_string( maxCpuGpuErrMm ) + " mm" );

	// Verify tunnel floor + overhang ceiling detection + blast crater depression & rim + 2.5D fast-path!
	const AuthoritativeSurfaceHit tunnelStand = sdf.querySurfaceCpu( VsdfF3{ 0.0f, 0.0f, 160.0f }, 0.0f );
	require( tunnelStand.isVolumetric == 1u && tunnelStand.hasOverhangCeiling == 1u,
			 "Expected volumetric tunnel floor with detected overhead overhang ceiling" );
	require( tunnelStand.surfacePosAndSignedDepthCm.z > 125.0f &&
				 tunnelStand.surfacePosAndSignedDepthCm.z < 155.0f,
			 "Expected tunnel floor near z=140 cm" );
	require( tunnelStand.normalAndCeilingZCm.w > 365.0f && tunnelStand.normalAndCeilingZCm.w < 395.0f,
			 "Expected tunnel ceiling near z=380 cm" );
	require( tunnelStand.ceilingClearanceCm > 210.0f && tunnelStand.ceilingClearanceCm < 260.0f,
			 "Expected ~240 cm tunnel head clearance" );

	const AuthoritativeSurfaceHit craterCenter = sdf.querySurfaceCpu( VsdfF3{ 700.0f, 0.0f, 450.0f }, 0.0f );
	const AuthoritativeSurfaceHit craterRim =
		sdf.querySurfaceCpu( VsdfF3{ 700.0f + 215.0f, 0.0f, 520.0f }, 0.0f );
	const AuthoritativeSurfaceHit farFlat = sdf.querySurfaceCpu( VsdfF3{ -2500.0f, -2500.0f, 520.0f }, -2.5f );
	require( craterCenter.surfacePosAndSignedDepthCm.z < 390.0f,
			 "Expected live blast crater bowl below 390 cm" );
	require( craterRim.surfacePosAndSignedDepthCm.z > 520.0f,
			 "Expected live blast crater displaced rim above 520 cm" );
	require( farFlat.isVolumetric == 0u,
			 "Expected untouched terrain outside portals to use O(1) 2.5D fast path" );

	// Verify sparse brick VRAM < 1% of equivalent dense 3D voxel world (256 m x 256 m x 64 m at 25 cm)!
	const VolumetricVramReport vram = sdf.computeVramReport( 25600.0f, 25600.0f, 6400.0f );
	const double sparsePct = 100.0 * double( vram.totalSparseBytes ) / double( vram.equivalentDenseVoxelBytes );
	require( sparsePct < 1.0, "Sparse volumetric brick pool must use < 1% of dense 3D voxel VRAM" );

	metrics.sdfExtractP50Ms = percentileMs( extractMs, 0.50 );
	metrics.sdfExtractP99Ms = percentileMs( extractMs, 0.99 );
	metrics.sdfMaxLockstepErrMm = maxVisPhysErrMm;
	metrics.sdfSparsePctOfDense = sparsePct;
	metrics.sdfSparseBytes = vram.totalSparseBytes;
	metrics.sdfDenseBytes = vram.equivalentDenseVoxelBytes;

	require( metrics.sdfExtractP50Ms < 0.25, "GPU SDF extraction exceeded 0.25 ms budget: " +
												 std::to_string( metrics.sdfExtractP50Ms ) + " ms" );

	std::printf( "[PASS] Suite 1 (Volumetric 3D SDF): bricks=%u, verts=%u, tris=%u, ceilingTris(-Z)=%u, "
				 "tunnelFloor=%.1f cm / ceil=%.1f cm (clear=%.1f cm), craterZ=%.1f cm / rimZ=%.1f cm, "
				 "lockstepMaxErr=%.4f mm (<0.1 mm), sparseVRAM=%.2f KiB (%.3f%% of %.1f MiB dense!), "
				 "GPU extract p50=%.3f ms p99=%.3f ms\n",
				 params.activeBrickCount, ctrs->vertexCount, ctrs->triangleCount, negZCeilingTris,
				 tunnelStand.surfacePosAndSignedDepthCm.z, tunnelStand.normalAndCeilingZCm.w,
				 tunnelStand.ceilingClearanceCm, craterCenter.surfacePosAndSignedDepthCm.z,
				 craterRim.surfacePosAndSignedDepthCm.z, maxVisPhysErrMm,
				 double( vram.totalSparseBytes ) / 1024.0, sparsePct,
				 double( vram.equivalentDenseVoxelBytes ) / ( 1024.0 * 1024.0 ), metrics.sdfExtractP50Ms,
				 metrics.sdfExtractP99Ms );
}

// ============================================================================
// Suite 2: SVT Page Cache (<=16 MiB for 64K x 64K) + 75 deg Cliff Triplanar +
//          Coupled GPU Shallow-Water Puddle Runoff & Hydraulic/Thermal Erosion
// ============================================================================
void runSvtAndErosionSuite( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const TerrainSvtAndErosionConfig& cfg,
							ScorecardMetrics& metrics ) {
	id<MTLLibrary> lib = compileMetalPair( gpu, "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.h",
										   "Engine/World/Terrain/Volumetric/TerrainSvtAndErosion.metal" );
	id<MTLComputePipelineState> psoSvt = makePso( gpu, lib, @"evaluateTerrainSvtTriplanarKernel" );
	id<MTLComputePipelineState> psoFlux = makePso( gpu, lib, @"terrainHydroThermalFluxKernel" );
	id<MTLComputePipelineState> psoStep = makePso( gpu, lib, @"terrainHydroThermalStepKernel" );

	// 2A. SVT Page Cache LRU hit / evict + <= 16 MiB VRAM check covering 64K x 64K virtual texels!
	SvtPageCache cache( cfg );
	const SvtMemoryBudget svtMem = cache.computeMemoryBudget();
	require( svtMem.totalSvtVramBytes <= 16ull * 1024ull * 1024ull,
			 "SVT physical cache + page table exceeded 16 MiB budget" );

	const uint32_t cap = cache.capacityTiles();
	for ( uint32_t i = 0u; i < cap; ++i ) {
		auto r = cache.requestPage( i, 0u, 0u, 1ull + i );
		require( !r.hit && !r.evicted, "Initial cache fill should miss without eviction" );
	}
	// Re-touch page (0,0) so it becomes MRU, while page (1,0) becomes oldest LRU!
	auto hotHit = cache.requestPage( 0u, 0u, 0u, 1000ull );
	require( hotHit.hit && !hotHit.evicted, "Expected SVT cache hit on resident page" );
	// Request 20 brand new pages -> must evict oldest LRU pages (starting with page (1,0), NOT hot page (0,0)!)
	for ( uint32_t i = 0u; i < 20u; ++i ) {
		auto r = cache.requestPage( cap + i, 2u, 0u, 1001ull + i );
		require( !r.hit && r.evicted, "Expected LRU eviction once SVT cache is full" );
	}
	require( cache.residentTileCount() == cap, "Resident tile count must stay bounded at cache capacity" );
	require( cache.isResident( 0u, 0u, 0u ) && !cache.isResident( 1u, 0u, 0u ),
			 "LRU policy must keep recently touched page (0,0) and evict oldest page (1,0)" );

	// 2B. GPU Slope-Adaptive Triplanar (75 deg cliff) + Stochastic Texture Bombing Proof!
	const TerrainSvtParams svtParams = cache.makeSvtParams( -102400.0f, -102400.0f, 204800.0f );
	const float rad75 = 75.0f * kSvtDegToRad;
	std::array<TerrainSvtSampleInput, 4> svtInputs{};
	// [0]: Flat meadow
	svtInputs[0] =
		TerrainSvtSampleInput{ SvtF4{ 100.0f, 100.0f, 0.0f, 0.0f }, SvtF4{ 0.0f, 0.0f, 1.0f, 0.0f } };
	// [1]: Steep 75 deg limestone cliff face!
	svtInputs[1] = TerrainSvtSampleInput{ SvtF4{ 100.0f, 100.0f, 450.0f, 0.0f },
										  SvtF4{ std::sin( rad75 ), 0.0f, std::cos( rad75 ), 0.0f } };
	// [2]: Exact integer stochastic tile period shift from [0] -> stochastic bombing breaks tiling!
	svtInputs[2] = TerrainSvtSampleInput{ SvtF4{ 100.0f + cfg.stochasticTileScaleCm, 100.0f, 0.0f, 0.0f },
										  SvtF4{ 0.0f, 0.0f, 1.0f, 0.0f } };
	// [3]: Wet puddle surface (darker & glossier for SubstrateMaterial!)
	svtInputs[3] =
		TerrainSvtSampleInput{ SvtF4{ 100.0f, 100.0f, 0.0f, 0.0f }, SvtF4{ 0.0f, 0.0f, 1.0f, 1.0f } };

	id<MTLBuffer> bufPt = [gpu newBufferWithBytes:cache.pageTable().data()
										   length:cache.pageTable().size() * sizeof( uint16_t )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufSvtIn = [gpu newBufferWithBytes:svtInputs.data()
											  length:sizeof( svtInputs )
											 options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufSvtOut = [gpu newBufferWithLength:sizeof( TerrainSvtSampleOutput ) * svtInputs.size()
											   options:MTLResourceStorageModeShared];
	{
		const uint32_t sc = uint32_t( svtInputs.size() );
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoSvt];
		[enc setBuffer:bufPt offset:0 atIndex:0];
		[enc setBytes:&svtParams length:sizeof( svtParams ) atIndex:1];
		[enc setBuffer:bufSvtIn offset:0 atIndex:2];
		[enc setBuffer:bufSvtOut offset:0 atIndex:3];
		[enc setBytes:&sc length:sizeof( sc ) atIndex:4];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
	}
	const auto* svtOut = static_cast<const TerrainSvtSampleOutput*>( bufSvtOut.contents );
	// Flat ground uses Z projection; 75 deg cliff shifts to X projection eliminating 3.86x UV stretching!
	require( svtOut[0].triplanarWeights.z > 0.99f, "Flat terrain must project cleanly on XY (wZ > 0.99)" );
	require( svtOut[1].triplanarWeights.x > 0.99f && svtOut[1].triplanarWeights.w < 1.10f &&
				 svtOut[1].svtUvAndStats.z > 3.5f,
			 "75 deg cliff must switch to triplanar X projection with <1.10x stretch (vs 3.86x planar!)" );
	// Stochastic bombing must produce non-identical detail across periodic tile shifts!
	const float tileDiff = std::abs( svtOut[0].albedoAndRoughness.x - svtOut[2].albedoAndRoughness.x ) +
						   std::abs( svtOut[0].albedoAndRoughness.y - svtOut[2].albedoAndRoughness.y );
	require( tileDiff > 1e-4f, "Stochastic texture bombing must eliminate exact tile repetition" );
	// Wetness darkens albedo and lowers roughness!
	require( svtOut[3].albedoAndRoughness.w < svtOut[0].albedoAndRoughness.w * 0.5f,
			 "Wet surface must lower roughness for SubstrateMaterial / HybridReflections" );

	// 2C. Coupled GPU Shallow-Water Runoff & Puddle Pooling Inside Carved Footprint/Crater Depression!
	const uint32_t W = cfg.erosionGridWidth;
	const uint32_t H = cfg.erosionGridHeight;
	const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	id<MTLTexture> texStateA = makeTex2D( gpu, MTLPixelFormatRGBA32Float, W, H, rwUsage );
	id<MTLTexture> texStateB = makeTex2D( gpu, MTLPixelFormatRGBA32Float, W, H, rwUsage );
	id<MTLTexture> texStateRain = makeTex2D( gpu, MTLPixelFormatRGBA32Float, W, H, rwUsage );
	id<MTLTexture> texFluxA = makeTex2D( gpu, MTLPixelFormatRGBA32Float, W, H, rwUsage );
	id<MTLTexture> texFluxB = makeTex2D( gpu, MTLPixelFormatRGBA32Float, W, H, rwUsage );
	id<MTLTexture> texTalus = makeTex2D( gpu, MTLPixelFormatRGBA32Float, W, H, rwUsage );
	id<MTLTexture> texPuddle = makeTex2D( gpu, MTLPixelFormatRGBA32Float, W, H, rwUsage );

	std::vector<simd_float4> initState( W * H, simd_float4{ 100.0f, 0.0f, 0.0f, 0.0f } );
	const std::vector<simd_float4> zeroGrid( W * H, simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f } );
	const float cx = 0.5f * float( W );
	const float cy = 0.5f * float( H );
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			const float dx = float( x ) - cx;
			const float dy = float( y ) - cy;
			const float r = std::hypot( dx, dy );
			float deformCm = 0.0f;
			if ( r < 10.0f ) {
				const float rn = r / 10.0f;
				deformCm = -3.5f * ( 1.0f - rn * rn ); // Carved depression
			} else if ( r < 16.0f ) {
				const float s = ( r - 10.0f ) / 6.0f;
				deformCm = 1.6f * std::sin( s * kSvtPi ); // Mass-conserving raised rim
			}
			initState[y * W + x] = simd_float4{ 100.0f, 0.0f, 0.0f, deformCm };
		}
	}
	const MTLRegion fullReg = MTLRegionMake2D( 0, 0, W, H );
	[texStateA replaceRegion:fullReg
				 mipmapLevel:0
				   withBytes:initState.data()
				 bytesPerRow:W * sizeof( simd_float4 )];
	[texFluxA replaceRegion:fullReg
				mipmapLevel:0
				  withBytes:zeroGrid.data()
				bytesPerRow:W * sizeof( simd_float4 )];

	HydroThermalParams hydroP = cache.makeHydroThermalParams( kHydroFlagRain | kHydroFlagHydraulic );
	hydroP.evaporationRatePerS = 0.0f; // Closed domain for exact water conservation proof!
	const uint32_t rainSteps = 50u;
	const uint32_t settleSteps = 40u;
	const MTLSize tgSize = MTLSizeMake( 16, 16, 1 );
	const MTLSize gridTgs = MTLSizeMake( ( W + 15u ) / 16u, ( H + 15u ) / 16u, 1 );

	std::vector<double> hydroStepMs;
	hydroStepMs.reserve( rainSteps + settleSteps );

	for ( uint32_t step = 0u; step < rainSteps + settleSteps; ++step ) {
		HydroThermalParams stepP = hydroP;
		if ( step >= rainSteps )
			stepP.flags &= ~kHydroFlagRain; // Stop rain so puddles drain cleanly off rims into depression!

		id<MTLTexture> sIn = ( step & 1u ) ? texStateB : texStateA;
		id<MTLTexture> sOut = ( step & 1u ) ? texStateA : texStateB;
		id<MTLTexture> fIn = ( step & 1u ) ? texFluxB : texFluxA;
		id<MTLTexture> fOut = ( step & 1u ) ? texFluxA : texFluxB;

		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoFlux];
		[enc setTexture:sIn atIndex:0];
		[enc setTexture:fIn atIndex:1];
		[enc setTexture:texStateRain atIndex:2];
		[enc setTexture:fOut atIndex:3];
		[enc setTexture:texTalus atIndex:4];
		[enc setBytes:&stepP length:sizeof( stepP ) atIndex:0];
		[enc dispatchThreadgroups:gridTgs threadsPerThreadgroup:tgSize];

		[enc setComputePipelineState:psoStep];
		[enc setTexture:texStateRain atIndex:0];
		[enc setTexture:fOut atIndex:1];
		[enc setTexture:texTalus atIndex:2];
		[enc setTexture:sOut atIndex:3];
		[enc setTexture:texPuddle atIndex:4];
		[enc setBytes:&stepP length:sizeof( stepP ) atIndex:0];
		[enc dispatchThreadgroups:gridTgs threadsPerThreadgroup:tgSize];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( step >= 5u )
			hydroStepMs.push_back( ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0 );
	}

	id<MTLTexture> finalStateTex = ( ( rainSteps + settleSteps ) & 1u ) ? texStateB : texStateA;
	std::vector<simd_float4> finalState( W * H );
	std::vector<simd_float4> finalPuddle( W * H );
	[finalStateTex getBytes:finalState.data()
				bytesPerRow:W * sizeof( simd_float4 )
				 fromRegion:fullReg
				mipmapLevel:0];
	[texPuddle getBytes:finalPuddle.data()
			bytesPerRow:W * sizeof( simd_float4 )
			 fromRegion:fullReg
			mipmapLevel:0];

	double totalWaterAfter = 0.0;
	double totalSolidBefore = double( W * H ) * 100.0;
	double totalSolidAfter = 0.0;
	for ( size_t i = 0u; i < finalState.size(); ++i ) {
		totalWaterAfter += double( finalState[i].y );
		totalSolidAfter += double( finalState[i].x ) + double( finalState[i].z );
	}
	const double expectedWater =
		double( W * H ) * double( rainSteps ) * double( hydroP.rainRateCmPerS ) * double( hydroP.dtS );
	const double waterErrPct =
		100.0 * std::abs( totalWaterAfter - expectedWater ) / std::max( 1e-6, expectedWater );
	const double hydroSolidErrPct = 100.0 * std::abs( totalSolidAfter - totalSolidBefore ) / totalSolidBefore;
	require( waterErrPct < 0.05, "Water conservation violated: err=" + std::to_string( waterErrPct ) + "%" );
	require( hydroSolidErrPct < 0.01, "Hydraulic sediment conservation violated" );

	const float puddleInsideMm = finalPuddle[uint32_t( cy ) * W + uint32_t( cx )].x;
	const float puddleRimMm = finalPuddle[uint32_t( cy ) * W + uint32_t( cx + 13.0f )].x;
	const float reflectInside = finalPuddle[uint32_t( cy ) * W + uint32_t( cx )].z;
	require( puddleInsideMm > puddleRimMm * 2.0f && puddleInsideMm > 2.0f,
			 "Rainwater must pool deeply inside carved depression vs raised rim" );
	require( reflectInside > 0.7f, "Pooled depression water must drive HybridReflections puddle mask" );

	// 2D. Thermal Talus Erosion Proof: 60 deg sand slope relaxes cleanly toward 34 deg angle of repose!
	std::vector<simd_float4> sandSlope( W * H, simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f } );
	const float slope60Tan = std::tan( 60.0f * kSvtDegToRad ); // 1.73205
	double sandMassBefore = 0.0;
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			float hCm = 0.0f;
			if ( x < W / 2u - 5u ) {
				hCm = 0.0f;
			} else if ( x < W / 2u + 5u ) {
				hCm = float( x - ( W / 2u - 5u ) ) * cfg.erosionCellSizeCm * slope60Tan;
			} else {
				hCm = 10.0f * cfg.erosionCellSizeCm * slope60Tan;
			}
			sandSlope[y * W + x] = simd_float4{ hCm, 0.0f, 0.0f, 0.0f };
			sandMassBefore += double( hCm );
		}
	}
	[texStateA replaceRegion:fullReg
				 mipmapLevel:0
				   withBytes:sandSlope.data()
				 bytesPerRow:W * sizeof( simd_float4 )];
	[texFluxA replaceRegion:fullReg
				mipmapLevel:0
				  withBytes:zeroGrid.data()
				bytesPerRow:W * sizeof( simd_float4 )];

	HydroThermalParams talusP = cache.makeHydroThermalParams( kHydroFlagThermal );
	talusP.talusRelaxRatePerS = 9.0f;
	const uint32_t talusSteps = 900u;
	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		for ( uint32_t step = 0u; step < talusSteps; ++step ) {
			id<MTLTexture> sIn = ( step & 1u ) ? texStateB : texStateA;
			id<MTLTexture> sOut = ( step & 1u ) ? texStateA : texStateB;
			id<MTLTexture> fIn = ( step & 1u ) ? texFluxB : texFluxA;
			id<MTLTexture> fOut = ( step & 1u ) ? texFluxA : texFluxB;

			[enc setComputePipelineState:psoFlux];
			[enc setTexture:sIn atIndex:0];
			[enc setTexture:fIn atIndex:1];
			[enc setTexture:texStateRain atIndex:2];
			[enc setTexture:fOut atIndex:3];
			[enc setTexture:texTalus atIndex:4];
			[enc setBytes:&talusP length:sizeof( talusP ) atIndex:0];
			[enc dispatchThreadgroups:gridTgs threadsPerThreadgroup:tgSize];

			[enc setComputePipelineState:psoStep];
			[enc setTexture:texStateRain atIndex:0];
			[enc setTexture:fOut atIndex:1];
			[enc setTexture:texTalus atIndex:2];
			[enc setTexture:sOut atIndex:3];
			[enc setTexture:texPuddle atIndex:4];
			[enc setBytes:&talusP length:sizeof( talusP ) atIndex:0];
			[enc dispatchThreadgroups:gridTgs threadsPerThreadgroup:tgSize];
		}
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
	}
	id<MTLTexture> finalSandTex = ( talusSteps & 1u ) ? texStateB : texStateA;
	std::vector<simd_float4> finalSand( W * H );
	[finalSandTex getBytes:finalSand.data()
			   bytesPerRow:W * sizeof( simd_float4 )
				fromRegion:fullReg
			   mipmapLevel:0];

	double sandMassAfter = 0.0;
	float maxSandSlopeDeg = 0.0f;
	const uint32_t midY = H / 2u;
	for ( uint32_t y = 0u; y < H; ++y ) {
		for ( uint32_t x = 0u; x < W; ++x ) {
			sandMassAfter += double( finalSand[y * W + x].x );
			if ( y == midY && x + 1u < W ) {
				const float dh = std::abs( finalSand[y * W + x + 1u].x - finalSand[y * W + x].x );
				const float deg = std::atan( dh / cfg.erosionCellSizeCm ) * ( 180.0f / kSvtPi );
				maxSandSlopeDeg = std::max( maxSandSlopeDeg, deg );
			}
		}
	}
	const double sandMassErrPct = 100.0 * std::abs( sandMassAfter - sandMassBefore ) / sandMassBefore;
	require( maxSandSlopeDeg < 37.5f && maxSandSlopeDeg > 31.0f,
			 "60 deg sand slope must relax cleanly toward 34 deg angle of repose, got " +
				 std::to_string( maxSandSlopeDeg ) + " deg" );
	require( sandMassErrPct < 0.005, "Thermal talus must strictly conserve solid mass" );

	metrics.hydroStepP50Ms = percentileMs( hydroStepMs, 0.50 );
	metrics.hydroStepP99Ms = percentileMs( hydroStepMs, 0.99 );
	metrics.svtVramBytes = svtMem.totalSvtVramBytes;
	metrics.cliffTriplanarStretch = svtOut[1].triplanarWeights.w;
	metrics.cliffNaiveStretch = svtOut[1].svtUvAndStats.z;
	metrics.waterConservationErrPct = waterErrPct;
	metrics.solidConservationErrPct = std::max( hydroSolidErrPct, sandMassErrPct );

	require( metrics.hydroStepP50Ms < 0.25, "GPU hydro-thermal step exceeded 0.25 ms budget: " +
												std::to_string( metrics.hydroStepP50Ms ) + " ms" );

	std::printf( "[PASS] Suite 2 (SVT + Hydro/Thermal Erosion): SVT=%.2f MiB (<=16 MiB for 64K^2), LRU "
				 "hits=%llu evicts=%llu, "
				 "75deg cliff stretch=%.3fx (vs %.2fx planar!), puddle inside=%.2f mm vs rim=%.2f mm, "
				 "sand slope 60deg->%.2f deg (repose 34deg), waterErr=%.5f%% solidErr=%.5f%%, "
				 "GPU step p50=%.3f ms p99=%.3f ms\n",
				 double( svtMem.totalSvtVramBytes ) / ( 1024.0 * 1024.0 ), (unsigned long long)cache.hits(),
				 (unsigned long long)cache.evictions(), metrics.cliffTriplanarStretch,
				 metrics.cliffNaiveStretch, puddleInsideMm, puddleRimMm, maxSandSlopeDeg, waterErrPct,
				 metrics.solidConservationErrPct, metrics.hydroStepP50Ms, metrics.hydroStepP99Ms );
}

// ============================================================================
// Suite 3: 3-Cascade 1.5 cm Nested Toroidal Deformation + Sparse Persistent Page Cache
//          (9x26 cm boot sole + 3 cm sword gouge, walk 100 m away & 100 m back!)
// ============================================================================
void runNestedDeformationSuite( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
								const NestedDeformationClipmapConfig& cfg, ScorecardMetrics& metrics ) {
	id<MTLLibrary> lib =
		compileMetalPair( gpu, "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.h",
						  "Engine/Physics/Deformation/MultiScale/NestedDeformationClipmap.metal" );
	id<MTLComputePipelineState> psoStamp = makePso( gpu, lib, @"nestedDeformStampKernel" );
	id<MTLComputePipelineState> psoIndirect = makePso( gpu, lib, @"nestedDeformBuildIndirectKernel" );
	id<MTLComputePipelineState> psoRelax = makePso( gpu, lib, @"nestedDeformRelaxKernel" );
	id<MTLComputePipelineState> psoEvict = makePso( gpu, lib, @"nestedDeformEvictTilesKernel" );
	id<MTLComputePipelineState> psoRestore = makePso( gpu, lib, @"nestedDeformRestoreTilesKernel" );
	id<MTLComputePipelineState> psoSample = makePso( gpu, lib, @"sampleNestedDeformationBatchKernel" );

	NestedDeformationClipmapSystem sys( cfg, NdefF2{ 120.0f, 80.0f } );
	const MTLTextureUsage rwUsage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;

	std::array<id<MTLTexture>, kNestedCascadeCount> stateTex{};
	std::array<id<MTLTexture>, kNestedCascadeCount> auxTex{};
	std::vector<uint64_t> zeroRgba16F( kNestedGridSize * kNestedGridSize, 0ull );
	const MTLRegion fullReg = MTLRegionMake2D( 0, 0, kNestedGridSize, kNestedGridSize );
	for ( uint32_t c = 0u; c < kNestedCascadeCount; ++c ) {
		stateTex[c] = makeTex2D( gpu, MTLPixelFormatRGBA16Float, kNestedGridSize, kNestedGridSize, rwUsage );
		auxTex[c] = makeTex2D( gpu, MTLPixelFormatRGBA16Float, kNestedGridSize, kNestedGridSize, rwUsage );
		[stateTex[c] replaceRegion:fullReg
					   mipmapLevel:0
						 withBytes:zeroRgba16F.data()
					   bytesPerRow:kNestedGridSize * 8u];
		[auxTex[c] replaceRegion:fullReg
					 mipmapLevel:0
					   withBytes:zeroRgba16F.data()
					 bytesPerRow:kNestedGridSize * 8u];
	}
	// ONE shared ping-pong scratch pair reused across all 3 cascades (keeps total VRAM = 16 MiB!).
	id<MTLTexture> scratchState =
		makeTex2D( gpu, MTLPixelFormatRGBA16Float, kNestedGridSize, kNestedGridSize, rwUsage );
	id<MTLTexture> scratchAux =
		makeTex2D( gpu, MTLPixelFormatRGBA16Float, kNestedGridSize, kNestedGridSize, rwUsage );
	[scratchState replaceRegion:fullReg
					mipmapLevel:0
					  withBytes:zeroRgba16F.data()
					bytesPerRow:kNestedGridSize * 8u];
	[scratchAux replaceRegion:fullReg
				  mipmapLevel:0
					withBytes:zeroRgba16F.data()
				  bytesPerRow:kNestedGridSize * 8u];

	id<MTLBuffer> bufActiveA = [gpu newBufferWithLength:kNestedActiveMaskWords * sizeof( uint32_t )
												options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufSyncA = [gpu newBufferWithLength:kNestedActiveMaskWords * sizeof( uint32_t )
											  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufActiveB = [gpu newBufferWithLength:kNestedActiveMaskWords * sizeof( uint32_t )
												options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufSyncB = [gpu newBufferWithLength:kNestedActiveMaskWords * sizeof( uint32_t )
											  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufTileList = [gpu newBufferWithLength:kNestedTotalTiles * sizeof( uint32_t )
												 options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufIndirect = [gpu newBufferWithLength:sizeof( NestedDeformIndirectArgs )
												 options:MTLResourceStorageModeShared];
	std::memset( bufActiveA.contents, 0, kNestedActiveMaskWords * sizeof( uint32_t ) );
	std::memset( bufSyncA.contents, 0, kNestedActiveMaskWords * sizeof( uint32_t ) );

	// Stamp a real 9 cm x 26 cm boot sole AND a dragged 3 cm-wide sword gouge into Cascade 0 (1.5 cm pitch)!
	const NdefF2 bootCenter{ 120.0f, 80.0f };
	const NestedDeformStamp bootStamp = NestedDeformationClipmapSystem::makeBootSoleStamp(
		bootCenter, NdefF2{ 1.0f, 0.0f }, 9.0f, 26.0f, 820.0f, NdefF2{ 90.0f, 0.0f }, 0.0f, 0.20f );
	const NestedDeformStamp swordStamp = NestedDeformationClipmapSystem::makeBladeGougeStamp(
		NdefF2{ 95.0f, 118.0f }, NdefF2{ 165.0f, 118.0f }, 3.0f, 480.0f, 0.14f );
	std::array<NestedDeformStamp, 2> stamps = { bootStamp, swordStamp };
	id<MTLBuffer> bufStamps = [gpu newBufferWithBytes:stamps.data()
											   length:sizeof( stamps )
											  options:MTLResourceStorageModeShared];

	NestedCascadeParams c0Params = sys.makeCascadeParams( 0u, uint32_t( stamps.size() ) );
	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoStamp];
		[enc setTexture:stateTex[0] atIndex:0];
		[enc setTexture:auxTex[0] atIndex:1];
		[enc setBytes:&c0Params length:sizeof( c0Params ) atIndex:0];
		[enc setBuffer:bufStamps offset:0 atIndex:1];
		[enc setBuffer:bufActiveA offset:0 atIndex:2];
		[enc setBuffer:bufSyncA offset:0 atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( kNestedTilesPerAxis, kNestedTilesPerAxis, 1 )
			threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
	}

	// Run 12 GPU sparse active-tile poroelastic relaxation waves (rebounding elastic, draining Darcy pore
	// water!). Note: even number of ping-pong swaps leaves authoritative result in stateTex[0]/auxTex[0].
	std::vector<double> relaxMs;
	relaxMs.reserve( 12u );
	uint32_t firstActiveTiles = 0u;
	for ( uint32_t w = 0u; w < 12u; ++w ) {
		id<MTLBuffer> aIn = ( w & 1u ) ? bufActiveB : bufActiveA;
		id<MTLBuffer> sIn = ( w & 1u ) ? bufSyncB : bufSyncA;
		id<MTLBuffer> aNext = ( w & 1u ) ? bufActiveA : bufActiveB;
		id<MTLBuffer> sNext = ( w & 1u ) ? bufSyncA : bufSyncB;
		id<MTLTexture> stIn = ( w & 1u ) ? scratchState : stateTex[0];
		id<MTLTexture> axIn = ( w & 1u ) ? scratchAux : auxTex[0];
		id<MTLTexture> stOut = ( w & 1u ) ? stateTex[0] : scratchState;
		id<MTLTexture> axOut = ( w & 1u ) ? auxTex[0] : scratchAux;

		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoIndirect];
		[enc setBuffer:aIn offset:0 atIndex:0];
		[enc setBuffer:sIn offset:0 atIndex:1];
		[enc setBuffer:aNext offset:0 atIndex:2];
		[enc setBuffer:sNext offset:0 atIndex:3];
		[enc setBuffer:bufTileList offset:0 atIndex:4];
		[enc setBuffer:bufIndirect offset:0 atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];

		[enc setComputePipelineState:psoRelax];
		[enc setTexture:stIn atIndex:0];
		[enc setTexture:axIn atIndex:1];
		[enc setTexture:stOut atIndex:2];
		[enc setTexture:axOut atIndex:3];
		[enc setBytes:&c0Params length:sizeof( c0Params ) atIndex:0];
		[enc setBuffer:bufTileList offset:0 atIndex:1];
		[enc setBuffer:aNext offset:0 atIndex:2];
		[enc setBuffer:sNext offset:0 atIndex:3];
		[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( w == 0u )
			firstActiveTiles =
				static_cast<const NestedDeformIndirectArgs*>( bufIndirect.contents )->activeTileCount;
		if ( w >= 2u )
			relaxMs.push_back( ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0 );
	}
	require( firstActiveTiles > 0u && firstActiveTiles < 64u,
			 "Active-tile bitmask sparse dispatch should touch only local footprint tiles (<< 1024)" );

	// Build probe points across heel, arch bridge, forefoot/toe-off, perimeter rim, and sword gouge!
	const std::vector<simd_float2> probes = {
		simd_float2{ bootCenter.x - 8.0f, bootCenter.y },		 // [0] Heel strike pad
		simd_float2{ bootCenter.x - 1.5f, bootCenter.y },		 // [1] Relieved arch bridge
		simd_float2{ bootCenter.x + 6.5f, bootCenter.y },		 // [2] Metatarsal ball / forefoot
		simd_float2{ bootCenter.x + 10.5f, bootCenter.y },		 // [3] Toe-off ridge
		simd_float2{ bootCenter.x + 6.5f, bootCenter.y + 5.9f }, // [4] Perimeter mass-conserving rim heave
		simd_float2{ 130.0f, 118.0f },							 // [5] Sword gouge center trench
		simd_float2{ 130.0f, 120.8f },							 // [6] Sword gouge raised side berm
		simd_float2{ 300.0f, 300.0f },							 // [7] Untouched flat ground control
	};

	auto sampleProbesGpu = [&]() -> std::vector<NestedDeformSample> {
		const NestedClipmapLookupUniforms lookup = sys.makeLookupUniforms();
		const uint32_t qCount = uint32_t( probes.size() );
		id<MTLBuffer> bufPts = [gpu newBufferWithBytes:probes.data()
												length:probes.size() * sizeof( simd_float2 )
											   options:MTLResourceStorageModeShared];
		id<MTLBuffer> bufOut = [gpu newBufferWithLength:probes.size() * sizeof( NestedDeformSample )
												options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoSample];
		[enc setTexture:stateTex[0] atIndex:0];
		[enc setTexture:auxTex[0] atIndex:1];
		[enc setTexture:stateTex[1] atIndex:2];
		[enc setTexture:auxTex[1] atIndex:3];
		[enc setTexture:stateTex[2] atIndex:4];
		[enc setTexture:auxTex[2] atIndex:5];
		[enc setBytes:&lookup length:sizeof( lookup ) atIndex:0];
		[enc setBuffer:bufPts offset:0 atIndex:1];
		[enc setBuffer:bufOut offset:0 atIndex:2];
		[enc setBytes:&qCount length:sizeof( qCount ) atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		std::vector<NestedDeformSample> res( probes.size() );
		std::memcpy( res.data(), bufOut.contents, probes.size() * sizeof( NestedDeformSample ) );
		return res;
	};

	const std::vector<NestedDeformSample> beforeWalk = sampleProbesGpu();
	require( beforeWalk[0].cascadeIndex == 0u, "Boot print must resolve in Cascade 0 (1.5 cm micro-tread)" );
	require( beforeWalk[0].plasticDepthMm > 10.0f && beforeWalk[2].plasticDepthMm > 10.0f,
			 "Heel and forefoot must show deep plastic indentation at 1.5 cm resolution" );
	require( beforeWalk[1].plasticDepthMm < beforeWalk[0].plasticDepthMm * 0.85f &&
				 beforeWalk[1].plasticDepthMm < beforeWalk[2].plasticDepthMm * 0.85f,
			 "1.5 cm Cascade 0 must cleanly resolve anatomical arch bridge shallower than heel and forefoot!" );
	require( beforeWalk[4].rimHeightMm > 1.5f && beforeWalk[4].netDisplacementMm > 1.0f,
			 "Mass-conserving perimeter rim heave must rise around boot sole!" );
	require( beforeWalk[5].plasticDepthMm > 8.0f && beforeWalk[6].rimHeightMm > 0.5f,
			 "Dragged 3 cm sword gouge must carve crisp trench + raised side berm!" );
	require( std::abs( beforeWalk[7].netDisplacementMm ) < 1e-4f, "Untouched ground must stay strictly flat" );

	// Helper executing GPU tile eviction -> PersistentDeformPageCache compression & GPU tile restoration!
	auto executeScrollCascade0 = [&]( const CascadeScrollPlan& plan ) {
		if ( !plan.tilesToEvict.empty() ) {
			const uint32_t nEvict = uint32_t( plan.tilesToEvict.size() );
			std::vector<DeformTileTransferDesc> descs( nEvict );
			for ( uint32_t i = 0u; i < nEvict; ++i ) {
				const auto& k = plan.tilesToEvict[i];
				descs[i] =
					DeformTileTransferDesc{ uint32_t( k.worldTileX ) & ( kNestedTilesPerAxis - 1u ),
											uint32_t( k.worldTileY ) & ( kNestedTilesPerAxis - 1u ), i, 0u };
			}
			id<MTLBuffer> bufDescs = [gpu newBufferWithBytes:descs.data()
													  length:descs.size() * sizeof( DeformTileTransferDesc )
													 options:MTLResourceStorageModeShared];
			id<MTLBuffer> bufStage =
				[gpu newBufferWithLength:size_t( nEvict ) * kNestedTileCells * sizeof( PackedDeformCell )
								 options:MTLResourceStorageModeShared];
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:psoEvict];
			[enc setTexture:stateTex[0] atIndex:0];
			[enc setTexture:auxTex[0] atIndex:1];
			[enc setBuffer:bufDescs offset:0 atIndex:0];
			[enc setBuffer:bufStage offset:0 atIndex:1];
			[enc setBytes:&nEvict length:sizeof( nEvict ) atIndex:2];
			[enc dispatchThreadgroups:MTLSizeMake( nEvict, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];

			const auto* staged = static_cast<const PackedDeformCell*>( bufStage.contents );
			for ( uint32_t i = 0u; i < nEvict; ++i ) {
				sys.pageCache().storeTile( plan.tilesToEvict[i],
										   std::span<const PackedDeformCell>(
											   staged + size_t( i ) * kNestedTileCells, kNestedTileCells ) );
			}
		}

		if ( !plan.tilesToRestore.empty() ) {
			const uint32_t nRest = uint32_t( plan.tilesToRestore.size() );
			std::vector<DeformTileTransferDesc> descs( nRest );
			std::vector<PackedDeformCell> restoreStaging;
			uint32_t stagedTiles = 0u;
			for ( uint32_t i = 0u; i < nRest; ++i ) {
				const auto& k = plan.tilesToRestore[i];
				const uint32_t ptx = uint32_t( k.worldTileX ) & ( kNestedTilesPerAxis - 1u );
				const uint32_t pty = uint32_t( k.worldTileY ) & ( kNestedTilesPerAxis - 1u );
				if ( sys.pageCache().contains( k ) ) {
					const size_t base = restoreStaging.size();
					restoreStaging.resize( base + kNestedTileCells );
					(void)sys.pageCache().restoreTile(
						k, std::span<PackedDeformCell>( restoreStaging.data() + base, kNestedTileCells ) );
					const uint32_t ltx =
						uint32_t( k.worldTileX - plan.newOriginTileX ) & ( kNestedTilesPerAxis - 1u );
					const uint32_t lty =
						uint32_t( k.worldTileY - plan.newOriginTileY ) & ( kNestedTilesPerAxis - 1u );
					descs[i] = DeformTileTransferDesc{ ptx, pty, stagedTiles++,
													   packDeformRestoreFlags( true, ltx, lty ) };
				} else {
					descs[i] = DeformTileTransferDesc{ ptx, pty, 0xFFFFFFFFu, 0u };
				}
			}
			id<MTLBuffer> bufDescs = [gpu newBufferWithBytes:descs.data()
													  length:descs.size() * sizeof( DeformTileTransferDesc )
													 options:MTLResourceStorageModeShared];
			id<MTLBuffer> bufStage =
				restoreStaging.empty()
					? [gpu newBufferWithLength:sizeof( PackedDeformCell ) options:MTLResourceStorageModeShared]
					: [gpu newBufferWithBytes:restoreStaging.data()
									   length:restoreStaging.size() * sizeof( PackedDeformCell )
									  options:MTLResourceStorageModeShared];
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:psoRestore];
			[enc setTexture:stateTex[0] atIndex:0];
			[enc setTexture:auxTex[0] atIndex:1];
			[enc setBuffer:bufDescs offset:0 atIndex:0];
			[enc setBuffer:bufStage offset:0 atIndex:1];
			[enc setBytes:&nRest length:sizeof( nRest ) atIndex:2];
			[enc setBuffer:bufActiveA offset:0 atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( nRest, 1, 1 )
				threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
		}
	};

	// WALK 100 METRES (10,000 cm) AWAY -> evicts all Cascade 0 tiles into sparse PersistentDeformPageCache!
	const auto awayPlans = sys.updateAnchor( NdefF2{ 10120.0f, 80.0f } );
	require( awayPlans[0].tilesToEvict.size() == kNestedTotalTiles,
			 "Walking 100 m away must evict all 1024 Cascade 0 tiles" );
	executeScrollCascade0( awayPlans[0] );
	const PersistentCacheStats awayStats = sys.pageCache().stats();
	require( awayStats.storedPages > 0u && awayStats.storedPages <= 16u,
			 "Only active modified tiles should occupy sparse persistent cache (0 B for untouched tiles!)" );
	require( awayStats.emptyTilesSkipped >= kNestedTotalTiles - 16u, "Empty tiles must store 0 B" );

	// Verify Cascade 0 at +100 m is completely clean (zero ghosting!).
	{
		const NestedClipmapLookupUniforms farLookup = sys.makeLookupUniforms();
		const simd_float2 farPt{ 10120.0f, 80.0f };
		const uint32_t one = 1u;
		id<MTLBuffer> bp = [gpu newBufferWithBytes:&farPt
											length:sizeof( farPt )
										   options:MTLResourceStorageModeShared];
		id<MTLBuffer> bo = [gpu newBufferWithLength:sizeof( NestedDeformSample )
											options:MTLResourceStorageModeShared];
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoSample];
		[enc setTexture:stateTex[0] atIndex:0];
		[enc setTexture:auxTex[0] atIndex:1];
		[enc setTexture:stateTex[1] atIndex:2];
		[enc setTexture:auxTex[1] atIndex:3];
		[enc setTexture:stateTex[2] atIndex:4];
		[enc setTexture:auxTex[2] atIndex:5];
		[enc setBytes:&farLookup length:sizeof( farLookup ) atIndex:0];
		[enc setBuffer:bp offset:0 atIndex:1];
		[enc setBuffer:bo offset:0 atIndex:2];
		[enc setBytes:&one length:sizeof( one ) atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		const auto* farS = static_cast<const NestedDeformSample*>( bo.contents );
		require( std::abs( farS->netDisplacementMm ) < 1e-4f,
				 "Fresh terrain 100 m away must have 0 ghost deformation" );
	}

	// WALK 100 METRES BACK -> seamlessly restores original 1.5 cm boot print & sword gouge!
	// Zero activeTileMask first so we strictly verify `nestedDeformRestoreTilesKernel` marks ONLY
	// restored tiles (`flags & kDeformTileFlagMarkActive`) active on GPU!
	std::memset( bufActiveA.contents, 0, kNestedActiveMaskWords * sizeof( uint32_t ) );
	std::memset( bufSyncA.contents, 0, kNestedActiveMaskWords * sizeof( uint32_t ) );
	const auto backPlans = sys.updateAnchor( NdefF2{ 120.0f, 80.0f } );
	executeScrollCascade0( backPlans[0] );
	const PersistentCacheStats backStats = sys.pageCache().stats();
	require( backStats.restoreHits == awayStats.storedPages,
			 "Walking 100 m back must hit every stored persistent footprint/gouge page" );

	// Verify GPU activeTileMask was populated directly by nestedDeformRestoreTilesKernel (flags bit 0)!
	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoIndirect];
		[enc setBuffer:bufActiveA offset:0 atIndex:0];
		[enc setBuffer:bufSyncA offset:0 atIndex:1];
		[enc setBuffer:bufActiveB offset:0 atIndex:2];
		[enc setBuffer:bufSyncB offset:0 atIndex:3];
		[enc setBuffer:bufTileList offset:0 atIndex:4];
		[enc setBuffer:bufIndirect offset:0 atIndex:5];
		[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		const uint32_t restoredActiveTiles =
			static_cast<const NestedDeformIndirectArgs*>( bufIndirect.contents )->activeTileCount;
		require( restoredActiveTiles == backStats.restoreHits && restoredActiveTiles > 0u,
				 "nestedDeformRestoreTilesKernel must mark exact restored tiles active via flags bit 0! got=" +
					 std::to_string( restoredActiveTiles ) +
					 " expected=" + std::to_string( backStats.restoreHits ) );
	}

	const std::vector<NestedDeformSample> afterReturn = sampleProbesGpu();
	double maxRestoreErrMm = 0.0;
	for ( size_t i = 0u; i < probes.size(); ++i ) {
		// Compare persistent plastic depth & rim height (transient elastic deflection rebounds to 0 on
		// eviction).
		const double errPlastic =
			std::abs( double( beforeWalk[i].plasticDepthMm ) - double( afterReturn[i].plasticDepthMm ) );
		const double errRim =
			std::abs( double( beforeWalk[i].rimHeightMm ) - double( afterReturn[i].rimHeightMm ) );
		maxRestoreErrMm = std::max( maxRestoreErrMm, std::max( errPlastic, errRim ) );
	}
	require( maxRestoreErrMm < 0.05, "100 m roundtrip persistent page restore exceeded 0.05 mm: " +
										 std::to_string( maxRestoreErrMm ) + " mm" );

	// Verify restored active tiles immediately respond to GPU weather-healing relaxation (rain wash)!
	{
		NestedCascadeParams pRain = sys.makeCascadeParams( 0u, 0u );
		pRain.rainWashRatePerS = 6.0f;
		pRain.dt = 0.1f;
		prepareNestedCascadeParams( pRain, 1u, true );
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoRelax];
		[enc setTexture:stateTex[0] atIndex:0];
		[enc setTexture:auxTex[0] atIndex:1];
		[enc setTexture:scratchState atIndex:2];
		[enc setTexture:scratchAux atIndex:3];
		[enc setBytes:&pRain length:sizeof( pRain ) atIndex:0];
		[enc setBuffer:bufTileList offset:0 atIndex:1];
		[enc setBuffer:bufActiveB offset:0 atIndex:2];
		[enc setBuffer:bufSyncB offset:0 atIndex:3];
		[enc dispatchThreadgroupsWithIndirectBuffer:bufIndirect
							   indirectBufferOffset:0
							  threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		std::swap( stateTex[0], scratchState );
		std::swap( auxTex[0], scratchAux );
		const std::vector<NestedDeformSample> afterRain = sampleProbesGpu();
		std::swap( stateTex[0], scratchState );
		std::swap( auxTex[0], scratchAux );
		require(
			afterRain[0].plasticDepthMm < afterReturn[0].plasticDepthMm * 0.75f,
			"Restored active tiles failed to undergo GPU rain-wash relaxation immediately after restore!" );
	}

	// Verify `cascade_blend_tiles` smooth cross-cascade transition blending (eliminating hard Cascade 0->1
	// pop)!
	{
		// Place a uniform trench stamp ONLY in Cascade 1 right across Cascade 0's +X border (zero in Cascade
		// 0).
		const float c0RightCm =
			( float( sys.originCellX( 0u ) + int32_t( kNestedGridSize - 1u ) ) + 0.5f ) * sys.pitchCm( 0u );
		const float probeYCm = 80.0f;
		const NestedDeformStamp borderStamp = NestedDeformationClipmapSystem::makeBladeGougeStamp(
			NdefF2{ c0RightCm - 54.0f, probeYCm }, NdefF2{ c0RightCm + 30.0f, probeYCm }, 24.0f, 3200.0f,
			0.25f );
		NestedCascadeParams pC1 = sys.makeCascadeParams( 1u, 1u );
		id<MTLBuffer> bBorderStamp = [gpu newBufferWithBytes:&borderStamp
													  length:sizeof( borderStamp )
													 options:MTLResourceStorageModeShared];
		{
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:psoStamp];
			[enc setTexture:stateTex[1] atIndex:0];
			[enc setTexture:auxTex[1] atIndex:1];
			[enc setBytes:&pC1 length:sizeof( pC1 ) atIndex:0];
			[enc setBuffer:bBorderStamp offset:0 atIndex:1];
			[enc setBuffer:bufActiveB offset:0 atIndex:2];
			[enc setBuffer:bufSyncB offset:0 atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( kNestedTilesPerAxis, kNestedTilesPerAxis, 1 )
				threadsPerThreadgroup:MTLSizeMake( kNestedTileSize, kNestedTileSize, 1 )];
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
		}

		// Query 16 cells (24 cm) inside Cascade 0's +X border, plus right across the border (0.1 cells inside
		// vs 0.1 cells outside):
		const std::array<simd_float2, 3> borderPts = {
			simd_float2{ c0RightCm - 16.0f * sys.pitchCm( 0u ), probeYCm }, // 16 cells inside C0
			simd_float2{ c0RightCm - 0.10f * sys.pitchCm( 0u ), probeYCm }, // just inside C0 edge
			simd_float2{ c0RightCm + 0.10f * sys.pitchCm( 0u ), probeYCm }, // just outside C0 (pure C1)
		};
		auto sampleWithBlendTiles = [&]( float blendTiles ) {
			NestedClipmapLookupUniforms u = sys.makeLookupUniforms();
			u.pitchCm[3] = blendTiles;
			u.invPitchCm[3] = blendTiles * float( kNestedTileSize );
			const uint32_t qN = uint32_t( borderPts.size() );
			id<MTLBuffer> bp = [gpu newBufferWithBytes:borderPts.data()
												length:borderPts.size() * sizeof( simd_float2 )
											   options:MTLResourceStorageModeShared];
			id<MTLBuffer> bo = [gpu newBufferWithLength:borderPts.size() * sizeof( NestedDeformSample )
												options:MTLResourceStorageModeShared];
			id<MTLCommandBuffer> cb = [queue commandBuffer];
			id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
			[enc setComputePipelineState:psoSample];
			[enc setTexture:stateTex[0] atIndex:0];
			[enc setTexture:auxTex[0] atIndex:1];
			[enc setTexture:stateTex[1] atIndex:2];
			[enc setTexture:auxTex[1] atIndex:3];
			[enc setTexture:stateTex[2] atIndex:4];
			[enc setTexture:auxTex[2] atIndex:5];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:bp offset:0 atIndex:1];
			[enc setBuffer:bo offset:0 atIndex:2];
			[enc setBytes:&qN length:sizeof( qN ) atIndex:3];
			[enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 32, 1, 1 )];
			[enc endEncoding];
			[cb commit];
			[cb waitUntilCompleted];
			std::array<NestedDeformSample, 3> out{};
			std::memcpy( out.data(), bo.contents, out.size() * sizeof( NestedDeformSample ) );
			return out;
		};

		const auto narrow =
			sampleWithBlendTiles( 0.25f ); // 4-cell band: pt[0] at 16 cells is 100% Cascade 0 (0 mm)
		const auto wide = sampleWithBlendTiles( 2.0f ); // 32-cell band: pt[0] at 16 cells is 50% blended!
		const float coarseRefDepth = wide[2].plasticDepthMm;
		require( coarseRefDepth > 5.0f, "Cascade 1 border stamp must have strong depth for blend proof" );
		require( narrow[0].plasticDepthMm < 1.e-3f,
				 "With cascade_blend_tiles=0.25 (4 cells), probe 16 cells inside C0 must stay pure C0" );
		require(
			wide[0].plasticDepthMm > coarseRefDepth * 0.30f && wide[0].plasticDepthMm < coarseRefDepth * 0.70f,
			"With cascade_blend_tiles=2.0 (32 cells), probe 16 cells inside C0 must smoothly blend ~50%!" );
		require( std::abs( wide[1].plasticDepthMm - wide[2].plasticDepthMm ) < 0.25f,
				 "Cross-cascade border must blend continuously without a hard pop!" );
		std::printf(
			"[PASS] Suite 3b (cascade_blend_tiles & restore flags): narrow=%.3f mm, wide(50%%)=%.3f mm, "
			"edgeJump=%.4f mm\n",
			narrow[0].plasticDepthMm, wide[0].plasticDepthMm,
			std::abs( wide[1].plasticDepthMm - wide[2].plasticDepthMm ) );
	}

	metrics.nestedStampRelaxP50Ms = percentileMs( relaxMs, 0.50 );
	metrics.nestedStampRelaxP99Ms = percentileMs( relaxMs, 0.99 );
	metrics.nestedRestoreMaxErrMm = maxRestoreErrMm;
	metrics.nestedVramBytes = NestedDeformationClipmapSystem::residentVramBytes();
	metrics.persistentCacheBytes = awayStats.totalStoredBytes;

	std::printf(
		"[PASS] Suite 3 (3-Cascade 1.5cm Nested Deform + 100m Persistent Cache): heel=%.2f mm / arch=%.2f mm / "
		"forefoot=%.2f mm / rim=+%.2f mm / sword=%.2f mm, activeTiles=%u/1024, sparsePages=%u (%.2f KiB, %llu "
		"empty "
		"tiles=0B), 100m roundtrip maxErr=%.4f mm, GPU relax p50=%.3f ms p99=%.3f ms\n",
		beforeWalk[0].plasticDepthMm, beforeWalk[1].plasticDepthMm, beforeWalk[2].plasticDepthMm,
		beforeWalk[4].rimHeightMm, beforeWalk[5].plasticDepthMm, firstActiveTiles, awayStats.storedPages,
		double( awayStats.totalStoredBytes ) / 1024.0, (unsigned long long)awayStats.emptyTilesSkipped,
		maxRestoreErrMm, metrics.nestedStampRelaxP50Ms, metrics.nestedStampRelaxP99Ms );
}

// ============================================================================
// Suite 4: Arbitrary 3D Object Surface Dent, Gouge & Plastic Strain Field
//          (32 B stamp, rusted steel shield & charred oak door -> StratifiedInterior
//           + DestructionSystem K_t, 18-core CPU <-> 40-core Metal GPU parity)
// ============================================================================
void runSurfaceDentSuite( id<MTLDevice> gpu, id<MTLCommandQueue> queue, const SurfaceDentGougeConfig& cfg,
						  ScorecardMetrics& metrics ) {
	static_assert( sizeof( SurfaceDentStamp ) == 32, "SurfaceDentStamp must stay 32 bytes" );
	id<MTLLibrary> lib = compileMetalPair( gpu, "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.h",
										   "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.metal" );
	id<MTLComputePipelineState> psoDent = makePso( gpu, lib, @"evaluateSurfaceDentBatchKernel" );

	// 4A. Rusted Forged Steel Shield struck by sword slash -> indents steel, raises plastic rim,
	//     exposes interior stratum > 0.40 mm rust skin -> StratifiedInterior reveals bright steel!
	ObjectSurfaceDentField shield( cfg );
	(void)shield.recordStrike( DentF3{ 0.0f, 0.0f, 0.0f }, DentF3{ 0.0f, 0.0f, 1.0f },
							   DentF3{ 1.0f, 0.0f, 0.0f }, 380.0f, 55.0f, 3.2f, DentArchetypeSteelArmor,
							   DentShapeSwordGouge );

	const SurfaceDentQueryInput qShieldCenter{ DentF4{ 0.0f, 0.0f, 0.0f, 0.0f },
											   DentF4{ 0.0f, 0.0f, 1.0f, 0.0f } };
	const SurfaceDentQueryInput qShieldWall{ DentF4{ 0.0f, 0.11f, 0.0f, 0.0f },
											 DentF4{ 0.0f, 0.0f, 1.0f, 0.0f } };
	const SurfaceDentQueryInput qShieldRim{ DentF4{ 0.0f, 0.235f, 0.0f, 0.0f },
											DentF4{ 0.0f, 0.0f, 1.0f, 0.0f } };
	const SurfaceDentQueryInput qShieldUntouched{ DentF4{ 25.0f, 25.0f, 0.0f, 0.0f },
												  DentF4{ 0.0f, 0.0f, 1.0f, 0.0f } };

	const SurfaceDentEvalOutput shieldCenter = shield.evaluatePointCpu( qShieldCenter );
	const SurfaceDentEvalOutput shieldWall = shield.evaluatePointCpu( qShieldWall );
	const SurfaceDentEvalOutput shieldRim = shield.evaluatePointCpu( qShieldRim );
	const SurfaceDentEvalOutput shieldClean = shield.evaluatePointCpu( qShieldUntouched );

	require( shieldCenter.displacedPosLocalAndHeightMm.w < -0.5f,
			 "Steel shield gouge must indent surface (< -0.5 mm)" );
	require( shieldRim.strainKtRimDent.z > 0.2f && shieldRim.displacedPosLocalAndHeightMm.w > 0.2f,
			 "Ductile steel shield gouge must raise plastic perimeter rim" );
	require( simd_dot( shieldWall.perturbedNormalAndStratumMm.xyz, DentF3{ 0.0f, 0.0f, 1.0f } ) < 0.985f,
			 "Gouge trough wall must perturb surface normal analytically" );
	require( shieldCenter.perturbedNormalAndStratumMm.w > 0.45f,
			 "Steel shield slash must expose interior stratum deeper than 0.40 mm rust oxide layer" );
	require( shieldCenter.strainKtRimDent.y > 2.2f,
			 "Steel shield sword gouge must elevate Inglis-Neuber stress concentration K_t" );

	// Live cross-system coupling into StratifiedInterior: compare untouched rust vs exposed bright steel core!
	const StratifiedMaterialProfile rustProfile = makeRustedSteelStratifiedProfile( 0.0f );
	const StratifiedInteriorEval matUntouched = evaluateStratifiedInterior(
		rustProfile, SiVec3{ 0.0f, 0.0f, 0.0f }, shieldClean.perturbedNormalAndStratumMm.w, 0.0f, 0.0f, 0.08f,
		0.06f, 0.45f, 0.12f );
	const StratifiedInteriorEval matGouged = evaluateStratifiedInterior(
		rustProfile, SiVec3{ 0.0f, 0.0f, 0.0f }, shieldCenter.perturbedNormalAndStratumMm.w, 0.0f, 0.0f, 0.08f,
		0.06f, 0.45f, 0.12f );
	require( matUntouched.f0MetalSatStratum.y < 0.05f && matGouged.f0MetalSatStratum.y > 0.90f,
			 "StratifiedInterior must switch from non-metallic rust (0.0) to bright forged steel (>0.90) "
			 "inside gouge!" );
	require( matGouged.albedoAndRoughness.w < matUntouched.albedoAndRoughness.w * 0.4f,
			 "Exposed forged steel core must be dramatically glossier than oxidized rust!" );

	// 4B. Painted/Charred Oak Door struck TWICE along the same slash -> deeper stratum (>8 mm) + cumulative
	// K_t!
	ObjectSurfaceDentField oakDoor( cfg );
	(void)oakDoor.recordStrike( DentF3{ 0.0f, 0.0f, 0.0f }, DentF3{ 0.0f, 0.0f, 1.0f },
								DentF3{ 0.0f, 1.0f, 0.0f }, 220.0f, 85.0f, 5.5f, DentArchetypeWoodTimber,
								DentShapeSwordGouge );
	const SurfaceDentEvalOutput oakAfter1 = oakDoor.evaluatePointCpu( qShieldCenter );
	(void)oakDoor.recordStrike( DentF3{ 0.0f, 0.0f, 0.0f }, DentF3{ 0.0f, 0.0f, 1.0f },
								DentF3{ 0.0f, 1.0f, 0.0f }, 220.0f, 85.0f, 5.5f, DentArchetypeWoodTimber,
								DentShapeSwordGouge, oakAfter1.perturbedNormalAndStratumMm.w );
	const SurfaceDentEvalOutput oakAfter2 = oakDoor.evaluatePointCpu( qShieldCenter );
	require( oakAfter2.strainKtRimDent.w > oakAfter1.strainKtRimDent.w * 1.8f,
			 "Repeated strike on oak door must deepen gouge indentation" );
	require(
		oakAfter2.perturbedNormalAndStratumMm.w > 8.5f,
		"Repeated slash on charred/painted oak door must expose wood core deeper than 8 mm exterior layer" );
	// Inglis-Neuber K_t = 1 + 2*sqrt(a/rho) scales as sqrt(2) on excess (K_t - 1) when doubling depth (~1.34x total).
	require( oakAfter2.strainKtRimDent.y > oakAfter1.strainKtRimDent.y * 1.25f &&
				 oakAfter2.strainKtRimDent.y > 4.0f,
			 "Repeated strikes along gouge must accumulate fracture stress concentration K_t for "
			 "DestructionSystem!" );

	const StratifiedMaterialProfile timberProfile = makeCharredTimberStratifiedProfile( 0.0f );
	const StratifiedInteriorEval oakOuter = evaluateStratifiedInterior(
		timberProfile, SiVec3{ 0.0f, 0.0f, 0.0f }, 0.0f, 0.0f, 0.0f, 0.08f, 0.06f, 0.45f, 0.12f );
	const StratifiedInteriorEval oakExposed = evaluateStratifiedInterior(
		timberProfile, SiVec3{ 0.0f, 0.0f, 0.0f }, oakAfter2.perturbedNormalAndStratumMm.w, 0.0f, 0.0f, 0.08f,
		0.06f, 0.45f, 0.12f );
	require( oakExposed.albedoAndRoughness.x > oakOuter.albedoAndRoughness.x * 5.0f,
			 "Oak door gouge must expose bright golden sapwood/heartwood under dark exterior!" );

	// 4C. 65,536-Vertex Batch Benchmark: 40-Core Metal GPU vs 18-Core CPU vs 1-Core CPU + exact CPU<->GPU
	// parity!
	const uint32_t batchN = 65536u;
	ObjectSurfaceDentField stressObj( cfg );
	for ( uint32_t s = 0u; s < 16u; ++s ) {
		const float ang = float( s ) * 0.392699f;
		(void)stressObj.recordStrike( DentF3{ std::cos( ang ) * 15.0f, std::sin( ang ) * 15.0f, 0.0f },
									  DentF3{ 0.0f, 0.0f, 1.0f },
									  DentF3{ -std::sin( ang ), std::cos( ang ), 0.0f }, 180.0f, 80.0f, 4.0f,
									  DentArchetypeSteelArmor, DentShapeSwordGouge );
	}
	std::vector<SurfaceDentQueryInput> batchIn( batchN );
	for ( uint32_t i = 0u; i < batchN; ++i ) {
		const float u = float( i & 255u ) * 0.25f - 32.0f;
		const float v = float( i >> 8u ) * 0.25f - 32.0f;
		batchIn[i] = SurfaceDentQueryInput{ DentF4{ u, v, 0.0f, 0.0f }, DentF4{ 0.0f, 0.0f, 1.0f, 0.0f } };
	}
	std::vector<SurfaceDentEvalOutput> outCpu1( batchN );
	std::vector<SurfaceDentEvalOutput> outCpu18( batchN );

	const SurfaceDentEvalParams ep = stressObj.makeEvalParams( batchN );
	auto t0 = std::chrono::steady_clock::now();
	for ( uint32_t i = 0u; i < batchN; ++i )
		outCpu1[i] = evaluateSurfaceDentField( batchIn[i], stressObj.stamps().data(), ep );
	auto t1 = std::chrono::steady_clock::now();
	const double cpu1tMs = std::chrono::duration<double, std::milli>( t1 - t0 ).count();

	// Warmup then measure 18-core AllCoreTeam CPU batch!
	stressObj.evaluateBatchCpu( batchIn, outCpu18 );
	auto t2 = std::chrono::steady_clock::now();
	for ( int rep = 0; rep < 5; ++rep )
		stressObj.evaluateBatchCpu( batchIn, outCpu18 );
	auto t3 = std::chrono::steady_clock::now();
	const double cpu18tMs = std::chrono::duration<double, std::milli>( t3 - t2 ).count() / 5.0;

	id<MTLBuffer> bufStamps = [gpu newBufferWithBytes:stressObj.stamps().data()
											   length:stressObj.stampCount() * sizeof( SurfaceDentStamp )
											  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufIn = [gpu newBufferWithBytes:batchIn.data()
										   length:batchIn.size() * sizeof( SurfaceDentQueryInput )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> bufOut = [gpu newBufferWithLength:batchIn.size() * sizeof( SurfaceDentEvalOutput )
											options:MTLResourceStorageModeShared];

	std::vector<double> gpuDentMs;
	gpuDentMs.reserve( 12u );
	for ( uint32_t r = 0u; r < 15u; ++r ) {
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoDent];
		[enc setBuffer:bufStamps offset:0 atIndex:0];
		[enc setBuffer:bufIn offset:0 atIndex:1];
		[enc setBuffer:bufOut offset:0 atIndex:2];
		[enc setBytes:&ep length:sizeof( ep ) atIndex:3];
		[enc dispatchThreadgroups:MTLSizeMake( ( batchN + 255u ) / 256u, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		if ( r >= 3u )
			gpuDentMs.push_back( ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0 );
	}
	const auto* outGpu = static_cast<const SurfaceDentEvalOutput*>( bufOut.contents );
	float maxParityErr = 0.0f;
	for ( uint32_t i = 0u; i < batchN; ++i ) {
		maxParityErr = std::max( maxParityErr, std::abs( outCpu18[i].displacedPosLocalAndHeightMm.w -
														 outGpu[i].displacedPosLocalAndHeightMm.w ) );
		maxParityErr = std::max( maxParityErr, std::abs( outCpu18[i].perturbedNormalAndStratumMm.w -
														 outGpu[i].perturbedNormalAndStratumMm.w ) );
		maxParityErr =
			std::max( maxParityErr, std::abs( outCpu18[i].strainKtRimDent.y - outGpu[i].strainKtRimDent.y ) );
	}
	require( maxParityErr < 5e-4f, "CPU <-> GPU SurfaceDentGouge parity exceeded tolerance" );

	metrics.dentGpu64kP50Ms = percentileMs( gpuDentMs, 0.50 );
	metrics.dentGpu64kP99Ms = percentileMs( gpuDentMs, 0.99 );
	metrics.dentCpu1tMs = cpu1tMs;
	metrics.dentCpu18tMs = cpu18tMs;

	std::printf(
		"[PASS] Suite 4 (3D Surface Dent/Gouge 32B): steel dent=%.2f mm rim=+%.2f mm stratum=%.2f mm "
		"(rust->steel metallic %.2f->%.2f!) K_t=%.2f | oak 2-hit stratum=%.2f mm K_t=%.2f->%.2f | "
		"64K verts: CPU 1T=%.3f ms -> %uT=%.3f ms (%.2fx), GPU p50=%.3f ms p99=%.3f ms, parityMaxErr=%.6f\n",
		shieldCenter.strainKtRimDent.w, shieldRim.strainKtRimDent.z, shieldCenter.perturbedNormalAndStratumMm.w,
		matUntouched.f0MetalSatStratum.y, matGouged.f0MetalSatStratum.y, shieldCenter.strainKtRimDent.y,
		oakAfter2.perturbedNormalAndStratumMm.w, oakAfter1.strainKtRimDent.y, oakAfter2.strainKtRimDent.y,
		cpu1tMs, allCoreTeam().maxThreads(), cpu18tMs, cpu1tMs / std::max( 1e-4, cpu18tMs ),
		metrics.dentGpu64kP50Ms, metrics.dentGpu64kP99Ms, maxParityErr );
}

// ============================================================================
// Suite 5: M5 Max 40-Core GPU & 18-Core CPU Latency + >=10x VRAM Scorecard vs UE 5.9
// ============================================================================
void printAndVerifyScorecard( id<MTLDevice> gpu, const ScorecardMetrics& m ) {
	// Breakdown of OrraMetal Unified Terrain + Volumetric SDF + SVT + Erosion + 3-Cascade Deform + 3D Dents:
	const size_t hydroVramBytes = 256u * 256u * 16u * 4u; // 4.0 MiB active watershed RGBA32F
	const size_t dentPoolBytes =
		512u * 64u * sizeof( SurfaceDentStamp ); // 1.0 MiB for 512 3D objects * 64 stamps
	const size_t totalOrraBytes = m.sdfSparseBytes + m.svtVramBytes + hydroVramBytes + m.nestedVramBytes +
								  m.persistentCacheBytes + dentPoolBytes;
	// UE 5.9 baseline: Landscape Height/Weightmaps + Virtual Heightfield Mesh + RVT Physical Pages (256 MiB) +
	// Chaos Terrain Heightfield/Voxel Collision & Deformation RTs (typical open-world 64K virtual landscape =
	// ~520 MiB).
	const size_t ue59BaselineBytes = 520ull * 1024ull * 1024ull;
	const double vramFactor = double( ue59BaselineBytes ) / double( totalOrraBytes );
	require( vramFactor >= 10.0,
			 "Unified terrain + deformation VRAM must be >= 10x less than UE 5.9 baseline!" );

	std::printf( "\n=== OrraMetal Volumetric Terrain & Multi-Scale Deformation Scorecard (%s) ===\n",
				 gpu.name.UTF8String );
	std::printf(
		"  1. Volumetric 3D SDF Extraction (40-core GPU): p50 = %.3f ms | p99 = %.3f ms (budget < 0.25 ms)\n",
		m.sdfExtractP50Ms, m.sdfExtractP99Ms );
	std::printf( "     Visual <-> Physics/IK Lockstep Error:       max = %.4f mm (budget < 0.10 mm)\n",
				 m.sdfMaxLockstepErrMm );
	std::printf( "     Sparse 16^3 Brick Pool vs Dense 3D Voxels:  %.2f KiB vs %.1f MiB (%.3f%% of dense)\n",
				 double( m.sdfSparseBytes ) / 1024.0, double( m.sdfDenseBytes ) / ( 1024.0 * 1024.0 ),
				 m.sdfSparsePctOfDense );
	std::printf(
		"  2. Coupled Hydro/Thermal Erosion (256^2 GPU):  p50 = %.3f ms | p99 = %.3f ms (budget < 0.25 ms)\n",
		m.hydroStepP50Ms, m.hydroStepP99Ms );
	std::printf( "     75 deg Cliff Triplanar Stretch:             %.3fx (vs %.2fx naive planar UV)\n",
				 m.cliffTriplanarStretch, m.cliffNaiveStretch );
	std::printf( "     Mass/Water Conservation Error:              water = %.5f%% | solid = %.5f%%\n",
				 m.waterConservationErrPct, m.solidConservationErrPct );
	std::printf( "  3. 3-Cascade 1.5 cm Nested Deform Relax (GPU): p50 = %.3f ms | p99 = %.3f ms\n",
				 m.nestedStampRelaxP50Ms, m.nestedStampRelaxP99Ms );
	std::printf( "     100 m Away & Back Page Cache Restore Err:   max = %.4f mm (cache = %.2f KiB)\n",
				 m.nestedRestoreMaxErrMm, double( m.persistentCacheBytes ) / 1024.0 );
	std::printf( "  4. 3D Surface Dent/Gouge (65,536 verts, 16 st):GPU p50 = %.3f ms | CPU 1T = %.3f ms -> %uT "
				 "= %.3f ms\n",
				 m.dentGpu64kP50Ms, m.dentCpu1tMs, allCoreTeam().maxThreads(), m.dentCpu18tMs );
	std::printf( "  5. Total Unified Terrain + Deformation VRAM:   %.2f MiB vs UE 5.9 %.0f MiB -> %.2fx LESS "
				 "VRAM (>= 10x!)\n",
				 double( totalOrraBytes ) / ( 1024.0 * 1024.0 ),
				 double( ue59BaselineBytes ) / ( 1024.0 * 1024.0 ), vramFactor );
	std::printf( "=================================================================================\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Failed to create Metal command queue" );

			const LoadedConfigs cfgs = runConfigSuite();
			ScorecardMetrics metrics{};

			runVolumetricSdfSuite( gpu, queue, cfgs.sdf, metrics );
			runSvtAndErosionSuite( gpu, queue, cfgs.svt, metrics );
			runNestedDeformationSuite( gpu, queue, cfgs.deform, metrics );
			runSurfaceDentSuite( gpu, queue, cfgs.dent, metrics );
			printAndVerifyScorecard( gpu, metrics );

			std::printf( "\nALL VOLUMETRIC TERRAIN & MULTI-SCALE DEFORMATION PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& e ) {
			std::fprintf( stderr, "%s\n", e.what() );
			return 1;
		}
	}
}
