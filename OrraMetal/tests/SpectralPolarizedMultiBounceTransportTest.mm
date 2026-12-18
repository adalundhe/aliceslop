// Live Apple Silicon Metal 3.1 Verification Suite for OrraShader Wave 4A:
//   - OrraMetal/Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.h
//   - OrraMetal/Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.hpp
//   - OrraMetal/Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.metal
//   - OrraMetal/Engine/Config/Shaders/Frontier/spectral_polarized_multi_bounce_transport_config.json
//
// Suites:
//   0. 16-byte POD ABI static_asserts, strict Engine JSON config load, positive
//      overrides, 5 negative controls, and zero-cost disabled path.
//   1. Brewster angle R_p(theta_B) < 1e-5 + linear polarizer glare extinction +
//      Rayleigh 90-deg skylight polarization + Cloude Coherency PSD validation
//      (including negative controls rejecting unphysical Mueller matrices).
//   2. Metallic complex-IOR reflection converting linear polarization into
//      elliptical (|V| > 0) while preserving Q^2 + U^2 + V^2 <= I^2, plus
//      birefringent quarter-wave plate & circular polarizer discrimination.
//   3. GPU-generated 32x32 Kulla-Conty directional-albedo LUT E(mu_o, alpha) +
//      6-slab Belcour/Jakob Adding-Doubling White-Furnace <= 1.005 + rough gold
//      (roughness = 0.9) multi-bounce energy recovery (E_multi > E_single) +
//      Belcour roughness-variance propagation.
//   4. Bispectral 4x4 Donaldson fluorescence (400 nm -> 550/650 nm Stokes shift,
//      strict up-conversion suppression unless multi-photon flagged) +
//      exponential phosphorescence decay + Planck Blackbody peak matching Wien's
//      displacement law (lambda_max * T = 2897.77 um*K) to < 0.1%.
//   5. 100%-element CPU<->GPU parity (< 1e-4, 0 NaN/Inf) across all 4 GPU
//      pipelines + 0 steady-state C++ heap allocations (with concurrent noise).

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Diagnostics/OrraGpuParityAndSafetyKit.hpp"
#include "Engine/Shaders/Frontier/SpectralPolarizedMultiBounceTransport.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

using namespace engine::shaders::frontier;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;
using engine::render::diag::OrraParityHarness;
using engine::render::diag::ParityReport;
using engine::render::diag::ParityTolerance;
using engine::render::diag::ScopedThreadLocalAllocCounter;

void requireCond( bool cond, std::string_view expr, std::string_view detail, const char* file, int line ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] %s:%d: %.*s (%.*s)\n", file, line, static_cast<int>( expr.size() ),
					  expr.data(), static_cast<int>( detail.size() ), detail.data() );
		std::abort();
	}
}

void requireNear( double actual, double expected, double tol, std::string_view label, const char* file,
				  int line ) {
	const double err = std::fabs( actual - expected );
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || err > tol ) {
		std::fprintf( stderr, "[FAIL] %s:%d: %.*s actual=%.8g expected=%.8g err=%.3e > tol=%.3e\n", file, line,
					  static_cast<int>( label.size() ), label.data(), actual, expected, err, tol );
		std::abort();
	}
}

#define SPMT_CHECK( cond, ctx )                                                                                \
	requireCond( ( cond ), std::string_view{ #cond }, std::string_view{ ctx }, __FILE__, __LINE__ )

#define SPMT_CHECK_NEAR( actual, expected, tol, label )                                                        \
	requireNear( static_cast<double>( actual ), static_cast<double>( expected ), static_cast<double>( tol ),   \
				 std::string_view{ label }, __FILE__, __LINE__ )

void appendF4( std::vector<float>& dst, simd_float4 v ) {
	dst.push_back( v.x );
	dst.push_back( v.y );
	dst.push_back( v.z );
	dst.push_back( v.w );
}

void flattenPolarizedResults( std::span<const SpmtPolarizedResult> results, std::vector<float>& out ) {
	out.clear();
	out.reserve( results.size() * 38u );
	for ( const SpmtPolarizedResult& r : results ) {
		appendF4( out, r.outPacket.wavelengthsNm );
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			appendF4( out, r.outPacket.stokes[b] );
		}
		appendF4( out, r.reflectanceS );
		appendF4( out, r.reflectanceP );
		appendF4( out, r.phaseRetardanceRad );
		appendF4( out, r.linearRgbAndDoP );
		out.push_back( r.minCloudeEigenvalue );
		out.push_back( r.maxMuellerGain );
	}
}

void flattenAddingDoublingResults( std::span<const SpmtAddingDoublingResult> results, std::vector<float>& out ) {
	out.clear();
	out.reserve( results.size() * 22u );
	for ( const SpmtAddingDoublingResult& r : results ) {
		appendF4( out, r.reflectanceSpectral );
		appendF4( out, r.transmittanceSpectral );
		appendF4( out, r.whiteFurnaceAlbedo );
		appendF4( out, r.singleScatterAlbedo );
		appendF4( out, r.brdfRgbAndRoughness );
		out.push_back( r.maxEnergySum );
		out.push_back( r.minSampleRadiance );
	}
}

void flattenDonaldsonResults( std::span<const SpmtDonaldsonResult> results, std::vector<float>& out ) {
	out.clear();
	out.reserve( results.size() * 20u );
	for ( const SpmtDonaldsonResult& r : results ) {
		appendF4( out, r.fluorescenceEmission );
		appendF4( out, r.phosphorescenceNextState );
		appendF4( out, r.blackbodyEmission );
		appendF4( out, r.totalEmission );
		appendF4( out, r.linearRgbAndPeak );
	}
}

// ============================================================================
// Suite 0: ABI static_asserts, Strict Engine JSON Config, Overrides,
//          5 Negative Controls, and Zero-Cost Disabled Path
// ============================================================================
SpectralPolarizedMultiBounceTransportConfig runSuite0ConfigAndAbi( id<MTLDevice> gpu, id<MTLLibrary> lib ) {
	static_assert( sizeof( SpectralStokesPacket ) == 128u && sizeof( SpectralStokesPacket ) % 16u == 0u );
	static_assert( sizeof( AddingDoublingSlab ) == 96u && sizeof( AddingDoublingSlab ) % 16u == 0u );
	static_assert( sizeof( AddingDoublingSlabStack ) == 592u && sizeof( AddingDoublingSlabStack ) % 16u == 0u );
	static_assert( sizeof( DonaldsonEmissionBlock ) == 144u && sizeof( DonaldsonEmissionBlock ) % 16u == 0u );
	static_assert( sizeof( PolarizerFilterDesc ) == 32u && sizeof( PolarizerFilterDesc ) % 16u == 0u );
	static_assert( sizeof( MicrofacetAlbedoLut ) == 4224u && sizeof( MicrofacetAlbedoLut ) % 16u == 0u );
	static_assert( sizeof( SpmtPolarizedQuery ) == 272u && sizeof( SpmtPolarizedQuery ) % 16u == 0u );
	static_assert( sizeof( SpmtPolarizedResult ) == 208u && sizeof( SpmtPolarizedResult ) % 16u == 0u );
	static_assert( sizeof( SpmtAddingDoublingQuery ) == 624u && sizeof( SpmtAddingDoublingQuery ) % 16u == 0u );
	static_assert( sizeof( SpmtAddingDoublingResult ) == 96u && sizeof( SpmtAddingDoublingResult ) % 16u == 0u );
	static_assert( sizeof( SpmtDonaldsonQuery ) == 176u && sizeof( SpmtDonaldsonQuery ) % 16u == 0u );
	static_assert( sizeof( SpmtDonaldsonResult ) == 96u && sizeof( SpmtDonaldsonResult ) % 16u == 0u );

	ConfigRegistry registry;
	auto defRes = SpectralPolarizedMultiBounceTransportConfig::loadDefaultConfig( registry );
	SPMT_CHECK( static_cast<bool>( defRes ), "load default spectral transport engine config" );
	const SpectralPolarizedMultiBounceTransportConfig cfg = *defRes.value();

	SPMT_CHECK( cfg.enabled, "default config enabled" );
	SPMT_CHECK( cfg.spectralBands == 4u, "4 hero spectral bands" );
	SPMT_CHECK_NEAR( cfg.wavelengthMinNm, 380.0, 1.0e-5, "wavelength_min_nm" );
	SPMT_CHECK_NEAR( cfg.wavelengthMaxNm, 780.0, 1.0e-5, "wavelength_max_nm" );
	SPMT_CHECK( cfg.maxAddingDoublingSlabs == 6u, "max_adding_doubling_slabs == 6" );
	SPMT_CHECK( cfg.lutMuResolution == 32u && cfg.lutAlphaResolution == 32u, "32x32 LUT resolution" );
	SPMT_CHECK_NEAR( cfg.whiteFurnaceCeiling, 1.005, 1.0e-6, "white_furnace_ceiling" );
	SPMT_CHECK_NEAR( cfg.cloudeEigenTolerance, 1.0e-4, 1.0e-8, "cloude_eigen_tolerance" );
	SPMT_CHECK( cfg.enforceStrictStokesRedshift, "enforce_strict_stokes_redshift" );
	SPMT_CHECK( cfg.maxBatchCapacity == 4096u, "max_batch_capacity" );

	// Positive Override Control
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson(
			"Shaders/Frontier/SpectralPolarizedMultiBounceTransport",
			R"({"lut_vndf_samples_per_dim": 24, "white_furnace_samples_per_dim": 16, "max_batch_capacity": 8192})" );
		auto ovRes = SpectralPolarizedMultiBounceTransportConfig::loadDefaultConfig( ovReg );
		SPMT_CHECK( static_cast<bool>( ovRes ), "positive override load" );
		SPMT_CHECK( ovRes.value()->lutVndfSamplesPerDim == 24u, "override lut_vndf_samples_per_dim" );
		SPMT_CHECK( ovRes.value()->whiteFurnaceSamplesPerDim == 16u, "override white_furnace_samples_per_dim" );
		SPMT_CHECK( ovRes.value()->maxBatchCapacity == 8192u, "override max_batch_capacity" );
	}

	// 5 Strict Negative Controls
	{
		ConfigRegistry negReg;
		negReg.setEngineOverrideJson( "Shaders/Frontier/SpectralPolarizedMultiBounceTransport", R"({"schema_version": 99})" );
		auto nc1 = SpectralPolarizedMultiBounceTransportConfig::loadDefaultConfig( negReg );
		SPMT_CHECK( !nc1 && nc1.error().code == ConfigErrorCode::SchemaVersionMismatch,
					"NC1: reject wrong schema_version" );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "Shaders/Frontier/SpectralPolarizedMultiBounceTransport",
									  R"({"unexpected_spectral_knob": 42})" );
		auto nc2 = SpectralPolarizedMultiBounceTransportConfig::loadDefaultConfig( negReg );
		SPMT_CHECK( !nc2 && nc2.error().code == ConfigErrorCode::UnknownKey, "NC2: reject unknown key" );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "Shaders/Frontier/SpectralPolarizedMultiBounceTransport",
									  R"({"max_adding_doubling_slabs": 9})" );
		auto nc3 = SpectralPolarizedMultiBounceTransportConfig::loadDefaultConfig( negReg );
		SPMT_CHECK( !nc3 && nc3.error().code == ConfigErrorCode::RangeViolation,
					"NC3: reject slabs > 6 range violation" );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "Shaders/Frontier/SpectralPolarizedMultiBounceTransport",
									  R"({"blackbody_min_temp_k": 1000.0, "blackbody_max_temp_k": 1000.0})" );
		auto nc4 = SpectralPolarizedMultiBounceTransportConfig::loadDefaultConfig( negReg );
		SPMT_CHECK( !nc4 && nc4.error().code == ConfigErrorCode::RangeViolation,
					"NC4: reject inverted blackbody temp range" );

		negReg.clearOverrides();
		negReg.setEngineOverrideJson( "Shaders/Frontier/SpectralPolarizedMultiBounceTransport",
									  R"({"white_furnace_ceiling": NaN})" );
		auto nc5 = SpectralPolarizedMultiBounceTransportConfig::loadDefaultConfig( negReg );
		SPMT_CHECK( !nc5 && nc5.error().code == ConfigErrorCode::ParseError, "NC5: reject NaN JSON token" );
	}

	// Zero-Cost Disabled Path Proof
	{
		SpectralPolarizedMultiBounceTransportConfig disabledCfg = cfg;
		disabledCfg.enabled = false;
		SpectralPolarizedMultiBounceTransportGpu disabledGpu;
		std::string err;
		SPMT_CHECK( disabledGpu.initialize( gpu, lib, disabledCfg, &err ), "disabled init succeeds" );
		SPMT_CHECK( !disabledGpu.isEnabled(), "disabled reports not enabled" );
		SPMT_CHECK( disabledGpu.gpuAllocatedBytes() == 0u, "disabled allocates 0 GPU bytes" );
	}

	std::printf( "[PASS] Suite 0: 16-byte POD ABI static_asserts, strict Engine JSON config + overrides + "
				 "5 negative controls + zero-cost disabled path\n" );
	return cfg;
}

