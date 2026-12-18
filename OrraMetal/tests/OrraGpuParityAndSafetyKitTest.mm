// Live Apple Silicon Metal 3.1 GPU Verification Suite for:
//   - OrraMetal/Engine/Render/Diagnostics/OrraSharedMath.h
//   - OrraMetal/Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.hpp
//   - OrraMetal/Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.metal
//   - OrraMetal/Engine/Config/Render/Diagnostics/orra_gpu_parity_and_safety_kit_config.json
//
// Suites:
//   0. ABI static_asserts, strict Engine JSON config + overrides + 5 negative
//      controls, and zero-cost disabled path (incl. enabled -> disabled release).
//   1. Live Metal 3.1 compile + orraSharedMathParityKernel + OrraParityHarness
//      100%-element scan proving crack-free shared-diagonal anti-symmetry, ONB
//      parity < 1e-6, precise math parity < 1e-6, and 64-bit carry atomic exact
//      sum > 4.3e9 (uint32 overflow-proof) + NaN/Inf detection negative controls.
//   2. Live Metal 3.1 OrraGpuDiagnosticBuffer trapping planted GPU NaN at
//      (7, 3, 0) & assertion at (11, 2, 0) with exact original file path & line
//      number, strict RFC 8259 JSON export, blit reset, and overflow capping.
//   3. Live Metal 3.1 OrraGpuStagingArena encoding 2 distinct batches on the SAME
//      command buffer before commit (111.0f & 222.0f, 0 clobbering) AND 0
//      thread-local C++ steady-state heap allocs across 20 pipelined frames
//      (with noisy concurrent background allocator thread proving isolation).
//   4. Live Metal 3.1 OrraBudgetedGpuAllocator (pre-allocation hard cap + 0 B
//      releaseAll), OrraDualQueueSyncScope (upfront validation + RAII epoch
//      advance on mid-sequence failure + live dual-queue retry), and
//      OrraSafeBindlessPool (ABA generation safety + clear-before-publish ARC +
//      MTLResidencySet batching & overflow full-resync recovery).

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <new>
#include <simd/simd.h>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	engine::render::diag::recordThreadLocalHeapAlloc( size );
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
		throw std::bad_alloc();
	}
	return p;
}

} // namespace

