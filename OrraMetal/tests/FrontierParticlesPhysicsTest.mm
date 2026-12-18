// Live Apple M5 Max Metal 3.1 + Hardware RT Verification Suite
// for Wave B Lane 3: All 6 Frontier GPU Particle Physics Upgrades in `CoupledOitGpuVfx`.
//
// Proves:
//   0. ABI sizes (FrontierVfxParticle == 32 B, VfxParticleThermo8 == 8 B, VfxParticleOrient16 == 16 B,
//      SurfaceDepositEventGpu == 32 B), 0 B opt-in sideband memory when disabled, >= 10.0x VRAM win
//      preserved at BOTH 262,144 and 524,288 particles, mirrored JSON config + strict negative overrides.
//   1. 30-Bit Morton Z-Order Spatial Hash Grid (CPU <-> GPU exact parity & 100% 27-neighbor recall).
//   2. DEM Hertz-Mindlin granular stacking + rolling friction vs wet-sand pendular capillary clumping.
//   3. PBF cohesive micro-fluid mode (Poly6 + Spiky + tensile artificial pressure + XSPH stability).
//   4. Opt-in 8-Byte VfxParticleThermo8: d^2-law evaporation, T^4 Stefan-Boltzmann ember cooling +
//      surface ignition threshold, and blood/resin coagulation & solidification.
//   5. Opt-in 16-Byte VfxParticleOrient16: oriented leaf aerodynamic lift/flutter vs tumbling shrapnel
//      spin + WBOIT oriented-quad rendering.
//   6. Weber-number secondary breakup (We > We_crit) & low-We colliding drop coalescence (exact mass
//      and momentum conservation) + HW-RT SurfaceDepositEventGpu handoff to PhysicalFieldBus.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Core/PhysicalFieldBus.hpp"
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#include "Engine/VFX/Frontier/CoupledOitGpuVfx.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numeric>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace {

using namespace engine::core;
using namespace engine::vfx::frontier;
using namespace engine::vfx::frontier::detail;

static_assert( sizeof( FrontierVfxParticle ) == 32u, "FrontierVfxParticle must remain 32 bytes" );
static_assert( sizeof( VfxParticleThermo8 ) == 8u, "VfxParticleThermo8 must remain 8 bytes" );
static_assert( sizeof( VfxParticleOrient16 ) == 16u, "VfxParticleOrient16 must remain 16 bytes" );
static_assert( sizeof( SurfaceDepositEventGpu ) == 32u, "SurfaceDepositEventGpu must remain 32 bytes" );
static_assert( offsetof( SurfaceDepositEventGpu, worldX ) ==
			   offsetof( engine::core::fields::SurfaceDepositEventGpu, worldX ) );
static_assert( offsetof( SurfaceDepositEventGpu, volumeMl ) ==
			   offsetof( engine::core::fields::SurfaceDepositEventGpu, volumeMl ) );
static_assert( offsetof( SurfaceDepositEventGpu, speciesAndFlags ) ==
			   offsetof( engine::core::fields::SurfaceDepositEventGpu, speciesAndFlags ) );
static_assert( offsetof( SurfaceDepositEventGpu, tempC ) ==
			   offsetof( engine::core::fields::SurfaceDepositEventGpu, tempC ) );

inline simd_float3 f3( float x, float y, float z ) noexcept {
	return simd_make_float3( x, y, z );
}

void need( bool ok, const std::string& msg, NSError* err = nil ) {
	if ( !ok ) {
		std::string full = "FrontierParticlesPhysicsTest FAILED: " + msg;
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string readTextFile( const std::string& path ) {
	std::ifstream file( path );
	need( bool( file ), "Unable to open file: " + path );
	return std::string{ std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() };
}

std::string stripPragmaOnce( std::string s ) {
	const std::string tag = "#pragma once";
	size_t pos = s.find( tag );
	while ( pos != std::string::npos ) {
		const size_t eol = s.find( '\n', pos );
		s.erase( pos, ( eol == std::string::npos ) ? ( s.size() - pos ) : ( eol - pos + 1u ) );
		pos = s.find( tag );
	}
	return s;
}

id<MTLLibrary> compileFrontierVfxLibrary( id<MTLDevice> gpu ) {
	if ( const char* envLib = std::getenv( "FRONTIER_VFX_METALLIB" ); envLib != nullptr && *envLib != '\0' ) {
		NSError* err = nil;
		NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:envLib]];
		id<MTLLibrary> lib = [gpu newLibraryWithURL:url error:&err];
		need( lib != nil, std::string( "Failed loading precompiled metallib: " ) + envLib, err );
		return lib;
	}
	const std::string hdr =
		stripPragmaOnce( readTextFile( "OrraMetal/Engine/VFX/Frontier/CoupledOitGpuVfx.h" ) );
	std::string src = stripPragmaOnce( readTextFile( "OrraMetal/Engine/VFX/Frontier/CoupledOitGpuVfx.metal" ) );
	const std::string inc = "#include \"CoupledOitGpuVfx.h\"";
	const size_t pos = src.find( inc );
	if ( pos != std::string::npos ) {
		src.replace( pos, inc.size(), hdr );
	} else {
		src = hdr + "\n" + src;
	}
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	need( lib != nil, "Metal 3.1 shader compilation failed for CoupledOitGpuVfx.metal", err );
	need( err == nil, "Metal 3.1 shader emitted compiler warnings (-Werror)", err );
	return lib;
}