// ============================================================================
// Suite 1: Brewster Angle R_p(theta_B) < 1e-5, Linear Polarizer Glare
//          Extinction, Rayleigh Sky Polarization & Cloude Physicality
// ============================================================================
void runSuite1BrewsterRayleighAndCloude( id<MTLCommandQueue> queue, SpectralPolarizedMultiBounceTransportGpu& driver,
										 const SpectralPolarizedMultiBounceTransportConfig& cfg ) {
	const simd_float4 wls = generateHeroWavelengthsNm( 410.0f );
	const std::array<float, 4> dielectricIors = { 1.333f, 1.52f, 1.65f, 2.417f };

	std::vector<SpmtPolarizedQuery> queries;
	queries.reserve( 16u );

	// For each dielectric: [0] raw Brewster reflection, [1] + p-polarizer (extinguish), [2] + s-polarizer (pass)
	for ( const float n2 : dielectricIors ) {
		const float thetaB = std::atan( n2 );
		const float cosB = std::cos( thetaB );
		const float sinB = std::sin( thetaB );
		const simd_float3 propDir = simd_make_float3( sinB, 0.0f, -cosB );
		const simd_float3 normal = simd_make_float3( 0.0f, 0.0f, 1.0f );
		const simd_float3 pRef = simd_make_float3( cosB, 0.0f, sinB );

		SpmtPolarizedQuery baseQ{};
		baseQ.incidentPacket =
			makeUnpolarizedSpectralPacket( wls, simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f ), propDir, pRef, 1.0f );
		baseQ.iorSpectral = simd_make_float4( n2, n2, n2, n2 );
		baseQ.kappaSpectral = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		baseQ.surfaceNormalCos = simd_make_float4( normal.x, normal.y, normal.z, cosB );
		baseQ.cameraRefAxisMeta = simd_make_float4( pRef.x, pRef.y, pRef.z, cfg.rayleighDepolarizationFactor );
		baseQ.transportMode = kSpmtModeFresnelReflection;
		baseQ.ambientIor = 1.0f;
		baseQ.applyWaveplate = 0u;
		baseQ.applyPolarizer = 0u;
		queries.push_back( baseQ );

		// Linear polarizer aligned to p-axis (0 rad) -> extinguishes 100% s-polarized Brewster glare!
		SpmtPolarizedQuery extQ = baseQ;
		extQ.polarizer = makeLinearPolarizer( 0.0f, 1.0f, 0.0f );
		extQ.applyPolarizer = 1u;
		queries.push_back( extQ );

		// Linear polarizer aligned to s-axis (pi/2 rad) -> transmits full s-polarized Brewster glare!
		SpmtPolarizedQuery passQ = baseQ;
		passQ.polarizer = makeLinearPolarizer( 0.5f * kSpmtPi, 1.0f, 0.0f );
		passQ.applyPolarizer = 1u;
		queries.push_back( passQ );
	}

	// Rayleigh 90-degree skylight: [12] unpolarized camera, [13] cross-polarizer, [14] aligned polarizer
	{
		const simd_float3 viewToSky = simd_make_float3( 0.0f, 0.0f, 1.0f );
		const simd_float3 propFromSky = simd_make_float3( -viewToSky.x, -viewToSky.y, -viewToSky.z );
		const simd_float3 sunDir = simd_make_float3( 1.0f, 0.0f, 0.0f );
		const simd_float3 camRef = simd_make_float3( 0.0f, 1.0f, 0.0f );

		SpmtPolarizedQuery skyQ{};
		skyQ.incidentPacket = makeUnpolarizedSpectralPacket( wls, simd_make_float4( 2.0f, 1.2f, 0.6f, 0.35f ),
															 propFromSky, camRef, 1.0f );
		skyQ.surfaceNormalCos = simd_make_float4( sunDir.x, sunDir.y, sunDir.z, 0.0f );
		skyQ.cameraRefAxisMeta = simd_make_float4( camRef.x, camRef.y, camRef.z, cfg.rayleighDepolarizationFactor );
		skyQ.transportMode = kSpmtModeRayleighSky;
		skyQ.ambientIor = 1.0f;
		skyQ.applyWaveplate = 0u;
		skyQ.applyPolarizer = 0u;
		queries.push_back( skyQ );

		SpmtPolarizedQuery skyCross = skyQ;
		skyCross.polarizer = makeLinearPolarizer( 0.5f * kSpmtPi, 1.0f, 0.0f );
		skyCross.applyPolarizer = 1u;
		queries.push_back( skyCross );

		SpmtPolarizedQuery skyAlign = skyQ;
		skyAlign.polarizer = makeLinearPolarizer( 0.0f, 1.0f, 0.0f );
		skyAlign.applyPolarizer = 1u;
		queries.push_back( skyAlign );
	}

	const uint32_t count = driver.uploadPolarizedQueries( queries );
	SPMT_CHECK( count == queries.size(), "upload Brewster & Rayleigh queries" );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		driver.encodePolarizedBatch( cmd, count );
		[cmd commit];
		[cmd waitUntilCompleted];
		SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "Suite 1 GPU command buffer completed" );
	}

	const auto gpuRes = driver.polarizedResults( count );
	double worstBrewsterRp = 0.0;
	double worstExtinguishedI = 0.0;

	for ( size_t i = 0u; i < dielectricIors.size(); ++i ) {
		const SpmtPolarizedResult& raw = gpuRes[i * 3u + 0u];
		const SpmtPolarizedResult& ext = gpuRes[i * 3u + 1u];
		const SpmtPolarizedResult& pass = gpuRes[i * 3u + 2u];

		SPMT_CHECK( raw.cloudePhysicalMask == 0xFu && raw.stokesRealizableMask == 0xFu,
					"Brewster raw Cloude & Stokes physicality" );
		SPMT_CHECK( ext.cloudePhysicalMask == 0xFu && ext.stokesRealizableMask == 0xFu,
					"Brewster extinguished Cloude & Stokes physicality" );
		SPMT_CHECK( pass.cloudePhysicalMask == 0xFu && pass.stokesRealizableMask == 0xFu,
					"Brewster transmitted Cloude & Stokes physicality" );

		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float rp = spmt_detail::sLane( raw.reflectanceP, b );
			const float rs = spmt_detail::sLane( raw.reflectanceS, b );
			worstBrewsterRp = std::max( worstBrewsterRp, static_cast<double>( rp ) );
			SPMT_CHECK( rp < 1.0e-5f, "Brewster angle R_p(theta_B) < 1e-5" );
			SPMT_CHECK( rs > 0.04f, "Brewster angle R_s(theta_B) > 0.04" );

			const simd_float4 sRaw = raw.outPacket.stokes[b];
			const simd_float4 sExt = ext.outPacket.stokes[b];
			const simd_float4 sPass = pass.outPacket.stokes[b];

			SPMT_CHECK_NEAR( sRaw.y / sRaw.x, -1.0, 1.0e-4, "Brewster glare 100% s-polarized (Q/I == -1)" );
			worstExtinguishedI = std::max( worstExtinguishedI, static_cast<double>( sExt.x ) );
			SPMT_CHECK( sExt.x < 1.0e-5f, "linear polarizer completely extinguishes Brewster glare" );
			SPMT_CHECK_NEAR( sPass.x, sRaw.x, 1.0e-5, "s-aligned polarizer passes full Brewster glare" );
		}
	}

	// Verify Rayleigh 90-degree skylight polarization & polarizer extinction
	const SpmtPolarizedResult& skyRaw = gpuRes[12u];
	const SpmtPolarizedResult& skyCross = gpuRes[13u];
	const SpmtPolarizedResult& skyAlign = gpuRes[14u];
	SPMT_CHECK( skyRaw.cloudePhysicalMask == 0xFu && skyRaw.stokesRealizableMask == 0xFu,
				"Rayleigh sky physicality" );
	SPMT_CHECK_NEAR( skyRaw.linearRgbAndDoP.w, cfg.rayleighDepolarizationFactor, 1.0e-4,
					 "Rayleigh 90-deg DoP matches turbidity factor" );
	SPMT_CHECK( skyCross.outPacket.stokes[0].x < 0.05f * skyAlign.outPacket.stokes[0].x,
				"cross polarizer strongly attenuates 90-deg Rayleigh skylight" );

	// Cloude Coherency Matrix Negative Controls (must REJECT unphysical Mueller matrices!)
	{
		Mueller4x4 badFlipV = muellerIdentity();
		badFlipV.row[3].w = -1.0f; // diag(1, 1, 1, -1) violates Cloude PSD!
		const CloudeValidationResult cvBadFlip = validateMuellerCloude( badFlipV, cfg.cloudeEigenTolerance );
		SPMT_CHECK( cvBadFlip.isPhysicallyValid == 0u && cvBadFlip.minEigenvalue < -0.5f,
					"Cloude validator rejects unphysical diag(1,1,1,-1)" );

		Mueller4x4 badOverPol = muellerIdentity();
		badOverPol.row[1].y = 1.5f;
		badOverPol.row[2].z = 0.0f;
		badOverPol.row[3].w = 0.0f;
		const CloudeValidationResult cvBadOver = validateMuellerCloude( badOverPol, cfg.cloudeEigenTolerance );
		SPMT_CHECK( cvBadOver.isPhysicallyValid == 0u && cvBadOver.minEigenvalue < -0.1f,
					"Cloude validator rejects over-polarizing Mueller matrix" );

		Mueller4x4 activeAmp = muellerZero();
		activeAmp.row[0].x = 1.5f;
		const CloudeValidationResult cvActive = validateMuellerCloude( activeAmp, cfg.cloudeEigenTolerance );
		SPMT_CHECK( cvActive.isPassive == 0u && cvActive.maxGain > 1.4f,
					"Cloude validator flags non-passive amplifying matrix" );
	}

	std::printf( "[PASS] Suite 1: Brewster extinction max R_p=%.2e (<1e-5), polarizer residual=%.2e, "
				 "Rayleigh DoP=%.3f, Cloude PSD validator + negative controls\n",
				 worstBrewsterRp, worstExtinguishedI, skyRaw.linearRgbAndDoP.w );
}