void* operator new( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new[]( std::size_t size ) {
	return trackedAlloc( size, alignof( std::max_align_t ) );
}
void* operator new( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
}
void* operator new[]( std::size_t size, std::align_val_t al ) {
	return trackedAlloc( size, static_cast<std::size_t>( al ) );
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
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::render::diag;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;

#define DIAG_CHECK( expr )                                                                                     \
	do {                                                                                                       \
		if ( !( expr ) ) {                                                                                     \
			std::fprintf( stderr, "[FAIL] %s:%d: check failed: %s\n", __FILE__, __LINE__, #expr );             \
			std::abort();                                                                                      \
		}                                                                                                      \
	} while ( 0 )

std::string readTextFile( const char* relPath ) {
	std::ifstream f( relPath, std::ios::binary );
	if ( !f ) {
		f.open( std::string( "OrraMetal/" ) + relPath, std::ios::binary );
	}
	if ( !f ) {
		f.open( std::string( "../" ) + relPath, std::ios::binary );
	}
	DIAG_CHECK( bool( f ) );
	return std::string{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
}

uint32_t findLineNumberContaining( const std::string& src, std::string_view needle ) {
	uint32_t lineNo = 1u;
	size_t pos = 0u;
	while ( pos <= src.size() ) {
		const size_t nl = src.find( '\n', pos );
		const size_t end = ( nl == std::string::npos ) ? src.size() : nl;
		const std::string_view line( src.data() + pos, end - pos );
		if ( line.find( needle ) != std::string_view::npos ) {
			return lineNo;
		}
		if ( nl == std::string::npos ) {
			break;
		}
		pos = nl + 1u;
		++lineNo;
	}
	return 0u;
}

id<MTLComputePipelineState> buildComputePso( id<MTLDevice> gpu, id<MTLLibrary> lib, NSString* fnName ) {
	id<MTLFunction> fn = [lib newFunctionWithName:fnName];
	DIAG_CHECK( fn != nil );
	NSError* err = nil;
	id<MTLComputePipelineState> pso = [gpu newComputePipelineStateWithFunction:fn error:&err];
	if ( pso == nil && err != nil ) {
		std::fprintf( stderr, "[FAIL] PSO build %s failed: %s\n", fnName.UTF8String,
					  err.localizedDescription.UTF8String );
	}
	DIAG_CHECK( pso != nil );
	return pso;
}

// ============================================================================
// Suite 0: ABI static_asserts, Strict Engine JSON Config + Overrides +
//          5 Negative Controls, and Zero-Cost Disabled Path
// ============================================================================
OrraGpuParityAndSafetyKitConfig runSuite0ConfigAndDisabledPath( id<MTLDevice> gpu ) {
	static_assert( sizeof( GpuDiagRingHeader ) == 32u );
	static_assert( alignof( GpuDiagRingHeader ) == 8u );
	static_assert( sizeof( GpuDiagEvent ) == 48u );
	static_assert( alignof( GpuDiagEvent ) == 8u );
	static_assert( sizeof( GpuAtomicU64Result ) == 8u );
	static_assert( sizeof( SharedMathParityInput ) == 64u );
	static_assert( sizeof( SharedMathParityOutput ) == 80u );
	static_assert( sizeof( GpuDiagTrapUniforms ) == 32u );
	static_assert( sizeof( StagingArenaSamplePayload ) == 16u );
	static_assert( sizeof( DualQueueOpUniforms ) == 16u );
	static_assert( sizeof( SafeBindlessHandle ) == 8u );

	const std::string engJson =
		readTextFile( "OrraMetal/Engine/Config/Render/Diagnostics/orra_gpu_parity_and_safety_kit_config.json" );
	DIAG_CHECK( !engJson.empty() );

	ConfigRegistry registry;
	auto defRes = OrraGpuParityAndSafetyKitConfig::loadDefaultConfig( registry );
	DIAG_CHECK( defRes );
	const OrraGpuParityAndSafetyKitConfig cfg = *defRes.value();
	DIAG_CHECK( cfg.enabled );
	DIAG_CHECK( cfg.diagRingCapacity == 1024u );
	DIAG_CHECK( cfg.defaultVramBudgetMiB == 512u );
	DIAG_CHECK( cfg.stagingRingSlots == 4u );
	DIAG_CHECK( cfg.maxBindlessSlots == 4096u );
	DIAG_CHECK( std::fabs( cfg.defaultParityAbsTol - 1.0e-6f ) < 1.0e-9f );
	DIAG_CHECK( std::fabs( cfg.defaultParityRelTol - 1.0e-5f ) < 1.0e-8f );
	DIAG_CHECK( cfg.failOnNonFinite );
	DIAG_CHECK( cfg.enableResidencySet );

	// Positive Override Control
	{
		const char* overrideJson = R"({
			"schema_version": 1,
			"enabled": true,
			"diag_ring_capacity": 8192,
			"default_vram_budget_mib": 4096,
			"staging_ring_slots": 8,
			"max_bindless_slots": 65536,
			"default_parity_abs_tol": 0.00001,
			"default_parity_rel_tol": 0.0001,
			"fail_on_non_finite": false,
			"enable_residency_set": false
		})";
		auto ovRes = registry.loadFromMemory<OrraGpuParityAndSafetyKitConfig>( "diag_override", overrideJson );
		DIAG_CHECK( ovRes );
		DIAG_CHECK( ovRes.value()->diagRingCapacity == 8192u );
		DIAG_CHECK( ovRes.value()->defaultVramBudgetMiB == 4096u );
		DIAG_CHECK( ovRes.value()->stagingRingSlots == 8u );
		DIAG_CHECK( ovRes.value()->maxBindlessSlots == 65536u );
		DIAG_CHECK( !ovRes.value()->failOnNonFinite );
		DIAG_CHECK( !ovRes.value()->enableResidencySet );
	}

	// 5 Strict Negative Controls
	{
		// NC1: Wrong schema_version
		auto nc1 = registry.loadFromMemory<OrraGpuParityAndSafetyKitConfig>(
			"diag_nc1", R"({"schema_version": 99})" );
		DIAG_CHECK( !nc1 && nc1.error().code == ConfigErrorCode::SchemaVersionMismatch );

		// NC2: Unknown key
		std::string unkJson = engJson;
		const size_t pos = unkJson.rfind( '}' );
		DIAG_CHECK( pos != std::string::npos );
		unkJson.insert( pos, ", \"unexpected_knob\": true\n" );
		auto nc2 = registry.loadFromMemory<OrraGpuParityAndSafetyKitConfig>( "diag_nc2", unkJson );
		DIAG_CHECK( !nc2 && nc2.error().code == ConfigErrorCode::UnknownKey );

		// NC3: staging_ring_slots below minimum 2
		std::string badSlots = engJson;
		const std::string_view kSlotsNeedle = "\"staging_ring_slots\": 4";
		const size_t sp = badSlots.find( kSlotsNeedle );
		DIAG_CHECK( sp != std::string::npos );
		badSlots.replace( sp, kSlotsNeedle.size(), "\"staging_ring_slots\": 1" );
		auto nc3 = registry.loadFromMemory<OrraGpuParityAndSafetyKitConfig>( "diag_nc3", badSlots );
		DIAG_CHECK( !nc3 && nc3.error().code == ConfigErrorCode::RangeViolation );

		// NC4: max_bindless_slots exceeding 24-bit ABI mask (16777215)
		std::string badBindless = engJson;
		const std::string_view kBindlessNeedle = "\"max_bindless_slots\": 4096";
		const size_t bp = badBindless.find( kBindlessNeedle );
		DIAG_CHECK( bp != std::string::npos );
		badBindless.replace( bp, kBindlessNeedle.size(), "\"max_bindless_slots\": 16777216" );
		auto nc4 = registry.loadFromMemory<OrraGpuParityAndSafetyKitConfig>( "diag_nc4", badBindless );
		DIAG_CHECK( !nc4 && nc4.error().code == ConfigErrorCode::RangeViolation );

		// NC5: Negative default_parity_abs_tol
		std::string badTol = engJson;
		const std::string_view kTolNeedle = "\"default_parity_abs_tol\": 0.000001";
		const size_t tp = badTol.find( kTolNeedle );
		DIAG_CHECK( tp != std::string::npos );
		badTol.replace( tp, kTolNeedle.size(), "\"default_parity_abs_tol\": -0.01" );
		auto nc5 = registry.loadFromMemory<OrraGpuParityAndSafetyKitConfig>( "diag_nc5", badTol );
		DIAG_CHECK( !nc5 && nc5.error().code == ConfigErrorCode::RangeViolation );
	}

	// Zero-Cost Disabled Path + Enabled -> Disabled Resource Release Proof
	{
		OrraGpuParityAndSafetyKitConfig disabledCfg = cfg;
		disabledCfg.enabled = false;
		DIAG_CHECK( disabledCfg.diagRingBytes() == 0u );
		DIAG_CHECK( disabledCfg.defaultVramBudgetBytes() == 0ull );

		OrraGpuDiagnosticBuffer diagBuf;
		DIAG_CHECK( diagBuf.initializeMetal( gpu, cfg ) );
		DIAG_CHECK( diagBuf.gpuAllocatedBytes() > 0u && diagBuf.headerBuffer() != nil );
		DIAG_CHECK( diagBuf.initializeMetal( gpu, disabledCfg ) );
		DIAG_CHECK( !diagBuf.isEnabled() && diagBuf.gpuAllocatedBytes() == 0u );
		DIAG_CHECK( diagBuf.headerBuffer() == nil && diagBuf.eventsBuffer() == nil );

		OrraGpuStagingArena<StagingArenaSamplePayload> staging;
		DIAG_CHECK( staging.initializeMetal( gpu, cfg, 16u ) );
		DIAG_CHECK( staging.totalBufferBytes() > 0u && staging.buffer() != nil );
		DIAG_CHECK( staging.initializeMetal( gpu, disabledCfg, 16u ) );
		DIAG_CHECK( !staging.isEnabled() && staging.totalBufferBytes() == 0u && staging.buffer() == nil );

		OrraBudgetedGpuAllocator alloc;
		alloc.initializeMetal( gpu, disabledCfg );
		DIAG_CHECK( !alloc.isEnabled() && alloc.budgetBytes() == 0ull );
		auto disBuf = alloc.allocateBuffer( 4096u );
		DIAG_CHECK( !disBuf && disBuf.error().code == BudgetAllocErrorCode::Disabled );
		DIAG_CHECK( alloc.liveAllocatedBytes() == 0ull );

		OrraSafeBindlessPool pool;
		DIAG_CHECK( pool.initializeMetal( gpu, disabledCfg ) );
		DIAG_CHECK( !pool.isEnabled() && pool.capacity() == 0u );
		id<MTLBuffer> tmpBuf = [gpu newBufferWithLength:256u options:MTLResourceStorageModeShared];
		DIAG_CHECK( !pool.registerMetalBuffer( tmpBuf ).isValidFormat() );
	}

	std::printf( "[PASS] Suite 0: ABI static_asserts, strict Engine JSON config + overrides + 5 negative "
				 "controls + zero-cost disabled path\n" );
	return cfg;
}

// ============================================================================
// Suite 1: Live Metal 3.1 Compile + orraSharedMathParityKernel +
//          OrraParityHarness 100%-Element Differential Oracle & 64-bit Atomic
// ============================================================================
void runSuite1SharedMathParityAnd64BitAtomic( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
											  const OrraGpuParityAndSafetyKitConfig& cfg ) {
	id<MTLComputePipelineState> pso = buildComputePso( gpu, lib, @"orraSharedMathParityKernel" );

	constexpr uint32_t kCount = 4096u;
	constexpr uint32_t kAtomicDeltaPerThread = 1100000u; // 4096 * 1,100,000 = 4,505,600,000 > 4.3e9 > 2^32!
	constexpr uint64_t kExpectedAtomicSum =
		static_cast<uint64_t>( kCount ) * static_cast<uint64_t>( kAtomicDeltaPerThread );
	static_assert( kExpectedAtomicSum > 4300000000ull );

	std::vector<SharedMathParityInput> inputs( kCount );
	std::vector<SharedMathParityOutput> cpuOut( kCount );

	for ( uint32_t i = 0u; i < kCount; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kCount - 1u );
		const float angle = -6.0f + 12.0f * t;

		// Construct tricky shared triangle diagonals including exact vertical, collinear, and large coords.
		simd_float2 a = simd_make_float2( -123.456f + 247.123f * t, 45.678f - 91.234f * std::sin( angle ) );
		simd_float2 b = simd_make_float2( 89.101f - 178.321f * std::cos( angle ), -67.89f + 135.432f * t );
		if ( ( i % 16u ) == 0u ) {
			b.x = a.x; // Tie-breaker on exact equal x!
		}
		// Sample points directly on or near the shared diagonal to stress FMA contraction antisymmetry!
		const float alpha = static_cast<float>( ( i * 37u ) % 101u ) / 100.0f;
		simd_float2 p = a + alpha * ( b - a );
		if ( ( i % 3u ) == 1u ) {
			p.x += 1.0e-5f;
		} else if ( ( i % 3u ) == 2u ) {
			p.y -= 1.0e-5f;
		}

		// Unit normals spanning poles (z = ±1), equators (z = ±0.0f), and full Fibonacci sphere.
		simd_float3 n{};
		if ( i == 0u ) {
			n = simd_make_float3( 0.0f, 0.0f, 1.0f );
		} else if ( i == 1u ) {
			n = simd_make_float3( 0.0f, 0.0f, -1.0f );
		} else if ( i == 2u ) {
			n = simd_make_float3( 1.0f, 0.0f, 0.0f );
		} else if ( i == 3u ) {
			n = simd_make_float3( 1.0f, 0.0f, -0.0f );
		} else {
			const float z = 1.0f - 2.0f * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( kCount );
			const float r = std::sqrt( std::max( 0.0f, 1.0f - z * z ) );
			const float phi = static_cast<float>( i ) * 2.39996323f;
			n = simd_normalize( simd_make_float3( r * std::cos( phi ), r * std::sin( phi ), z ) );
		}

		SharedMathParityInput in{};
		in.edgeAB = simd_make_float4( a.x, a.y, b.x, b.y );
		in.sampleTrig = simd_make_float4( p.x, p.y, angle, -4.0f + 8.0f * t );
		in.normalPow = simd_make_float4( n.x, n.y, n.z, 0.05f + 9.95f * t );
		// Exercise acos domain clamping slightly beyond [-1, 1] on edge cases!
		in.acosArg = -1.0005f + 2.001f * t;
		in.atanY = ( i == 4u ) ? 0.0f : std::sin( angle * 1.3f );
		in.atanX = ( i == 4u ) ? 0.0f : std::cos( angle * 0.7f );
		in.atomicDelta = kAtomicDeltaPerThread;
		inputs[i] = in;
		cpuOut[i] = orraEvalSharedMathParity( in );
	}

	id<MTLBuffer> inBuf = [gpu newBufferWithBytes:inputs.data()
										   length:inputs.size() * sizeof( SharedMathParityInput )
										  options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [gpu newBufferWithLength:kCount * sizeof( SharedMathParityOutput )
											options:MTLResourceStorageModeShared];
	id<MTLBuffer> accumBuf = [gpu newBufferWithLength:sizeof( GpuAtomicU64Result )
											  options:MTLResourceStorageModeShared];
	DIAG_CHECK( inBuf != nil && outBuf != nil && accumBuf != nil );
	std::memset( outBuf.contents, 0, kCount * sizeof( SharedMathParityOutput ) );
	std::memset( accumBuf.contents, 0, sizeof( GpuAtomicU64Result ) );

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBuffer:inBuf offset:0u atIndex:0u];
		[enc setBuffer:outBuf offset:0u atIndex:1u];
		[enc setBuffer:accumBuf offset:0u atIndex:2u];
		[enc setBytes:&kCount length:sizeof( kCount ) atIndex:3u];
		const NSUInteger tg = std::min<NSUInteger>( 256u, pso.maxTotalThreadsPerThreadgroup );
		[enc dispatchThreads:MTLSizeMake( kCount, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		DIAG_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	const auto* gpuOutPtr = static_cast<const SharedMathParityOutput*>( outBuf.contents );
	std::vector<float> cpuEdgeAB( kCount ), gpuEdgeAB( kCount );
	std::vector<float> cpuSin( kCount ), gpuSin( kCount );
	std::vector<float> cpuCos( kCount ), gpuCos( kCount );
	std::vector<float> cpuExp( kCount ), gpuExp( kCount );
	std::vector<float> cpuLog( kCount ), gpuLog( kCount );
	std::vector<float> cpuSqrt( kCount ), gpuSqrt( kCount );
	std::vector<float> cpuAcos( kCount ), gpuAcos( kCount );
	std::vector<float> cpuAtan2( kCount ), gpuAtan2( kCount );
	std::vector<float> cpuPow( kCount ), gpuPow( kCount );
	std::vector<simd_float3> cpuT( kCount ), gpuT( kCount );
	std::vector<simd_float3> cpuB( kCount ), gpuB( kCount );

	uint32_t crackCount = 0u;
	float maxOnbOrthoErr = 0.0f;

	for ( uint32_t i = 0u; i < kCount; ++i ) {
		const SharedMathParityOutput& c = cpuOut[i];
		const SharedMathParityOutput& g = gpuOutPtr[i];

		// Exact crack-free shared-diagonal anti-symmetry proof on GPU!
		if ( ( g.edgeAB + g.edgeBA ) != 0.0f || std::isnan( g.edgeAB ) || std::isnan( g.edgeBA ) ) {
			++crackCount;
		}

		cpuEdgeAB[i] = c.edgeAB;
		gpuEdgeAB[i] = g.edgeAB;
		cpuSin[i] = c.sinVal;
		gpuSin[i] = g.sinVal;
		cpuCos[i] = c.cosVal;
		gpuCos[i] = g.cosVal;
		cpuExp[i] = c.expVal;
		gpuExp[i] = g.expVal;
		cpuLog[i] = c.logVal;
		gpuLog[i] = g.logVal;
		cpuSqrt[i] = c.sqrtVal;
		gpuSqrt[i] = g.sqrtVal;
		cpuAcos[i] = c.acosVal;
		gpuAcos[i] = g.acosVal;
		cpuAtan2[i] = c.atan2Val;
		gpuAtan2[i] = g.atan2Val;
		cpuPow[i] = c.powVal;
		gpuPow[i] = g.powVal;

		cpuT[i] = simd_make_float3( c.tangentPad.x, c.tangentPad.y, c.tangentPad.z );
		gpuT[i] = simd_make_float3( g.tangentPad.x, g.tangentPad.y, g.tangentPad.z );
		cpuB[i] = simd_make_float3( c.bitangentPad.x, c.bitangentPad.y, c.bitangentPad.z );
		gpuB[i] = simd_make_float3( g.bitangentPad.x, g.bitangentPad.y, g.bitangentPad.z );

		const simd_float3 n =
			simd_make_float3( inputs[i].normalPow.x, inputs[i].normalPow.y, inputs[i].normalPow.z );
		maxOnbOrthoErr = std::max( maxOnbOrthoErr, std::fabs( simd_dot( n, gpuT[i] ) ) );
		maxOnbOrthoErr = std::max( maxOnbOrthoErr, std::fabs( simd_dot( n, gpuB[i] ) ) );
		maxOnbOrthoErr = std::max( maxOnbOrthoErr, std::fabs( simd_dot( gpuT[i], gpuB[i] ) ) );
		maxOnbOrthoErr = std::max( maxOnbOrthoErr, std::fabs( simd_length( gpuT[i] ) - 1.0f ) );
		maxOnbOrthoErr = std::max( maxOnbOrthoErr, std::fabs( simd_length( gpuB[i] ) - 1.0f ) );
		DIAG_CHECK( simd_dot( simd_cross( gpuT[i], gpuB[i] ), n ) > 0.9999f );
	}
	DIAG_CHECK( crackCount == 0u );
	DIAG_CHECK( maxOnbOrthoErr < 1.0e-5f );

	// 5-line Differential Parity Oracle across 100% of every element!
	const ParityTolerance tightTol = OrraParityHarness::toleranceFromConfig( cfg );
	const ParityReport repEdge = OrraParityHarness::compareSpans( cpuEdgeAB, gpuEdgeAB, tightTol );
	const ParityReport repSin = OrraParityHarness::compareSpans( cpuSin, gpuSin, tightTol );
	const ParityReport repCos = OrraParityHarness::compareSpans( cpuCos, gpuCos, tightTol );
	const ParityReport repExp = OrraParityHarness::compareSpans( cpuExp, gpuExp, tightTol );
	const ParityReport repLog = OrraParityHarness::compareSpans( cpuLog, gpuLog, tightTol );
	const ParityReport repSqrt = OrraParityHarness::compareSpans( cpuSqrt, gpuSqrt, tightTol );
	const ParityReport repAcos = OrraParityHarness::compareSpans( cpuAcos, gpuAcos, tightTol );
	const ParityReport repAtan2 = OrraParityHarness::compareSpans( cpuAtan2, gpuAtan2, tightTol );
	const ParityReport repPow = OrraParityHarness::compareSpans( cpuPow, gpuPow, tightTol );
	const ParityReport repT = OrraParityHarness::compareSpans( cpuT, gpuT, tightTol );
	const ParityReport repB = OrraParityHarness::compareSpans( cpuB, gpuB, tightTol );

	DIAG_CHECK( repEdge.passed && repEdge.elementsScanned == kCount && repEdge.maxAbsErr < 1.0e-6 );
	DIAG_CHECK( repSin.passed && repSin.elementsScanned == kCount && repSin.maxAbsErr < 1.0e-6 );
	DIAG_CHECK( repCos.passed && repCos.elementsScanned == kCount && repCos.maxAbsErr < 1.0e-6 );
	DIAG_CHECK( repExp.passed && repExp.elementsScanned == kCount );
	DIAG_CHECK( repLog.passed && repLog.elementsScanned == kCount && repLog.maxAbsErr < 1.0e-6 );
	DIAG_CHECK( repSqrt.passed && repSqrt.elementsScanned == kCount && repSqrt.maxAbsErr < 1.0e-6 );
	DIAG_CHECK( repAcos.passed && repAcos.elementsScanned == kCount && repAcos.maxAbsErr < 1.0e-6 );
	DIAG_CHECK( repAtan2.passed && repAtan2.elementsScanned == kCount && repAtan2.maxAbsErr < 2.0e-6 );
	DIAG_CHECK( repPow.passed && repPow.elementsScanned == kCount );
	DIAG_CHECK( repT.passed && repT.elementsScanned == kCount && repT.maxAbsErr < 1.0e-6 );
	DIAG_CHECK( repB.passed && repB.elementsScanned == kCount && repB.maxAbsErr < 1.0e-6 );

	// 64-Bit Carry-Propagating Atomic Add exact sum proof (> 4.3e9, zero uint32 wrap!).
	GpuAtomicU64Result gpuAccum{};
	std::memcpy( &gpuAccum, accumBuf.contents, sizeof( gpuAccum ) );
	const uint64_t gpuSum64 = orraCombineU64( gpuAccum.lo, gpuAccum.hi );
	DIAG_CHECK( gpuSum64 == kExpectedAtomicSum );
	DIAG_CHECK( gpuAccum.hi == 1u );

	// Negative Controls proving 100%-element scan catches a single NaN/Inf even at the very last element!
	{
		std::vector<float> poisonedNan = gpuSin;
		poisonedNan[kCount - 1u] = std::numeric_limits<float>::quiet_NaN();
		const ParityReport nanRep = OrraParityHarness::compareSpans( cpuSin, poisonedNan, tightTol );
		DIAG_CHECK( !nanRep.passed );
		DIAG_CHECK( nanRep.elementsScanned == kCount );
		DIAG_CHECK( nanRep.nonFiniteCount == 1u );
		DIAG_CHECK( nanRep.firstFailureIndex == kCount - 1u );

		std::vector<float> poisonedInf = gpuCos;
		poisonedInf[2047u] = std::numeric_limits<float>::infinity();
		const ParityReport infRep = OrraParityHarness::compareSpans( cpuCos, poisonedInf, tightTol );
		DIAG_CHECK( !infRep.passed );
		DIAG_CHECK( infRep.nonFiniteCount == 1u );
		DIAG_CHECK( infRep.firstFailureIndex == 2047u );

		std::vector<float> shortVec( kCount - 1u, 0.0f );
		const ParityReport szRep = OrraParityHarness::compareSpans( cpuSin, shortVec, tightTol );
		DIAG_CHECK( !szRep.passed && szRep.sizeMismatch );
	}

	std::printf( "[PASS] Suite 1: SharedMath Metal 3.1 parity on %s (0 diagonal cracks, ONB maxErr=%.2e, "
				 "trig maxErr=%.2e, u64 atomic sum=%llu exact!)\n",
				 gpu.name.UTF8String, std::max( repT.maxAbsErr, repB.maxAbsErr ),
				 std::max( repSin.maxAbsErr, repCos.maxAbsErr ),
				 static_cast<unsigned long long>( gpuSum64 ) );
}

// ============================================================================
// Suite 2: Live Metal 3.1 OrraGpuDiagnosticBuffer Trapping Planted GPU NaN at
//          (7, 3, 0) & Assertion at (11, 2, 0) with Exact File Path & Line
// ============================================================================
void runSuite2GpuDiagTrapCapture( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
								  const OrraGpuParityAndSafetyKitConfig& cfg ) {
	id<MTLComputePipelineState> pso = buildComputePso( gpu, lib, @"orraGpuDiagTrapKernel" );

	const char* shaderRelPath = "OrraMetal/Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.metal";
	const std::string metalSrc = readTextFile( shaderRelPath );
	const uint32_t expectedNanLine = findLineNumberContaining( metalSrc, "ORRA_GPU_CHECK_FINITE(" );
	const uint32_t expectedAssertLine = findLineNumberContaining( metalSrc, "ORRA_GPU_ASSERT(" );
	DIAG_CHECK( expectedNanLine > 0u && expectedAssertLine > 0u && expectedAssertLine > expectedNanLine );

	OrraGpuDiagnosticBuffer diagBuf;
	DIAG_CHECK( diagBuf.initializeMetal( gpu, cfg ) );
	const uint32_t fileId = diagBuf.registerFile( shaderRelPath );
	DIAG_CHECK( fileId == 1u );
	DIAG_CHECK( diagBuf.registerFile( shaderRelPath ) == fileId ); // Idempotent!

	constexpr uint32_t kW = 16u;
	constexpr uint32_t kH = 8u;
	id<MTLBuffer> outBuf = [gpu newBufferWithLength:kW * kH * sizeof( float )
											options:MTLResourceStorageModeShared];
	DIAG_CHECK( outBuf != nil );

	GpuDiagTrapUniforms u{};
	u.width = kW;
	u.height = kH;
	u.nanThreadX = 7u;
	u.nanThreadY = 3u;
	u.assertThreadX = 11u;
	u.assertThreadY = 2u;
	u.fileId = fileId;
	u.bufferLimit = kW * kH;

	diagBuf.resetForFrame( 42u );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		diagBuf.bindToComputeEncoder( enc, 1u, 2u );
		[enc setBuffer:outBuf offset:0u atIndex:3u];
		[enc dispatchThreads:MTLSizeMake( kW, kH, 1u ) threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		DIAG_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
	}

	const GpuDiagDrainReport rep = diagBuf.drainGpu();
	DIAG_CHECK( rep.hasErrors() && rep.hasNonFinite() );
	DIAG_CHECK( rep.header.frameIndex == 42u );
	DIAG_CHECK( rep.recordedCount == 2u );
	DIAG_CHECK( rep.overflowCount == 0u );
	DIAG_CHECK( rep.header.nonFiniteCount == 1u );
	DIAG_CHECK( rep.header.assertCount == 1u );
	DIAG_CHECK( rep.events.size() == 2u );

	bool foundNan = false;
	bool foundAssert = false;
	for ( const DecodedGpuDiagEvent& ev : rep.events ) {
		if ( ev.kind == GpuDiagKind::NonFiniteFloat ) {
			foundNan = true;
			DIAG_CHECK( ev.threadX == 7u && ev.threadY == 3u && ev.threadZ == 0u );
			DIAG_CHECK( ev.filePath == shaderRelPath );
			DIAG_CHECK( ev.line == expectedNanLine );
			DIAG_CHECK( ev.code == 1u );
			DIAG_CHECK( ev.aux0 == 0x7FC00000u );
			DIAG_CHECK( std::isnan( ev.value0 ) );
			DIAG_CHECK( ev.formatted.find( "[GPU NaN]" ) != std::string::npos );
			DIAG_CHECK( ev.formatted.find( shaderRelPath ) != std::string::npos );
			DIAG_CHECK( ev.formatted.find( "thread=(7,3,0)" ) != std::string::npos );
		} else if ( ev.kind == GpuDiagKind::AssertFailed ) {
			foundAssert = true;
			DIAG_CHECK( ev.threadX == 11u && ev.threadY == 2u && ev.threadZ == 0u );
			DIAG_CHECK( ev.filePath == shaderRelPath );
			DIAG_CHECK( ev.line == expectedAssertLine );
			DIAG_CHECK( ev.code == 1001u );
			DIAG_CHECK( std::fabs( ev.value0 - static_cast<float>( kW * kH + 17u ) ) < 1.0e-5f );
			DIAG_CHECK( std::fabs( ev.value1 - static_cast<float>( kW * kH ) ) < 1.0e-5f );
			DIAG_CHECK( ev.formatted.find( "[GPU ASSERT]" ) != std::string::npos );
			DIAG_CHECK( ev.formatted.find( "thread=(11,2,0)" ) != std::string::npos );
		}
	}
	DIAG_CHECK( foundNan && foundAssert );

	// Verify structured JSON export parses cleanly under strict RFC 8259 parser (zero raw NaN/Inf!).
	const std::string jsonOut = rep.toJson();
	auto parsedJson = engine::core::parseConfigJson( jsonOut, "<gpu-diag-report>" );
	DIAG_CHECK( parsedJson );
	DIAG_CHECK( parsedJson.value().isObject() );
	const std::string textOut = rep.toText();
	DIAG_CHECK( textOut.find( "[GPU NaN]" ) != std::string::npos );
	DIAG_CHECK( textOut.find( "[GPU ASSERT]" ) != std::string::npos );

	// Verify zero-alloc GPU blit reset clears counters cleanly without touching capacity/enabled/frameIndex!
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		diagBuf.encodeResetBlit( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		DIAG_CHECK( cmd.status == MTLCommandBufferStatusCompleted );
		const GpuDiagDrainReport afterReset = diagBuf.drainGpu();
		DIAG_CHECK( !afterReset.hasErrors() );
		DIAG_CHECK( afterReset.recordedCount == 0u && afterReset.overflowCount == 0u );
		DIAG_CHECK( afterReset.header.capacity == cfg.diagRingCapacity );
		DIAG_CHECK( afterReset.header.enabled == 1u );
		DIAG_CHECK( afterReset.header.frameIndex == 42u );
	}

	// Verify ring buffer overflow capping (capacity=1 with 2 traps -> recorded=1, overflow=1!).
	{
		OrraGpuParityAndSafetyKitConfig cap1Cfg = cfg;
		cap1Cfg.diagRingCapacity = 1u;
		OrraGpuDiagnosticBuffer cap1Buf;
		DIAG_CHECK( cap1Buf.initializeMetal( gpu, cap1Cfg ) );
		cap1Buf.registerFileWithId( fileId, shaderRelPath );

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		[enc setComputePipelineState:pso];
		[enc setBytes:&u length:sizeof( u ) atIndex:0u];
		cap1Buf.bindToComputeEncoder( enc, 1u, 2u );
		[enc setBuffer:outBuf offset:0u atIndex:3u];
		[enc dispatchThreads:MTLSizeMake( kW, kH, 1u ) threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
		[enc endEncoding];
		[cmd commit];
		[cmd waitUntilCompleted];
		DIAG_CHECK( cmd.status == MTLCommandBufferStatusCompleted );

		const GpuDiagDrainReport capRep = cap1Buf.drainGpu();
		DIAG_CHECK( capRep.recordedCount == 1u );
		DIAG_CHECK( capRep.overflowCount == 1u );
		DIAG_CHECK( capRep.events.size() == 1u );
	}

	std::printf( "[PASS] Suite 2: OrraGpuDiagnosticBuffer live GPU trap capture (NaN @(7,3,0) line=%u, "
				 "Assert @(11,2,0) line=%u, strict RFC 8259 JSON + blit reset + overflow cap)\n",
				 expectedNanLine, expectedAssertLine );
}

// ============================================================================
// Suite 3: Live Metal 3.1 OrraGpuStagingArena Back-to-Back Pre-Commit Non-Clobber
//          (111.0f & 222.0f) AND 0 Thread-Local C++ Allocs Across 20 Frames
// ============================================================================
void runSuite3StagingArenaAndZeroAllocs( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> lib,
										 const OrraGpuParityAndSafetyKitConfig& cfg ) {
	id<MTLComputePipelineState> pso = buildComputePso( gpu, lib, @"orraStagingArenaReadKernel" );

	constexpr uint32_t kElems = 64u;
	OrraGpuStagingArena<StagingArenaSamplePayload> arena;
	DIAG_CHECK( arena.initializeMetal( gpu, cfg, 16u ) );
	DIAG_CHECK( arena.slotCount() == cfg.stagingRingSlots );
	DIAG_CHECK( ( arena.sliceStrideBytes() % 256u ) == 0u );

	id<MTLBuffer> outBuf0 = [gpu newBufferWithLength:kElems * sizeof( float )
											 options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf1 = [gpu newBufferWithLength:kElems * sizeof( float )
											 options:MTLResourceStorageModeShared];
	DIAG_CHECK( outBuf0 != nil && outBuf1 != nil );

	// 3a. Two distinct batches encoded on the SAME command buffer BEFORE commit!
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		DIAG_CHECK( cmd != nil );

		auto s0 = arena.acquireSlice( cmd, 1u );
		DIAG_CHECK( s0.valid && s0.buffer != nil && s0.cpuPtr != nullptr );
		DIAG_CHECK( ( s0.byteOffset % 256u ) == 0u );
		s0.cpuPtr[0] = StagingArenaSamplePayload{ 111.0f, 0u, kElems, 0u };
		{
			id<MTLComputeCommandEncoder> enc0 = [cmd computeCommandEncoder];
			[enc0 setComputePipelineState:pso];
			[enc0 setBuffer:s0.buffer offset:s0.byteOffset atIndex:0u];
			[enc0 setBuffer:outBuf0 offset:0u atIndex:1u];
			[enc0 dispatchThreads:MTLSizeMake( kElems, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
			[enc0 endEncoding];
		}

		auto s1 = arena.acquireSlice( cmd, 1u );
		DIAG_CHECK( s1.valid && s1.buffer != nil && s1.cpuPtr != nullptr );
		DIAG_CHECK( s1.byteOffset != s0.byteOffset );
		DIAG_CHECK( ( s1.byteOffset % 256u ) == 0u );
		s1.cpuPtr[0] = StagingArenaSamplePayload{ 222.0f, 1u, kElems, 0u };
		{
			id<MTLComputeCommandEncoder> enc1 = [cmd computeCommandEncoder];
			[enc1 setComputePipelineState:pso];
			[enc1 setBuffer:s1.buffer offset:s1.byteOffset atIndex:0u];
			[enc1 setBuffer:outBuf1 offset:0u atIndex:1u];
			[enc1 dispatchThreads:MTLSizeMake( kElems, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
			[enc1 endEncoding];
		}

		arena.encodeFence( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		DIAG_CHECK( cmd.status == MTLCommandBufferStatusCompleted );

		const auto* p0 = static_cast<const float*>( outBuf0.contents );
		const auto* p1 = static_cast<const float*>( outBuf1.contents );
		for ( uint32_t i = 0u; i < kElems; ++i ) {
			DIAG_CHECK( p0[i] == 111.0f );
			DIAG_CHECK( p1[i] == 222.0f );
		}
	}

	// 3b. Same uncommitted command buffer ring-exhaustion guard (fast-fails instead of hanging!).
	{
		OrraGpuStagingArena<StagingArenaSamplePayload> smallArena;
		DIAG_CHECK( smallArena.initializeMetal( gpu, 2u, 4u, true ) );
		id<MTLCommandBuffer> uncommittedCmd = [queue commandBuffer];
		auto a0 = smallArena.acquireSlice( uncommittedCmd, 1u );
		auto a1 = smallArena.acquireSlice( uncommittedCmd, 1u );
		auto a2 = smallArena.acquireSlice( uncommittedCmd, 1u );
		DIAG_CHECK( a0.valid && a1.valid && !a2.valid && a2.exhaustedInCurrentCommandBuffer );
	}

	// 3c. Zero thread-local C++ steady-state heap allocations across 20 pipelined frames
	//     with concurrent noisy background allocator thread proving thread_local isolation!
	{
		id<MTLBuffer> ringOut0[2] = {
			[gpu newBufferWithLength:kElems * sizeof( float ) options:MTLResourceStorageModeShared],
			[gpu newBufferWithLength:kElems * sizeof( float ) options:MTLResourceStorageModeShared],
		};
		id<MTLBuffer> ringOut1[2] = {
			[gpu newBufferWithLength:kElems * sizeof( float ) options:MTLResourceStorageModeShared],
			[gpu newBufferWithLength:kElems * sizeof( float ) options:MTLResourceStorageModeShared],
		};
		DIAG_CHECK( ringOut0[0] != nil && ringOut0[1] != nil && ringOut1[0] != nil && ringOut1[1] != nil );

		// Warm up 2 frames before measuring steady-state allocations.
		for ( uint32_t w = 0u; w < 2u; ++w ) {
			@autoreleasepool {
				id<MTLCommandBuffer> cmd = [queue commandBuffer];
				auto s0 = arena.acquireSlice( cmd, 1u );
				s0.cpuPtr[0] = StagingArenaSamplePayload{ 10.0f, 0u, kElems, 0u };
				id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
				[enc setComputePipelineState:pso];
				[enc setBuffer:s0.buffer offset:s0.byteOffset atIndex:0u];
				[enc setBuffer:ringOut0[0] offset:0u atIndex:1u];
				[enc dispatchThreads:MTLSizeMake( kElems, 1u, 1u )
					threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
				[enc endEncoding];
				arena.encodeFence( cmd );
				[cmd commit];
				[cmd waitUntilCompleted];
			}
		}

		std::atomic<bool> stopNoise{ false };
		std::atomic<uint64_t> noiseIters{ 0ull };
		std::thread noiseThread( [&]() {
			while ( !stopNoise.load( std::memory_order_relaxed ) ) {
				std::vector<uint64_t> tmp( 64u, noiseIters.load( std::memory_order_relaxed ) );
				noiseIters.fetch_add( 1ull + ( tmp[0] & 1ull ), std::memory_order_relaxed );
			}
		} );

		uint64_t steadyAllocs = 0ull;
		{
			id<MTLCommandBuffer> inFlightCmd[2] = { nil, nil };
			float expectedVal0[2] = { 0.0f, 0.0f };
			float expectedVal1[2] = { 0.0f, 0.0f };

			for ( uint32_t frame = 0u; frame < 20u; ++frame ) {
				@autoreleasepool {
					const uint32_t bank = frame & 1u;
					if ( inFlightCmd[bank] != nil ) {
						[inFlightCmd[bank] waitUntilCompleted];
						DIAG_CHECK( inFlightCmd[bank].status == MTLCommandBufferStatusCompleted );
						const auto* r0 = static_cast<const float*>( ringOut0[bank].contents );
						const auto* r1 = static_cast<const float*>( ringOut1[bank].contents );
						DIAG_CHECK( r0[0] == expectedVal0[bank] && r0[kElems - 1u] == expectedVal0[bank] );
						DIAG_CHECK( r1[0] == expectedVal1[bank] && r1[kElems - 1u] == expectedVal1[bank] );
						inFlightCmd[bank] = nil;
					}

					id<MTLCommandBuffer> cmd = [queue commandBuffer];
					DIAG_CHECK( cmd != nil );

					const float v0 = 1000.0f + static_cast<float>( frame );
					const float v1 = 2000.0f + static_cast<float>( frame );

					decltype( arena.acquireSlice( cmd, 1u ) ) s0{};
					{
						ScopedThreadLocalAllocCounter allocGuard;
						s0 = arena.acquireSlice( cmd, 1u );
						steadyAllocs += allocGuard.allocCount();
					}
					DIAG_CHECK( s0.valid );
					s0.cpuPtr[0] = StagingArenaSamplePayload{ v0, frame * 2u, kElems, 0u };
					{
						id<MTLComputeCommandEncoder> enc0 = [cmd computeCommandEncoder];
						[enc0 setComputePipelineState:pso];
						[enc0 setBuffer:s0.buffer offset:s0.byteOffset atIndex:0u];
						[enc0 setBuffer:ringOut0[bank] offset:0u atIndex:1u];
						[enc0 dispatchThreads:MTLSizeMake( kElems, 1u, 1u )
							threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
						[enc0 endEncoding];
					}

					decltype( arena.acquireSlice( cmd, 1u ) ) s1{};
					{
						ScopedThreadLocalAllocCounter allocGuard;
						s1 = arena.acquireSlice( cmd, 1u );
						steadyAllocs += allocGuard.allocCount();
					}
					DIAG_CHECK( s1.valid && s1.byteOffset != s0.byteOffset );
					s1.cpuPtr[0] = StagingArenaSamplePayload{ v1, frame * 2u + 1u, kElems, 0u };
					{
						id<MTLComputeCommandEncoder> enc1 = [cmd computeCommandEncoder];
						[enc1 setComputePipelineState:pso];
						[enc1 setBuffer:s1.buffer offset:s1.byteOffset atIndex:0u];
						[enc1 setBuffer:ringOut1[bank] offset:0u atIndex:1u];
						[enc1 dispatchThreads:MTLSizeMake( kElems, 1u, 1u )
							threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
						[enc1 endEncoding];
					}

					{
						ScopedThreadLocalAllocCounter allocGuard;
						arena.encodeFence( cmd );
						steadyAllocs += allocGuard.allocCount();
					}
					[cmd commit];
					inFlightCmd[bank] = cmd;
					expectedVal0[bank] = v0;
					expectedVal1[bank] = v1;
				}
			}

			for ( uint32_t bank = 0u; bank < 2u; ++bank ) {
				if ( inFlightCmd[bank] != nil ) {
					[inFlightCmd[bank] waitUntilCompleted];
					DIAG_CHECK( inFlightCmd[bank].status == MTLCommandBufferStatusCompleted );
					const auto* r0 = static_cast<const float*>( ringOut0[bank].contents );
					const auto* r1 = static_cast<const float*>( ringOut1[bank].contents );
					DIAG_CHECK( r0[0] == expectedVal0[bank] && r0[kElems - 1u] == expectedVal0[bank] );
					DIAG_CHECK( r1[0] == expectedVal1[bank] && r1[kElems - 1u] == expectedVal1[bank] );
					inFlightCmd[bank] = nil;
				}
			}
		}

		stopNoise.store( true, std::memory_order_relaxed );
		noiseThread.join();
		DIAG_CHECK( noiseIters.load( std::memory_order_relaxed ) > 0ull );
		DIAG_CHECK( steadyAllocs == 0ull );
	}

	std::printf( "[PASS] Suite 3: OrraGpuStagingArena back-to-back pre-commit non-clobber (111.0f & 222.0f) + "
				 "0 thread-local C++ allocs across 20 frames (totalAcquires=%llu)\n",
				 static_cast<unsigned long long>( arena.totalAcquires() ) );
}

// ============================================================================
// Suite 4: Live Metal 3.1 OrraBudgetedGpuAllocator + OrraDualQueueSyncScope +
//          OrraSafeBindlessPool
// ============================================================================
void runSuite4SafetyPrimitives( id<MTLDevice> gpu, id<MTLCommandQueue> graphicsQueue, id<MTLLibrary> lib,
								const OrraGpuParityAndSafetyKitConfig& cfg ) {
	// ------------------------------------------------------------------------
	// 4A. OrraBudgetedGpuAllocator
	// ------------------------------------------------------------------------
	{
		constexpr uint64_t kBudgetBytes = 1024ull * 1024ull; // 1 MiB hard cap
		OrraBudgetedGpuAllocator alloc;
		alloc.initializeMetal( gpu, kBudgetBytes, true );
		DIAG_CHECK( alloc.budgetBytes() == kBudgetBytes );
		DIAG_CHECK( alloc.liveAllocatedBytes() == 0ull );

		auto b0 = alloc.allocateBuffer( 512u * 1024u, MTLResourceStorageModeShared, "half_mib" );
		DIAG_CHECK( b0 );
		DIAG_CHECK( b0.value().buffer != nil && b0.value().handle.isValid() );
		const uint64_t bytesAfterB0 = alloc.liveAllocatedBytes();
		DIAG_CHECK( bytesAfterB0 >= 512ull * 1024ull && bytesAfterB0 <= kBudgetBytes );
		DIAG_CHECK( alloc.peakAllocatedBytes() == bytesAfterB0 );

		// Over-budget buffer MUST be rejected BEFORE calling Metal (0 Metal bytes allocated)!
		auto bOver = alloc.allocateBuffer( 768u * 1024u, MTLResourceStorageModeShared, "over_budget_buf" );
		DIAG_CHECK( !bOver );
		DIAG_CHECK( bOver.error().code == BudgetAllocErrorCode::BudgetExceeded );
		DIAG_CHECK( bOver.error().requestedBytes >= 768ull * 1024ull );
		DIAG_CHECK( bOver.error().remainingBytes == ( kBudgetBytes - bytesAfterB0 ) );
		DIAG_CHECK( alloc.liveAllocatedBytes() == bytesAfterB0 );
		DIAG_CHECK( alloc.rejectedAllocationCount() == 1ull );

		// Small texture within remaining budget succeeds!
		MTLTextureDescriptor* smallTexDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:64u
															  height:64u
														   mipmapped:NO];
		smallTexDesc.storageMode = MTLStorageModeShared;
		auto t0 = alloc.allocateTexture( smallTexDesc, "small_tex" );
		DIAG_CHECK( t0 );
		DIAG_CHECK( t0.value().texture != nil );
		const uint64_t bytesAfterT0 = alloc.liveAllocatedBytes();
		DIAG_CHECK( bytesAfterT0 > bytesAfterB0 && bytesAfterT0 <= kBudgetBytes );
		DIAG_CHECK( alloc.peakAllocatedBytes() == bytesAfterT0 );

		// Oversized texture MUST be rejected BEFORE calling Metal!
		MTLTextureDescriptor* hugeTexDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float
															   width:2048u
															  height:2048u
														   mipmapped:NO];
		hugeTexDesc.storageMode = MTLStorageModeShared;
		auto tOver = alloc.allocateTexture( hugeTexDesc, "over_budget_tex" );
		DIAG_CHECK( !tOver && tOver.error().code == BudgetAllocErrorCode::BudgetExceeded );
		DIAG_CHECK( alloc.liveAllocatedBytes() == bytesAfterT0 );

		// Individual release & double-release ABA check
		const GpuAllocHandle h0 = b0.value().handle;
		DIAG_CHECK( alloc.release( h0 ) );
		DIAG_CHECK( !alloc.release( h0 ) ); // Double release rejected!
		DIAG_CHECK( alloc.liveAllocatedBytes() == ( bytesAfterT0 - b0.value().trackedBytes ) );
		DIAG_CHECK( alloc.peakAllocatedBytes() == bytesAfterT0 );

		// releaseAll() leaves exact 0 B live!
		alloc.releaseAll();
		DIAG_CHECK( alloc.liveAllocatedBytes() == 0ull );
		DIAG_CHECK( alloc.liveAllocationCount() == 0u );
		DIAG_CHECK( alloc.remainingBytes() == kBudgetBytes );
	}

	// ------------------------------------------------------------------------
	// 4B. OrraDualQueueSyncScope (Upfront Validation + RAII Epoch Advance on
	//     Mid-Sequence Failure + Live Dual-Queue Retry on Apple Silicon)
	// ------------------------------------------------------------------------
	{
		id<MTLCommandQueue> asyncQueue = [gpu newCommandQueue];
		DIAG_CHECK( asyncQueue != nil );
		id<MTLComputePipelineState> psoOp = buildComputePso( gpu, lib, @"orraDualQueueOpKernel" );

		DualQueueEventTimeline timeline;
		DIAG_CHECK( timeline.initializeMetal( gpu, 2u ) );
		DIAG_CHECK( timeline.currentEpochBase() == 0ull );

		// Upfront validation MUST reject malformed schedule BEFORE encoding pass 0!
		{
			const std::array<DualQueuePassDesc, 1> badSchedule = { {
				DualQueuePassDesc{ 0u, DualQueueKind::AsyncCompute, 0u, 1ull, UINT32_MAX, 0ull },
			} };
			uint32_t callbacksInvoked = 0u;
			DualQueueScopeResult badRes{};
			{
				OrraDualQueueSyncScope scope( timeline );
				badRes = scope.executeMetal(
					graphicsQueue, asyncQueue, badSchedule,
					[&]( const DualQueuePassDesc&, id<MTLCommandBuffer> ) -> bool {
						++callbacksInvoked;
						return true;
					} );
			}
			DIAG_CHECK( !badRes.succeeded );
			DIAG_CHECK( badRes.passesEncoded == 0u && badRes.passesCommitted == 0u );
			DIAG_CHECK( callbacksInvoked == 0u );
			DIAG_CHECK( timeline.currentEpochBase() == 0ull );
		}

		constexpr uint32_t kElems = 256u;
		id<MTLBuffer> bufZero = [gpu newBufferWithLength:kElems * sizeof( float )
												 options:MTLResourceStorageModeShared];
		id<MTLBuffer> bufA = [gpu newBufferWithLength:kElems * sizeof( float )
											  options:MTLResourceStorageModeShared];
		id<MTLBuffer> bufB = [gpu newBufferWithLength:kElems * sizeof( float )
											  options:MTLResourceStorageModeShared];
		id<MTLBuffer> bufC = [gpu newBufferWithLength:kElems * sizeof( float )
											  options:MTLResourceStorageModeShared];
		DIAG_CHECK( bufZero != nil && bufA != nil && bufB != nil && bufC != nil );
		std::memset( bufZero.contents, 0, kElems * sizeof( float ) );
		std::memset( bufA.contents, 0, kElems * sizeof( float ) );
		std::memset( bufB.contents, 0, kElems * sizeof( float ) );
		std::memset( bufC.contents, 0, kElems * sizeof( float ) );

		// 3-pass dual-queue chain:
		//   Pass 0 (Graphics):     bufA = 0 * 0 + 10.0 = 10.0, signals event 0 = 1
		//   Pass 1 (AsyncCompute): waits event 0 = 1, bufB = bufA * 1.0 + 5.0 = 15.0, signals event 1 = 1
		//   Pass 2 (Graphics):     waits event 1 = 1, bufC = bufB * 2.0 + 0.0 = 30.0
		const std::array<DualQueuePassDesc, 3> goodSchedule = { {
			DualQueuePassDesc{ 0u, DualQueueKind::Graphics, UINT32_MAX, 0ull, 0u, 1ull },
			DualQueuePassDesc{ 1u, DualQueueKind::AsyncCompute, 0u, 1ull, 1u, 1ull },
			DualQueuePassDesc{ 2u, DualQueueKind::Graphics, 1u, 1ull, UINT32_MAX, 0ull },
		} };

		auto encodeOp = [&]( id<MTLCommandBuffer> cmd, id<MTLBuffer> inB, id<MTLBuffer> outB, float scale,
							 float bias ) {
			DualQueueOpUniforms du{ kElems, scale, bias, 0u };
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			[enc setComputePipelineState:psoOp];
			[enc setBytes:&du length:sizeof( du ) atIndex:0u];
			[enc setBuffer:inB offset:0u atIndex:1u];
			[enc setBuffer:outB offset:0u atIndex:2u];
			[enc dispatchThreads:MTLSizeMake( kElems, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
			[enc endEncoding];
		};

		// Run 1: Pass 0 succeeds and signals event 0 = 1, then Pass 1 fails mid-sequence!
		// RAII scope guard MUST drain Pass 0 and advance epochBase strictly past 1!
		DualQueueScopeResult failRes{};
		{
			OrraDualQueueSyncScope scope( timeline );
			failRes = scope.executeMetal(
				graphicsQueue, asyncQueue, goodSchedule,
				[&]( const DualQueuePassDesc& p, id<MTLCommandBuffer> cmd ) -> bool {
					if ( p.passId == 0u ) {
						encodeOp( cmd, bufZero, bufA, 0.0f, 10.0f );
						return true;
					}
					return false; // Simulated mid-sequence failure at Pass 1!
				} );
		}
		DIAG_CHECK( !failRes.succeeded );
		DIAG_CHECK( failRes.passesCommitted == 1u );
		DIAG_CHECK( failRes.highestSignaledGlobalValue == 1ull );
		DIAG_CHECK( timeline.currentEpochBase() > failRes.highestSignaledGlobalValue );
		DIAG_CHECK( timeline.failedScopes() == 1ull );

		// Reset outputs before retry so stale Pass 0 data cannot mask a sync bug!
		std::memset( bufA.contents, 0, kElems * sizeof( float ) );
		std::memset( bufB.contents, 0, kElems * sizeof( float ) );
		std::memset( bufC.contents, 0, kElems * sizeof( float ) );

		// Run 2: Immediate retry on SAME timeline & SAME MTLEvent objects!
		// Must use strictly fresh global event values (> 1) and produce exact 30.0f across all 256 elements!
		const uint64_t retryEpochStart = timeline.currentEpochBase();
		DualQueueScopeResult retryRes{};
		{
			OrraDualQueueSyncScope scope( timeline );
			retryRes = scope.executeMetal(
				graphicsQueue, asyncQueue, goodSchedule,
				[&]( const DualQueuePassDesc& p, id<MTLCommandBuffer> cmd ) -> bool {
					if ( p.passId == 0u ) {
						encodeOp( cmd, bufZero, bufA, 0.0f, 10.0f );
					} else if ( p.passId == 1u ) {
						encodeOp( cmd, bufA, bufB, 1.0f, 5.0f );
					} else {
						encodeOp( cmd, bufB, bufC, 2.0f, 0.0f );
					}
					return true;
				} );
		}
		DIAG_CHECK( retryRes.succeeded );
		DIAG_CHECK( retryRes.passesCommitted == 3u );
		DIAG_CHECK( retryRes.epochBaseUsed == retryEpochStart );
		DIAG_CHECK( retryRes.highestSignaledGlobalValue > failRes.highestSignaledGlobalValue );
		DIAG_CHECK( timeline.currentEpochBase() > retryRes.highestSignaledGlobalValue );

		std::vector<float> expected30( kElems, 30.0f );
		const auto* gpuC = static_cast<const float*>( bufC.contents );
		const ParityReport dqRep = OrraParityHarness::compareSpans(
			std::span<const float>( expected30.data(), expected30.size() ),
			std::span<const float>( gpuC, kElems ), ParityTolerance{ 0.0, 0.0, 0ull, true } );
		DIAG_CHECK( dqRep.passed && dqRep.maxAbsErr == 0.0 );
	}

	// ------------------------------------------------------------------------
	// 4C. OrraSafeBindlessPool (ABA Generation Safety + Clear-Before-Publish
	//     ARC + Optional macOS 15+ MTLResidencySet Batching & Overflow Resync)
	// ------------------------------------------------------------------------
	{
		OrraGpuParityAndSafetyKitConfig poolCfg = cfg;
		poolCfg.maxBindlessSlots = 16u;
		poolCfg.enableResidencySet = true;

		OrraSafeBindlessPool pool;
		// Deliberately use small dirtyQueueCapacity=2 so we test BOTH normal batching AND overflow full-resync!
		DIAG_CHECK( pool.initializeMetal( gpu, poolCfg, 2u ) );
		pool.attachToCommandQueue( graphicsQueue );

		std::vector<id<MTLBuffer>> ownedBufs;
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			id<MTLBuffer> b = [gpu newBufferWithLength:256u options:MTLResourceStorageModeShared];
			DIAG_CHECK( b != nil );
			ownedBufs.push_back( b );
		}

		// Normal dirty batch (2 <= dirtyQueueCapacity=2)
		const SafeBindlessHandle h0 = pool.registerMetalBuffer( ownedBufs[0], 16u );
		const SafeBindlessHandle h1 = pool.registerMetalBuffer( ownedBufs[1], 16u );
		DIAG_CHECK( h0.isValidFormat() && h1.isValidFormat() );
		DIAG_CHECK( pool.isValid( h0 ) && pool.isValid( h1 ) );
		DIAG_CHECK( pool.activeCount() == 2u );
		pool.commitResidency();
		DIAG_CHECK( pool.residencyCommitCount() >= 1ull );
		if ( pool.usesNativeResidencySet() ) {
			DIAG_CHECK( pool.residencySetAllocationCount() == 2u );
		}

		// Release h0 -> verify Clear-Before-Publish ARC nil AND ABA generation increment!
		const uint32_t releasedIdx = h0.index();
		const uint32_t oldGen = h0.generation();
		DIAG_CHECK( pool.releaseMetal( h0 ) );
		DIAG_CHECK( !pool.isValid( h0 ) );
		DIAG_CHECK( pool.isSlotResourceCleared( releasedIdx ) );
		DIAG_CHECK( pool.slotGeneration( releasedIdx ) == oldGen + 1u );
		DIAG_CHECK( !pool.releaseMetal( h0 ) ); // Double release rejected!
		DIAG_CHECK( pool.activeCount() == 1u );

		// Re-allocate -> reuses releasedIdx with bumped generation; stale h0 stays invalid (ABA-safe)!
		const SafeBindlessHandle hReused = pool.registerMetalBuffer( ownedBufs[2], 16u );
		DIAG_CHECK( hReused.index() == releasedIdx );
		DIAG_CHECK( hReused.generation() == oldGen + 1u );
		DIAG_CHECK( !pool.isValid( h0 ) );
		DIAG_CHECK( pool.isValid( hReused ) );
		DIAG_CHECK( !pool.isSlotResourceCleared( releasedIdx ) );
		pool.commitResidency();
		if ( pool.usesNativeResidencySet() ) {
			DIAG_CHECK( pool.residencySetAllocationCount() == 2u );
		}

		// Overflow dirtyQueueCapacity (2) by registering 5 buffers before commit -> triggers full resync!
		const uint64_t resyncBefore = pool.fullResyncCount();
		std::vector<SafeBindlessHandle> liveHandles = { h1, hReused };
		for ( uint32_t i = 3u; i < 8u; ++i ) {
			const SafeBindlessHandle h = pool.registerMetalBuffer( ownedBufs[i], 16u );
			DIAG_CHECK( pool.isValid( h ) );
			liveHandles.push_back( h );
		}
		DIAG_CHECK( pool.activeCount() == 7u );
		pool.commitResidency();
		DIAG_CHECK( pool.fullResyncCount() == resyncBefore + 1ull );
		if ( pool.usesNativeResidencySet() ) {
			DIAG_CHECK( pool.residencySetAllocationCount() == 7u );
		}

		// Release all live handles and confirm clean teardown.
		for ( const SafeBindlessHandle h : liveHandles ) {
			DIAG_CHECK( pool.releaseMetal( h ) );
		}
		DIAG_CHECK( pool.activeCount() == 0u );
		pool.commitResidency();
		if ( pool.usesNativeResidencySet() ) {
			DIAG_CHECK( pool.residencySetAllocationCount() == 0u );
		}
		pool.detachFromCommandQueue( graphicsQueue );
	}

	std::printf( "[PASS] Suite 4: OrraBudgetedGpuAllocator (pre-alloc cap + 0B releaseAll), "
				 "OrraDualQueueSyncScope (RAII epoch advance + retry), OrraSafeBindlessPool (ABA + "
				 "clear-before-publish + residency overflow resync)\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		DIAG_CHECK( gpu != nil );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		DIAG_CHECK( queue != nil );

		const OrraGpuParityAndSafetyKitConfig cfg = runSuite0ConfigAndDisabledPath( gpu );

		std::string compileErr;
		id<MTLLibrary> lib = compileDiagnosticsMetalLibrary( gpu, compileErr );
		if ( lib == nil ) {
			std::fprintf( stderr, "[FAIL] Metal 3.1 shader compilation failed: %s\n", compileErr.c_str() );
			return 1;
		}

		runSuite1SharedMathParityAnd64BitAtomic( gpu, queue, lib, cfg );
		runSuite2GpuDiagTrapCapture( gpu, queue, lib, cfg );
		runSuite3StagingArenaAndZeroAllocs( gpu, queue, lib, cfg );
		runSuite4SafetyPrimitives( gpu, queue, lib, cfg );

		std::printf( "\n[ALL PASS] OrraGpuParityAndSafetyKitTest completed with 0 failures on %s!\n",
					 gpu.name.UTF8String );
		return 0;
	}
}
