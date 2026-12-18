#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Render/Lighting/PhysicalSkyAtmosphere.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::render::lighting {

// ============================================================================
// PhysicalSkyAtmosphereConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct PhysicalSkyAtmosphereConfig {
	uint32_t transmittanceWidth = 256u;
	uint32_t transmittanceHeight = 64u;
	uint32_t multiScatterDim = 32u;
	uint32_t skyViewWidth = 192u;
	uint32_t skyViewHeight = 108u;
	uint32_t aerialFroxelDim = 32u;
	uint32_t iblCubeDim = 64u;
	uint32_t iblMipCount = 6u;
	uint32_t skyRaymarchSteps = 32u;
	uint32_t multiScatterDirs = 32u;
	uint32_t maxQueries = 1024u;
	float aerialMaxDistanceKm = 32.0f;
	float defaultOzoneMultiplier = 1.0f;
	float defaultMieTurbidity = 1.0f;
	bool enableMultiScattering = true;
	bool enableLiveIbl = true;

	[[nodiscard]] static engine::core::ConfigResult<PhysicalSkyAtmosphereConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		PhysicalSkyAtmosphereConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.transmittanceWidth = r.requireUint( "transmittance_width", 16u, 4096u );
		cfg.transmittanceHeight = r.requireUint( "transmittance_height", 16u, 2048u );
		cfg.multiScatterDim = r.requireUint( "multi_scatter_dim", 8u, 512u );
		cfg.skyViewWidth = r.requireUint( "sky_view_width", 32u, 4096u );
		cfg.skyViewHeight = r.requireUint( "sky_view_height", 16u, 2048u );
		cfg.aerialFroxelDim = r.requireUint( "aerial_froxel_dim", 4u, 256u );
		cfg.iblCubeDim = r.requireUint( "ibl_cube_dim", 16u, 2048u );
		cfg.iblMipCount = r.requireUint( "ibl_mip_count", 1u, 12u );
		cfg.skyRaymarchSteps = r.requireUint( "sky_raymarch_steps", 4u, 512u );
		cfg.multiScatterDirs = r.requireUint( "multi_scatter_dirs", 4u, 512u );
		cfg.maxQueries = r.requireUint( "max_queries", 16u, 16777216u );
		cfg.aerialMaxDistanceKm = r.requireFloat( "aerial_max_distance_km", 0.1f, 10000.0f );
		cfg.defaultOzoneMultiplier = r.requireFloat( "default_ozone_multiplier", 0.0f, 64.0f );
		cfg.defaultMieTurbidity = r.requireFloat( "default_mie_turbidity", 0.0f, 100.0f );
		cfg.enableMultiScattering = r.requireBool( "enable_multi_scattering" );
		cfg.enableLiveIbl = r.requireBool( "enable_live_ibl" );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PhysicalSkyAtmosphereConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PhysicalSkyAtmosphereConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PhysicalSkyAtmosphereConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PhysicalSkyAtmosphereConfig>( "Render/Lighting/PhysicalSkyAtmosphere" );
	}
};

// ============================================================================
// High-Level Sky & Celestial State Descriptor
// ============================================================================
struct SkyAtmosphereState {
	// Astronomical ephemeris (used if useEphemeris == true)
	bool useEphemeris = false;
	float latitudeDeg = 51.5f;
	float dayOfYear = 172.0f; // Summer solstice
	float solarHour = 12.0f;  // Solar noon

	// Explicit celestial angles (used when useEphemeris == false)
	float sunElevationDeg = 60.0f;
	float sunAzimuthDeg = 180.0f;
	float moonElevationDeg = -30.0f;
	float moonAzimuthDeg = 35.0f;
	float moonPhase01 = 0.0f; // 0 = New Moon, 0.5 = Quarter, 1.0 = Full Moon