// ============================================================================
// Suite 2: Metallic Complex-IOR Elliptical Polarization (|V| > 0, Stokes Cone)
//          + Quarter-Wave Plate + Circular Polarizer Discrimination
// ============================================================================
void runSuite2MetallicEllipticalAndWaveplates( id<MTLCommandQueue> queue,
											   SpectralPolarizedMultiBounceTransportGpu& driver ) {
	const simd_float4 wls = simd_make_float4( 400.0f, 500.0f, 600.0f, 700.0f );
	const std::array<AddingDoublingSlab, 3> metals = {
		makeGoldSpectralSlab( 0.1f ),
		makeSilverSpectralSlab( 0.1f ),
		makeCopperSpectralSlab( 0.1f ),
	};
	const std::array<float, 3> anglesDeg = { 45.0f, 60.0f, 70.0f };

	std::vector<SpmtPolarizedQuery> queries;
	queries.reserve( 16u );

	// 9 metallic oblique reflection queries with +45 deg linearly polarized incident light (V_in == 0!)
	for ( const AddingDoublingSlab& metal : metals ) {
		for ( const float deg : anglesDeg ) {
			const float rad = deg * kSpmtDegToRad;
			const float ci = std::cos( rad );
			const float si = std::sin( rad );
			const simd_float3 propDir = simd_make_float3( si, 0.0f, -ci );
			const simd_float3 normal = simd_make_float3( 0.0f, 0.0f, 1.0f );
			const simd_float3 pRef = simd_make_float3( ci, 0.0f, si );

			SpmtPolarizedQuery q{};
			q.incidentPacket = makeLinearlyPolarizedPacket( wls, simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f ),
															0.25f * kSpmtPi, propDir, pRef, 1.0f );
			q.iorSpectral = metal.iorSpectral;
			q.kappaSpectral = metal.kappaSpectral;
			q.surfaceNormalCos = simd_make_float4( normal.x, normal.y, normal.z, ci );
			q.cameraRefAxisMeta = simd_make_float4( pRef.x, pRef.y, pRef.z, 0.96f );
			q.transportMode = kSpmtModeFresnelReflection;
			q.ambientIor = 1.0f;
			q.applyWaveplate = 0u;
			q.applyPolarizer = 0u;
			queries.push_back( q );
		}
	}

	// [9] QWP (pi/2 @ 0 rad) converting +45 deg linear -> right circular (V == +I)
	// [10] QWP + right-circular polarizer (full pass)
	// [11] QWP + left-circular polarizer (full extinction)
	{
		const simd_float3 prop = simd_make_float3( 0.0f, 0.0f, -1.0f );
		const simd_float3 ref = simd_make_float3( 1.0f, 0.0f, 0.0f );

		SpmtPolarizedQuery qwp{};
		qwp.incidentPacket = makeLinearlyPolarizedPacket( wls, simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f ),
														  0.25f * kSpmtPi, prop, ref, 1.0f );
		qwp.surfaceNormalCos = simd_make_float4( 0.0f, 0.0f, 1.0f, 1.0f );
		qwp.cameraRefAxisMeta = simd_make_float4( ref.x, ref.y, ref.z, 0.96f );
		qwp.waveplate = makeWaveplateRetarder( 0.5f * kSpmtPi, 0.0f );
		qwp.transportMode = kSpmtModeWaveplateAndPolarizer;
		qwp.ambientIor = 1.0f;
		qwp.applyWaveplate = 1u;
		qwp.applyPolarizer = 0u;
		queries.push_back( qwp );

		SpmtPolarizedQuery qwpRcp = qwp;
		qwpRcp.polarizer = makeCircularPolarizer( true, 1.0f, 0.0f );
		qwpRcp.applyPolarizer = 1u;
		queries.push_back( qwpRcp );

		SpmtPolarizedQuery qwpLcp = qwp;
		qwpLcp.polarizer = makeCircularPolarizer( false, 1.0f, 0.0f );
		qwpLcp.applyPolarizer = 1u;
		queries.push_back( qwpLcp );
	}

	const uint32_t count = driver.uploadPolarizedQueries( queries );
	SPMT_CHECK( count == queries.size(), "upload metallic & waveplate queries" );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		driver.encodePolarizedBatch( cmd, count );
		[cmd commit];
		[cmd waitUntilCompleted];
		SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "Suite 2 GPU command buffer completed" );
	}

	const auto gpuRes = driver.polarizedResults( count );
	float maxMetalCircularRatio = 0.0f;
	float maxStokesConeMargin = 0.0f;

	for ( size_t i = 0u; i < 9u; ++i ) {
		const SpmtPolarizedResult& r = gpuRes[i];
		SPMT_CHECK( r.cloudePhysicalMask == 0xFu, "metallic Fresnel Mueller passes Cloude PSD" );
		SPMT_CHECK( r.stokesRealizableMask == 0xFu, "metallic reflected Stokes passes Poincare cone" );

		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const simd_float4 s = r.outPacket.stokes[b];
			const float polSq = s.y * s.y + s.z * s.z + s.w * s.w;
			const float iSq = s.x * s.x;
			SPMT_CHECK( s.x > 0.1f, "metallic reflected intensity positive" );
			SPMT_CHECK( polSq <= iSq + 1.0e-5f, "strict Stokes realizability Q^2 + U^2 + V^2 <= I^2" );
			maxStokesConeMargin = std::max( maxStokesConeMargin, std::fabs( polSq - iSq ) );

			const float vRatio = std::fabs( s.w ) / s.x;
			SPMT_CHECK( std::fabs( s.w ) > 0.05f * s.x,
						"metallic reflection converts linear polarization into elliptical (|V| > 0)" );
			maxMetalCircularRatio = std::max( maxMetalCircularRatio, vRatio );
		}
	}

	const SpmtPolarizedResult& rQwp = gpuRes[9u];
	const SpmtPolarizedResult& rRcp = gpuRes[10u];
	const SpmtPolarizedResult& rLcp = gpuRes[11u];
	SPMT_CHECK( rQwp.cloudePhysicalMask == 0xFu && rRcp.cloudePhysicalMask == 0xFu &&
					rLcp.cloudePhysicalMask == 0xFu,
				"QWP & circular polarizer Cloude physicality" );
	SPMT_CHECK_NEAR( rQwp.outPacket.stokes[0].w, rQwp.outPacket.stokes[0].x, 1.0e-4,
					 "QWP converts +45 deg linear into exact right-circular (V == +I)" );
	SPMT_CHECK_NEAR( rRcp.outPacket.stokes[0].x, 1.0, 1.0e-4, "RCP passes right-circular light" );
	SPMT_CHECK( rLcp.outPacket.stokes[0].x < 1.0e-5f, "LCP extinguishes right-circular light" );

	std::printf( "[PASS] Suite 2: Metallic linear->elliptical peak |V|/I=%.3f (cone err=%.2e), "
				 "QWP V/I=%.4f, circular polarizer pass=%.4f / block=%.2e\n",
				 maxMetalCircularRatio, maxStokesConeMargin,
				 rQwp.outPacket.stokes[0].w / rQwp.outPacket.stokes[0].x, rRcp.outPacket.stokes[0].x,
				 rLcp.outPacket.stokes[0].x );
}