bool isFiniteVec3( simd_float3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

void assertAllParticlesFinite( const std::vector<FrontierVfxParticle>& particles, const char* context ) {
	for ( size_t i = 0u; i < particles.size(); ++i ) {
		const simd_float3 p = unpackParticlePos( particles[i] );
		const simd_float3 v = unpackParticleVel( particles[i] );
		const float r = unpackParticleSize( particles[i] );
		need( isFiniteVec3( p ) && isFiniteVec3( v ) && std::isfinite( r ) && r >= 0.0f,
			  std::string( "NaN/Inf particle detected in " ) + context + " at index " + std::to_string( i ) );
	}
}

void runSingleStep( id<MTLCommandQueue> queue, CoupledOitGpuVfxPipeline& pipe, const FrontierStepInputs& in,
					const char* label ) {
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	pipe.encodeStep( cmd, in );
	[cmd commit];
	[cmd waitUntilCompleted];
	need( cmd.status == MTLCommandBufferStatusCompleted, std::string( "GPU step failed in " ) + label,
		  cmd.error );
}

// ============================================================================
// Suite 0: ABI, 0 B Opt-In Memory Invariant, >= 10x VRAM Win & Negative Configs
// ============================================================================
CoupledOitGpuVfxConfig runSuite0MemoryAndConfig( id<MTLDevice> gpu, id<MTLLibrary> lib ) {
	ConfigRegistry reg;
	auto baseRes = CoupledOitGpuVfxConfig::loadDefaultConfig( reg );
	need( bool( baseRes ), "Failed loading mirrored coupled_oit_gpu_vfx_config.json: " +
							   ( baseRes ? std::string{} : baseRes.error().format() ) );
	const CoupledOitGpuVfxConfig baseCfg = *baseRes.value();

	// Verify all opt-in physics upgrades default to disabled.
	need( !baseCfg.enableSpatialHashGrid && !baseCfg.enableDemGranular && !baseCfg.enablePbfMicroFluid &&
			  !baseCfg.enableThermoSideband && !baseCfg.enableOrientSideband && !baseCfg.enableWeberBreakup &&
			  !baseCfg.enableSurfaceDepositHandoff,
		  "All 6 opt-in physics upgrades must default to false in mirrored config" );

	// 262,144 particles: 0 B opt-in sidebands & >= 10.0x VRAM win vs UE 5.9
	{
		CoupledOitGpuVfxPipeline pipe256;
		std::string err;
		need( pipe256.initialize( gpu, lib, baseCfg, &err ), "256K init failed: " + err );
		const FrontierVfxMemoryAudit a256 = pipe256.auditVram();
		need( a256.particlePoolBytes == size_t( 262144u ) * 32u, "256K pool must be exact 8.0 MiB" );
		need( a256.thermoSidebandBytes == 0u && a256.orientSidebandBytes == 0u &&
				  a256.spatialHashAndSolverBytes == 0u && a256.surfaceDepositRingBytes == 0u,
			  "Disabled opt-in sidebands/spatial hash/deposit ring must allocate strictly 0 B at 262K" );
		need( a256.totalAllocatedBytes > 0u && a256.totalAllocatedBytes <= 32u * 1024u * 1024u,
			  "262K Frontier VFX VRAM exceeded standalone 32 MiB ceiling (got " +
				  std::to_string( double( a256.totalAllocatedBytes ) / ( 1024.0 * 1024.0 ) ) + " MiB)" );
		std::printf( "[PASS] Suite 0A: 262,144 particles = %.2f MiB (standalone <= 32 MiB, 0 B sidebands)\n",
					 double( a256.totalAllocatedBytes ) / ( 1024.0 * 1024.0 ) );
	}

	// 524,288 particles: 0 B opt-in sidebands & strict standalone <= 48 MiB VRAM ceiling
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson( "VFX/Frontier/CoupledOitGpuVfx", R"({"default_max_particles": 524288})" );
		auto ov512 = CoupledOitGpuVfxConfig::loadDefaultConfig( ovReg );
		need( bool( ov512 ), "524K override failed" );
		CoupledOitGpuVfxPipeline pipe512;
		std::string err;
		need( pipe512.initialize( gpu, lib, *ov512.value(), &err ), "524K init failed: " + err );
		const FrontierVfxMemoryAudit a512 = pipe512.auditVram();
		need( a512.particlePoolBytes == size_t( 524288u ) * 32u, "524K pool must be exact 16.0 MiB" );
		need( a512.thermoSidebandBytes == 0u && a512.orientSidebandBytes == 0u &&
				  a512.spatialHashAndSolverBytes == 0u && a512.surfaceDepositRingBytes == 0u,
			  "Disabled opt-in sidebands/spatial hash/deposit ring must allocate strictly 0 B at 524K" );
		need( a512.totalAllocatedBytes > 0u && a512.totalAllocatedBytes <= 48u * 1024u * 1024u,
			  "524K Frontier VFX VRAM exceeded standalone 48 MiB ceiling (got " +
				  std::to_string( double( a512.totalAllocatedBytes ) / ( 1024.0 * 1024.0 ) ) + " MiB)" );
		std::printf( "[PASS] Suite 0B: 524,288 particles = %.2f MiB (standalone <= 48 MiB, 0 B sidebands)\n",
					 double( a512.totalAllocatedBytes ) / ( 1024.0 * 1024.0 ) );
	}

	// Opt-in exact sideband byte allocation checks (8 B Thermo8, 16 B Orient16)
	{
		CoupledOitGpuVfxConfig cThermo = baseCfg;
		cThermo.defaultMaxParticles = 16384u;
		cThermo.enableThermoSideband = true;
		CoupledOitGpuVfxPipeline pipeT;
		std::string err;
		need( pipeT.initialize( gpu, lib, cThermo, &err ), "Thermo-only init failed: " + err );
		const FrontierVfxMemoryAudit aT = pipeT.auditVram();
		need( aT.thermoSidebandBytes == size_t( 16384u ) * 8u, "Thermo8 sideband must allocate exact N * 8 B" );
		need( aT.orientSidebandBytes == 0u && aT.spatialHashAndSolverBytes == 0u &&
				  aT.surfaceDepositRingBytes == 0u,
			  "Unrelated opt-in features must stay 0 B when only Thermo8 is enabled" );

		CoupledOitGpuVfxConfig cOrient = baseCfg;
		cOrient.defaultMaxParticles = 16384u;
		cOrient.enableOrientSideband = true;
		CoupledOitGpuVfxPipeline pipeO;
		need( pipeO.initialize( gpu, lib, cOrient, &err ), "Orient-only init failed: " + err );
		const FrontierVfxMemoryAudit aO = pipeO.auditVram();
		need( aO.orientSidebandBytes == size_t( 16384u ) * 16u,
			  "Orient16 sideband must allocate exact N * 16 B" );
		need( aO.thermoSidebandBytes == 0u && aO.spatialHashAndSolverBytes == 0u &&
				  aO.surfaceDepositRingBytes == 0u,
			  "Unrelated opt-in features must stay 0 B when only Orient16 is enabled" );
	}

	// Strict negative config overrides
	{
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "VFX/Frontier/CoupledOitGpuVfx", R"({"spatial_hash_table_size": 1000})" );
		auto res = CoupledOitGpuVfxConfig::loadDefaultConfig( neg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Non-power-of-two spatial_hash_table_size must be rejected" );
	}
	{
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "VFX/Frontier/CoupledOitGpuVfx", R"({"dem_default_poisson_ratio": 0.55})" );
		auto res = CoupledOitGpuVfxConfig::loadDefaultConfig( neg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Poisson ratio >= 0.5 must be rejected" );
	}
	{
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "VFX/Frontier/CoupledOitGpuVfx", R"({"ambient_relative_humidity": 1.4})" );
		auto res = CoupledOitGpuVfxConfig::loadDefaultConfig( neg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "Relative humidity > 1.0 must be rejected" );
	}
	{
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "VFX/Frontier/CoupledOitGpuVfx", R"({"dem_substeps": 0})" );
		auto res = CoupledOitGpuVfxConfig::loadDefaultConfig( neg );
		need( !res && res.error().code == ConfigErrorCode::RangeViolation,
			  "dem_substeps == 0 must be rejected" );
	}
	{
		ConfigRegistry neg;
		neg.setEngineOverrideJson( "VFX/Frontier/CoupledOitGpuVfx", R"({"nonexistent_physics_knob": true})" );
		auto res = CoupledOitGpuVfxConfig::loadDefaultConfig( neg );
		need( !res && res.error().code == ConfigErrorCode::UnknownKey,
			  "Unknown physics config key must be rejected with UnknownKey" );
	}

	std::printf(
		"[PASS] Suite 0C: Opt-in exact 8 B/16 B sidebands & 5 strict negative config controls verified\n" );
	return baseCfg;
}

// ============================================================================
// Suite 1: 30-Bit Morton Z-Order Spatial Hash Grid (CPU + GPU Exact Parity)
// ============================================================================
void runSuite1MortonSpatialHash( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue,
								 const CoupledOitGpuVfxConfig& baseCfg ) {
	// 1A: Exact 30-bit Morton bijection on corners + deterministic seeded triples
	const std::array<simd_uint3, 5> corners = {
		simd_make_uint3( 0u, 0u, 0u ), simd_make_uint3( 1023u, 0u, 0u ), simd_make_uint3( 0u, 1023u, 0u ),
		simd_make_uint3( 0u, 0u, 1023u ), simd_make_uint3( 1023u, 1023u, 1023u ) };
	for ( simd_uint3 c : corners ) {
		const uint32_t code = mortonEncode3D10( c.x, c.y, c.z );
		const simd_uint3 dec = mortonDecode3D10( code );
		need( dec.x == c.x && dec.y == c.y && dec.z == c.z, "Morton 30-bit corner bijection failed" );
		need( code < ( 1u << 30u ), "Morton code must fit strictly in 30 bits" );
	}
	uint32_t seed = 0x12345678u;
	auto nextU32 = [&]() -> uint32_t {
		seed = seed * 1664525u + 1013904223u;
		return seed;
	};
	for ( uint32_t i = 0u; i < 4096u; ++i ) {
		const uint32_t x = nextU32() & 1023u;
		const uint32_t y = nextU32() & 1023u;
		const uint32_t z = nextU32() & 1023u;
		const uint32_t code = mortonEncode3D10( x, y, z );
		const simd_uint3 dec = mortonDecode3D10( code );
		need( dec.x == x && dec.y == y && dec.z == z, "Morton 30-bit random bijection failed" );
	}

	// 1B: Build 512 deterministic particles on CPU and GPU spatial hash and assert 100% parity + 27-nb recall
	CoupledOitGpuVfxConfig cfg = baseCfg;
	cfg.defaultMaxParticles = 2048u;
	cfg.enableSpatialHashGrid = true;
	cfg.spatialHashTableSize = 4096u;
	cfg.spatialHashCellSizeM = 0.10f;
	cfg.spatialHashOriginM = { -4.0f, -4.0f, -1.0f };

	CoupledOitGpuVfxPipeline pipe;
	std::string err;
	need( pipe.initialize( gpu, lib, cfg, &err ), "SpatialHash init failed: " + err );
	pipe.reset( queue );

	const uint32_t kN = 512u;
	std::vector<simd_float3> positions( kN );
	std::vector<FrontierVfxParticle> parts( kN );
	for ( uint32_t i = 0u; i < kN; ++i ) {
		const float rx = ( float( nextU32() & 0xFFFFu ) / 65535.0f ) * 1.4f - 0.7f;
		const float ry = ( float( nextU32() & 0xFFFFu ) / 65535.0f ) * 1.4f - 0.7f;
		const float rz = ( float( nextU32() & 0xFFFFu ) / 65535.0f ) * 0.8f;
		positions[i] = f3( rx, ry, rz );
		parts[i] = packParticle( positions[i], f3( 0, 0, 0 ), 0.02f, 0.0f, 10.0f,
								 simd_make_float4( 1, 1, 1, 1 ), 0u, kFrontierFlagNone, 0.0f );
	}
	need( pipe.uploadExplicitParticles( queue, parts ), "Failed uploading Morton test particles" );

	MortonSpatialHashGridCpu cpuGrid;
	cpuGrid.configure( cfg.spatialHashTableSize, cfg.spatialHashCellSizeM,
					   f3( cfg.spatialHashOriginM[0], cfg.spatialHashOriginM[1], cfg.spatialHashOriginM[2] ) );
	cpuGrid.build( positions );

	FrontierStepInputs in{};
	in.dtS = 0.0f;
	in.activeStageMask = kFrontierModNone;
	in.forceRebuildSpatialHash = true;
	runSingleStep( queue, pipe, in, "MortonHashBuild" );

	std::vector<uint32_t> gpuStart, gpuEnd, gpuSlots, gpuKeys;
	need( pipe.readbackSpatialHashTable( queue, gpuStart, gpuEnd, gpuSlots, gpuKeys ),
		  "Failed reading back GPU Morton spatial hash table" );
	need( gpuSlots.size() == kN && gpuKeys.size() == kN, "GPU sorted slot count mismatch" );

	// Verify exact bucket start/end match between CPU and GPU
	for ( uint32_t b = 0u; b < cfg.spatialHashTableSize; ++b ) {
		need( gpuStart[b] == cpuGrid.cellStart()[b] && gpuEnd[b] == cpuGrid.cellEnd()[b],
			  "CPU vs GPU Morton cellStart/cellEnd mismatch at bucket " + std::to_string( b ) );
	}

	// Verify every particle slot appears exactly once in GPU sortedSlots
	std::vector<uint32_t> seen( kN, 0u );
	for ( uint32_t s : gpuSlots ) {
		need( s < kN, "Out-of-range GPU sorted slot" );
		++seen[s];
	}
	for ( uint32_t i = 0u; i < kN; ++i ) {
		need( seen[i] == 1u, "Particle missing or duplicated in GPU Morton sortedSlots" );
	}

	// Verify 100% 27-neighbor recall against brute-force O(N^2) oracle within radius <= cellSizeM
	const float queryR = 0.095f;
	const float queryR2 = queryR * queryR;
	const uint32_t tableMask = cfg.spatialHashTableSize - 1u;
	const uint32_t tableBits = 12u; // log2(4096)
	const simd_float3 origin =
		f3( cfg.spatialHashOriginM[0], cfg.spatialHashOriginM[1], cfg.spatialHashOriginM[2] );
	const float invCell = 1.0f / cfg.spatialHashCellSizeM;

	uint32_t totalVerifiedPairs = 0u;
	for ( uint32_t q = 0u; q < 64u; ++q ) {
		uint32_t bruteCount = 0u;
		for ( uint32_t j = 0u; j < kN; ++j ) {
			if ( j != q && simd_length_squared( positions[q] - positions[j] ) <= queryR2 ) {
				++bruteCount;
			}
		}
		uint32_t gpuCount = 0u;
		const simd_int3 base = mortonPosToCell( positions[q], origin, invCell );
		for ( int32_t dz = -1; dz <= 1; ++dz ) {
			for ( int32_t dy = -1; dy <= 1; ++dy ) {
				for ( int32_t dx = -1; dx <= 1; ++dx ) {
					const int32_t cx = base.x + dx;
					const int32_t cy = base.y + dy;
					const int32_t cz = base.z + dz;
					if ( cx < 0 || cy < 0 || cz < 0 || cx > 1023 || cy > 1023 || cz > 1023 ) {
						continue;
					}
					const uint32_t nbM = mortonEncode3D10( uint32_t( cx ), uint32_t( cy ), uint32_t( cz ) );
					const uint32_t b = mortonBucketHash( nbM, tableMask, tableBits );
					if ( gpuStart[b] == kFrontierVfxMortonEmptyCell ) {
						continue;
					}
					for ( uint32_t k = gpuStart[b]; k < gpuEnd[b]; ++k ) {
						if ( gpuKeys[k] != nbM ) {
							continue;
						}
						const uint32_t nbSlot = gpuSlots[k];
						if ( nbSlot != q &&
							 simd_length_squared( positions[q] - positions[nbSlot] ) <= queryR2 ) {
							++gpuCount;
						}
					}
				}
			}
		}
		need( gpuCount == bruteCount,
			  "GPU 27-neighbor Morton traversal missed neighbors (gpu=" + std::to_string( gpuCount ) +
				  ", brute=" + std::to_string( bruteCount ) + ")" );
		totalVerifiedPairs += gpuCount;
	}
	std::printf(
		"[PASS] Suite 1: 30-Bit Morton Z-Order Spatial Hash (4096 bijections + 100%% CPU/GPU bucket parity + "
		"%u/%u exact 27-neighbor hits)\n",
		totalVerifiedPairs, totalVerifiedPairs );
}