	// Atmosphere physics & weather (< 0 inherits PhysicalSkyAtmosphereConfig defaults in toUniforms)
	float ozoneMultiplier = -1.0f;
	float mieTurbidity = -1.0f;
	float mieAnisotropyG = 0.80f;
	float overcastCoverage = 0.0f; // 0 = clear, 1 = dense storm overcast
	simd_float3 groundAlbedo = simd_float3{ 0.18f, 0.18f, 0.18f };

	[[nodiscard]] static SkyAtmosphereState fromConfig( const PhysicalSkyAtmosphereConfig& cfg ) noexcept {
		SkyAtmosphereState st{};
		st.ozoneMultiplier = cfg.defaultOzoneMultiplier;
		st.mieTurbidity = cfg.defaultMieTurbidity;
		return st;
	}

	// Night sky, Aurora, Eclipse & Dual-Sun artistic controls
	float starIntensity = 1.0f;
	float airglowLux = 0.0015f;
	float auroraIntensity = 0.0f;
	float eclipseCoverage = 0.0f;
	bool enableDualSun = false;
	float secondarySunElevationDeg = 22.0f;
	float secondarySunAzimuthDeg = 40.0f;
	float secondarySunScale = 0.35f;
	simd_float3 secondarySunColor = simd_float3{ 0.72f, 0.88f, 1.25f };
	float timeSec = 0.0f;

	// Camera pose for AerialPerspective froxel LUT
	simd_float3 cameraPosKm = simd_float3{ 0.0f, 0.0f, 0.002f };
	simd_float3 cameraForward = simd_float3{ 1.0f, 0.0f, 0.0f };
	simd_float3 cameraRight = simd_float3{ 0.0f, -1.0f, 0.0f };
	float cameraTanHalfFov = 0.57735f;
	float cameraAspect = 16.0f / 9.0f;