// ============================================================================
// Suite 3: Kulla-Conty Directional-Albedo LUT + Multi-Bounce Rough Gold (r=0.9)
//          + 6-Slab Belcour/Jakob Adding-Doubling White-Furnace <= 1.005
// ============================================================================
void runSuite3MultiBounceAndAddingDoubling( id<MTLCommandQueue> queue,
											SpectralPolarizedMultiBounceTransportGpu& driver,
											const SpectralPolarizedMultiBounceTransportConfig& cfg,
											MicrofacetAlbedoLut& cpuLutOut ) {
	// 3A. Generate 32x32 Directional-Albedo LUT E(mu_o, alpha) on GPU and CPU
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		driver.encodeGenerateMicrofacetLut( cmd );
		[cmd commit];
		[cmd waitUntilCompleted];
		SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "GPU LUT generation completed" );
	}
	generateMicrofacetAlbedoLutCpu( cpuLutOut, cfg.lutVndfSamplesPerDim );

	const MicrofacetAlbedoLut* gpuLut = driver.lutContents();
	SPMT_CHECK( gpuLut != nullptr, "GPU LUT contents valid" );

	const ParityTolerance lutTol{ static_cast<double>( cfg.parityAbsTolerance ),
								  static_cast<double>( cfg.parityRelTolerance ), 0ull, true };
	const ParityReport repDir = OrraParityHarness::compareSpans(
		std::span<const float>( cpuLutOut.eDirectional, kSpmtLutTotalTexels ),
		std::span<const float>( gpuLut->eDirectional, kSpmtLutTotalTexels ), lutTol );
	const ParityReport repAvg = OrraParityHarness::compareSpans(
		std::span<const float>( cpuLutOut.eAvg, kSpmtLutAlphaDim ),
		std::span<const float>( gpuLut->eAvg, kSpmtLutAlphaDim ), lutTol );
	SPMT_CHECK( repDir.passed && repDir.elementsScanned == kSpmtLutTotalTexels, "LUT E(mu,alpha) CPU<->GPU parity" );
	SPMT_CHECK( repAvg.passed && repAvg.elementsScanned == kSpmtLutAlphaDim, "LUT E_avg(alpha) CPU<->GPU parity" );

	// 3B. Build White-Furnace, Rough Gold (r=0.9), 6-Slab Stack, and Variance-Propagation Queries
	const simd_float4 wls = simd_make_float4( 400.0f, 500.0f, 600.0f, 700.0f );
	const std::array<float, 5> testMus = { 0.15f, 0.35f, 0.55f, 0.75f, 0.95f };

	std::vector<SpmtAddingDoublingQuery> queries;
	queries.reserve( 32u );

	// [0..14]: Perfect white-furnace conductor across roughness = {0.1, 0.5, 0.9} x 5 angles
	const std::array<float, 3> wfRoughs = { 0.10f, 0.50f, 0.90f };
	for ( const float r : wfRoughs ) {
		AddingDoublingSlabStack st{};
		st.slabCount = 1u;
		st.ambientIor = 1.0f;
		st.enableMultiBounce = 1u;
		st.slabs[0] = makeWhiteFurnaceConductorSlab( r );
		for ( const float mu : testMus ) {
			SpmtAddingDoublingQuery q{};
			q.stack = st;
			q.wavelengthsNm = wls;
			q.cosThetaV = mu;
			q.cosThetaL = mu;
			q.integrateWhiteFurnace = 1u;
			q.whiteFurnaceSamplesPerDim = cfg.whiteFurnaceSamplesPerDim;
			queries.push_back( q );
		}
	}

	// [15..19]: Rough Gold (roughness = 0.9) single-slab across 5 angles (compares E_multi vs E_single!)
	{
		AddingDoublingSlabStack goldStack{};
		goldStack.slabCount = 1u;
		goldStack.ambientIor = 1.0f;
		goldStack.enableMultiBounce = 1u;
		goldStack.slabs[0] = makeGoldSpectralSlab( 0.90f );
		for ( const float mu : testMus ) {
			SpmtAddingDoublingQuery q{};
			q.stack = goldStack;
			q.wavelengthsNm = wls;
			q.cosThetaV = mu;
			q.cosThetaL = mu;
			q.integrateWhiteFurnace = 1u;
			q.whiteFurnaceSamplesPerDim = cfg.whiteFurnaceSamplesPerDim;
			queries.push_back( q );
		}
	}

	// [20..24]: Full 6-Slab Physical Stack (liquid -> patina/dust -> clearcoat -> oxide -> sheen -> rough gold 0.9)
	{
		const AddingDoublingSlabStack sixStack = makeSixSlabPhysicalStack( 0.90f, true );
		for ( const float mu : testMus ) {
			SpmtAddingDoublingQuery q{};
			q.stack = sixStack;
			q.wavelengthsNm = wls;
			q.cosThetaV = mu;
			q.cosThetaL = mu;
			q.integrateWhiteFurnace = 1u;
			q.whiteFurnaceSamplesPerDim = cfg.whiteFurnaceSamplesPerDim;
			queries.push_back( q );
		}
	}

	// [25] Bare smooth gold (r=0.10) vs [26] Dusty rough coat (r=0.80) over smooth gold (r=0.10)
	{
		AddingDoublingSlabStack smoothGold{};
		smoothGold.slabCount = 1u;
		smoothGold.ambientIor = 1.0f;
		smoothGold.enableMultiBounce = 1u;
		smoothGold.slabs[0] = makeGoldSpectralSlab( 0.10f );

		SpmtAddingDoublingQuery qSmooth{};
		qSmooth.stack = smoothGold;
		qSmooth.wavelengthsNm = wls;
		qSmooth.cosThetaV = 0.75f;
		qSmooth.cosThetaL = 0.75f;
		qSmooth.integrateWhiteFurnace = 0u;
		qSmooth.whiteFurnaceSamplesPerDim = cfg.whiteFurnaceSamplesPerDim;
		queries.push_back( qSmooth );

		AddingDoublingSlabStack dustyGold{};
		dustyGold.slabCount = 2u;
		dustyGold.ambientIor = 1.0f;
		dustyGold.enableMultiBounce = 1u;
		dustyGold.slabs[0] = makeDielectricSlab( simd_make_float4( 1.50f, 1.50f, 1.50f, 1.50f ), 0.80f, 0.0001f,
												 simd_make_float4( 10.0f, 10.0f, 10.0f, 10.0f ),
												 simd_make_float4( 0.35f, 0.32f, 0.28f, 0.25f ),
												 kSlabKindPatinaDust, 0.65f, 0.35f, 0.0f );
		dustyGold.slabs[1] = makeGoldSpectralSlab( 0.10f );

		SpmtAddingDoublingQuery qDusty = qSmooth;
		qDusty.stack = dustyGold;
		queries.push_back( qDusty );
	}

	const uint32_t count = driver.uploadAddingDoublingQueries( queries );
	SPMT_CHECK( count == queries.size(), "upload Adding-Doubling queries" );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		driver.encodeAddingDoublingBatch( cmd, count );
		[cmd commit];
		[cmd waitUntilCompleted];
		SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "Suite 3 GPU command buffer completed" );
	}

	const auto gpuRes = driver.addingDoublingResults( count );
	float worstWhiteFurnace = 0.0f;
	float goldMulti700 = 0.0f;
	float goldSingle700 = 0.0f;
	float sixSlabMaxWf = 0.0f;

	for ( size_t i = 0u; i < 15u; ++i ) {
		const SpmtAddingDoublingResult& r = gpuRes[i];
		SPMT_CHECK( r.energyConserving == 1u, "white-furnace conductor energy conserving" );
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float wf = spmt_detail::sLane( r.whiteFurnaceAlbedo, b );
			worstWhiteFurnace = std::max( worstWhiteFurnace, wf );
			SPMT_CHECK( wf <= cfg.whiteFurnaceCeiling, "white-furnace directional albedo <= 1.005" );
			SPMT_CHECK( wf >= 0.96f, "white-furnace multi-bounce recovers full conductor energy" );
		}
	}

	// Rough gold (r=0.9): E_multi > E_single AND <= 1.005!
	float goldMulti35 = 0.0f;
	float goldSingle35 = 0.0f;
	for ( size_t i = 15u; i < 20u; ++i ) {
		const SpmtAddingDoublingResult& r = gpuRes[i];
		SPMT_CHECK( r.energyConserving == 1u, "rough gold energy conserving" );
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float eMulti = spmt_detail::sLane( r.whiteFurnaceAlbedo, b );
			const float eSingle = spmt_detail::sLane( r.singleScatterAlbedo, b );
			SPMT_CHECK( eMulti <= cfg.whiteFurnaceCeiling, "rough gold E_multi <= 1.005" );
			SPMT_CHECK( eMulti > eSingle, "rough gold (r=0.9) recovers lost energy: E_multi > E_single" );
			if ( i == 16u && b == 3u ) {
				goldMulti35 = eMulti;
				goldSingle35 = eSingle;
			}
			if ( i == 18u && b == 3u ) {
				goldMulti700 = eMulti;
				goldSingle700 = eSingle;
			}
		}
	}
	SPMT_CHECK( goldMulti700 > goldSingle700 * 1.20f,
				"rough gold 700nm (mu=0.75) multi-bounce recovery > 1.20x single" );
	SPMT_CHECK( goldMulti35 > goldSingle35 * 1.45f,
				"rough gold 700nm (mu=0.35) multi-bounce recovery > 1.45x single" );

	// 6-Slab Adding-Doubling Stack: White-Furnace <= 1.005, R + T <= 1.001, E_multi > E_single!
	for ( size_t i = 20u; i < 25u; ++i ) {
		const SpmtAddingDoublingResult& r = gpuRes[i];
		SPMT_CHECK( r.energyConserving == 1u, "6-slab stack energy conserving" );
		SPMT_CHECK( r.maxEnergySum <= 1.001f, "6-slab stack R + T <= 1.001" );
		for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
			const float eMulti = spmt_detail::sLane( r.whiteFurnaceAlbedo, b );
			const float eSingle = spmt_detail::sLane( r.singleScatterAlbedo, b );
			sixSlabMaxWf = std::max( sixSlabMaxWf, eMulti );
			SPMT_CHECK( eMulti <= cfg.whiteFurnaceCeiling, "6-slab stack E_WF <= 1.005" );
			SPMT_CHECK( eMulti > eSingle, "6-slab stack with rough gold recovers energy: E_multi > E_single" );
		}
	}

	// Belcour roughness-variance propagation check
	const float smoothAlphaEff = gpuRes[25u].brdfRgbAndRoughness.w;
	const float dustyAlphaEff = gpuRes[26u].brdfRgbAndRoughness.w;
	SPMT_CHECK( dustyAlphaEff > smoothAlphaEff * 2.0f,
				"Belcour roughness-variance propagation broadens smooth base under rough dust slab" );

	std::printf( "[PASS] Suite 3: LUT parity maxErr=%.2e, White-Furnace max=%.4f (<=1.005), "
				 "rough gold(0.9) E_multi=%.3f vs E_single=%.3f, 6-slab maxWF=%.4f, alpha_eff %.3f->%.3f\n",
				 std::max( repDir.maxAbsErr, repAvg.maxAbsErr ), worstWhiteFurnace, goldMulti700, goldSingle700,
				 sixSlabMaxWf, smoothAlphaEff, dustyAlphaEff );
}

