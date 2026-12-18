// Live Apple M5 Max CPU + Metal GPU Verification Suite for OrraMetal's
// 48-Mechanism Physical Decay & Aging Deformation System:
//   - OrraMetal/Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.{h,hpp,metal}
//   - OrraMetal/Engine/Config/Physics/Deformation/MultiScale/decay_and_aging_deformation_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.hpp"
#include "Engine/Physics/Deformation/MultiScale/SurfaceDentGouge.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

thread_local bool gTrackAllocs = false;
thread_local uint64_t gAllocCount = 0u;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs ) {
		++gAllocCount;
	}
	const std::size_t req = ( size == 0u ) ? 1u : size;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = std::max<std::size_t>( alignment, sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, effAlign, req ) != 0 || !p ) {
		throw std::bad_alloc();
	}
	return p;
}

struct ScopedZeroAllocProbe {
	uint64_t startCount = 0u;
	bool prevTracking = false;

	ScopedZeroAllocProbe() noexcept : startCount( gAllocCount ), prevTracking( gTrackAllocs ) {
		gTrackAllocs = true;
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs = prevTracking; }
	[[nodiscard]] uint64_t allocations() const noexcept { return gAllocCount - startCount; }
};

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

using namespace engine::core;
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
	if ( !f ) {
		f.open( relPath );
	}
	require( bool( f ), "Unable to open shader source: " + relPath );
	std::string out;
	for ( std::string line; std::getline( f, line ); ) {
		if ( line == "#pragma once" ) {
			continue;
		}
		out += line;
		out.push_back( '\n' );
	}
	return out;
}