	// Build packed GPU uniforms with auto-ranging FP16 lutRadianceScale spanning 10+ decades!
	[[nodiscard]] SkyAtmosphereUniforms toUniforms( const PhysicalSkyAtmosphereConfig& cfg ) const noexcept {
		SkyAtmosphereUniforms u{};

		simd_float3 sunDir{};
		float sunElevDeg = sunElevationDeg;
		if ( useEphemeris ) {
			const CelestialAngles ephem = skyComputeSolarEphemeris( latitudeDeg, dayOfYear, solarHour );
			sunDir = ephem.directionZUp;
			sunElevDeg = ephem.elevationRad * kSkyRadToDeg;
		} else {
			sunDir = skyDirectionFromElevAzDeg( sunElevationDeg, sunAzimuthDeg );
		}
		const simd_float3 moonDir = skyDirectionFromElevAzDeg( moonElevationDeg, moonAzimuthDeg );
		const simd_float3 secSunDir =
			skyDirectionFromElevAzDeg( secondarySunElevationDeg, secondarySunAzimuthDeg );

		const float eclipseAtten = std::clamp( 1.0f - eclipseCoverage * 0.996f, 0.004f, 1.0f );
		const float sunLux = kSkySolarIlluminanceLux * eclipseAtten;
		const float moonFullLux = kSkySolarIlluminanceLux / kSkySunToFullMoonRatio;
		const float moonLux = moonFullLux * skyLunarPhaseFactor( moonPhase01 );
		const float secSunLux = enableDualSun ? ( kSkySolarIlluminanceLux * secondarySunScale ) : 0.0f;

		// Auto-ranging FP16 LUT scale so SkyView & IBL stay in [0.01..500] FP16 sweet spot across
		// Noon (~100,000 lx), Twilight (~100 lx), Full Moon (~0.25 lx), and Starlit Night (~0.0015 lx)!
		float expectedSkyScale = 1.0f;
		if ( sunElevDeg > 2.0f || enableDualSun ) {
			expectedSkyScale = 64.0f;
		} else if ( sunElevDeg > -9.0f ) {
			expectedSkyScale = 2.0f;
		} else if ( moonLux > 0.02f || auroraIntensity > 0.05f ) {
			expectedSkyScale = 0.01f;
		} else {
			expectedSkyScale = 0.001f;
		}

		// Hillaire (2020) Table 1 physical scattering & absorption coefficients (km^-1).
		// Inherit configured defaults when state overrides were not explicitly set, and align
		// clamps with the validated PhysicalSkyAtmosphereConfig bounds ([0..64] ozone, [0..100] Mie).
		const float resolvedOzone = std::clamp(
			( ozoneMultiplier >= 0.0f ) ? ozoneMultiplier : cfg.defaultOzoneMultiplier, 0.0f, 64.0f );
		const float resolvedMie =
			std::clamp( ( mieTurbidity >= 0.0f ) ? mieTurbidity : cfg.defaultMieTurbidity, 0.0f, 100.0f );
		const float clampedOvercast = std::clamp( overcastCoverage, 0.0f, 1.0f );
		const float turb = std::clamp( resolvedMie * ( 1.0f + clampedOvercast * 2.5f ), 0.0f, 350.0f );
		const float mieS = 3.996e-3f * turb;
		const float mieT = 4.400e-3f * turb;

		u.sunDirAndLux = simd_make_float4( simd_normalize( sunDir ), sunLux );
		u.sunColorAndEclipse =
			simd_make_float4( 1.0f, 0.985f, 0.965f, std::clamp( eclipseCoverage, 0.0f, 1.0f ) );
		u.moonDirAndLux = simd_make_float4( simd_normalize( moonDir ), moonLux );
		// Cool lunar spectral tint reflecting solar light off lunar regolith + mesopic cool perception
		u.moonColorAndPhase = simd_make_float4( 0.84f, 0.92f, 1.15f, std::clamp( moonPhase01, 0.0f, 1.0f ) );
		u.secondarySunDirLux = simd_make_float4( simd_normalize( secSunDir ), secSunLux );
		u.secondarySunColorPad = simd_make_float4( secondarySunColor, timeSec );

		u.rayleighScatterH = simd_make_float4( 5.802e-3f, 13.558e-3f, 33.100e-3f, kSkyRayleighScaleHeightKm );
		u.mieScatterExtG =
			simd_make_float4( mieS, mieT, std::clamp( mieAnisotropyG, 0.0f, 0.95f ), kSkyMieScaleHeightKm );
		u.ozoneAbsorbAndMult = simd_make_float4( 0.650e-3f, 1.881e-3f, 0.085e-3f, resolvedOzone );
		u.groundAlbedoOvercast = simd_make_float4( groundAlbedo, clampedOvercast );
		u.auroraAndNight = simd_make_float4( std::max( auroraIntensity, 0.0f ), std::max( starIntensity, 0.0f ),
											 std::max( airglowLux, 0.0f ), expectedSkyScale );

		u.cameraPosAndAerial = simd_make_float4( cameraPosKm, cfg.aerialMaxDistanceKm );
		u.cameraForwardAndFov = simd_make_float4( simd_normalize( cameraForward ), cameraTanHalfFov );
		u.cameraRightAndAspect = simd_make_float4( simd_normalize( cameraRight ), cameraAspect );

		uint32_t flags = kSkyFlagStarsAndMilkyWay;
		if ( cfg.enableMultiScattering ) {
			flags |= kSkyFlagMultiScattering;
		}
		if ( resolvedOzone > 1e-4f ) {
			flags |= kSkyFlagOzone;
		}
		if ( auroraIntensity > 1e-4f ) {
			flags |= kSkyFlagAurora;
		}
		if ( enableDualSun ) {
			flags |= kSkyFlagDualSun;
		}

		u.lutDimsA = simd_make_uint4( cfg.transmittanceWidth, cfg.transmittanceHeight, cfg.multiScatterDim,
									  cfg.skyViewWidth );
		u.lutDimsB = simd_make_uint4( cfg.skyViewHeight, cfg.aerialFroxelDim, flags,
									  ( cfg.skyRaymarchSteps & 0xFFFFu ) |
										  ( ( cfg.multiScatterDirs & 0xFFFFu ) << 16u ) );
		return u;
	}
};