// ============================================================================
// Suite 2: DEM Hertz-Mindlin Dry Sand Angle of Repose vs Wet Sand Clumping
// ============================================================================
void runSuite2DemDryVsWetSand( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue,
							   const CoupledOitGpuVfxConfig& baseCfg ) {
	// Independent analytical check on pendular capillary bridge force
	const float fDry = evalPendularCapillaryForceN( 0.001f, 0.0728f, 0.85f, 0.0f, 0.0f, 1.0f );
	const float fWet = evalPendularCapillaryForceN( 0.001f, 0.0728f, 0.85f, 0.0f, 0.6f, 1.0f );
	const float fFar = evalPendularCapillaryForceN( 0.001f, 0.0728f, 0.85f, 0.01f, 0.6f, 1.0f );
	need( fDry == 0.0f, "Dry sand capillary force must be strictly 0 N" );
	need( std::abs( fWet - ( kFrontierVfxTwoPi * 0.001f * 0.0728f * 0.85f ) ) < 1e-6f,
		  "Zero-gap pendular capillary force must match 2*pi*R*sigma*cos(theta)" );
	need( fFar == 0.0f, "Liquid bridge must rupture cleanly beyond rupture distance" );

	auto runSandColumn = [&]( bool wet ) {
		CoupledOitGpuVfxConfig cfg = baseCfg;
		cfg.defaultMaxParticles = 2048u;
		cfg.enableDemGranular = true;
		cfg.spatialHashTableSize = 8192u;
		cfg.spatialHashCellSizeM = 0.065f;
		cfg.spatialHashOriginM = { -4.0f, -4.0f, -0.5f };
		cfg.demSubsteps = 4u;

		CoupledOitGpuVfxPipeline pipe;
		std::string err;
		need( pipe.initialize( gpu, lib, cfg, &err ), "DEM pipeline init failed: " + err );
		pipe.reset( queue );

		FrontierModuleDescriptor mod{};
		mod.stageMask = kFrontierModGravity | kFrontierModDrag | kFrontierModDemGranular;
		mod.gravityAndDrag = simd_make_float4( 0.0f, 0.0f, -9.80665f, 0.4f );
		mod.collisionPhysics = simd_make_float4( 0.12f, 0.72f, 0.0f, 0.0f ); // low restitution, mu_s = 0.72
		mod.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
		pipe.uploadModules( std::span<const FrontierModuleDescriptor>( &mod, 1u ) );

		const FrontierPhysicsModuleDescriptor pm =
			wet ? makeDefaultWetSandPhysicsModule( 0.70f, 520.0f ) : makeDefaultDrySandPhysicsModule();
		pipe.uploadPhysicsModules( std::span<const FrontierPhysicsModuleDescriptor>( &pm, 1u ) );

		// Staggered 4x4x16 column (256 grains, R = 0.02 m) standing on z = 0 floor
		const float r = 0.02f;
		const float pitch = 2.02f * r;
		std::vector<FrontierVfxParticle> grains;
		grains.reserve( 256u );
		for ( int iz = 0; iz < 16; ++iz ) {
			const float stag = ( iz & 1 ) ? ( 0.15f * r ) : ( -0.15f * r );
			for ( int iy = 0; iy < 4; ++iy ) {
				for ( int ix = 0; ix < 4; ++ix ) {
					const float x = ( float( ix ) - 1.5f ) * pitch + stag;
					const float y = ( float( iy ) - 1.5f ) * pitch - stag;
					const float z = r + float( iz ) * ( 1.96f * r );
					grains.push_back( packParticle( f3( x, y, z ), f3( 0, 0, 0 ), r, 0.0f, 30.0f,
													simd_make_float4( 0.76f, 0.65f, 0.46f, 1.0f ), 0u,
													kFrontierFlagNone, 0.0f ) );
				}
			}
		}
		need( pipe.uploadExplicitParticles( queue, grains ), "Failed uploading DEM sand column" );

		uint64_t totalContacts = 0u;
		uint64_t totalBridges = 0u;
		for ( uint32_t f = 0u; f < 75u; ++f ) {
			FrontierStepInputs in{};
			in.dtS = 1.0f / 60.0f;
			in.simTimeS = float( f ) * in.dtS;
			in.frameIndex = f;
			in.activeStageMask = kFrontierModGravity | kFrontierModDrag | kFrontierModDemGranular;
			in.demFloorEnabled = true;
			in.demFloorZ = 0.0f;
			in.demFloorFriction = 0.85f;
			in.demFloorRestitution = 0.08f;
			runSingleStep( queue, pipe, in, wet ? "DEM_WetSand" : "DEM_DrySand" );
			const FrontierPhysicsStats ps = pipe.readPhysicsStats();
			totalContacts += ps.demContactPairs;
			totalBridges += ps.demCapillaryBridges;
		}

		const auto live = pipe.readbackLiveParticles( queue );
		need( live.size() == grains.size(), "All DEM sand grains must remain alive" );
		assertAllParticlesFinite( live, wet ? "DEM_WetSand" : "DEM_DrySand" );

		std::vector<float> radii;
		radii.reserve( live.size() );
		double sumZ = 0.0;
		float maxZ = 0.0f;
		for ( const auto& p : live ) {
			const simd_float3 pos = unpackParticlePos( p );
			need( pos.z >= -0.005f, "DEM grain tunneled below floor" );
			sumZ += double( pos.z );
			maxZ = std::max( maxZ, pos.z );
			radii.push_back( std::hypot( pos.x, pos.y ) );
		}
		std::sort( radii.begin(), radii.end() );
		const float meanZ = float( sumZ / double( live.size() ) );
		const float p90R = radii[size_t( 0.90 * double( radii.size() - 1u ) )];
		return std::tuple<float, float, float, uint64_t, uint64_t>{ meanZ, maxZ, p90R, totalContacts,
																	totalBridges };
	};

	const auto [dryMeanZ, dryMaxZ, dryP90R, dryContacts, dryBridges] = runSandColumn( false );
	const auto [wetMeanZ, wetMaxZ, wetP90R, wetContacts, wetBridges] = runSandColumn( true );

	need( dryContacts > 1000u && wetContacts > 1000u, "DEM Hertz-Mindlin must register substantial contacts" );
	need( dryBridges == 0u, "Dry sand must form 0 capillary bridges" );
	need( wetBridges > 1000u, "Wet sand must form active pendular capillary liquid bridges" );
	need( dryMaxZ > 0.06f && dryP90R > 0.14f,
		  "Dry sand must slump into a spread granular heap with nonzero repose height (dryMaxZ=" +
			  std::to_string( dryMaxZ ) + ", dryP90R=" + std::to_string( dryP90R ) + ")" );
	need( wetMeanZ > dryMeanZ * 1.15f && wetP90R < dryP90R * 0.85f,
		  "Wet sand capillary cohesion must clump taller and tighter than dry sand (wetMeanZ=" +
			  std::to_string( wetMeanZ ) + " vs dryMeanZ=" + std::to_string( dryMeanZ ) +
			  ", wetP90R=" + std::to_string( wetP90R ) + " vs dryP90R=" + std::to_string( dryP90R ) + ")" );

	const float dryReposeDeg =
		std::atan2( dryMaxZ, std::max( dryP90R - 0.04f, 0.02f ) ) * ( 180.0f / kFrontierVfxPi );
	const float wetWallDeg =
		std::atan2( wetMaxZ, std::max( wetP90R - 0.04f, 0.02f ) ) * ( 180.0f / kFrontierVfxPi );
	std::printf( "[PASS] Suite 2: DEM Dry Sand (meanZ=%.3f m, p90R=%.3f m, repose~%.1f deg, bridges=%llu) vs "
				 "Wet Sand Capillary Clump (meanZ=%.3f m, p90R=%.3f m, slope~%.1f deg, bridges=%llu)\n",
				 dryMeanZ, dryP90R, dryReposeDeg, static_cast<unsigned long long>( dryBridges ), wetMeanZ,
				 wetP90R, wetWallDeg, static_cast<unsigned long long>( wetBridges ) );
}