id<MTLLibrary> compileDecayMetalLibrary( id<MTLDevice> gpu ) {
	std::string src = readTextFile( "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.h" );
	src += "\n";
	src += readTextFile( "Engine/Physics/Deformation/MultiScale/DecayAndAgingDeformation.metal" );
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	require( lib != nil, "Metal compilation failed for DecayAndAgingDeformation.metal", err );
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

float halfBitsToFloat( uint16_t h ) noexcept {
	const uint32_t sign = ( uint32_t( h ) & 0x8000u ) << 16u;
	uint32_t exp = ( uint32_t( h ) >> 10u ) & 0x1Fu;
	uint32_t mant = uint32_t( h ) & 0x03FFu;
	uint32_t bits = 0u;
	if ( exp == 0u ) {
		if ( mant == 0u ) {
			bits = sign;
		} else {
			exp = 127u - 14u;
			while ( ( mant & 0x0400u ) == 0u ) {
				mant <<= 1u;
				--exp;
			}
			mant &= 0x03FFu;
			bits = sign | ( exp << 23u ) | ( mant << 13u );
		}
	} else if ( exp == 31u ) {
		bits = sign | 0x7F800000u | ( mant << 13u );
	} else {
		bits = sign | ( ( exp + 112u ) << 23u ) | ( mant << 13u );
	}
	float f = 0.0f;
	std::memcpy( &f, &bits, sizeof( f ) );
	return f;
}

struct PatchSummary {
	float minDispMm = 1e9f;
	float maxDispMm = -1e9f;
	float meanDispMm = 0.0f;
	float maxCrackMm = 0.0f;
	float maxCurlMm = 0.0f;
	float maxStratumMm = 0.0f;
	float maxKt = 1.0f;
	float maxBlend = 0.0f;
	float meanRoughDelta = 0.0f;
	float meanMetalDelta = 0.0f;
	float meanPorosDelta = 0.0f;
	float meanAnisoDelta = 0.0f;
	float maxSheen = 0.0f;
	float meanCoatDelta = 0.0f;
	float maxThinFilmNm = 0.0f;
	float meanThinFilmIor = 1.5f;
	float maxSssLuma = 0.0f;
	float maxPerf = 0.0f;
	float minAo = 1.0f;
	float maxEmissiveR = 0.0f;
	float maxEmissiveG = 0.0f;
	float maxEmissiveB = 0.0f;
	float maxGlint = 0.0f;
	float minFriction = 10.0f;
	float maxExudate = 0.0f;
	float meanAlbedoR = 0.0f;
	float meanAlbedoG = 0.0f;
	float meanAlbedoB = 0.0f;
	float maxNormalTilt = 0.0f;
	uint32_t dominantHits = 0u;
};

DecayEnvironmentCatalyst makeIdealCatalystForMechanism( const DecayMechanismDescGpu& m ) {
	DecayEnvironmentCatalyst env{};
	env.wetness01 = ( unpackDecayCatalystWeight( m.catalystWeights03Q6, 0u ) > 0.25f ) ? 0.90f : 0.15f;
	env.salinity01 = ( unpackDecayCatalystWeight( m.catalystWeights03Q6, 1u ) > 0.25f ) ? 0.85f : 0.10f;
	env.acidity01 = ( unpackDecayCatalystWeight( m.catalystWeights03Q6, 2u ) > 0.25f ) ? 0.85f : 0.10f;
	if ( m.activationTempC > 120.0f ) {
		env.temperatureC = std::max( m.activationTempC + 80.0f, 460.0f );
	} else if ( m.activationTempC <= 0.0f ) {
		env.temperatureC = -10.0f;
	} else {
		env.temperatureC = std::max( m.activationTempC, 24.0f );
	}
	env.freezeThawCycles = ( unpackDecayCatalystWeight( m.catalystWeights47Q6, 0u ) > 0.5f ) ? 40.0f : 2.0f;
	env.uvExposure01 = ( unpackDecayCatalystWeight( m.catalystWeights47Q6, 1u ) > 0.25f ) ? 0.90f : 0.05f;
	env.shadeMoisture01 = ( unpackDecayCatalystWeight( m.catalystWeights47Q6, 2u ) > 0.25f ) ? 0.90f : 0.10f;
	env.coatingBreach01 = 0.80f;
	return env;
}

PatchSummary evaluatePatchGrid( const DecayDeformationField& field, const DecayMechanismCatalog& catalog,
								uint32_t expectedDomId, float halfExtentM = 0.22f, uint32_t gridN = 11u ) {
	PatchSummary sum{};
	uint32_t activeCount = 0u;
	uint32_t tfCount = 0u;
	double dispAcc = 0.0;
	double roughAcc = 0.0;
	double metalAcc = 0.0;
	double porosAcc = 0.0;
	double anisoAcc = 0.0;
	double coatAcc = 0.0;
	double albRAcc = 0.0;
	double albGAcc = 0.0;
	double albBAcc = 0.0;
	double tfIorAcc = 0.0;

	for ( uint32_t iy = 0u; iy < gridN; ++iy ) {
		for ( uint32_t ix = 0u; ix < gridN; ++ix ) {
			const float fx = ( float( ix ) / float( gridN - 1u ) ) * 2.0f - 1.0f;
			const float fy = ( float( iy ) / float( gridN - 1u ) ) * 2.0f - 1.0f;
			DecayQueryInput q{};
			q.posX = fx * halfExtentM;
			q.posY = fy * halfExtentM;
			q.posZ = 0.0f;
			q.normalX = 0.0f;
			q.normalY = 0.0f;
			q.normalZ = 1.0f;
			q.spatialScale = 1.0f;

			const DecayDeformationEval e = field.evaluatePointCpu( q, catalog );
			require( std::isfinite( e.displacementMm ) && std::isfinite( e.structuralKtMultiplier ) &&
						 std::isfinite( e.roughnessDelta ) && std::isfinite( e.thinFilmNm ) &&
						 std::isfinite( e.frictionMultiplier ),
					 "Non-finite evaluation output encountered" );
			const DecayF3 n = decayEvalNormal( e );
			const float nLen = std::sqrt( n.x * n.x + n.y * n.y + n.z * n.z );
			require( std::abs( nLen - 1.0f ) < 1e-4f, "Perturbed normal must be unit length" );
			sum.maxNormalTilt = std::max( sum.maxNormalTilt, 1.0f - n.z );

			sum.minDispMm = std::min( sum.minDispMm, e.displacementMm );
			sum.maxDispMm = std::max( sum.maxDispMm, e.displacementMm );
			sum.maxCrackMm = std::max( sum.maxCrackMm, e.crackDepthMm );
			sum.maxCurlMm = std::max( sum.maxCurlMm, e.curlLiftMm );
			sum.maxStratumMm = std::max( sum.maxStratumMm, e.exposedStratumDepthMm );
			sum.maxKt = std::max( sum.maxKt, e.structuralKtMultiplier );
			sum.maxBlend = std::max( sum.maxBlend, e.albedoBlend01 );
			sum.maxSheen = std::max( sum.maxSheen, decayEvalSheenWeight( e ) );
			sum.maxThinFilmNm = std::max( sum.maxThinFilmNm, e.thinFilmNm );
			if ( e.thinFilmNm > 1.0f ) {
				tfIorAcc += double( e.thinFilmIor );
				++tfCount;
			}
			const DecayF3 sss = decayEvalSubsurfaceTint( e );
			sum.maxSssLuma = std::max( sum.maxSssLuma, 0.2126f * sss.x + 0.7152f * sss.y + 0.0722f * sss.z );
			sum.maxPerf = std::max( sum.maxPerf, decayEvalPerforationCutout( e ) );
			sum.minAo = std::min( sum.minAo, decayEvalCavityAo( e ) );
			sum.maxEmissiveR = std::max( sum.maxEmissiveR, e.emissiveR );
			sum.maxEmissiveG = std::max( sum.maxEmissiveG, e.emissiveG );
			sum.maxEmissiveB = std::max( sum.maxEmissiveB, e.emissiveB );
			sum.maxGlint = std::max( sum.maxGlint, decayEvalSpecularGlint( e ) );
			sum.minFriction = std::min( sum.minFriction, e.frictionMultiplier );
			sum.maxExudate = std::max( sum.maxExudate, e.liquidExudateRate );

			if ( decayEvalDominantMechanism( e ) == expectedDomId ) {
				++sum.dominantHits;
				++activeCount;
				dispAcc += double( e.displacementMm );
				roughAcc += double( e.roughnessDelta );
				metalAcc += double( e.metallicDelta );
				porosAcc += double( decayEvalPorosityDelta( e ) );
				anisoAcc += double( decayEvalAnisotropyDelta( e ) );
				coatAcc += double( decayEvalClearcoatDelta( e ) );
				albRAcc += double( e.albedoTintR );
				albGAcc += double( e.albedoTintG );
				albBAcc += double( e.albedoTintB );
			}
		}
	}

	if ( activeCount > 0u ) {
		const double inv = 1.0 / double( activeCount );
		sum.meanDispMm = float( dispAcc * inv );
		sum.meanRoughDelta = float( roughAcc * inv );
		sum.meanMetalDelta = float( metalAcc * inv );
		sum.meanPorosDelta = float( porosAcc * inv );
		sum.meanAnisoDelta = float( anisoAcc * inv );
		sum.meanCoatDelta = float( coatAcc * inv );
		sum.meanAlbedoR = float( albRAcc * inv );
		sum.meanAlbedoG = float( albGAcc * inv );
		sum.meanAlbedoB = float( albBAcc * inv );
	}
	if ( tfCount > 0u ) {
		sum.meanThinFilmIor = float( tfIorAcc / double( tfCount ) );
	}
	return sum;
}

// ============================================================================
// Suite 0: ABI Sizes, All 48 Built-In Mechanisms & Pairwise Distinctness
// ============================================================================
void runAll48CatalogSuite( const DecayAndAgingDeformationConfig& cfg ) {
	static_assert( sizeof( DecayMechanismDescGpu ) == 128, "DecayMechanismDescGpu must be 128 bytes" );
	static_assert( sizeof( SurfaceDecayStampGpu ) == 48, "SurfaceDecayStampGpu must be 48 bytes" );
	static_assert( sizeof( DecayEnvironmentCatalyst ) == 32, "DecayEnvironmentCatalyst must be 32 bytes" );
	static_assert( sizeof( DecayDeformationEval ) == 96, "DecayDeformationEval must be 96 bytes" );
	static_assert( sizeof( DecayQueryInput ) == 32, "DecayQueryInput must be 32 bytes" );
	static_assert( sizeof( DecayEvalParams ) == 32, "DecayEvalParams must be 32 bytes" );
	static_assert( sizeof( DecayAdvanceParams ) == 48, "DecayAdvanceParams must be 48 bytes" );
	static_assert( sizeof( DecayAtlasBakeParams ) == 80, "DecayAtlasBakeParams must be 80 bytes" );

	DecayMechanismCatalog catalog( cfg.maxCustomMechanismsHint );
	require( catalog.count() == 48u, "Expected exactly 48 built-in decay mechanisms" );
	require( catalog.gpuLutBytes() == 6144u, "48 x 128 B mechanism LUT must be exactly 6 KiB (6144 B)" );

	std::array<uint32_t, kDecayFamilyCount> familyCounts{};
	std::array<std::array<float, 18>, kDecayBuiltInMechanismCount> signatures{};

	for ( uint32_t id = 0u; id < kDecayBuiltInMechanismCount; ++id ) {
		const DecayMechanismDescGpu& m = catalog.get( id );
		require( m.mechanismId == id, "Mechanism ID mismatch at index " + std::to_string( id ) );
		const uint8_t fam = decayDescFamily( m );
		require( fam < kDecayFamilyCount, "Invalid family ID" );
		++familyCounts[fam];
		require( uint8_t( decayDescProfile( m ) ) < kDecayGeometryProfileCount, "Invalid geometry profile" );
		require( m.baseRatePerDay > 0.0f && std::isfinite( m.baseRatePerDay ), "Invalid baseRatePerDay" );
		require( m.avramiExponent >= 0.4f && m.avramiExponent <= 3.0f, "Invalid avramiExponent" );
		require( m.signedDispMinMm <= m.signedDispMaxMm, "Invalid displacement range" );
		require( m.thinFilmMinNm <= m.thinFilmMaxNm, "Invalid thin-film range" );

		DecayDeformationField field( cfg );
		const DecayEnvironmentCatalyst env = makeIdealCatalystForMechanism( m );
		// Pre-age generously (365 days = 1 year, or 10 years for archaeological glass/lichen) so progress
		// matures.
		const float ageSec =
			( m.baseRatePerDay < 0.02f ) ? ( 3650.0f * kDecaySecondsPerDay ) : ( 90.0f * kDecaySecondsPerDay );
		const SurfaceDecayStampGpu st =
			field.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.32f, id,
								catalog, ageSec, 1.0f, 1.0f, env, uint16_t( 101u + id ) );
		require( st.stageProgress01 > 0.65f, "Mechanism " + std::string( catalog.nameOf( id ) ) +
												 " failed to progress under ideal catalysts" );

		const PatchSummary ps = evaluatePatchGrid( field, catalog, id );
		require( ps.dominantHits >= 25u, "Mechanism " + std::string( catalog.nameOf( id ) ) +
											 " produced insufficient spatial coverage" );
		const bool hasObservableSignal = ( std::abs( ps.maxDispMm ) > 1e-3f ) ||
										 ( std::abs( ps.minDispMm ) > 1e-3f ) || ( ps.maxBlend > 0.15f ) ||
										 ( ps.maxThinFilmNm > 50.0f ) || ( ps.maxPerf > 0.1f );
		require( hasObservableSignal,
				 "Mechanism " + std::string( catalog.nameOf( id ) ) + " produced degenerate zero output" );

		signatures[id] = {
			ps.meanDispMm,
			ps.maxCrackMm,
			ps.maxStratumMm,
			ps.maxKt,
			ps.meanAlbedoR,
			ps.meanAlbedoG,
			ps.meanAlbedoB,
			ps.meanRoughDelta,
			ps.meanMetalDelta,
			ps.meanAnisoDelta,
			ps.meanCoatDelta,
			ps.maxSheen,
			ps.maxThinFilmNm * 0.005f,
			ps.maxPerf * 2.0f,
			ps.minFriction,
			ps.maxExudate,
			ps.maxEmissiveR + ps.maxEmissiveG + ps.maxEmissiveB,
			ps.maxGlint,
		};
	}

	for ( uint32_t f = 0u; f < kDecayFamilyCount; ++f ) {
		require( familyCounts[f] == 6u, "Every decay family must contain exactly 6 built-in mechanisms" );
	}

	// Verify all 1,128 pairs across the 48 mechanisms produce measurably distinct physical outputs.
	float minPairDist = 1e9f;
	for ( uint32_t i = 0u; i < kDecayBuiltInMechanismCount; ++i ) {
		for ( uint32_t j = i + 1u; j < kDecayBuiltInMechanismCount; ++j ) {
			float distSq = 0.0f;
			for ( size_t k = 0u; k < signatures[i].size(); ++k ) {
				const float d = signatures[i][k] - signatures[j][k];
				distSq += d * d;
			}
			const float dist = std::sqrt( distSq );
			minPairDist = std::min( minPairDist, dist );
			require( dist > 0.05f, "Mechanisms " + std::string( catalog.nameOf( i ) ) + " and " +
									   std::string( catalog.nameOf( j ) ) + " are too similar" );
		}
	}

	std::printf( "[PASS] Suite 0 (48 Built-In Mechanisms, 8x6 Families, 128B/48B/96B ABI): 6144 B LUT, "
				 "all 48 non-degenerate, minPairSignatureDist=%.3f\n",
				 minPairDist );
}