#ifdef __OBJC__

// ============================================================================
// PhysicalSkyAtmosphereEngine: Zero-Steady-State-Alloc Hillaire 2020 GPU Driver
// ============================================================================
class PhysicalSkyAtmosphereEngine {
public:
	PhysicalSkyAtmosphereEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const PhysicalSkyAtmosphereConfig& cfg,
					 uint32_t maxQueries = 0u, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "PhysicalSkyAtmosphereEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		cfg_ = cfg;
		maxQueries_ = std::max( ( maxQueries > 0u ) ? maxQueries : cfg_.maxQueries, 16u );

		if ( !buildPipeline( @"skyTransmittanceLutKernel", psoTrans_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"skyMultiScatteringLutKernel", psoMultiScatter_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"skyViewLutKernel", psoSkyView_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"skyAerialPerspectiveLutKernel", psoAerial_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"skyPrefilterIblKernel", psoIblPrefilter_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"skyComputeShKernel", psoComputeSh_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"skyEvalQueryBatchKernel", psoEvalQueries_, errorOut ) ) {
			return false;
		}

		auto makeTex2D = [&]( uint32_t w, uint32_t h ) -> id<MTLTexture> {
			MTLTextureDescriptor* d =
				[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																   width:w
																  height:h
															   mipmapped:NO];
			d.storageMode = MTLStorageModePrivate;
			d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
			return [device_ newTextureWithDescriptor:d];
		};

		transLutTex_ = makeTex2D( cfg_.transmittanceWidth, cfg_.transmittanceHeight );
		multiScatterLutTex_ = makeTex2D( cfg_.multiScatterDim, cfg_.multiScatterDim );
		skyViewLutTex_ = makeTex2D( cfg_.skyViewWidth, cfg_.skyViewHeight );

		MTLTextureDescriptor* aerialDesc = [MTLTextureDescriptor new];
		aerialDesc.textureType = MTLTextureType3D;
		aerialDesc.pixelFormat = MTLPixelFormatRGBA16Float;
		aerialDesc.width = cfg_.aerialFroxelDim;
		aerialDesc.height = cfg_.aerialFroxelDim;
		aerialDesc.depth = cfg_.aerialFroxelDim;
		aerialDesc.storageMode = MTLStorageModePrivate;
		aerialDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		aerialLutTex_ = [device_ newTextureWithDescriptor:aerialDesc];

		// Compact 64x64x6 GGX-prefiltered RGBA16F cubemap (~262 KiB across all mips)
		uint32_t maxPossibleMips = 1u;
		for ( uint32_t d = cfg_.iblCubeDim; d > 1u; d >>= 1u ) {
			++maxPossibleMips;
		}
		cfg_.iblMipCount = std::clamp( cfg_.iblMipCount, 1u, maxPossibleMips );
		MTLTextureDescriptor* cubeDesc =
			[MTLTextureDescriptor textureCubeDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
																  size:cfg_.iblCubeDim
															 mipmapped:YES];
		cubeDesc.mipmapLevelCount = cfg_.iblMipCount;
		cubeDesc.storageMode = MTLStorageModePrivate;
		cubeDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		iblCubeTex_ = [device_ newTextureWithDescriptor:cubeDesc];

		// Per-mip 2D array views for compute writes into cubemap faces without extra VRAM
		iblMipViews_.clear();
		iblMipViews_.reserve( cfg_.iblMipCount );
		for ( uint32_t m = 0u; m < cfg_.iblMipCount; ++m ) {
			id<MTLTexture> view = [iblCubeTex_ newTextureViewWithPixelFormat:MTLPixelFormatRGBA16Float
																 textureType:MTLTextureType2DArray
																	  levels:NSMakeRange( m, 1u )
																	  slices:NSMakeRange( 0u, 6u )];
			if ( view == nil ) {
				setError( errorOut, "Failed to create IBL cubemap mip view" );
				return false;
			}
			iblMipViews_.push_back( view );
		}