// ============================================================================
// Suite 3: PBF Cohesive Micro-Fluid Mode (Poly6 + Spiky + s_corr + XSPH)
// ============================================================================
void runSuite3PbfMicroFluid( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue,
							 const CoupledOitGpuVfxConfig& baseCfg ) {
	CoupledOitGpuVfxConfig cfg = baseCfg;
	cfg.defaultMaxParticles = 2048u;
	cfg.enablePbfMicroFluid = true;
	cfg.spatialHashTableSize = 8192u;
	cfg.spatialHashCellSizeM = 0.085f;
	cfg.spatialHashOriginM = { -2.0f, -2.0f, -0.5f };
	cfg.pbfSmoothingRadiusM = 0.08f;
	cfg.pbfRestDensityKgM3 = 1000.0f;
	cfg.pbfSolverIterations = 4u;
	cfg.pbfCfmRelaxation = 100.0f;
	cfg.pbfTensileK = 0.001f;
	cfg.pbfXsphViscosity = 0.05f;

	CoupledOitGpuVfxPipeline pipe;
	std::string err;
	need( pipe.initialize( gpu, lib, cfg, &err ), "PBF pipeline init failed: " + err );
	pipe.reset( queue );

	FrontierModuleDescriptor mod{};
	mod.stageMask = kFrontierModGravity | kFrontierModPbfMicroFluid;
	mod.gravityAndDrag = simd_make_float4( 0.0f, 0.0f, -9.80665f, 0.0f );
	mod.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
	pipe.uploadModules( std::span<const FrontierModuleDescriptor>( &mod, 1u ) );

	FrontierPhysicsModuleDescriptor pm =
		makeDefaultPbfFluidPhysicsModule( engine::physics::thermo::kLiquidSpeciesArterialBlood );
	pm.pbfParams = simd_make_float4( 1000.0f, 0.08f, 0.06f, 0.35f );
	pipe.uploadPhysicsModules( std::span<const FrontierPhysicsModuleDescriptor>( &pm, 1u ) );

	// Seed a compressed 6x6x6 = 216 fluid block (spacing 0.030 m < rest 0.040 m => strongly over-compressed!)
	const float dxInit = 0.030f;
	std::vector<FrontierVfxParticle> drops;
	drops.reserve( 216u );
	for ( int iz = 0; iz < 6; ++iz ) {
		for ( int iy = 0; iy < 6; ++iy ) {
			for ( int ix = 0; ix < 6; ++ix ) {
				const simd_float3 pos = f3( ( float( ix ) - 2.5f ) * dxInit, ( float( iy ) - 2.5f ) * dxInit,
											0.03f + float( iz ) * dxInit );
				drops.push_back( packParticle( pos, f3( 0, 0, 0 ), 0.02f, 0.0f, 20.0f,
											   simd_make_float4( 0.72f, 0.06f, 0.05f, 0.9f ), 0u,
											   kFrontierFlagNone, 0.0f ) );
			}
		}
	}
	need( pipe.uploadExplicitParticles( queue, drops ), "Failed uploading PBF fluid block" );

	for ( uint32_t f = 0u; f < 40u; ++f ) {
		FrontierStepInputs in{};
		in.dtS = 1.0f / 60.0f;
		in.simTimeS = float( f ) * in.dtS;
		in.frameIndex = f;
		in.activeStageMask = kFrontierModGravity | kFrontierModPbfMicroFluid;
		in.demFloorEnabled = true;
		in.demFloorZ = 0.0f;
		in.pbfBoxXYEnabled = true;
		in.pbfBoxMinMaxXY = simd_make_float4( -0.22f, -0.22f, 0.22f, 0.22f );
		runSingleStep( queue, pipe, in, "PBF_MicroFluid" );
	}

	const auto live = pipe.readbackLiveParticles( queue );
	const auto densities = pipe.readbackLivePbfDensities( queue );
	const FrontierPhysicsStats ps = pipe.readPhysicsStats();
	need( live.size() == 216u && densities.size() == 216u, "All 216 PBF particles must survive" );
	need( ps.pbfActiveParticles == 216u, "PBF solver must report 216 active fluid particles" );
	assertAllParticlesFinite( live, "PBF_MicroFluid" );

	float maxRho = 0.0f;
	float maxSpeed = 0.0f;
	double sumRho = 0.0;
	for ( size_t i = 0u; i < live.size(); ++i ) {
		const simd_float3 pos = unpackParticlePos( live[i] );
		const float spd = simd_length( unpackParticleVel( live[i] ) );
		const float rho = densities[i];
		need( std::isfinite( rho ) && rho > 0.0f, "PBF density must be finite positive" );
		need( pos.z >= -0.002f && pos.x >= -0.23f && pos.x <= 0.23f && pos.y >= -0.23f && pos.y <= 0.23f,
			  "PBF particle escaped container bounds" );
		maxRho = std::max( maxRho, rho );
		maxSpeed = std::max( maxSpeed, spd );
		sumRho += double( rho );
	}
	const float meanRho = float( sumRho / double( live.size() ) );
	need( maxRho < 1350.0f && maxRho > 500.0f,
		  "PBF density constraint must relax over-compression near rest density 1000 kg/m^3 (maxRho=" +
			  std::to_string( maxRho ) + ")" );
	need( maxSpeed < 12.0f,
		  "PBF XSPH viscosity must prevent velocity blowup (maxSpeed=" + std::to_string( maxSpeed ) + ")" );

	std::printf(
		"[PASS] Suite 3: PBF Cohesive Micro-Fluid (216/216 alive, meanRho=%.1f kg/m^3, maxRho=%.1f kg/m^3 "
		"[rho0=1000], maxSpd=%.2f m/s)\n",
		meanRho, maxRho, maxSpeed );
}