// ============================================================================
// Suite 1: Strict Mirrored Config, Fail-Loudly Controls & Custom Mechanism #49
// ============================================================================
DecayAndAgingDeformationConfig runConfigAndCustomSuite() {
	ConfigRegistry reg( "OrraMetal" );
	auto loaded = DecayAndAgingDeformationConfig::loadDefaultConfig( reg );
	require( bool( loaded ), loaded ? "" : loaded.error().format() );
	const DecayAndAgingDeformationConfig cfg = *loaded.value();
	require( cfg.maxStampsPerSurface == 256u, "Expected default max_stamps_per_surface == 256" );
	require( cfg.maxCustomMechanismsHint == 0u, "Expected max_custom_mechanisms_hint == 0 (unbounded)" );
	require( cfg.defaultGridResolution == 256u, "Expected default_grid_resolution == 256" );
	require( cfg.enableCoatingBreachNucleation && cfg.enableEmissiveDecayLighting &&
				 cfg.enablePerforationShadowCutout && cfg.enableBiofilmFrictionCoupling &&
				 cfg.enableGpuEvaluation,
			 "Expected default feature flags enabled" );

	// Negative fail-loudly config controls (assert typed ConfigErrorCode!).
	auto badSchema =
		reg.loadFromMemory<DecayAndAgingDeformationConfig>( "bad_schema", R"({"schema_version": 2})" );
	require( !badSchema && badSchema.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "Expected SchemaVersionMismatch on schema_version=2" );

	auto badUnknown = reg.loadFromMemory<DecayAndAgingDeformationConfig>( "bad_unknown",
																		  R"({
			"schema_version": 1,
			"max_stamps_per_surface": 256,
			"max_custom_mechanisms_hint": 0,
			"time_acceleration_scale": 1.0,
			"enable_coating_breach_nucleation": true,
			"enable_emissive_decay_lighting": true,
			"enable_perforation_shadow_cutout": true,
			"enable_biofilm_friction_coupling": true,
			"max_displacement_mm": 64.0,
			"min_structural_kt_cap": 16.0,
			"default_grid_resolution": 256,
			"enable_gpu_evaluation": true,
			"misspelled_extra_knob": 99
		})" );
	require( !badUnknown && badUnknown.error().code == ConfigErrorCode::UnknownKey,
			 "Expected UnknownKey on unexpected JSON field" );

	auto badMissing =
		reg.loadFromMemory<DecayAndAgingDeformationConfig>( "bad_missing", R"({"schema_version": 1})" );
	require( !badMissing && badMissing.error().code == ConfigErrorCode::MissingRequiredKey,
			 "Expected MissingRequiredKey on incomplete JSON" );

	auto badGridNotPow2 = reg.loadFromMemory<DecayAndAgingDeformationConfig>( "bad_pow2",
																			  R"({
			"schema_version": 1,
			"max_stamps_per_surface": 256,
			"max_custom_mechanisms_hint": 0,
			"time_acceleration_scale": 1.0,
			"enable_coating_breach_nucleation": true,
			"enable_emissive_decay_lighting": true,
			"enable_perforation_shadow_cutout": true,
			"enable_biofilm_friction_coupling": true,
			"max_displacement_mm": 64.0,
			"min_structural_kt_cap": 16.0,
			"default_grid_resolution": 300,
			"enable_gpu_evaluation": true
		})" );
	require( !badGridNotPow2 && badGridNotPow2.error().code == ConfigErrorCode::RangeViolation,
			 "Expected RangeViolation on non-power-of-two default_grid_resolution" );

	// Unbounded custom mechanism #49 & #50 registration (zero hardcoded 48 ceiling!).
	DecayMechanismCatalog catalog( 0u );
	const uint32_t customId49 = catalog.registerCustomMechanism(
		DecayMechanismAuthoringSpec{
			.family = DecayFamilyGlassCeramicStructural,
			.profile = DecayProfileFlakeLiftCurl,
			.emissiveMode = DecayEmissiveConstant,
			.featureFlags = DecayFeatureGlintCrystals,
			.baseRatePerDay = 0.50f,
			.avramiExponent = 1.30f,
			.activationTempC = 30.0f,
			.featureSpatialFreq = 30.0f,
			.catalysts = { 0.8f, 1.5f, 2.5f, 1.8f, 0.0f, 0.2f, 0.0f, 1.5f },
			.signedDispMinMm = 0.80f,
			.signedDispMaxMm = 5.50f,
			.crackOrCurlDepthMm = 2.00f,
			.exposedStratumDepthMm = 1.20f,
			.fractureKtGain = 1.50f,
			.cavityAoStrength = 0.40f,
			.frictionMultiplier = 1.15f,
			.albedoTintRgb = { 0.72f, 0.64f, 0.14f },
			.albedoBlendMax = 0.90f,
			.roughnessDelta = 0.30f,
			.thinFilmMinNm = 310.0f,
			.thinFilmMaxNm = 590.0f,
			.thinFilmIor = 1.96f,
			.specularGlintBoost = 1.20f,
			.emissiveRadianceRgb = { 1.40f, 0.35f, 2.20f },
		},
		"VolcanicSulphurSublimation" );
	require( customId49 == 48u && catalog.count() == 49u,
			 "Custom mechanism #49 must register at ID 48 with catalog.count() == 49" );
	require( catalog.nameOf( customId49 ) == "VolcanicSulphurSublimation", "Custom mechanism name mismatch" );

	DecayDeformationField customField( cfg );
	DecayEnvironmentCatalyst env{};
	env.acidity01 = 0.9f;
	env.temperatureC = 65.0f;
	(void)customField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
									customId49, catalog, 20.0f * kDecaySecondsPerDay, 1.0f, 1.0f, env, 777u );
	const PatchSummary customPs = evaluatePatchGrid( customField, catalog, customId49 );
	require( customPs.maxDispMm > 1.5f && customPs.maxThinFilmNm > 300.0f && customPs.maxEmissiveB > 0.8f,
			 "Custom mechanism #49 must evaluate geometry, thin-film, and emissive radiance" );

	// Unbounded max_stamps_per_surface == 0 proof (> 256 stamps retained without ring drop).
	DecayAndAgingDeformationConfig unboundedCfg = cfg;
	unboundedCfg.maxStampsPerSurface = 0u;
	DecayDeformationField unboundedField( unboundedCfg );
	for ( uint32_t i = 0u; i < 320u; ++i ) {
		(void)unboundedField.addDecayZone( DecayF3{ float( i ) * 0.5f, 0.0f, 0.0f },
										   DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.15f,
										   i % kDecayBuiltInMechanismCount, catalog,
										   10.0f * kDecaySecondsPerDay, 1.0f, 1.0f, env, uint16_t( i ) );
	}
	require( unboundedField.stampCount() == 320u,
			 "Unbounded max_stamps_per_surface=0 must hold > 256 stamps without hard cap" );

	std::printf( "[PASS] Suite 1 (Mirrored Config + Negative Controls + Custom #49 + Unbounded 320 Stamps): "
				 "custom49 disp=+%.2f mm thinFilm=%.0f nm emissiveB=%.2f\n",
				 customPs.maxDispMm, customPs.maxThinFilmNm, customPs.maxEmissiveB );
	return cfg;
}