		shBuf_ = [device_ newBufferWithLength:sizeof( SkyIblShData ) options:MTLResourceStorageModeShared];
		queryBuf_ = [device_ newBufferWithLength:size_t( maxQueries_ ) * sizeof( SkySampleQuery )
										 options:MTLResourceStorageModeShared];
		resultBuf_ = [device_ newBufferWithLength:size_t( maxQueries_ ) * sizeof( SkySampleResult )
										  options:MTLResourceStorageModeShared];

		if ( !transLutTex_ || !multiScatterLutTex_ || !skyViewLutTex_ || !aerialLutTex_ || !iblCubeTex_ ||
			 !shBuf_ || !queryBuf_ || !resultBuf_ ) {
			setError( errorOut, "Failed to allocate PhysicalSkyAtmosphereEngine GPU resources" );
			return false;
		}

		const size_t transBytes = size_t( cfg_.transmittanceWidth ) * size_t( cfg_.transmittanceHeight ) * 8u;
		const size_t msBytes = size_t( cfg_.multiScatterDim ) * size_t( cfg_.multiScatterDim ) * 8u;
		const size_t viewBytes = size_t( cfg_.skyViewWidth ) * size_t( cfg_.skyViewHeight ) * 8u;
		const size_t aerialBytes = size_t( cfg_.aerialFroxelDim ) * size_t( cfg_.aerialFroxelDim ) *
								   size_t( cfg_.aerialFroxelDim ) * 8u;
		size_t cubeBytes = 0u;
		for ( uint32_t m = 0u; m < cfg_.iblMipCount; ++m ) {
			const uint32_t dim = std::max( cfg_.iblCubeDim >> m, 1u );
			cubeBytes += size_t( dim ) * size_t( dim ) * 6u * 8u;
		}
		coreLutBytes_ = transBytes + msBytes + viewBytes + aerialBytes;
		iblBytes_ = cubeBytes + sizeof( SkyIblShData );
		vramBytes_ = coreLutBytes_ + iblBytes_;
		return true;
	}

	// Encodes full 4-LUT Hillaire update + live GGX IBL cubemap & L2 SH irradiance!
	// Pass `rebuildAtmosphereProfile = false` when only sun/time-of-day moved (skips Transmittance & MS LUTs!).
	void encodeUpdate( id<MTLCommandBuffer> cmd, const SkyAtmosphereState& state,
					   bool rebuildAtmosphereProfile = true, bool updateIbl = true ) {
		if ( cmd == nil ) {
			return;
		}
		lastUniforms_ = state.toUniforms( cfg_ );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"PhysicalSkyAtmosphere.UpdateLutsAndIbl";

		const SkyAtmosphereUniforms& u = lastUniforms_;
		const MTLSize tg8 = MTLSizeMake( 8u, 8u, 1u );

		// Pass 1 & 2: Transmittance (256x64) + MultiScattering (32x32 threadgroups x 32 SIMD lanes!)
		if ( rebuildAtmosphereProfile ) {
			[enc setComputePipelineState:psoTrans_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setTexture:transLutTex_ atIndex:0];
			[enc dispatchThreads:MTLSizeMake( cfg_.transmittanceWidth, cfg_.transmittanceHeight, 1u )
				threadsPerThreadgroup:tg8];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];

			[enc setComputePipelineState:psoMultiScatter_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setTexture:transLutTex_ atIndex:0];
			[enc setTexture:multiScatterLutTex_ atIndex:1];
			[enc dispatchThreadgroups:MTLSizeMake( cfg_.multiScatterDim, cfg_.multiScatterDim, 1u )
				threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
		}

		// Pass 3: SkyView LUT (192x108 RGBA16F)
		[enc setComputePipelineState:psoSkyView_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:transLutTex_ atIndex:0];
		[enc setTexture:multiScatterLutTex_ atIndex:1];
		[enc setTexture:skyViewLutTex_ atIndex:2];
		[enc dispatchThreads:MTLSizeMake( cfg_.skyViewWidth, cfg_.skyViewHeight, 1u )
			threadsPerThreadgroup:tg8];

		// Pass 4: AerialPerspective 3D Froxel LUT (32x32 rays x cumulative Z prefix-scan -> 8x fewer steps!)
		[enc setComputePipelineState:psoAerial_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setTexture:transLutTex_ atIndex:0];
		[enc setTexture:multiScatterLutTex_ atIndex:1];
		[enc setTexture:aerialLutTex_ atIndex:2];
		[enc dispatchThreads:MTLSizeMake( cfg_.aerialFroxelDim, cfg_.aerialFroxelDim, 1u )
			threadsPerThreadgroup:tg8];

		// Pass 5 & 6: Live Analytical Sky-to-IBL Prefilter + 9-coeff L2 SH Irradiance
		if ( updateIbl && cfg_.enableLiveIbl ) {
			[enc memoryBarrierWithScope:MTLBarrierScopeTextures];
			[enc setComputePipelineState:psoIblPrefilter_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setTexture:skyViewLutTex_ atIndex:0];
			for ( uint32_t m = 0u; m < cfg_.iblMipCount; ++m ) {
				const uint32_t dim = std::max( cfg_.iblCubeDim >> m, 1u );
				const float rough =
					( cfg_.iblMipCount > 1u ) ? ( float( m ) / float( cfg_.iblMipCount - 1u ) ) : 0.0f;
				const simd_float4 mipMeta = simd_make_float4( float( dim ), rough, float( m ), 0.0f );
				[enc setBytes:&mipMeta length:sizeof( mipMeta ) atIndex:1];
				[enc setTexture:iblMipViews_[m] atIndex:1];
				const uint32_t tgSide = std::min<uint32_t>( dim, 8u );
				[enc dispatchThreads:MTLSizeMake( dim, dim, 6u )
					threadsPerThreadgroup:MTLSizeMake( tgSide, tgSide, 1u )];
			}

			[enc setComputePipelineState:psoComputeSh_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setTexture:transLutTex_ atIndex:0];
			[enc setTexture:skyViewLutTex_ atIndex:1];
			[enc setBuffer:shBuf_ offset:0 atIndex:1];
			[enc dispatchThreadgroups:MTLSizeMake( 1u, 1u, 1u )
				threadsPerThreadgroup:MTLSizeMake( 32u, 1u, 1u )];
		}

		[enc endEncoding];
	}

	// Evaluates arbitrary world directions against the live SkyView + Transmittance + Aerial LUTs.
	uint32_t encodeSampleQueries( id<MTLCommandBuffer> cmd, std::span<const SkySampleQuery> queries ) {
		const uint32_t req = static_cast<uint32_t>( queries.size() );
		if ( req == 0u || cmd == nil ) {
			return 0u;
		}
		if ( req > maxQueries_ && device_ != nil ) {
			const uint32_t nextCap = std::max( req, maxQueries_ * 2u );
			id<MTLBuffer> qb = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( SkySampleQuery )
													options:MTLResourceStorageModeShared];
			id<MTLBuffer> rb = [device_ newBufferWithLength:size_t( nextCap ) * sizeof( SkySampleResult )
													options:MTLResourceStorageModeShared];
			if ( qb != nil && rb != nil ) {
				queryBuf_ = qb;
				resultBuf_ = rb;
				maxQueries_ = nextCap;
			}
		}
		const uint32_t n = std::min( req, maxQueries_ );
		std::memcpy( queryBuf_.contents, queries.data(), n * sizeof( SkySampleQuery ) );
		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			return 0u;
		}
		enc.label = @"PhysicalSkyAtmosphere.SampleQueries";
		[enc setComputePipelineState:psoEvalQueries_];
		[enc setBytes:&lastUniforms_ length:sizeof( lastUniforms_ ) atIndex:0];
		[enc setBytes:&n length:sizeof( n ) atIndex:1];
		[enc setBuffer:queryBuf_ offset:0 atIndex:2];
		[enc setBuffer:resultBuf_ offset:0 atIndex:3];
		[enc setTexture:transLutTex_ atIndex:0];
		[enc setTexture:skyViewLutTex_ atIndex:1];
		[enc setTexture:aerialLutTex_ atIndex:2];
		[enc setTexture:multiScatterLutTex_ atIndex:3];
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( 64u, 1u, 1u )];
		[enc endEncoding];
		return n;
	}

	const SkyIblShData& iblShData() const noexcept {
		return *static_cast<const SkyIblShData*>( shBuf_.contents );
	}

	std::span<const SkySampleResult> sampleResults( uint32_t count ) const noexcept {
		const uint32_t n = std::min( count, maxQueries_ );
		return std::span<const SkySampleResult>( static_cast<const SkySampleResult*>( resultBuf_.contents ),
												 n );
	}

	id<MTLTexture> transmittanceLut() const noexcept { return transLutTex_; }
	id<MTLTexture> multiScatteringLut() const noexcept { return multiScatterLutTex_; }
	id<MTLTexture> skyViewLut() const noexcept { return skyViewLutTex_; }
	id<MTLTexture> aerialPerspectiveLut() const noexcept { return aerialLutTex_; }
	id<MTLTexture> iblCubemap() const noexcept { return iblCubeTex_; }
	const SkyAtmosphereUniforms& lastUniforms() const noexcept { return lastUniforms_; }
	size_t coreLutBytes() const noexcept { return coreLutBytes_; }
	size_t iblBytes() const noexcept { return iblBytes_; }
	size_t vramBytes() const noexcept { return vramBytes_; }