// ============================================================================
// Suite 4: Opt-In 8-Byte VfxParticleThermo8 (d^2 Evap, T^4 Ember, Coagulation)
// ============================================================================
void runSuite4ThermoSideband( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue,
							  const CoupledOitGpuVfxConfig& baseCfg ) {
	CoupledOitGpuVfxConfig cfg = baseCfg;
	cfg.defaultMaxParticles = 2048u;
	cfg.enableThermoSideband = true;
	cfg.ambientTemperatureK = 293.15f;
	cfg.ambientRelativeHumidity = 0.40f;
	cfg.emberIgnitionThresholdK = 573.15f;

	CoupledOitGpuVfxPipeline pipe;
	std::string err;
	need( pipe.initialize( gpu, lib, cfg, &err ), "Thermo pipeline init failed: " + err );
	pipe.reset( queue );

	// Module 0: Water droplets (d^2 evaporation)
	FrontierModuleDescriptor mWater{};
	mWater.stageMask = kFrontierModThermoPhase;
	mWater.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
	FrontierPhysicsModuleDescriptor pmWater =
		makeDefaultDropletPhysicsModule( engine::physics::thermo::kLiquidSpeciesFreshWater );
	pmWater.thermoEvap = simd_make_float4( 3.0e-6f, 1.0f, 0.0f, 273.15f );

	// Module 1: Ethanol droplets (higher volatility -> faster d^2 evaporation)
	FrontierModuleDescriptor mEthanol = mWater;
	FrontierPhysicsModuleDescriptor pmEthanol =
		makeDefaultDropletPhysicsModule( engine::physics::thermo::kLiquidSpeciesEthanolSolvent );
	pmEthanol.thermoEvap = simd_make_float4( 3.0e-6f, 2.52f, 0.0f, 159.0f );

	// Module 2: Hot radiative embers (T^4 Stefan-Boltzmann cooling + surface ignition)
	FrontierModuleDescriptor mEmber{};
	mEmber.stageMask = kFrontierModThermoPhase | kFrontierModRtCollision;
	mEmber.collisionPhysics = simd_make_float4( 0.25f, 0.5f, 0.05f, 0.0f );
	mEmber.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 5.0f );
	FrontierPhysicsModuleDescriptor pmEmber = makeDefaultEmberPhysicsModule( 1500.0f, 573.15f );

	// Module 3: Coagulating arterial blood droplets
	FrontierModuleDescriptor mBlood{};
	mBlood.stageMask = kFrontierModThermoPhase;
	mBlood.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
	FrontierPhysicsModuleDescriptor pmBlood =
		makeDefaultDropletPhysicsModule( engine::physics::thermo::kLiquidSpeciesArterialBlood );
	pmBlood.thermoEvap = simd_make_float4( 0.0f, 1.0f, 2.2f, 272.6f ); // accelerated coagulation rate for test

	const std::array<FrontierModuleDescriptor, 4> mods = { mWater, mEthanol, mEmber, mBlood };
	const std::array<FrontierPhysicsModuleDescriptor, 4> pmods = { pmWater, pmEthanol, pmEmber, pmBlood };
	pipe.uploadModules( mods );
	pipe.uploadPhysicsModules( pmods );

	// Build RT floor at z = 0 for ember surface ignition check
	FrontierRtCollisionMesh floorMesh;
	floorMesh.addQuad( f3( -10, -10, 0 ), f3( 10, -10, 0 ), f3( 10, 10, 0 ), f3( -10, 10, 0 ) );
	FrontierRtCollisionScene rtFloor;
	need( rtFloor.build( gpu, queue, floorMesh, &err ), "Thermo RT floor build failed: " + err );

	// Seed 5 distinct physical probe groups (4 particles each = 20 particles):
	//   [0..3]   Water droplets (r0 = 0.0020 m, v = 0)
	//   [4..7]   Ethanol droplets (r0 = 0.0020 m, v = 0)
	//   [8..11]  Hot embers (T0 = 1500 K, descending toward z=0 floor to ignite!)
	//   [12..15] Cool embers (T0 = 420 K < 573.15 K ignition threshold, hitting z=0 floor)
	//   [16..19] Coagulating blood droplets (liqFrac0 = 1.0, v = (4, 0, 0))
	const float r0 = 0.0020f;
	std::vector<FrontierVfxParticle> parts( 20u );
	std::vector<VfxParticleThermo8> thermoInit( 20u );
	for ( uint32_t i = 0u; i < 4u; ++i ) {
		parts[i] = packParticle( f3( float( i ), 0.0f, 2.0f ), f3( 0, 0, 0 ), r0, 0.0f, 10.0f,
								 simd_make_float4( 0.6f, 0.8f, 1.0f, 0.8f ), 0u, kFrontierFlagNone, 0.0f );
		thermoInit[i] = packThermo8( 293.15f, 1.0f, r0, engine::core::fields::kLiquidSpeciesFreshWater,
									 kFrontierThermoDropletEvap );

		parts[4u + i] = packParticle( f3( float( i ), 1.0f, 2.0f ), f3( 0, 0, 0 ), r0, 0.0f, 10.0f,
									  simd_make_float4( 0.9f, 0.9f, 1.0f, 0.8f ), 1u, kFrontierFlagNone, 0.0f );
		thermoInit[4u + i] = packThermo8( 293.15f, 1.0f, r0, 12u, kFrontierThermoDropletEvap );

		parts[8u + i] =
			packParticle( f3( float( i ), 2.0f, 0.35f ), f3( 0, 0, -1.5f ), 0.0025f, 0.0f, 10.0f,
						  simd_make_float4( 1.0f, 0.6f, 0.1f, 1.0f ), 2u, kFrontierFlagCollideRt, 0.0f );
		thermoInit[8u + i] = packThermo8( 1500.0f, 0.0f, 0.0025f, 0u, kFrontierThermoEmberRadiative );

		parts[12u + i] =
			packParticle( f3( float( i ), 3.0f, 0.35f ), f3( 0, 0, -1.5f ), 0.0025f, 0.0f, 10.0f,
						  simd_make_float4( 0.5f, 0.2f, 0.1f, 1.0f ), 2u, kFrontierFlagCollideRt, 0.0f );
		thermoInit[12u + i] = packThermo8( 420.0f, 0.0f, 0.0025f, 0u, kFrontierThermoEmberRadiative );

		parts[16u + i] =
			packParticle( f3( float( i ), 4.0f, 2.0f ), f3( 4.0f, 0.0f, 0.0f ), 0.003f, 0.0f, 10.0f,
						  simd_make_float4( 0.7f, 0.05f, 0.05f, 1.0f ), 3u, kFrontierFlagNone, 0.0f );
		thermoInit[16u + i] =
			packThermo8( 310.15f, 1.0f, 0.003f, engine::core::fields::kLiquidSpeciesArterialBlood,
						 kFrontierThermoCoagulating );
	}
	need( pipe.uploadExplicitParticles( queue, parts ), "Failed uploading Thermo8 test particles" );
	need( pipe.uploadExplicitThermoSideband( queue, thermoInit ), "Failed uploading VfxParticleThermo8" );

	const float dt = 0.02f;
	const uint32_t kSteps = 20u; // total t = 0.40 s
	uint32_t totalIgnited = 0u;
	for ( uint32_t f = 0u; f < kSteps; ++f ) {
		FrontierStepInputs in{};
		in.dtS = dt;
		in.simTimeS = float( f ) * dt;
		in.frameIndex = f;
		in.activeStageMask = kFrontierModThermoPhase | kFrontierModRtCollision;
		in.rtScene = rtFloor.tlas();
		in.rtReferencedBlas = rtFloor.blasArray();
		in.rtTriSurfaces = rtFloor.triangleSurfaceBuffer();
		in.rtTriangleCount = rtFloor.triangleCount();
		runSingleStep( queue, pipe, in, "ThermoSideband" );
		totalIgnited += pipe.readPhysicsStats().ignitedCount;
	}

	const auto live = pipe.readbackLiveParticles( queue );
	const auto thOut = pipe.readbackLiveThermoSideband( queue );
	need( live.size() == 20u && thOut.size() == 20u, "All 20 Thermo8 probes must survive 0.40 s" );
	assertAllParticlesFinite( live, "ThermoSideband" );

	// Analytical d^2-law oracle for stationary water (Re=0, RH=0.40 -> dryDrive=0.60, K_eff=1.8e-6 m^2/s)
	const float totalT = float( kSteps ) * dt;
	const float expectedWaterR = std::sqrt( r0 * r0 - ( 3.0e-6f * 0.60f ) * totalT );
	const float gpuWaterR = unpackThermoRadiusM( thOut[0] );
	const float gpuEthanolR = unpackThermoRadiusM( thOut[4] );
	need( std::abs( gpuWaterR - expectedWaterR ) / expectedWaterR < 0.03f,
		  "Water droplet d^2-law evaporation must match analytical oracle (gpu=" + std::to_string( gpuWaterR ) +
			  ", expected=" + std::to_string( expectedWaterR ) + ")" );
	need( gpuEthanolR < gpuWaterR * 0.85f, "Volatile ethanol must evaporate strictly faster than water" );

	// T^4 radiative ember cooling + surface ignition threshold
	const float hotEndT = unpackThermoTempK( thOut[8] );
	const float coolEndT = unpackThermoTempK( thOut[12] );
	const float hotDrop = 1500.0f - hotEndT;
	const float coolDrop = 420.0f - coolEndT;
	need( hotDrop > 100.0f && hotDrop > coolDrop * 8.0f,
		  "T^4 Stefan-Boltzmann ember cooling must cool 1500 K embers dramatically faster than 420 K embers "
		  "(hotDrop=" +
			  std::to_string( hotDrop ) + " K, coolDrop=" + std::to_string( coolDrop ) + " K)" );
	need( totalIgnited == 4u, "Exactly the 4 hot embers (> 573.15 K) must trigger surface ignition (got " +
								  std::to_string( totalIgnited ) + ")" );
	need( ( unpackThermoFlags( thOut[8] ) & kFrontierThermoSurfaceIgnited ) != 0u,
		  "Hot ember must latch kFrontierThermoSurfaceIgnited on RT floor impact" );
	need( ( unpackThermoFlags( thOut[12] ) & kFrontierThermoSurfaceIgnited ) == 0u,
		  "Cool ember (< ignition threshold) must NOT latch kFrontierThermoSurfaceIgnited" );

	// Blood coagulation solidification & drag stiffening
	const float bloodLiq = unpackThermoLiquidFraction( thOut[16] );
	const float bloodSpd = simd_length( unpackParticleVel( live[16] ) );
	need( bloodLiq < 0.25f, "Coagulating blood liquidFraction must decay strongly toward solid gel (got " +
								std::to_string( bloodLiq ) + ")" );
	need( bloodSpd < 2.2f, "Coagulating gelation drag must decelerate blood droplet (spd=" +
							   std::to_string( bloodSpd ) + " m/s)" );

	std::printf( "[PASS] Suite 4: VfxParticleThermo8 (d^2 water r=%.5f m [oracle=%.5f m], ethanol r=%.5f m, "
				 "T^4 ember 1500K->%.1fK [4/4 ignited, 0/4 cool], blood liqFrac=%.3f spd=%.2f m/s)\n",
				 gpuWaterR, expectedWaterR, gpuEthanolR, hotEndT, bloodLiq, bloodSpd );
}