// ============================================================================
// Suite 4: Bispectral 4x4 Donaldson Fluorescence + Exponential Phosphorescence
//          + CODATA-2018 Planck Blackbody Peak Matching Wien's Law (< 0.1%)
// ============================================================================
void runSuite4DonaldsonPhosphorescenceAndPlanck( id<MTLCommandQueue> queue,
												 SpectralPolarizedMultiBounceTransportGpu& driver ) {
	const simd_float4 fluorWls = simd_make_float4( 400.0f, 480.0f, 550.0f, 650.0f );

	// 4A. Donaldson Fluorescence (Stokes redshift 400nm -> 550/650nm + up-conversion guard)
	{
		DonaldsonEmissionBlock blk{};
		// Plant both legal lower-triangular entries (400->550, 400->650) AND an illegal upper-triangular
		// up-conversion entry (650->400) to prove strict Stokes redshift suppression!
		blk.donaldsonRows[0] = simd_make_float4( 0.10f, 0.00f, 0.00f, 0.85f ); // diagonal + unphysical upconv!
		blk.donaldsonRows[1] = simd_make_float4( 0.05f, 0.00f, 0.00f, 0.00f );
		blk.donaldsonRows[2] = simd_make_float4( 0.45f, 0.15f, 0.00f, 0.00f ); // 400nm -> 550nm green!
		blk.donaldsonRows[3] = simd_make_float4( 0.25f, 0.10f, 0.20f, 0.00f ); // 400nm -> 650nm red!
		blk.fluorescenceScale = 1.0f;
		blk.flags = kDonaldsonFlagFluorescence;

		std::array<SpmtDonaldsonQuery, 3> qs{};
		// [0] Pure 400 nm UV/violet excitation -> strong 550 nm & 650 nm emission, 0 diagonal leak
		qs[0].block = blk;
		qs[0].wavelengthsNm = fluorWls;
		qs[0].incidentIrradiance = simd_make_float4( 1.0f, 0.0f, 0.0f, 0.0f );

		// [1] Pure 650 nm red excitation WITHOUT multi-photon flag -> ZERO 400 nm up-conversion!
		qs[1].block = blk;
		qs[1].wavelengthsNm = fluorWls;
		qs[1].incidentIrradiance = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );

		// [2] Pure 650 nm red excitation WITH explicit multi-photon flag -> allows 650 -> 400 nm up-conversion!
		qs[2].block = blk;
		qs[2].block.flags |= kDonaldsonFlagAllowMultiPhotonUpconversion;
		qs[2].wavelengthsNm = fluorWls;
		qs[2].incidentIrradiance = simd_make_float4( 0.0f, 0.0f, 0.0f, 1.0f );

		const uint32_t n = driver.uploadDonaldsonQueries( qs );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		driver.encodeDonaldsonBatch( cmd, n );
		[cmd commit];
		[cmd waitUntilCompleted];
		SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "Suite 4A Donaldson GPU completed" );

		const auto res = driver.donaldsonResults( n );
		// Check [0]: 400 nm -> 550 nm (0.45) & 650 nm (0.25), diagonal 400->400 suppressed to 0!
		SPMT_CHECK( res[0].strictlyLowerTriangular == 1u && res[0].suppressedUpconvCount >= 2u,
					"Donaldson enforces strictly lower-triangular Stokes redshift" );
		SPMT_CHECK_NEAR( res[0].fluorescenceEmission.x, 0.0, 1.0e-6, "400nm diagonal fluorescence == 0" );
		SPMT_CHECK_NEAR( res[0].fluorescenceEmission.z, 0.45, 1.0e-5, "400nm -> 550nm fluorescence emission" );
		SPMT_CHECK_NEAR( res[0].fluorescenceEmission.w, 0.25, 1.0e-5, "400nm -> 650nm fluorescence emission" );

		// Check [1]: 650 nm excitation produces ZERO 400 nm emission when multi-photon flag is off
		SPMT_CHECK_NEAR( res[1].fluorescenceEmission.x, 0.0, 1.0e-6,
						 "unphysical 650nm -> 400nm up-conversion strictly blocked" );

		// Check [2]: explicit multi-photon flag unlocks 650 -> 400 nm up-conversion
		SPMT_CHECK_NEAR( res[2].fluorescenceEmission.x, 0.85, 1.0e-5,
						 "explicit multi-photon flag enables up-conversion" );
		SPMT_CHECK( res[2].strictlyLowerTriangular == 0u, "multi-photon flagged result marked non-lower-tri" );
	}

	// 4B. Exact Rate-Independent Phosphorescence Afterglow:
	//     E(t+dt) = E(t)*exp(-dt/tau) + eta*I_exc*(1 - exp(-dt/tau))
	{
		SpmtDonaldsonQuery q{};
		q.wavelengthsNm = fluorWls;
		q.block.phosphorescenceState = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		q.block.phosphorescenceTauSec = simd_make_float4( 1.0f, 2.0f, 4.0f, 2.5f );
		q.block.phosphorescenceEta = simd_make_float4( 0.0f, 0.25f, 0.50f, 0.40f );
		q.block.flags = kDonaldsonFlagPhosphorescence;
		q.incidentIrradiance = simd_make_float4( 0.0f, 2.0f, 2.0f, 1.0f );

		// Zero-dt step must leave state unchanged (no spurious frame-rate-dependent charge pulse).
		q.block.deltaTimeSec = 0.0f;
		{
			const uint32_t n = driver.uploadDonaldsonQueries( std::span<const SpmtDonaldsonQuery>( &q, 1u ) );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			driver.encodeDonaldsonBatch( cmd, n );
			[cmd commit];
			[cmd waitUntilCompleted];
			SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted,
						"Suite 4B zero-dt phosphorescence step completed" );
			const simd_float4 zeroRes = driver.donaldsonResults( 1u )[0].phosphorescenceNextState;
			SPMT_CHECK_NEAR( zeroRes.z, 0.0, 1.0e-6, "phosphorescence dt=0 leaves state unchanged" );
		}

		// Charge for 2.0 s in a single step -> E(2.0) = eta * I * (1 - exp(-2.0 / tau)).
		q.block.deltaTimeSec = 2.0f;
		{
			const uint32_t n = driver.uploadDonaldsonQueries( std::span<const SpmtDonaldsonQuery>( &q, 1u ) );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			driver.encodeDonaldsonBatch( cmd, n );
			[cmd commit];
			[cmd waitUntilCompleted];
			SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted,
						"Suite 4B phosphorescence charge completed" );
			q.block.phosphorescenceState = driver.donaldsonResults( 1u )[0].phosphorescenceNextState;
		}
		const simd_float4 e0 = q.block.phosphorescenceState;
		SPMT_CHECK_NEAR( e0.y, 0.25 * 2.0 * ( 1.0 - std::exp( -2.0 / 2.0 ) ), 1.0e-5,
						 "phosphorescence charged band 1 (exact exp integration)" );
		SPMT_CHECK_NEAR( e0.z, 0.50 * 2.0 * ( 1.0 - std::exp( -2.0 / 4.0 ) ), 1.0e-5,
						 "phosphorescence charged band 2 (exact exp integration)" );
		SPMT_CHECK_NEAR( e0.w, 0.40 * 1.0 * ( 1.0 - std::exp( -2.0 / 2.5 ) ), 1.0e-5,
						 "phosphorescence charged band 3 (exact exp integration)" );

		// Rate-independence proof: 16 steps of dt = 0.125 s (total 2.0 s) must match the single 2.0 s step!
		SpmtDonaldsonQuery qSub = q;
		qSub.block.phosphorescenceState = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		qSub.block.deltaTimeSec = 0.125f;
		for ( uint32_t step = 0u; step < 16u; ++step ) {
			const uint32_t n = driver.uploadDonaldsonQueries( std::span<const SpmtDonaldsonQuery>( &qSub, 1u ) );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			driver.encodeDonaldsonBatch( cmd, n );
			[cmd commit];
			[cmd waitUntilCompleted];
			SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted,
						"Suite 4B phosphorescence substep charge completed" );
			qSub.block.phosphorescenceState = driver.donaldsonResults( 1u )[0].phosphorescenceNextState;
		}
		SPMT_CHECK_NEAR( qSub.block.phosphorescenceState.y, e0.y, 1.0e-5,
						 "phosphorescence band 1 charge is frame-rate independent" );
		SPMT_CHECK_NEAR( qSub.block.phosphorescenceState.z, e0.z, 1.0e-5,
						 "phosphorescence band 2 charge is frame-rate independent" );
		SPMT_CHECK_NEAR( qSub.block.phosphorescenceState.w, e0.w, 1.0e-5,
						 "phosphorescence band 3 charge is frame-rate independent" );

		// Zero excitation, integrate 5 steps of dt = 0.5 s -> exact exponential decay E(0) * exp(-t / tau)!
		q.incidentIrradiance = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		q.block.deltaTimeSec = 0.5f;
		float elapsed = 0.0f;
		for ( uint32_t step = 1u; step <= 5u; ++step ) {
			elapsed += q.block.deltaTimeSec;
			const uint32_t n = driver.uploadDonaldsonQueries( std::span<const SpmtDonaldsonQuery>( &q, 1u ) );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			driver.encodeDonaldsonBatch( cmd, n );
			[cmd commit];
			[cmd waitUntilCompleted];
			SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted,
						"Suite 4B phosphorescence decay step completed" );
			const simd_float4 cur = driver.donaldsonResults( 1u )[0].phosphorescenceNextState;
			SPMT_CHECK_NEAR( cur.y, e0.y * std::exp( -elapsed / 2.0f ), 1.0e-5, "phosphorescence band 1 decay" );
			SPMT_CHECK_NEAR( cur.z, e0.z * std::exp( -elapsed / 4.0f ), 1.0e-5, "phosphorescence band 2 decay" );
			SPMT_CHECK_NEAR( cur.w, e0.w * std::exp( -elapsed / 2.5f ), 1.0e-5, "phosphorescence band 3 decay" );
			q.block.phosphorescenceState = cur;
		}
	}

	// 4C. Live Metal 3.1 Planck Blackbody Sweep Matching Wien's Displacement Law (< 0.1%)
	const std::array<float, 4> tempsK = { 4000.0f, 5000.0f, 5778.0f, 6500.0f };
	constexpr uint32_t kSweepQueries = 400u; // 400 * 4 bands = 1600 wavelengths across [380, 780] nm (0.25 nm step!)
	std::vector<SpmtDonaldsonQuery> bbQueries( kSweepQueries );
	double worstWienRelErrPct = 0.0;

	for ( const float tempK : tempsK ) {
		for ( uint32_t qIdx = 0u; qIdx < kSweepQueries; ++qIdx ) {
			SpmtDonaldsonQuery q{};
			q.block.emissivitySpectral = simd_make_float4( 1.0f, 1.0f, 1.0f, 1.0f );
			q.block.temperatureK = tempK;
			q.block.flags = kDonaldsonFlagBlackbody;
			const float baseLam = kSpmtLambdaMinNm + static_cast<float>( qIdx * 4u ) * 0.25f;
			q.wavelengthsNm = simd_make_float4( baseLam, baseLam + 0.25f, baseLam + 0.50f, baseLam + 0.75f );
			q.incidentIrradiance = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
			bbQueries[qIdx] = q;
		}

		const uint32_t n = driver.uploadDonaldsonQueries( bbQueries );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		driver.encodeDonaldsonBatch( cmd, n );
		[cmd commit];
		[cmd waitUntilCompleted];
		SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "Suite 4C Planck GPU sweep completed" );

		const auto res = driver.donaldsonResults( n );
		float bestVal = -1.0f;
		float peakLamGpuNm = 0.0f;
		for ( uint32_t qIdx = 0u; qIdx < kSweepQueries; ++qIdx ) {
			SPMT_CHECK( res[qIdx].finiteNonNegativeMask == 1u, "Planck radiance finite & non-negative" );
			for ( uint32_t b = 0u; b < kSpmtSpectralBands; ++b ) {
				const float val = spmt_detail::sLane( res[qIdx].blackbodyEmission, b );
				if ( val > bestVal ) {
					bestVal = val;
					peakLamGpuNm = spmt_detail::sLane( bbQueries[qIdx].wavelengthsNm, b );
				}
			}
		}

		const double wienExpectedNm = static_cast<double>( evalWienPeakWavelengthNm( tempK ) );
		const double relErrGpu = std::fabs( static_cast<double>( peakLamGpuNm ) - wienExpectedNm ) / wienExpectedNm;
		worstWienRelErrPct = std::max( worstWienRelErrPct, relErrGpu * 100.0 );
		SPMT_CHECK( relErrGpu < 0.001, "live GPU Planck peak matches Wien displacement law < 0.1%" );

		const float peakLamCpuNm = findPlanckPeakWavelengthNmCpu( tempK );
		const double relErrCpu = std::fabs( static_cast<double>( peakLamCpuNm ) - wienExpectedNm ) / wienExpectedNm;
		SPMT_CHECK( relErrCpu < 0.0002, "CPU Planck peak matches Wien displacement law < 0.02%" );
	}

	std::printf( "[PASS] Suite 4: Donaldson 400->550/650nm Stokes shift + up-conversion guard, "
				 "exponential phosphorescence decay, Planck peak Wien maxRelErr=%.4f%% (<0.1%%)\n",
				 worstWienRelErrPct );
}