private:
	static void setError( std::string* out, const char* msg, NSError* err = nil ) {
		if ( out == nullptr ) {
			return;
		}
		*out = msg;
		if ( err != nil ) {
			*out += ": ";
			*out += err.localizedDescription.UTF8String;
		}
	}

	bool buildPipeline( NSString* fnName, __strong id<MTLComputePipelineState>& outPso,
						std::string* errorOut ) {
		NSError* err = nil;
		id<MTLFunction> fn = [library_ newFunctionWithName:fnName];
		if ( fn == nil ) {
			setError( errorOut, "Missing PhysicalSkyAtmosphere Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed to compile PhysicalSkyAtmosphere pipeline", err );
			return false;
		}
		return true;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	PhysicalSkyAtmosphereConfig cfg_{};
	SkyAtmosphereUniforms lastUniforms_{};

	id<MTLComputePipelineState> psoTrans_ = nil;
	id<MTLComputePipelineState> psoMultiScatter_ = nil;
	id<MTLComputePipelineState> psoSkyView_ = nil;
	id<MTLComputePipelineState> psoAerial_ = nil;
	id<MTLComputePipelineState> psoIblPrefilter_ = nil;
	id<MTLComputePipelineState> psoComputeSh_ = nil;
	id<MTLComputePipelineState> psoEvalQueries_ = nil;

	id<MTLTexture> transLutTex_ = nil;
	id<MTLTexture> multiScatterLutTex_ = nil;
	id<MTLTexture> skyViewLutTex_ = nil;
	id<MTLTexture> aerialLutTex_ = nil;
	id<MTLTexture> iblCubeTex_ = nil;
	std::vector<id<MTLTexture>> iblMipViews_{};

	id<MTLBuffer> shBuf_ = nil;
	id<MTLBuffer> queryBuf_ = nil;
	id<MTLBuffer> resultBuf_ = nil;

	uint32_t maxQueries_ = 0u;
	size_t coreLutBytes_ = 0u;
	size_t iblBytes_ = 0u;
	size_t vramBytes_ = 0u;
};

#endif // __OBJC__

} // namespace engine::render::lighting