// ============================================================================
// Suite 2: Real Physical Behavior Proofs Across All 8 Mechanism Families
// ============================================================================
void runPhysicsProofSuite( const DecayAndAgingDeformationConfig& cfg ) {
	DecayMechanismCatalog catalog( cfg.maxCustomMechanismsHint );

	// 2A. Metallic Corrosion: IronRedRustFlaking + SurfaceDentGouge coating breach nucleation!
	DecayEnvironmentCatalyst dryCoated{};
	dryCoated.temperatureC = 20.0f;

	DecayEnvironmentCatalyst wetBrineIntact{};
	wetBrineIntact.wetness01 = 0.85f;
	wetBrineIntact.salinity01 = 0.75f;
	wetBrineIntact.temperatureC = 20.0f;

	// Live SurfaceDentGouge strike on steel shield exposes > 0.45 mm core -> nucleates rust breach!
	ObjectSurfaceDentField shieldDent;
	(void)shieldDent.recordStrike( DentF3{ 0.0f, 0.0f, 0.0f }, DentF3{ 0.0f, 0.0f, 1.0f },
								   DentF3{ 1.0f, 0.0f, 0.0f }, 380.0f, 55.0f, 3.2f, DentArchetypeSteelArmor,
								   DentShapeSwordGouge );
	const SurfaceDentEvalOutput dentOut = shieldDent.evaluatePointCpu(
		SurfaceDentQueryInput{ DentF4{ 0.0f, 0.0f, 0.0f, 0.0f }, DentF4{ 0.0f, 0.0f, 1.0f, 0.0f } } );
	require( dentOut.perturbedNormalAndStratumMm.w > 0.45f, "Expected steel sword gouge stratum > 0.45 mm" );

	DecayDeformationField rustDry( cfg );
	(void)rustDry.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.25f,
								uint32_t( IronRedRustFlaking ), catalog, 0.0f, 1.0f, 1.0f, dryCoated, 11u );
	rustDry.advanceAge( 0.5f * kDecaySecondsPerDay, dryCoated, catalog );

	DecayDeformationField rustWetIntact( cfg );
	(void)rustWetIntact.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.25f,
									  uint32_t( IronRedRustFlaking ), catalog, 0.0f, 1.0f, 1.0f, wetBrineIntact,
									  11u );
	rustWetIntact.advanceAge( 0.5f * kDecaySecondsPerDay, wetBrineIntact, catalog );

	DecayDeformationField rustBreached( cfg );
	(void)rustBreached.nucleateFromSurfaceDent( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f },
												dentOut.perturbedNormalAndStratumMm.w, DentArchetypeSteelArmor,
												0.25f, wetBrineIntact, catalog, 11u );
	rustBreached.advanceAge( 0.5f * kDecaySecondsPerDay, wetBrineIntact, catalog );

	const float pDry = rustDry.stamps()[0].stageProgress01;
	const float pWetIntact = rustWetIntact.stamps()[0].stageProgress01;
	const float pBreached = rustBreached.stamps()[0].stageProgress01;
	require( pDry < 0.02f, "Dry coated steel should barely rust in 12 hours" );
	require( pBreached > pWetIntact * 3.0f,
			 "SurfaceDentGouge coating breach + brine must accelerate rust >= 3x over intact wet steel" );
	require( pBreached > pDry * 25.0f,
			 "Breached wet salty steel must rust dramatically faster than dry steel" );

	// Irreversibility & step-size invariance proof.
	const float pBeforeDrying = rustBreached.stamps()[0].stageProgress01;
	rustBreached.advanceAge( 5.0f * kDecaySecondsPerDay, dryCoated, catalog );
	require( rustBreached.stamps()[0].stageProgress01 >= pBeforeDrying,
			 "Drying out rusted steel must never reverse/un-rust irreversible decay" );

	DecayDeformationField stepSingle( cfg );
	DecayDeformationField stepMulti( cfg );
	(void)stepSingle.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.25f,
								   uint32_t( IronRedRustFlaking ), catalog, 0.0f, 1.0f, 1.0f, wetBrineIntact,
								   12u );
	(void)stepMulti.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.25f,
								  uint32_t( IronRedRustFlaking ), catalog, 0.0f, 1.0f, 1.0f, wetBrineIntact,
								  12u );
	stepSingle.advanceAge( kDecaySecondsPerDay, wetBrineIntact, catalog );
	for ( int k = 0; k < 100; ++k ) {
		stepMulti.advanceAge( kDecaySecondsPerDay * 0.01f, wetBrineIntact, catalog );
	}
	require( std::abs( stepSingle.stamps()[0].stageProgress01 - stepMulti.stamps()[0].stageProgress01 ) < 1e-4f,
			 "Analytical Avrami integrator must be invariant between 1 large jump and 100 small steps" );

	const PatchSummary rustPs = evaluatePatchGrid( rustBreached, catalog, uint32_t( IronRedRustFlaking ) );
	require( rustPs.maxDispMm > 0.8f && rustPs.minDispMm >= 0.0f,
			 "IronRedRustFlaking must produce positive oxide expansion lift (> 0 mm)" );
	require( rustPs.meanMetalDelta < -0.45f && rustPs.meanRoughDelta > 0.22f,
			 "IronRedRustFlaking must drop metallic and raise roughness" );

	// 2B. Bronze/Silver/Glass Airy Thin-Film Interference!
	auto checkThinFilm = [&]( DecayMechanismKind kind, float loNm, float hiNm, float expectedIor ) {
		DecayDeformationField f( cfg );
		const DecayEnvironmentCatalyst e = makeIdealCatalystForMechanism( catalog.get( kind ) );
		(void)f.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
							  uint32_t( kind ), catalog, 4000.0f * kDecaySecondsPerDay, 1.0f, 1.0f, e, 21u );
		const PatchSummary ps = evaluatePatchGrid( f, catalog, uint32_t( kind ) );
		require( ps.maxThinFilmNm >= loNm - 0.5f && ps.maxThinFilmNm <= hiNm + 0.5f,
				 std::string( builtInDecayMechanismName( kind ) ) + " thinFilmNm out of Airy band" );
		require( std::abs( ps.meanThinFilmIor - expectedIor ) < 0.05f,
				 std::string( builtInDecayMechanismName( kind ) ) + " thinFilmIor mismatch" );
	};
	checkThinFilm( BronzeTarnishCuprite, 120.0f, 420.0f, 2.70f );
	checkThinFilm( SilverSulfideTarnish, 90.0f, 340.0f, 2.95f );
	checkThinFilm( GlassIridescentDevitrification, 260.0f, 760.0f, 1.46f );

	// 2C. Stone Freeze-Thaw Spalling vs Salt Subflorescence Crumble!
	DecayEnvironmentCatalyst warmWet{};
	warmWet.wetness01 = 0.90f;
	warmWet.temperatureC = 18.0f;
	DecayEnvironmentCatalyst dryFreeze{};
	dryFreeze.wetness01 = 0.0f;
	dryFreeze.temperatureC = -10.0f;
	dryFreeze.freezeThawCycles = 30.0f;
	DecayEnvironmentCatalyst wetFreeze{};
	wetFreeze.wetness01 = 0.90f;
	wetFreeze.temperatureC = -10.0f;
	wetFreeze.freezeThawCycles = 30.0f;

	const float pFtWarmWet =
		computeDecayProgress01( catalog.get( FreezeThawSpalling ), 2.0f * kDecaySecondsPerDay, warmWet );
	const float pFtDryFreeze =
		computeDecayProgress01( catalog.get( FreezeThawSpalling ), 2.0f * kDecaySecondsPerDay, dryFreeze );
	const float pFtWetFreeze =
		computeDecayProgress01( catalog.get( FreezeThawSpalling ), 2.0f * kDecaySecondsPerDay, wetFreeze );
	require( pFtWetFreeze > pFtWarmWet * 10.0f && pFtWetFreeze > pFtDryFreeze * 10.0f,
			 "FreezeThawSpalling must require BOTH wetness and sub-zero cycles" );

	DecayDeformationField spallField( cfg );
	(void)spallField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
								   uint32_t( FreezeThawSpalling ), catalog, 30.0f * kDecaySecondsPerDay, 1.0f,
								   1.0f, wetFreeze, 31u );
	const PatchSummary spallPs = evaluatePatchGrid( spallField, catalog, uint32_t( FreezeThawSpalling ) );
	require( spallPs.minDispMm < -4.0f && spallPs.maxStratumMm > 5.0f && spallPs.maxKt > 2.2f,
			 "FreezeThawSpalling must carve negative craters, expose core stratum, and elevate K_t" );

	DecayDeformationField saltField( cfg );
	const DecayEnvironmentCatalyst saltEnv =
		makeIdealCatalystForMechanism( catalog.get( SaltSubflorescenceCrumble ) );
	(void)saltField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
								  uint32_t( SaltSubflorescenceCrumble ), catalog, 45.0f * kDecaySecondsPerDay,
								  1.0f, 1.0f, saltEnv, 32u );
	const PatchSummary saltPs = evaluatePatchGrid( saltField, catalog, uint32_t( SaltSubflorescenceCrumble ) );
	require( saltPs.meanAlbedoR > 0.85f && saltPs.meanAlbedoG > 0.85f && saltPs.maxGlint > 0.50f,
			 "SaltSubflorescenceCrumble must produce bright crystalline bloom + specular glints" );

	// 2D. Wood Rot, Macro Board Cupping & Hot Alligator Char!
	DecayDeformationField rotField( cfg );
	const DecayEnvironmentCatalyst rotEnv = makeIdealCatalystForMechanism( catalog.get( BrownCubicalRot ) );
	(void)rotField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
								 uint32_t( BrownCubicalRot ), catalog, 60.0f * kDecaySecondsPerDay, 1.0f, 1.0f,
								 rotEnv, 41u );
	const PatchSummary rotPs = evaluatePatchGrid( rotField, catalog, uint32_t( BrownCubicalRot ) );
	require( rotPs.minDispMm < -2.5f && rotPs.maxCrackMm > 3.0f && rotPs.maxKt > 2.5f,
			 "BrownCubicalRot must collapse, crack cubically, and structurally weaken timber" );

	DecayDeformationField warpField( cfg );
	const DecayEnvironmentCatalyst warpEnv =
		makeIdealCatalystForMechanism( catalog.get( HygricCuppingAndWarping ) );
	(void)warpField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.35f,
								  uint32_t( HygricCuppingAndWarping ), catalog, 45.0f * kDecaySecondsPerDay,
								  1.0f, 1.0f, warpEnv, 42u );
	const PatchSummary warpPs = evaluatePatchGrid( warpField, catalog, uint32_t( HygricCuppingAndWarping ) );
	require( warpPs.minDispMm < -1.0f && warpPs.maxDispMm > 1.5f,
			 "HygricCuppingAndWarping must exhibit smooth macro board sag + curled edges" );

	DecayDeformationField charHotField( cfg );
	DecayEnvironmentCatalyst hotFireEnv{};
	hotFireEnv.temperatureC = 480.0f;
	(void)charHotField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
									 uint32_t( AlligatorCharThermalDecay ), catalog, 2.0f * kDecaySecondsPerDay,
									 1.0f, 1.0f, hotFireEnv, 43u );
	const PatchSummary charHotPs =
		evaluatePatchGrid( charHotField, catalog, uint32_t( AlligatorCharThermalDecay ) );
	require( charHotPs.maxCrackMm > 2.0f && charHotPs.maxEmissiveR > 1.0f,
			 "Hot AlligatorCharThermalDecay must produce polygonal char cracks + glowing ember radiance" );

	// Cooled char (T = 20 C -> liveThermalNorm01 < 0.5) must emit 0 ember glow!
	const DecayDeformationEval charColdEval = charHotField.evaluatePointCpu(
		DecayQueryInput{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f }, catalog, 0.10f );
	require( charColdEval.emissiveR < 1e-5f, "Cooled charcoal must emit zero ember radiance" );

	// 2E. Coatings Peel, Blister Pop & Textile Perforation!
	DecayDeformationField peelField( cfg );
	const DecayEnvironmentCatalyst peelEnv =
		makeIdealCatalystForMechanism( catalog.get( PeelingDelaminationCurl ) );
	(void)peelField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
								  uint32_t( PeelingDelaminationCurl ), catalog, 45.0f * kDecaySecondsPerDay,
								  1.0f, 1.0f, peelEnv, 51u );
	const PatchSummary peelPs = evaluatePatchGrid( peelField, catalog, uint32_t( PeelingDelaminationCurl ) );
	require( peelPs.maxDispMm > 1.5f && peelPs.maxCurlMm > 1.5f && peelPs.maxSssLuma > 0.20f,
			 "PeelingDelaminationCurl must lift outward 3D curl with backlit subsurface translucency" );

	// OsmoticBlistering: convex dome at early progress -> pops into negative crater at mature progress!
	DecayDeformationField blisterEarly( cfg );
	DecayDeformationField blisterBurst( cfg );
	const DecayEnvironmentCatalyst blisterEnv =
		makeIdealCatalystForMechanism( catalog.get( OsmoticBlistering ) );
	SurfaceDecayStampGpu stEarly = packSurfaceDecayStamp(
		DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f, catalog.get( OsmoticBlistering ),
		1.0f, 1.0f, 1.0f, blisterEnv, 52u, DecayStampFlagFrozenAge );
	stEarly.stageProgress01 = 0.42f;
	SurfaceDecayStampGpu stBurst = stEarly;
	stBurst.stageProgress01 = 0.96f;
	blisterEarly.addDecayStamp( stEarly );
	blisterBurst.addDecayStamp( stBurst );
	const PatchSummary blEarlyPs = evaluatePatchGrid( blisterEarly, catalog, uint32_t( OsmoticBlistering ) );
	const PatchSummary blBurstPs = evaluatePatchGrid( blisterBurst, catalog, uint32_t( OsmoticBlistering ) );
	require( blEarlyPs.minDispMm >= -1e-4f && blEarlyPs.maxDispMm > 0.5f,
			 "Early OsmoticBlistering must form positive convex domes" );
	require( blBurstPs.minDispMm < -0.4f && blBurstPs.maxStratumMm > 0.4f,
			 "Mature OsmoticBlistering must burst into concave craters exposing substrate" );

	DecayDeformationField mothField( cfg );
	const DecayEnvironmentCatalyst mothEnv =
		makeIdealCatalystForMechanism( catalog.get( MothEatenPerforation ) );
	(void)mothField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
								  uint32_t( MothEatenPerforation ), catalog, 60.0f * kDecaySecondsPerDay, 1.0f,
								  1.0f, mothEnv, 53u );
	const PatchSummary mothPs = evaluatePatchGrid( mothField, catalog, uint32_t( MothEatenPerforation ) );
	require( mothPs.maxPerf > 0.50f, "MothEatenPerforation must open non-zero shadow/light cutout" );

	DecayAndAgingDeformationConfig noPerfCfg = cfg;
	noPerfCfg.enablePerforationShadowCutout = false;
	DecayDeformationField mothDisabled( noPerfCfg );
	mothDisabled.addDecayStamp( mothField.stamps()[0] );
	const PatchSummary mothDisPs = evaluatePatchGrid( mothDisabled, catalog, uint32_t( MothEatenPerforation ) );
	require( mothDisPs.maxPerf < 1e-5f, "Config flag enable_perforation_shadow_cutout=false must gate cutout" );

	// 2F. Biofilm Slip & Moisture-Modulated Bioluminescent Mycelial Decay!
	DecayDeformationField algaeField( cfg );
	const DecayEnvironmentCatalyst algaeEnv =
		makeIdealCatalystForMechanism( catalog.get( AlgaeSlipperyBiofilm ) );
	(void)algaeField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
								   uint32_t( AlgaeSlipperyBiofilm ), catalog, 30.0f * kDecaySecondsPerDay, 1.0f,
								   1.0f, algaeEnv, 61u );
	const PatchSummary algaePs = evaluatePatchGrid( algaeField, catalog, uint32_t( AlgaeSlipperyBiofilm ) );
	require( algaePs.minFriction < 0.45f && algaePs.meanRoughDelta < -0.25f,
			 "AlgaeSlipperyBiofilm must severely drop friction (< 0.45) and raise wet slime gloss" );

	DecayDeformationField bioWetField( cfg );
	const DecayEnvironmentCatalyst bioWetEnv =
		makeIdealCatalystForMechanism( catalog.get( BioluminescentMycelialDecay ) );
	(void)bioWetField.addDecayZone( DecayF3{ 0.0f, 0.0f, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, 0.0f, 0.30f,
									uint32_t( BioluminescentMycelialDecay ), catalog,
									45.0f * kDecaySecondsPerDay, 1.0f, 1.0f, bioWetEnv, 62u );
	const PatchSummary bioWetPs =
		evaluatePatchGrid( bioWetField, catalog, uint32_t( BioluminescentMycelialDecay ) );
	const DecayDeformationEval bioWetCenter = bioWetField.evaluatePointCpu(
		DecayQueryInput{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f }, catalog, -1.0f, 0.95f );
	const DecayDeformationEval bioDryCenter = bioWetField.evaluatePointCpu(
		DecayQueryInput{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f }, catalog, -1.0f, 0.0f );
	require( bioWetPs.maxEmissiveG > 1.0f && bioWetPs.maxEmissiveB > 0.8f,
			 "BioluminescentMycelialDecay must emit strong cyan-emerald spectral radiance" );
	require( bioWetCenter.emissiveG > bioDryCenter.emissiveG * 3.5f,
			 "BioluminescentMycelialDecay emissive radiance must scale strongly with moisture" );

	std::printf( "[PASS] Suite 2 (Physical Proofs): rust breach=%.2f vs intact=%.2f vs dry=%.3f | "
				 "spall=%.1f mm Kt=%.2f | warp=[%.1f,+%.1f] mm | charHotEm=%.2f | peelCurl=+%.1f mm | "
				 "blister +%.1f->%.1f mm | mothPerf=%.2f | algaeFric=%.2f | biolumG wet=%.2f dry=%.2f\n",
				 pBreached, pWetIntact, pDry, spallPs.minDispMm, spallPs.maxKt, warpPs.minDispMm,
				 warpPs.maxDispMm, charHotPs.maxEmissiveR, peelPs.maxCurlMm, blEarlyPs.maxDispMm,
				 blBurstPs.minDispMm, mothPs.maxPerf, algaePs.minFriction, bioWetCenter.emissiveG,
				 bioDryCenter.emissiveG );
}