// ============================================================================
// Suite 5: 100%-Element CPU<->GPU Differential Parity (< 1e-4, 0 NaN/Inf) +
//          0 Steady-State C++ Heap Allocations (CPU & Live Metal 3.1 GPU)
// ============================================================================
void runSuite5FullParityAndZeroSteadyStateAllocs( id<MTLCommandQueue> queue,
												  SpectralPolarizedMultiBounceTransportGpu& driver,
												  const SpectralPolarizedMultiBounceTransportConfig& cfg,
												  const MicrofacetAlbedoLut& cpuLut ) {
	constexpr uint32_t kPolCount = 256u;
	constexpr uint32_t kAdCount = 64u;
	constexpr uint32_t kDonCount = 256u;

	std::vector<SpmtPolarizedQuery> polQueries( kPolCount );
	std::vector<SpmtPolarizedResult> polCpu( kPolCount );
	for ( uint32_t i = 0u; i < kPolCount; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kPolCount - 1u );
		const float hero = 385.0f + 390.0f * t;
		const simd_float4 wls = generateHeroWavelengthsNm( hero );
		const float angleRad = ( 10.0f + 72.0f * t ) * kSpmtDegToRad;
		const float ci = std::cos( angleRad );
		const float si = std::sin( angleRad );
		const simd_float3 prop = simd_make_float3( si, 0.0f, -ci );
		const simd_float3 normal = simd_make_float3( 0.0f, 0.0f, 1.0f );
		const simd_float3 pRef = simd_make_float3( ci, 0.0f, si );

		SpmtPolarizedQuery q{};
		q.incidentPacket = makeLinearlyPolarizedPacket( wls, simd_make_float4( 1.2f, 0.9f, 0.7f, 1.1f ),
														0.2f + 1.1f * t, prop, pRef, 1.0f );
		const uint32_t mode = i % 4u;
		q.transportMode = mode;
		q.ambientIor = 1.0f;
		q.surfaceNormalCos = simd_make_float4( normal.x, normal.y, normal.z, ci );
		q.cameraRefAxisMeta = simd_make_float4( pRef.x, pRef.y, pRef.z, cfg.rayleighDepolarizationFactor );
		if ( mode == kSpmtModeFresnelReflection ) {
			const bool metallic = ( ( i / 4u ) % 2u ) == 1u;
			q.iorSpectral = metallic ? simd_make_float4( 1.66f, 0.92f, 0.24f, 0.13f )
									 : simd_make_float4( 1.54f, 1.52f, 1.51f, 1.50f );
			q.kappaSpectral = metallic ? simd_make_float4( 1.95f, 1.84f, 3.09f, 4.10f )
									   : simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		} else if ( mode == kSpmtModeFresnelTransmission ) {
			q.iorSpectral = simd_make_float4( 1.35f, 1.34f, 1.333f, 1.33f );
			q.kappaSpectral = simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		} else if ( mode == kSpmtModeRayleighSky ) {
			q.surfaceNormalCos = simd_make_float4( std::cos( t * 2.5f ), std::sin( t * 2.5f ), 0.35f, 0.0f );
		}
		q.waveplate = makeWaveplateRetarder( 0.5f * kSpmtPi * t, 0.7f * t );
		q.polarizer = ( ( i & 1u ) == 0u ) ? makeLinearPolarizer( 1.4f * t, 0.98f, 0.01f )
										   : makeCircularPolarizer( ( i & 2u ) == 0u, 0.98f, 0.01f );
		q.applyWaveplate = ( ( i % 3u ) == 0u ) ? 1u : 0u;
		q.applyPolarizer = ( ( i % 2u ) == 0u ) ? 1u : 0u;
		polQueries[i] = q;
	}

	std::vector<SpmtAddingDoublingQuery> adQueries( kAdCount );
	std::vector<SpmtAddingDoublingResult> adCpu( kAdCount );
	for ( uint32_t i = 0u; i < kAdCount; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kAdCount - 1u );
		SpmtAddingDoublingQuery q{};
		q.wavelengthsNm = simd_make_float4( 400.0f, 500.0f, 600.0f, 700.0f );
		q.cosThetaV = 0.12f + 0.85f * t;
		q.cosThetaL = 0.15f + 0.80f * ( 1.0f - t );
		q.integrateWhiteFurnace = ( ( i % 2u ) == 0u ) ? 1u : 0u;
		q.whiteFurnaceSamplesPerDim = 8u;
		if ( ( i % 3u ) == 0u ) {
			q.stack = makeSixSlabPhysicalStack( 0.15f + 0.75f * t, true );
		} else if ( ( i % 3u ) == 1u ) {
			q.stack.slabCount = 1u;
			q.stack.ambientIor = 1.0f;
			q.stack.enableMultiBounce = 1u;
			q.stack.slabs[0] = makeGoldSpectralSlab( 0.10f + 0.85f * t );
		} else {
			q.stack = makeSixSlabPhysicalStack( 0.25f + 0.65f * t, false );
			q.stack.slabCount = 3u;
		}
		adQueries[i] = q;
	}

	std::vector<SpmtDonaldsonQuery> donQueries( kDonCount );
	std::vector<SpmtDonaldsonResult> donCpu( kDonCount );
	for ( uint32_t i = 0u; i < kDonCount; ++i ) {
		const float t = static_cast<float>( i ) / static_cast<float>( kDonCount - 1u );
		SpmtDonaldsonQuery q{};
		q.wavelengthsNm = simd_make_float4( 400.0f, 490.0f, 580.0f, 680.0f );
		q.incidentIrradiance = simd_make_float4( 0.8f + 0.4f * t, 0.5f, 0.3f, 0.2f );
		q.block.donaldsonRows[0] = simd_make_float4( 0.05f, 0.0f, 0.0f, 0.2f );
		q.block.donaldsonRows[1] = simd_make_float4( 0.15f, 0.0f, 0.0f, 0.0f );
		q.block.donaldsonRows[2] = simd_make_float4( 0.35f, 0.18f, 0.0f, 0.0f );
		q.block.donaldsonRows[3] = simd_make_float4( 0.20f, 0.12f, 0.22f, 0.0f );
		q.block.phosphorescenceState = simd_make_float4( 0.1f, 0.3f, 0.6f, 0.4f );
		q.block.phosphorescenceTauSec = simd_make_float4( 1.2f, 2.5f, 3.8f, 5.0f );
		q.block.phosphorescenceEta = simd_make_float4( 0.05f, 0.20f, 0.45f, 0.30f );
		q.block.emissivitySpectral = simd_make_float4( 0.85f, 0.90f, 0.92f, 0.95f );
		q.block.temperatureK = 2200.0f + 5000.0f * t;
		q.block.deltaTimeSec = 0.05f + 1.5f * t;
		q.block.fluorescenceScale = 0.8f + 0.4f * t;
		q.block.flags = kDonaldsonFlagFluorescence | kDonaldsonFlagPhosphorescence | kDonaldsonFlagBlackbody;
		donQueries[i] = q;
	}

	// Execute CPU reference batches
	evaluatePolarizedBatchCpu( polQueries, polCpu, cfg.cloudeEigenTolerance );
	evaluateAddingDoublingBatchCpu( adQueries, cpuLut, adCpu, cfg.whiteFurnaceCeiling );
	evaluateDonaldsonBatchCpu( donQueries, donCpu );

	// Execute live GPU batches
	{
		SPMT_CHECK( driver.uploadPolarizedQueries( polQueries ) == kPolCount, "upload parity pol" );
		SPMT_CHECK( driver.uploadAddingDoublingQueries( adQueries ) == kAdCount, "upload parity AD" );
		SPMT_CHECK( driver.uploadDonaldsonQueries( donQueries ) == kDonCount, "upload parity Donaldson" );
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		driver.encodePolarizedBatch( cmd, kPolCount );
		driver.encodeAddingDoublingBatch( cmd, kAdCount );
		driver.encodeDonaldsonBatch( cmd, kDonCount );
		[cmd commit];
		[cmd waitUntilCompleted];
		SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "Suite 5 GPU parity batch completed" );
	}

	// 100%-Element CPU<->GPU Parity Verification (< 1e-4 abs & rel tolerance, 0 NaN/Inf!)
	const ParityTolerance tol{ static_cast<double>( cfg.parityAbsTolerance ),
							   static_cast<double>( cfg.parityRelTolerance ), 0ull, true };

	std::vector<float> cpuFlat;
	std::vector<float> gpuFlat;

	flattenPolarizedResults( polCpu, cpuFlat );
	flattenPolarizedResults( driver.polarizedResults( kPolCount ), gpuFlat );
	const ParityReport repPol = OrraParityHarness::compareSpans( cpuFlat, gpuFlat, tol );
	SPMT_CHECK( repPol.passed && repPol.nonFiniteCount == 0u && repPol.elementsScanned == cpuFlat.size(),
				"100%-element Polarized Transport CPU<->GPU parity < 1e-4" );

	flattenAddingDoublingResults( adCpu, cpuFlat );
	flattenAddingDoublingResults( driver.addingDoublingResults( kAdCount ), gpuFlat );
	const ParityReport repAd = OrraParityHarness::compareSpans( cpuFlat, gpuFlat, tol );
	SPMT_CHECK( repAd.passed && repAd.nonFiniteCount == 0u && repAd.elementsScanned == cpuFlat.size(),
				"100%-element Adding-Doubling CPU<->GPU parity < 1e-4" );

	flattenDonaldsonResults( donCpu, cpuFlat );
	flattenDonaldsonResults( driver.donaldsonResults( kDonCount ), gpuFlat );
	const ParityReport repDon = OrraParityHarness::compareSpans( cpuFlat, gpuFlat, tol );
	SPMT_CHECK( repDon.passed && repDon.nonFiniteCount == 0u && repDon.elementsScanned == cpuFlat.size(),
				"100%-element Donaldson/Phosphorescence/Planck CPU<->GPU parity < 1e-4" );

	// Zero Steady-State Heap Allocation Proof (with concurrent noisy background allocator thread)
	for ( uint32_t warm = 0u; warm < 2u; ++warm ) {
		@autoreleasepool {
			driver.uploadPolarizedQueries( polQueries );
			driver.uploadAddingDoublingQueries( adQueries );
			driver.uploadDonaldsonQueries( donQueries );
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			driver.encodePolarizedBatch( cmd, kPolCount );
			driver.encodeAddingDoublingBatch( cmd, kAdCount );
			driver.encodeDonaldsonBatch( cmd, kDonCount );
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

	const size_t initialGpuBytes = driver.gpuAllocatedBytes();
	uint64_t steadyCpuAllocs = 0ull;
	uint64_t steadyGpuAllocs = 0ull;
	for ( uint32_t frame = 0u; frame < 10u; ++frame ) {
		{
			ScopedThreadLocalAllocCounter cpuGuard;
			evaluatePolarizedBatchCpu( polQueries, polCpu, cfg.cloudeEigenTolerance );
			evaluateAddingDoublingBatchCpu( adQueries, cpuLut, adCpu, cfg.whiteFurnaceCeiling );
			evaluateDonaldsonBatchCpu( donQueries, donCpu );
			const AddingDoublingSlabStack tmpStack = makeSixSlabPhysicalStack( 0.90f, true );
			const float tmpPeak = findPlanckPeakWavelengthNmCpu( 5778.0f );
			SPMT_CHECK( tmpStack.slabCount == 6u && tmpPeak > 490.0f, "zero-alloc builders valid" );
			steadyCpuAllocs += cpuGuard.allocCount();
		}
		@autoreleasepool {
			{
				ScopedThreadLocalAllocCounter gpuGuard;
				(void)driver.uploadPolarizedQueries( polQueries );
				(void)driver.uploadAddingDoublingQueries( adQueries );
				(void)driver.uploadDonaldsonQueries( donQueries );
				steadyGpuAllocs += gpuGuard.allocCount();
			}
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			driver.encodePolarizedBatch( cmd, kPolCount );
			driver.encodeAddingDoublingBatch( cmd, kAdCount );
			driver.encodeDonaldsonBatch( cmd, kDonCount );
			[cmd commit];
			[cmd waitUntilCompleted];
			SPMT_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "steady-state GPU frame completed" );
			{
				ScopedThreadLocalAllocCounter gpuGuard;
				(void)driver.lutContents();
				(void)driver.polarizedResults( kPolCount );
				(void)driver.addingDoublingResults( kAdCount );
				(void)driver.donaldsonResults( kDonCount );
				steadyGpuAllocs += gpuGuard.allocCount();
			}
			SPMT_CHECK( driver.gpuAllocatedBytes() == initialGpuBytes,
						"0 dynamic GPU buffer reallocations during steady-state frames" );
		}
	}

	stopNoise.store( true, std::memory_order_relaxed );
	noiseThread.join();
	SPMT_CHECK( noiseIters.load( std::memory_order_relaxed ) > 0ull, "background noise thread ran" );
	SPMT_CHECK( steadyCpuAllocs == 0ull, "0 steady-state CPU heap allocations" );
	SPMT_CHECK( steadyGpuAllocs == 0ull, "0 steady-state GPU driver C++ heap allocations" );

	std::printf( "[PASS] Suite 5: 100%%-element CPU<->GPU parity (Pol maxErr=%.2e [%zu], AD maxErr=%.2e [%zu], "
				 "Don maxRel=%.2e [%zu]) + 0 steady-state allocs (CPU=%llu, GPU=%llu)\n",
				 repPol.maxAbsErr, repPol.elementsScanned, repAd.maxAbsErr, repAd.elementsScanned,
				 repDon.maxRelErr, repDon.elementsScanned, static_cast<unsigned long long>( steadyCpuAllocs ),
				 static_cast<unsigned long long>( steadyGpuAllocs ) );
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
		SPMT_CHECK( gpu != nil, "MTLCreateSystemDefaultDevice" );
		id<MTLCommandQueue> queue = [gpu newCommandQueue];
		SPMT_CHECK( queue != nil, "newCommandQueue" );

		std::string compileErr;
		id<MTLLibrary> lib = compileSpectralTransportMetalLibrary( gpu, compileErr );
		if ( lib == nil ) {
			std::fprintf( stderr, "[FAIL] Metal 3.1 shader compilation failed: %s\n", compileErr.c_str() );
			return 1;
		}

		const SpectralPolarizedMultiBounceTransportConfig cfg = runSuite0ConfigAndAbi( gpu, lib );

		SpectralPolarizedMultiBounceTransportGpu driver;
		std::string initErr;
		if ( !driver.initialize( gpu, lib, cfg, &initErr ) ) {
			std::fprintf( stderr, "[FAIL] GPU driver init failed: %s\n", initErr.c_str() );
			return 1;
		}

		MicrofacetAlbedoLut cpuLut{};
		runSuite1BrewsterRayleighAndCloude( queue, driver, cfg );
		runSuite2MetallicEllipticalAndWaveplates( queue, driver );
		runSuite3MultiBounceAndAddingDoubling( queue, driver, cfg, cpuLut );
		runSuite4DonaldsonPhosphorescenceAndPlanck( queue, driver );
		runSuite5FullParityAndZeroSteadyStateAllocs( queue, driver, cfg, cpuLut );

		std::printf( "\n[ALL PASS] SpectralPolarizedMultiBounceTransportTest completed with 0 failures on %s!\n",
					 gpu.name.UTF8String );
		return 0;
	}
}