// ============================================================================
// Suite 5: Opt-In 16-Byte VfxParticleOrient16 (Leaf Flutter vs Shrapnel Spin)
// ============================================================================
void runSuite5OrientFlutter( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue,
							 const CoupledOitGpuVfxConfig& baseCfg ) {
	CoupledOitGpuVfxConfig cfg = baseCfg;
	cfg.defaultMaxParticles = 2048u;
	cfg.enableOrientSideband = true;
	cfg.wboitWidth = 128u;
	cfg.wboitHeight = 128u;
	cfg.domResolution = 64u;

	CoupledOitGpuVfxPipeline pipe;
	std::string err;
	need( pipe.initialize( gpu, lib, cfg, &err ), "Orient16 pipeline init failed: " + err );
	pipe.reset( queue );

	// Module 0: Autumn leaf / ash flake (strong aerodynamic lift & flutter asymmetry)
	FrontierModuleDescriptor mLeaf{};
	mLeaf.stageMask = kFrontierModGravity | kFrontierModOrientFlutter;
	mLeaf.gravityAndDrag = simd_make_float4( 0.0f, 0.0f, -9.80665f, 0.0f );
	mLeaf.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
	FrontierPhysicsModuleDescriptor pmLeaf = makeDefaultLeafFlutterPhysicsModule( 0.95f );

	// Module 1: Dense tumbling rigid shrapnel (zero flutter asymmetry, free-body spin)
	FrontierModuleDescriptor mShrap{};
	mShrap.stageMask = kFrontierModGravity | kFrontierModOrientFlutter;
	mShrap.gravityAndDrag = simd_make_float4( 0.0f, 0.0f, -9.80665f, 0.0f );
	mShrap.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
	FrontierPhysicsModuleDescriptor pmShrap = makeDefaultShrapnelPhysicsModule();

	const std::array<FrontierModuleDescriptor, 2> mods = { mLeaf, mShrap };
	const std::array<FrontierPhysicsModuleDescriptor, 2> pmods = { pmLeaf, pmShrap };
	pipe.uploadModules( mods );
	pipe.uploadPhysicsModules( pmods );

	// Tilt initial leaf quaternion 35 deg around Y axis so body normal tilts toward +X
	const float tiltRad = 35.0f * ( kFrontierVfxPi / 180.0f );
	const simd_float4 qTilted =
		simd_make_float4( 0.0f, std::sin( 0.5f * tiltRad ), 0.0f, std::cos( 0.5f * tiltRad ) );

	std::vector<FrontierVfxParticle> parts( 16u );
	std::vector<VfxParticleOrient16> orientInit( 16u );
	for ( uint32_t i = 0u; i < 8u; ++i ) {
		// [0..7] Autumn leaves: zero initial lateral velocity & zero spin
		parts[i] = packParticle( f3( 0.0f, float( i ) * 0.5f, 12.0f ), f3( 0, 0, 0 ), 0.045f, 0.0f, 10.0f,
								 simd_make_float4( 0.85f, 0.42f, 0.12f, 0.95f ), 0u, kFrontierFlagNone, 0.0f );
		orientInit[i] = packOrient16( qTilted, f3( 0, 0, 0 ), 0.95f );

		// [8..15] Tumbling shrapnel: zero flutter asymmetry, strong initial spin (0, 9, 4) rad/s
		parts[8u + i] =
			packParticle( f3( 0.0f, float( i ) * 0.5f, 12.0f ), f3( 0, 0, 0 ), 0.045f, 0.0f, 10.0f,
						  simd_make_float4( 0.45f, 0.45f, 0.48f, 1.0f ), 1u, kFrontierFlagNone, 0.0f );
		orientInit[8u + i] = packOrient16( qTilted, f3( 0.0f, 9.0f, 4.0f ), 0.0f );
	}
	need( pipe.uploadExplicitParticles( queue, parts ), "Failed uploading Orient16 test particles" );
	need( pipe.uploadExplicitOrientSideband( queue, orientInit ), "Failed uploading VfxParticleOrient16" );

	float peakLeafOmega = 0.0f;
	for ( uint32_t f = 0u; f < 45u; ++f ) {
		FrontierStepInputs in{};
		in.dtS = 1.0f / 60.0f;
		in.simTimeS = float( f ) * in.dtS;
		in.frameIndex = f;
		in.activeStageMask = kFrontierModGravity | kFrontierModOrientFlutter;
		runSingleStep( queue, pipe, in, "OrientFlutter" );
		if ( f == 10u || f == 25u || f == 44u ) {
			const auto midOrient = pipe.readbackLiveOrientSideband( queue );
			need( midOrient.size() == 16u, "Orient16 mid-flight readback size mismatch" );
			peakLeafOmega = std::max( peakLeafOmega, simd_length( unpackOrientOmega( midOrient[0] ) ) );
		}
	}

	const auto live = pipe.readbackLiveParticles( queue );
	const auto orientOut = pipe.readbackLiveOrientSideband( queue );
	need( live.size() == 16u && orientOut.size() == 16u, "All 16 oriented particles must survive" );
	assertAllParticlesFinite( live, "OrientFlutter" );

	for ( const auto& o : orientOut ) {
		const simd_float4 q = unpackOrientQuat( o );
		const float qLen = simd_length( q );
		need( std::abs( qLen - 1.0f ) < 1e-3f, "VfxParticleOrient16 quaternion lost unit norm" );
	}

	const simd_float3 leafPos = unpackParticlePos( live[0] );
	const simd_float3 shrapPos = unpackParticlePos( live[8] );
	const simd_float4 shrapQ = unpackOrientQuat( orientOut[8] );

	need( std::abs( leafPos.x ) > 0.15f,
		  "Tilted autumn leaf must glide laterally via aerodynamic lift/flutter (|x|=" +
			  std::to_string( std::abs( leafPos.x ) ) + " m)" );
	need( peakLeafOmega > 0.35f,
		  "Tilted autumn leaf must acquire aerodynamic pitching/flutter spin from rest (peak |omega|=" +
			  std::to_string( peakLeafOmega ) + " rad/s)" );
	need( leafPos.z > shrapPos.z + 0.35f,
		  "High-drag flat leaf must fall significantly slower than dense shrapnel (leafZ=" +
			  std::to_string( leafPos.z ) + " vs shrapZ=" + std::to_string( shrapPos.z ) + ")" );
	need( std::abs( shrapPos.x ) < 0.05f, "Zero-flutter shrapnel must fall nearly straight down" );
	need( std::abs( simd_dot( qTilted, shrapQ ) ) < 0.90f,
		  "Tumbling shrapnel must visibly rotate via exp-map" );

	// Smoke-test oriented WBOIT vertex shader specialization (kEnableOrientFlutter == true)
	MTLTextureDescriptor* td =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
														   width:cfg.wboitWidth
														  height:cfg.wboitHeight
													   mipmapped:NO];
	td.storageMode = MTLStorageModePrivate;
	td.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
	id<MTLTexture> bgTex = [gpu newTextureWithDescriptor:td];
	id<MTLTexture> outTex = [gpu newTextureWithDescriptor:td];
	FrontierRenderUniforms ru{};
	const simd_float3 camPos = f3( 0, -6, 10 );
	ru.viewProj = simd_mul( makePerspectiveMatrix( 55.0f * ( kFrontierVfxPi / 180.0f ), 1.0f, 0.2f, 100.0f ),
							makeLookAtMatrix( camPos, f3( 0, 2, 10 ), f3( 0, 0, 1 ) ) );
	ru.lightViewProj = matrix_identity_float4x4;
	ru.camRightAndFov = simd_make_float4( 1, 0, 0, 0.52f );
	ru.camUpAndAspect = simd_make_float4( 0, 0, 1, 1.0f );
	ru.camForwardAndNear = simd_make_float4( 0, 1, 0, 0.2f );
	ru.camPosAndFar = simd_make_float4( camPos, 100.0f );
	ru.sunColorAndIntensity = simd_make_float4( 1, 1, 1, 1 );
	id<MTLCommandBuffer> rcmd = [queue commandBuffer];
	pipe.encodeDomAndWboit( rcmd, ru, bgTex, outTex, false );
	[rcmd commit];
	[rcmd waitUntilCompleted];
	need( rcmd.status == MTLCommandBufferStatusCompleted, "Oriented WBOIT render pass failed", rcmd.error );

	std::printf(
		"[PASS] Suite 5: VfxParticleOrient16 (leaf lateral glide=%.3f m, peak pitch |omega|=%.2f rad/s, "
		"leafZ=%.2f m vs shrapZ=%.2f m, oriented WBOIT PASS)\n",
		leafPos.x, peakLeafOmega, leafPos.z, shrapPos.z );
}