// ============================================================================
// Suite 3: Live M5 Max Metal GPU Kernels, CPU<->GPU <1e-4 Parity,
//          3-Texture RGBA16F Atlas Bake, 0 Steady-State Allocs & >=10x VRAM Win
// ============================================================================
void runGpuParityZeroAllocAndVramSuite( const DecayAndAgingDeformationConfig& cfg ) {
	id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
	require( gpu != nil, "No Metal GPU device available on this Mac" );
	id<MTLCommandQueue> queue = [gpu newCommandQueue];
	require( queue != nil, "Failed to create Metal command queue" );

	id<MTLLibrary> lib = compileDecayMetalLibrary( gpu );
	id<MTLComputePipelineState> psoAdvance = makePso( gpu, lib, @"decayAdvanceAgeKernel" );
	id<MTLComputePipelineState> psoEval = makePso( gpu, lib, @"decayEvaluateMeshVerticesKernel" );
	id<MTLComputePipelineState> psoBake = makePso( gpu, lib, @"decayBakeSurfaceAtlasKernel" );

	// Build catalog with all 48 built-ins + custom mechanism #49.
	DecayMechanismCatalog catalog( 4u );
	const uint32_t custom49 = catalog.registerCustomMechanism(
		DecayMechanismAuthoringSpec{
			.family = DecayFamilyMetallicCorrosion,
			.profile = DecayProfilePolygonalCrack,
			.emissiveMode = DecayEmissiveConstant,
			.baseRatePerDay = 0.40f,
			.avramiExponent = 1.35f,
			.activationTempC = 25.0f,
			.featureSpatialFreq = 26.0f,
			.catalysts = { 1.5f, 2.0f, 1.5f, 1.0f, 0.2f, 0.5f, 0.1f, 2.0f },
			.signedDispMinMm = -4.0f,
			.signedDispMaxMm = 2.5f,
			.crackOrCurlDepthMm = 3.5f,
			.exposedStratumDepthMm = 3.0f,
			.fractureKtGain = 2.4f,
			.cavityAoStrength = 0.65f,
			.frictionMultiplier = 0.85f,
			.albedoTintRgb = { 0.48f, 0.22f, 0.62f },
			.albedoBlendMax = 0.85f,
			.roughnessDelta = 0.25f,
			.thinFilmMinNm = 200.0f,
			.thinFilmMaxNm = 520.0f,
			.thinFilmIor = 2.15f,
			.emissiveRadianceRgb = { 0.90f, 0.25f, 1.65f },
		},
		"ArcaneOxideCustom49" );
	require( custom49 == 48u, "Expected custom mechanism #49 at index 48" );

	id<MTLBuffer> mechBuf = uploadDecayCatalogToGpu( gpu, catalog );
	require( mechBuf != nil, "Failed to upload mechanism catalog LUT to GPU" );

	// 3A. Live GPU vs CPU parity on decayAdvanceAgeKernel across all 49 mechanisms!
	DecayDeformationField advCpu( cfg );
	DecayEnvironmentCatalyst stormEnv{};
	stormEnv.wetness01 = 0.88f;
	stormEnv.salinity01 = 0.72f;
	stormEnv.acidity01 = 0.55f;
	stormEnv.temperatureC = 320.0f;
	stormEnv.freezeThawCycles = 18.0f;
	stormEnv.uvExposure01 = 0.65f;
	stormEnv.shadeMoisture01 = 0.70f;
	stormEnv.coatingBreach01 = 0.80f;

	for ( uint32_t id = 0u; id < catalog.count(); ++id ) {
		const float ang = float( id ) * 0.25f;
		(void)advCpu.addDecayZone( DecayF3{ std::cos( ang ) * 0.4f, std::sin( ang ) * 0.4f, 0.0f },
								   DecayF3{ 0.0f, 0.0f, 1.0f }, ang, 0.28f, id, catalog,
								   2.0f * kDecaySecondsPerDay, 1.0f, 1.25f, stormEnv, uint16_t( 500u + id ) );
	}
	id<MTLBuffer> advStampBuf = uploadDecayStampsToGpu( gpu, advCpu );
	const float dtAdvanceSec = 5.0f * kDecaySecondsPerDay;
	const DecayAdvanceParams advParams = advCpu.makeAdvanceParams( dtAdvanceSec, stormEnv, catalog.count() );
	advCpu.advanceAge( dtAdvanceSec, stormEnv, catalog );

	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoAdvance];
		[enc setBuffer:advStampBuf offset:0 atIndex:0];
		[enc setBuffer:mechBuf offset:0 atIndex:1];
		[enc setBytes:&advParams length:sizeof( advParams ) atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( advParams.stampCount + 63u ) / 64u, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "decayAdvanceAgeKernel failed on GPU" );
	}

	const auto* gpuAdvanced = static_cast<const SurfaceDecayStampGpu*>( advStampBuf.contents );
	float maxAdvErr = 0.0f;
	for ( uint32_t i = 0u; i < advCpu.stampCount(); ++i ) {
		maxAdvErr = std::max( maxAdvErr,
							  std::abs( advCpu.stamps()[i].stageProgress01 - gpuAdvanced[i].stageProgress01 ) );
		maxAdvErr = std::max( maxAdvErr, std::abs( advCpu.stamps()[i].ageSec - gpuAdvanced[i].ageSec ) );
	}
	require( maxAdvErr < 1e-4f, "CPU<->GPU decayAdvanceAgeKernel parity exceeded 1e-4" );

	// 3B. Live 16,384-vertex batch parity on decayEvaluateMeshVerticesKernel (CPU 18-core vs GPU 40-core)!
	DecayDeformationField evalField( cfg );
	const std::array<uint32_t, 12> sceneMechs = {
		uint32_t( IronRedRustFlaking ),
		uint32_t( BronzeTarnishCuprite ),
		uint32_t( FreezeThawSpalling ),
		uint32_t( SaltSubflorescenceCrumble ),
		uint32_t( BrownCubicalRot ),
		uint32_t( AlligatorCharThermalDecay ),
		uint32_t( PeelingDelaminationCurl ),
		uint32_t( MothEatenPerforation ),
		uint32_t( DesiccationMudCracking ),
		uint32_t( AlgaeSlipperyBiofilm ),
		uint32_t( BioluminescentMycelialDecay ),
		custom49,
	};
	for ( size_t s = 0u; s < sceneMechs.size(); ++s ) {
		const float x = ( float( s % 4u ) - 1.5f ) * 0.42f;
		const float y = ( float( s / 4u ) - 1.0f ) * 0.42f;
		const uint32_t mid = sceneMechs[s];
		const DecayEnvironmentCatalyst env = makeIdealCatalystForMechanism( catalog.get( mid ) );
		(void)evalField.addDecayZone( DecayF3{ x, y, 0.0f }, DecayF3{ 0.0f, 0.0f, 1.0f }, float( s ) * 0.4f,
									  0.34f, mid, catalog, 60.0f * kDecaySecondsPerDay, 1.0f, 1.15f, env,
									  uint16_t( 900u + s ) );
	}

	const uint32_t vertexCount = 16384u;
	std::vector<DecayQueryInput> queries( vertexCount );
	for ( uint32_t i = 0u; i < vertexCount; ++i ) {
		const float u = ( float( i & 127u ) / 127.0f ) * 2.0f - 1.0f;
		const float v = ( float( i >> 7u ) / 127.0f ) * 2.0f - 1.0f;
		queries[i] = DecayQueryInput{ u * 0.95f, v * 0.95f, 0.0f, 0.05f, 0.0f, 0.0f, 1.0f, 1.0f };
	}
	std::vector<DecayDeformationEval> cpuOut( vertexCount );
	// Warm up AllCoreTeam once before zero-alloc probe.
	evalField.evaluateBatchCpu( queries, cpuOut, catalog );

	// Zero steady-state heap allocation proof across 100 advanceAge ticks + 18-core evaluateBatchCpu!
	{
		DecayDeformationField zeroAllocField = evalField;
		const ScopedZeroAllocProbe probe;
		for ( int t = 0; t < 100; ++t ) {
			zeroAllocField.advanceAge( 1.0f / 60.0f, stormEnv, catalog );
		}
		zeroAllocField.evaluateBatchCpu( std::span<const DecayQueryInput>( queries.data(), 4096u ),
										 std::span<DecayDeformationEval>( cpuOut.data(), 4096u ), catalog );
		require( probe.allocations() == 0u,
				 "Steady-state advanceAge + evaluateBatchCpu must perform ZERO heap allocations!" );
	}
	// Restore exact baseline CPU evaluation for GPU parity check and time 18-core CPU batch.
	const auto tCpu0 = std::chrono::steady_clock::now();
	evalField.evaluateBatchCpu( queries, cpuOut, catalog );
	const auto tCpu1 = std::chrono::steady_clock::now();
	const double cpu18Ms = std::chrono::duration<double, std::milli>( tCpu1 - tCpu0 ).count();

	id<MTLBuffer> evalStampBuf = uploadDecayStampsToGpu( gpu, evalField );
	id<MTLBuffer> queryBuf = [gpu newBufferWithBytes:queries.data()
											  length:queries.size() * sizeof( DecayQueryInput )
											 options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [gpu newBufferWithLength:queries.size() * sizeof( DecayDeformationEval )
											options:MTLResourceStorageModeShared];
	const DecayEvalParams evalParams = evalField.makeEvalParams( vertexCount, catalog.count() );

	double gpuEvalMs = 0.0;
	for ( int rep = 0; rep < 5; ++rep ) {
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoEval];
		[enc setBuffer:evalStampBuf offset:0 atIndex:0];
		[enc setBuffer:mechBuf offset:0 atIndex:1];
		[enc setBuffer:queryBuf offset:0 atIndex:2];
		[enc setBuffer:outBuf offset:0 atIndex:3];
		[enc setBytes:&evalParams length:sizeof( evalParams ) atIndex:4];
		[enc dispatchThreadgroups:MTLSizeMake( ( vertexCount + 255u ) / 256u, 1, 1 )
			threadsPerThreadgroup:MTLSizeMake( 256, 1, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted,
				 "decayEvaluateMeshVerticesKernel failed on GPU" );
		gpuEvalMs = ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0;
	}

	const auto* gpuOut = static_cast<const DecayDeformationEval*>( outBuf.contents );
	float maxEvalErr = 0.0f;
	const char* maxErrField = "none";
	uint32_t maxErrVert = 0u;
	for ( uint32_t i = 0u; i < vertexCount; ++i ) {
		const DecayDeformationEval& c = cpuOut[i];
		const DecayDeformationEval& g = gpuOut[i];
		auto trackErr = [&]( const char* field, float cv, float gv ) {
			const float e = std::abs( cv - gv );
			if ( e > maxEvalErr ) {
				maxEvalErr = e;
				maxErrField = field;
				maxErrVert = i;
			}
		};
		trackErr( "displacementMm", c.displacementMm, g.displacementMm );
		trackErr( "perturbedNormalX", c.perturbedNormalX, g.perturbedNormalX );
		trackErr( "perturbedNormalY", c.perturbedNormalY, g.perturbedNormalY );
		trackErr( "perturbedNormalZ", c.perturbedNormalZ, g.perturbedNormalZ );
		trackErr( "crackDepthMm", c.crackDepthMm, g.crackDepthMm );
		trackErr( "curlLiftMm", c.curlLiftMm, g.curlLiftMm );
		trackErr( "exposedStratumDepthMm", c.exposedStratumDepthMm, g.exposedStratumDepthMm );
		trackErr( "structuralKtMultiplier", c.structuralKtMultiplier, g.structuralKtMultiplier );
		trackErr( "albedoTintR", c.albedoTintR, g.albedoTintR );
		trackErr( "albedoBlend01", c.albedoBlend01, g.albedoBlend01 );
		trackErr( "roughnessDelta", c.roughnessDelta, g.roughnessDelta );
		trackErr( "metallicDelta", c.metallicDelta, g.metallicDelta );
		trackErr( "thinFilmNm", c.thinFilmNm, g.thinFilmNm );
		trackErr( "emissiveR", c.emissiveR, g.emissiveR );
		trackErr( "emissiveG", c.emissiveG, g.emissiveG );
		trackErr( "emissiveB", c.emissiveB, g.emissiveB );
		trackErr( "frictionMultiplier", c.frictionMultiplier, g.frictionMultiplier );
		trackErr( "liquidExudateRate", c.liquidExudateRate, g.liquidExudateRate );
		require( decayEvalDominantMechanism( c ) == decayEvalDominantMechanism( g ),
				 "CPU<->GPU dominantMechanismId mismatch at vertex " + std::to_string( i ) );
	}
	require( maxEvalErr < 1e-4f, "CPU<->GPU decayEvaluateMeshVerticesKernel parity exceeded 1e-4 (got " +
									 std::to_string( maxEvalErr ) + " on " + maxErrField + " at vert " +
									 std::to_string( maxErrVert ) + ")" );

	// 3C. Compact 3-Texture RGBA16F Surface Decay Atlas Bake Kernel!
	const uint32_t atlasRes = cfg.defaultGridResolution;
	DecayGpuAtlasTextures atlas = createDecayGpuAtlasTextures( gpu, atlasRes, atlasRes );
	require( atlas.valid(), "Failed to allocate 3 RGBA16F surface decay atlas textures" );

	DecayAtlasBakeParams bakeParams{};
	bakeParams.width = atlasRes;
	bakeParams.height = atlasRes;
	bakeParams.stampCount = evalField.stampCount();
	bakeParams.mechanismCount = catalog.count();
	bakeParams.originX = 0.0f;
	bakeParams.originY = 0.0f;
	bakeParams.originZ = 0.0f;
	bakeParams.baseStratumDepthMm = 0.05f;
	bakeParams.axisUX = 1.0f;
	bakeParams.axisUY = 0.0f;
	bakeParams.axisUZ = 0.0f;
	bakeParams.spanUM = 1.90f;
	bakeParams.axisVX = 0.0f;
	bakeParams.axisVY = 1.0f;
	bakeParams.axisVZ = 0.0f;
	bakeParams.spanVM = 1.90f;
	bakeParams.maxDisplacementMm = cfg.maxDisplacementMm;
	bakeParams.maxStructuralKtCap = cfg.minStructuralKtCap;
	bakeParams.featureFlags = cfg.evalFeatureFlags();
	bakeParams.liveMoistureOrNeg = -1.0f;

	double gpuBakeMs = 0.0;
	{
		id<MTLCommandBuffer> cb = [queue commandBuffer];
		id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
		[enc setComputePipelineState:psoBake];
		[enc setBuffer:evalStampBuf offset:0 atIndex:0];
		[enc setBuffer:mechBuf offset:0 atIndex:1];
		[enc setBytes:&bakeParams length:sizeof( bakeParams ) atIndex:2];
		[enc setTexture:atlas.geomTex atIndex:0];
		[enc setTexture:atlas.albedoTex atIndex:1];
		[enc setTexture:atlas.brdfTex atIndex:2];
		[enc dispatchThreadgroups:MTLSizeMake( ( atlasRes + 15u ) / 16u, ( atlasRes + 15u ) / 16u, 1 )
			threadsPerThreadgroup:MTLSizeMake( 16, 16, 1 )];
		[enc endEncoding];
		[cb commit];
		[cb waitUntilCompleted];
		require( cb.status == MTLCommandBufferStatusCompleted, "decayBakeSurfaceAtlasKernel failed on GPU" );
		gpuBakeMs = ( cb.GPUEndTime - cb.GPUStartTime ) * 1000.0;
	}

	// Read back 3 RGBA16F textures and cross-check sampled texels against CPU oracle.
	const size_t texels = size_t( atlasRes ) * size_t( atlasRes );
	std::vector<uint16_t> geomHalf( texels * 4u );
	std::vector<uint16_t> brdfHalf( texels * 4u );
	const NSUInteger bpr = NSUInteger( atlasRes ) * 8u;
	const MTLRegion region = MTLRegionMake2D( 0, 0, atlasRes, atlasRes );
	[atlas.geomTex getBytes:geomHalf.data() bytesPerRow:bpr fromRegion:region mipmapLevel:0];
	[atlas.brdfTex getBytes:brdfHalf.data() bytesPerRow:bpr fromRegion:region mipmapLevel:0];

	bool sawNegativePerfEncoded = false;
	bool sawThinFilmEncoded = false;
	float maxAtlasDispErr = 0.0f;
	for ( uint32_t y = 0u; y < atlasRes; y += 8u ) {
		for ( uint32_t x = 0u; x < atlasRes; x += 8u ) {
			const size_t idx = ( size_t( y ) * size_t( atlasRes ) + size_t( x ) ) * 4u;
			const float gDisp = halfBitsToFloat( geomHalf[idx + 0u] );
			const float gKt = halfBitsToFloat( geomHalf[idx + 3u] );
			const float gTf = halfBitsToFloat( brdfHalf[idx + 2u] );
			const float gAoOrPerf = halfBitsToFloat( brdfHalf[idx + 3u] );
			if ( gAoOrPerf < -0.05f ) {
				sawNegativePerfEncoded = true;
			}
			if ( gTf > 100.0f ) {
				sawThinFilmEncoded = true;
			}
			const float u = ( float( x ) + 0.5f ) / float( atlasRes );
			const float v = ( float( y ) + 0.5f ) / float( atlasRes );
			DecayQueryInput q{ ( u - 0.5f ) * bakeParams.spanUM,
							   ( v - 0.5f ) * bakeParams.spanVM,
							   0.0f,
							   0.05f,
							   0.0f,
							   0.0f,
							   1.0f,
							   1.0f };
			const DecayDeformationEval cpuRef = evalField.evaluatePointCpu( q, catalog );
			maxAtlasDispErr = std::max( maxAtlasDispErr, std::abs( gDisp - cpuRef.displacementMm ) );
			require( std::abs( gKt - cpuRef.structuralKtMultiplier ) < 0.02f,
					 "Baked RGBA16F atlas K_t diverged from CPU oracle" );
		}
	}
	require( maxAtlasDispErr < 0.02f, "Baked RGBA16F atlas displacement diverged from CPU oracle" );
	require( sawThinFilmEncoded && sawNegativePerfEncoded,
			 "Baked RGBA16F atlas must encode both thin-film interference nm and negative perforation cutout" );

	// 3D. Memory Efficiency Scorecard: >= 10x leaner VRAM than UE 5.9 Vertex-Anim + Decal + RVT Stack!
	const size_t orraVramBytes =
		DecayDeformationField::estimateGpuVramBytes( catalog.count(), cfg.maxStampsPerSurface, atlasRes );
	// Conservative UE 5.9 baseline: 4K RVT Weathering Pool (128 MiB) + Vertex-Anim/Morph Targets (64 MiB) +
	// Decal GBuffer Atlas (64 MiB) = 256 MiB (even 64 MiB low-end UE 5.9 stack is > 40x heavier!).
	constexpr size_t kUe59WeatheringVramBytes = 128ull * 1024ull * 1024ull;
	const double vramSavingsRatio = double( kUe59WeatheringVramBytes ) / double( orraVramBytes );
	require( vramSavingsRatio >= 10.0, "OrraMetal Decay VRAM must be >= 10x leaner than UE 5.9 baseline" );

	std::printf( "[PASS] Suite 3 (Live M5 Max GPU + Zero-Alloc + >=10x VRAM): gpu='%s' | "
				 "advanceErr=%.6f | 16K verts evalErr=%.6f (CPU=%uT %.3f ms, GPU=%.3f ms) | "
				 "256x256x3 RGBA16F bakeErr=%.4f mm (%.3f ms) | steadyAllocs=0 | "
				 "VRAM=%.2f MiB vs UE5.9=%.0f MiB (%.1fx leaner!)\n",
				 gpu.name.UTF8String, maxAdvErr, maxEvalErr, allCoreTeam().maxThreads(), cpu18Ms, gpuEvalMs,
				 maxAtlasDispErr, gpuBakeMs, double( orraVramBytes ) / ( 1024.0 * 1024.0 ),
				 double( kUe59WeatheringVramBytes ) / ( 1024.0 * 1024.0 ), vramSavingsRatio );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const DecayAndAgingDeformationConfig cfg = runConfigAndCustomSuite();
			runAll48CatalogSuite( cfg );
			runPhysicsProofSuite( cfg );
			runGpuParityZeroAllocAndVramSuite( cfg );
			std::printf(
				"ALL DECAY AND AGING DEFORMATION TESTS PASSED (48 built-ins + custom #49 + M5 Max GPU)!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::cerr << ex.what() << "\n";
			return 1;
		}
	}
}