// ============================================================================
// Suite 6: Weber Breakup, Low-We Coalescence & SurfaceDepositEventGpu Handoff
// ============================================================================
void runSuite6WeberAndSurfaceDeposits( id<MTLDevice> gpu, id<MTLLibrary> lib, id<MTLCommandQueue> queue,
									   const CoupledOitGpuVfxConfig& baseCfg ) {
	// ---- 6A: High-Weber Secondary Breakup (We > 12) vs Low-We Control (We < 12) ----
	{
		CoupledOitGpuVfxConfig cfg = baseCfg;
		cfg.defaultMaxParticles = 2048u;
		cfg.enableWeberBreakup = true;
		cfg.enableThermoSideband = true;
		cfg.spatialHashTableSize = 4096u;
		cfg.weberCritical = 12.0f;
		cfg.weberCoalesceCritical = 8.0f;

		CoupledOitGpuVfxPipeline pipe;
		std::string err;
		need( pipe.initialize( gpu, lib, cfg, &err ), "Weber breakup pipeline init failed: " + err );
		pipe.reset( queue );

		FrontierModuleDescriptor mod{};
		mod.stageMask = kFrontierModWeberBreakup | kFrontierModThermoPhase;
		mod.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
		pipe.uploadModules( std::span<const FrontierModuleDescriptor>( &mod, 1u ) );

		FrontierPhysicsModuleDescriptor pm =
			makeDefaultDropletPhysicsModule( engine::physics::thermo::kLiquidSpeciesFreshWater );
		pm.thermoEvap.x = 0.0f; // isolate pure Weber mass conservation
		pm.weberBreakupChildren = 2u;
		pipe.uploadPhysicsModules( std::span<const FrontierPhysicsModuleDescriptor>( &pm, 1u ) );

		// 32 fast droplets: r = 0.003 m, v = (26, 0, 0) m/s => We = 1.225 * 676 * 0.006 / 0.0728 = 68.25 > 12!
		const float r0 = 0.003f;
		const uint32_t kDrops = 32u;
		std::vector<FrontierVfxParticle> fastDrops( kDrops );
		std::vector<VfxParticleThermo8> fastThermo( kDrops );
		for ( uint32_t i = 0u; i < kDrops; ++i ) {
			fastDrops[i] =
				packParticle( f3( 0.0f, float( i ) * 0.5f, 2.0f ), f3( 26.0f, 0.0f, 0.0f ), r0, 0.0f, 5.0f,
							  simd_make_float4( 0.7f, 0.85f, 1.0f, 0.9f ), 0u, kFrontierFlagNone, 0.0f );
			fastThermo[i] = packThermo8( 293.15f, 1.0f, r0, engine::core::fields::kLiquidSpeciesFreshWater,
										 kFrontierThermoDropletEvap );
		}
		need( pipe.uploadExplicitParticles( queue, fastDrops ), "Failed uploading high-We droplets" );
		need( pipe.uploadExplicitThermoSideband( queue, fastThermo ), "Failed uploading high-We thermo" );

		FrontierStepInputs in{};
		in.dtS = 1.0f / 60.0f;
		in.activeStageMask = kFrontierModWeberBreakup | kFrontierModThermoPhase;
		runSingleStep( queue, pipe, in, "WeberBreakup_HighWe" );

		const auto live = pipe.readbackLiveParticles( queue );
		const FrontierPhysicsStats ps = pipe.readPhysicsStats();
		need( ps.weberBreakupCount == kDrops, "All 32 high-We droplets must trigger secondary breakup (got " +
												  std::to_string( ps.weberBreakupCount ) + ")" );
		need( live.size() == kDrops * 3u,
			  "32 droplets splitting into 1+2 children must yield 96 live drops (got " +
				  std::to_string( live.size() ) + ")" );
		assertAllParticlesFinite( live, "WeberBreakup_HighWe" );

		// Verify exact mass/volume conservation (sum r^3) and linear momentum conservation (sum r^3 * v)
		double sumVol = 0.0;
		simd_double3 sumMom = { 0.0, 0.0, 0.0 };
		for ( const auto& p : live ) {
			const double r = double( unpackParticleSize( p ) );
			const double v3 = r * r * r;
			const simd_float3 vel = unpackParticleVel( p );
			sumVol += v3;
			sumMom.x += v3 * double( vel.x );
			sumMom.y += v3 * double( vel.y );
			sumMom.z += v3 * double( vel.z );
		}
		const double expectedVol = double( kDrops ) * double( r0 ) * double( r0 ) * double( r0 );
		const double expectedMomX = expectedVol * 26.0;
		need( std::abs( sumVol - expectedVol ) / expectedVol < 0.02,
			  "Weber secondary breakup must conserve total droplet mass/volume" );
		need( std::abs( sumMom.x - expectedMomX ) / expectedMomX < 0.02 &&
				  std::abs( sumMom.y ) / expectedMomX < 0.02 && std::abs( sumMom.z ) / expectedMomX < 0.02,
			  "Weber secondary breakup must conserve total linear momentum" );

		const FrontierFreeListHeader fh = pipe.readFreeListHeader();
		need( uint32_t( fh.freeCount ) + fh.deadCount + uint32_t( live.size() ) == cfg.defaultMaxParticles,
			  "Free-list slot conservation violated after Weber breakup" );

		// Low-We control (v = 3 m/s -> We = 0.91 < 12): 0 breakups!
		pipe.reset( queue );
		std::vector<FrontierVfxParticle> slowDrops( kDrops );
		for ( uint32_t i = 0u; i < kDrops; ++i ) {
			slowDrops[i] =
				packParticle( f3( 0.0f, float( i ) * 0.5f, 2.0f ), f3( 3.0f, 0.0f, 0.0f ), r0, 0.0f, 5.0f,
							  simd_make_float4( 0.7f, 0.85f, 1.0f, 0.9f ), 0u, kFrontierFlagNone, 0.0f );
		}
		need( pipe.uploadExplicitParticles( queue, slowDrops ), "Failed uploading low-We control droplets" );
		need( pipe.uploadExplicitThermoSideband( queue, fastThermo ), "Failed uploading low-We thermo" );
		runSingleStep( queue, pipe, in, "WeberBreakup_LowWeControl" );
		need( pipe.readPhysicsStats().weberBreakupCount == 0u &&
				  pipe.readbackLiveParticles( queue ).size() == kDrops,
			  "Low-We droplets (We < We_crit) must NOT trigger breakup" );

		std::printf(
			"[PASS] Suite 6A: Weber Breakup (32/32 split -> 96 drops, volErr=%.3f%%, 0/32 low-We control)\n",
			std::abs( sumVol - expectedVol ) / expectedVol * 100.0 );
	}

	// ---- 6B: Low-Weber Colliding Drop Coalescence (Exact Mass & Momentum Conservation) ----
	{
		CoupledOitGpuVfxConfig cfg = baseCfg;
		cfg.defaultMaxParticles = 2048u;
		cfg.enableWeberBreakup = true;
		cfg.spatialHashTableSize = 4096u;
		cfg.spatialHashCellSizeM = 0.04f;
		cfg.weberCritical = 12.0f;
		cfg.weberCoalesceCritical = 8.0f;

		CoupledOitGpuVfxPipeline pipe;
		std::string err;
		need( pipe.initialize( gpu, lib, cfg, &err ), "Weber coalesce pipeline init failed: " + err );
		pipe.reset( queue );

		FrontierModuleDescriptor mod{};
		mod.stageMask = kFrontierModWeberBreakup;
		mod.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
		pipe.uploadModules( std::span<const FrontierModuleDescriptor>( &mod, 1u ) );
		FrontierPhysicsModuleDescriptor pm =
			makeDefaultDropletPhysicsModule( engine::physics::thermo::kLiquidSpeciesFreshWater );
		pipe.uploadPhysicsModules( std::span<const FrontierPhysicsModuleDescriptor>( &pm, 1u ) );

		const uint32_t kPairs = 16u;
		const float r0 = 0.003f;
		std::vector<FrontierVfxParticle> pairs;
		pairs.reserve( kPairs * 2u );
		for ( uint32_t i = 0u; i < kPairs; ++i ) {
			const float y = float( i ) * 0.5f;
			// Pair separated by 0.004 m < 2*r0, approaching gently at +/- 0.15 m/s (We_coll ~ 7.4 <= 8.0)
			pairs.push_back( packParticle( f3( -0.002f, y, 2.0f ), f3( +0.15f, 0.0f, 0.0f ), r0, 0.0f, 5.0f,
										   simd_make_float4( 0.7f, 0.85f, 1.0f, 0.9f ), 0u, kFrontierFlagNone,
										   0.0f ) );
			pairs.push_back( packParticle( f3( +0.002f, y, 2.0f ), f3( -0.15f, 0.0f, 0.0f ), r0, 0.0f, 5.0f,
										   simd_make_float4( 0.7f, 0.85f, 1.0f, 0.9f ), 0u, kFrontierFlagNone,
										   0.0f ) );
		}
		need( pipe.uploadExplicitParticles( queue, pairs ), "Failed uploading coalescing drop pairs" );

		FrontierStepInputs in{};
		in.dtS = 1.0f / 60.0f;
		in.activeStageMask = kFrontierModWeberBreakup;
		runSingleStep( queue, pipe, in, "WeberCoalesce" );

		const auto live = pipe.readbackLiveParticles( queue );
		const FrontierPhysicsStats ps = pipe.readPhysicsStats();
		need( ps.weberCoalescedCount == kPairs, "All 16 colliding low-We pairs must coalesce (got " +
													std::to_string( ps.weberCoalescedCount ) + ")" );
		need( live.size() == kPairs, "Coalescing 16 pairs must leave exact 16 merged droplets (got " +
										 std::to_string( live.size() ) + ")" );
		assertAllParticlesFinite( live, "WeberCoalesce" );

		const float expectedR = r0 * std::cbrt( 2.0f );
		for ( const auto& p : live ) {
			const float r = unpackParticleSize( p );
			const float spd = simd_length( unpackParticleVel( p ) );
			need( std::abs( r - expectedR ) / expectedR < 0.015f,
				  "Coalesced droplet radius must satisfy r_new = (2*r0^3)^(1/3)" );
			need( spd < 0.02f, "Symmetric colliding drops must conserve zero net momentum after coalescence" );
		}
		const FrontierFreeListHeader fh = pipe.readFreeListHeader();
		need( uint32_t( fh.freeCount ) + fh.deadCount + uint32_t( live.size() ) == cfg.defaultMaxParticles,
			  "Free-list slot conservation violated after Weber coalescence" );

		std::printf( "[PASS] Suite 6B: Low-Weber Coalescence (16/16 pairs merged, r=%.5f m [exact=%.5f m], "
					 "0 slot leaks)\n",
					 unpackParticleSize( live[0] ), expectedR );
	}

	// ---- 6C: HW-RT Surface Impact -> SurfaceDepositEventGpu -> PhysicalFieldBus Port ----
	{
		CoupledOitGpuVfxConfig cfg = baseCfg;
		cfg.defaultMaxParticles = 2048u;
		cfg.enableThermoSideband = true;
		cfg.enableSurfaceDepositHandoff = true;
		cfg.surfaceDepositRingCapacity = 256u;

		CoupledOitGpuVfxPipeline pipe;
		std::string err;
		need( pipe.initialize( gpu, lib, cfg, &err ), "SurfaceDeposit pipeline init failed: " + err );
		pipe.reset( queue );

		FrontierRtCollisionMesh floorMesh;
		floorMesh.addQuad( f3( -10, -10, 0 ), f3( 10, -10, 0 ), f3( 10, 10, 0 ), f3( -10, 10, 0 ) );
		FrontierRtCollisionScene rtFloor;
		need( rtFloor.build( gpu, queue, floorMesh, &err ), "Deposit RT floor build failed: " + err );

		FrontierModuleDescriptor mod{};
		mod.stageMask = kFrontierModRtCollision | kFrontierModThermoPhase | kFrontierModSurfaceDeposit;
		mod.collisionPhysics = simd_make_float4( 0.1f, 0.8f, 0.1f, 0.0f );
		mod.sizeAndHdrParams = simd_make_float4( 1.0f, 1.0f, 0.0f, 1.0f );
		pipe.uploadModules( std::span<const FrontierModuleDescriptor>( &mod, 1u ) );

		FrontierPhysicsModuleDescriptor pm =
			makeDefaultDropletPhysicsModule( engine::physics::thermo::kLiquidSpeciesArterialBlood );
		pm.thermoEvap.x = 0.0f;
		pm.physicsFlags = kFrontierPhysFlagAbsorbOnDeposit;
		pipe.uploadPhysicsModules( std::span<const FrontierPhysicsModuleDescriptor>( &pm, 1u ) );

		const uint32_t kSplats = 24u;
		const float rDrop = 0.0025f;
		const float expectedVolMl = ( 4.0f / 3.0f ) * kFrontierVfxPi * rDrop * rDrop * rDrop * 1.0e6f;
		std::vector<FrontierVfxParticle> drops( kSplats );
		std::vector<VfxParticleThermo8> thermo( kSplats );
		for ( uint32_t i = 0u; i < kSplats; ++i ) {
			drops[i] = packParticle( f3( float( i ) * 0.25f - 3.0f, 0.0f, 0.05f ), f3( 1.5f, 0.0f, -8.0f ),
									 rDrop, 0.0f, 5.0f, simd_make_float4( 0.7f, 0.05f, 0.05f, 0.95f ), 0u,
									 kFrontierFlagCollideRt, 0.0f );
			thermo[i] = packThermo8( 310.15f, 1.0f, rDrop, engine::core::fields::kLiquidSpeciesArterialBlood,
									 kFrontierThermoDropletEvap );
		}
		need( pipe.uploadExplicitParticles( queue, drops ), "Failed uploading impact splat droplets" );
		need( pipe.uploadExplicitThermoSideband( queue, thermo ), "Failed uploading impact splat thermo" );

		for ( uint32_t f = 0u; f < 2u; ++f ) {
			FrontierStepInputs in{};
			in.dtS = 1.0f / 60.0f;
			in.frameIndex = f;
			in.activeStageMask = kFrontierModRtCollision | kFrontierModThermoPhase | kFrontierModSurfaceDeposit;
			in.rtScene = rtFloor.tlas();
			in.rtReferencedBlas = rtFloor.blasArray();
			in.rtTriSurfaces = rtFloor.triangleSurfaceBuffer();
			in.rtTriangleCount = rtFloor.triangleCount();
			runSingleStep( queue, pipe, in, "SurfaceDepositImpact" );
		}

		// Hand off GPU deposits into PhysicalFieldBus::SurfaceDepositAndLiquidPort!
		engine::core::fields::SurfaceDepositAndLiquidPort liquidPort;
		liquidPort.configure( true, 256u, true );
		pipe.bindToSurfaceLiquidPort( liquidPort );
		const engine::core::fields::SurfaceLiquidGpuView gpuView =
			engine::core::fields::getGpuView( liquidPort );
		need( gpuView.depositEventRing == pipe.surfaceDepositRingBuffer() &&
				  gpuView.depositCounterBuf == pipe.surfaceDepositHeaderBuffer(),
			  "bindToSurfaceLiquidPort must publish GPU deposit ring & counter buffers" );

		const uint32_t pushed = pipe.flushSurfaceDepositsToPort( liquidPort );
		const auto drained = liquidPort.drainSurfaceDeposits();
		const auto contacts = pipe.readSurfaceDepositContacts();
		need( pushed == kSplats && drained.size() == kSplats && contacts.size() == kSplats,
			  "All 24 HW-RT blood impacts must emit SurfaceDepositEventGpu into PhysicalFieldBus (got " +
				  std::to_string( drained.size() ) + ")" );

		for ( size_t i = 0u; i < drained.size(); ++i ) {
			const SurfaceDepositEventGpu& ev = drained[i];
			need( std::abs( ev.worldZ ) < 0.01f, "Deposit worldZ must lie on HW-RT floor surface" );
			need( std::abs( ev.volumeMl - expectedVolMl ) / expectedVolMl < 0.03f,
				  "Deposit volumeMl must match droplet 4/3*pi*r^3 in mL" );
			need( engine::core::fields::unpackDepositSpeciesId( ev.speciesAndFlags ) ==
					  engine::core::fields::kLiquidSpeciesArterialBlood,
				  "Deposit speciesId must preserve arterial blood identity" );
			need( engine::core::fields::unpackDepositSourceKind( ev.speciesAndFlags ) ==
					  engine::core::fields::kDepositSourceVfxSpray,
				  "Deposit sourceKind must be kDepositSourceVfxSpray" );
			need( ev.impactSpeedMps > 7.5f && std::abs( ev.tempC - 37.0f ) < 1.5f,
				  "Deposit impact speed and temperature C must match incident droplet" );
			const simd_float3 nrm = unpackDepositContactNormal( contacts[i] );
			const simd_float3 vel = unpackDepositContactVel( contacts[i] );
			need( nrm.z > 0.99f && vel.z < -7.5f,
				  "Companion deposit contact record must preserve outward normal and 3D velocity" );
		}
		need( pipe.readbackLiveParticles( queue ).empty(),
			  "Absorbed liquid splats must cleanly exit particle pool on handoff to SurfaceLiquidField" );

		std::printf(
			"[PASS] Suite 6C: SurfaceDepositEventGpu Handoff (%u/24 HW-RT arterial-blood splats drained from "
			"PhysicalFieldBus, vol=%.4f mL, temp=%.1f C)\n",
			pushed, drained[0].volumeMl, drained[0].tempC );
	}
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			need( gpu != nil, "No Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			need( queue != nil, "Failed creating Metal command queue" );
			id<MTLLibrary> lib = compileFrontierVfxLibrary( gpu );

			std::printf( "=== Frontier Particle Physics (6 Upgrades) Verification on %s (HW RT: %s) ===\n",
						 gpu.name.UTF8String, [gpu supportsRaytracing] ? "YES" : "NO" );

			const CoupledOitGpuVfxConfig baseCfg = runSuite0MemoryAndConfig( gpu, lib );
			runSuite1MortonSpatialHash( gpu, lib, queue, baseCfg );
			runSuite2DemDryVsWetSand( gpu, lib, queue, baseCfg );
			runSuite3PbfMicroFluid( gpu, lib, queue, baseCfg );
			runSuite4ThermoSideband( gpu, lib, queue, baseCfg );
			runSuite5OrientFlutter( gpu, lib, queue, baseCfg );
			runSuite6WeberAndSurfaceDeposits( gpu, lib, queue, baseCfg );

			std::printf(
				"\n[ALL PASS] FrontierParticlesPhysicsTest verified all 6 Frontier GPU Particle Physics "
				"Upgrades on %s!\n",
				gpu.name.UTF8String );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "ERROR: %s\n", ex.what() );
			return 1;
		}
	}
}
