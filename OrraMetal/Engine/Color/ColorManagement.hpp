#pragma once

#include "Engine/Color/ColorManagement.h"
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::color {

// ============================================================================
// String Parsing Helpers for Color Space & Chromatic Adaptation Config Keys
// ============================================================================
[[nodiscard]] inline bool parseColorSpaceId( std::string_view name, ColorSpaceId& out ) noexcept {
	if ( name == "cie_xyz" ) {
		out = kColorSpaceCieXyz;
		return true;
	}
	if ( name == "aces2065_1_ap0" ) {
		out = kColorSpaceAces2065_1_Ap0;
		return true;
	}
	if ( name == "acescg_ap1" ) {
		out = kColorSpaceAcesCg_Ap1;
		return true;
	}
	if ( name == "rec2020" ) {
		out = kColorSpaceRec2020;
		return true;
	}
	if ( name == "display_p3_d65" ) {
		out = kColorSpaceDisplayP3_D65;
		return true;
	}
	if ( name == "dci_p3_d63" ) {
		out = kColorSpaceDciP3_D63;
		return true;
	}
	if ( name == "rec709_srgb" ) {
		out = kColorSpaceRec709_sRgb;
		return true;
	}
	if ( name == "arri_wide_gamut4" ) {
		out = kColorSpaceArriWideGamut4;
		return true;
	}
	if ( name == "red_wide_gamut_rgb" ) {
		out = kColorSpaceRedWideGamutRgb;
		return true;
	}
	if ( name == "prophoto_rgb" ) {
		out = kColorSpaceProPhotoRgb;
		return true;
	}
	return false;
}

[[nodiscard]] inline bool parseAdaptationMethod( std::string_view name,
												 ChromaticAdaptationMethod& out ) noexcept {
	if ( name == "none" ) {
		out = kAdaptationNone;
		return true;
	}
	if ( name == "bradford" ) {
		out = kAdaptationBradford;
		return true;
	}
	if ( name == "cat16" ) {
		out = kAdaptationCat16;
		return true;
	}
	return false;
}

// ============================================================================
// ColorManagementConfig: Strict Fail-Loudly Mirrored Configuration
// ============================================================================
struct ColorManagementConfig {
	ColorSpaceId defaultWorkingSpace = kColorSpaceAcesCg_Ap1;
	ChromaticAdaptationMethod defaultAdaptationMethod = kAdaptationCat16;
	bool enableAcesRgc = true;
	engine::core::ConfigVec3 rgcThresholdRgb{ 0.815f, 0.803f, 0.880f };
	engine::core::ConfigVec3 rgcLimitRgb{ 1.147f, 1.264f, 1.312f };
	float rgcPower = 1.2f;
	float jzAzBzReferencePeakNits = 10000.0f;
	float deltaE2000KL = 1.0f;
	float deltaE2000KC = 1.0f;
	float deltaE2000KH = 1.0f;
	uint32_t gpuBatchThreadgroupSize = 256u;
	uint32_t defaultGpuBatchCapacity = 4096u;

	[[nodiscard]] AcesRgcParams toRgcParams() const noexcept {
		AcesRgcParams p{};
		p.thresholdPower = makeColorF4( rgcThresholdRgb.x, rgcThresholdRgb.y, rgcThresholdRgb.z, rgcPower );
		p.limitPad = makeColorF4( rgcLimitRgb.x, rgcLimitRgb.y, rgcLimitRgb.z, enableAcesRgc ? 1.0f : 0.0f );
		return p;
	}

	[[nodiscard]] static engine::core::ConfigResult<ColorManagementConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		ColorManagementConfig cfg{};
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		const std::string wsStr = r.requireString( "default_working_space" );
		if ( !parseColorSpaceId( wsStr, cfg.defaultWorkingSpace ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_working_space",
					"unknown color space identifier" );
		}

		const std::string catStr = r.requireString( "default_adaptation_method" );
		if ( !parseAdaptationMethod( catStr, cfg.defaultAdaptationMethod ) && r.ok() ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "default_adaptation_method",
					"expected one of: none, bradford, cat16" );
		}

		cfg.enableAcesRgc = r.requireBool( "enable_aces_rgc" );
		cfg.rgcThresholdRgb = r.requireVec3( "rgc_threshold_rgb", 0.001f, 0.9999f );
		cfg.rgcLimitRgb = r.requireVec3( "rgc_limit_rgb", 1.001f, 64.0f );
		cfg.rgcPower = r.requireFloat( "rgc_power", 1.001f, 16.0f );
		cfg.jzAzBzReferencePeakNits = r.requireFloat( "jzazbz_reference_peak_nits", 1.0f, 1000000.0f );
		cfg.deltaE2000KL = r.requireFloat( "delta_e2000_k_l", 0.01f, 100.0f );
		cfg.deltaE2000KC = r.requireFloat( "delta_e2000_k_c", 0.01f, 100.0f );
		cfg.deltaE2000KH = r.requireFloat( "delta_e2000_k_h", 0.01f, 100.0f );
		cfg.gpuBatchThreadgroupSize = r.requireUint( "gpu_batch_threadgroup_size", 1u, 1024u );
		cfg.defaultGpuBatchCapacity = r.requireUint( "default_gpu_batch_capacity", 1u, 16777216u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<ColorManagementConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<ColorManagementConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const ColorManagementConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<ColorManagementConfig>( "Color/ColorManagement" );
	}
};

// ============================================================================
// High-Precision FP64 Reference Metrology (CPU Ground Truth for CIEDE2000 & JzAzBz)
// ============================================================================
struct ColorD3 {
	double x = 0.0;
	double y = 0.0;
	double z = 0.0;
};

[[nodiscard]] inline double cieDeltaE2000Double( ColorD3 lab1, ColorD3 lab2, double kL = 1.0, double kC = 1.0,
												 double kH = 1.0 ) noexcept {
	constexpr double kRadToDeg = 180.0 / 3.14159265358979323846;
	constexpr double kDegToRad = 3.14159265358979323846 / 180.0;
	constexpr double k25_7 = 6103515625.0;

	const double C1 = std::hypot( lab1.y, lab1.z );
	const double C2 = std::hypot( lab2.y, lab2.z );
	const double Cbar = 0.5 * ( C1 + C2 );
	const double Cbar7 = std::pow( Cbar, 7.0 );
	const double G = 0.5 * ( 1.0 - std::sqrt( Cbar7 / ( Cbar7 + k25_7 ) ) );

	const double a1p = ( 1.0 + G ) * lab1.y;
	const double a2p = ( 1.0 + G ) * lab2.y;
	const double C1p = std::hypot( a1p, lab1.z );
	const double C2p = std::hypot( a2p, lab2.z );

	auto hueDeg = [&]( double ap, double b ) noexcept -> double {
		if ( ap == 0.0 && b == 0.0 ) {
			return 0.0;
		}
		double h = std::atan2( b, ap ) * kRadToDeg;
		return h < 0.0 ? h + 360.0 : h;
	};
	const double h1p = hueDeg( a1p, lab1.z );
	const double h2p = hueDeg( a2p, lab2.z );

	const double dLp = lab2.x - lab1.x;
	const double dCp = C2p - C1p;
	const double prodC = C1p * C2p;

	double dhp = 0.0;
	if ( prodC > 0.0 ) {
		const double dh = h2p - h1p;
		if ( std::fabs( dh ) <= 180.0 ) {
			dhp = dh;
		} else if ( dh > 180.0 ) {
			dhp = dh - 360.0;
		} else {
			dhp = dh + 360.0;
		}
	}
	const double dHp = 2.0 * std::sqrt( prodC ) * std::sin( 0.5 * dhp * kDegToRad );

	const double Lbarp = 0.5 * ( lab1.x + lab2.x );
	const double Cbarp = 0.5 * ( C1p + C2p );
	double hbarp = h1p + h2p;
	if ( prodC > 0.0 ) {
		if ( std::fabs( h1p - h2p ) <= 180.0 ) {
			hbarp = 0.5 * ( h1p + h2p );
		} else if ( h1p + h2p < 360.0 ) {
			hbarp = 0.5 * ( h1p + h2p + 360.0 );
		} else {
			hbarp = 0.5 * ( h1p + h2p - 360.0 );
		}
	}

	const double T = 1.0 - 0.17 * std::cos( ( hbarp - 30.0 ) * kDegToRad ) +
					 0.24 * std::cos( ( 2.0 * hbarp ) * kDegToRad ) +
					 0.32 * std::cos( ( 3.0 * hbarp + 6.0 ) * kDegToRad ) -
					 0.20 * std::cos( ( 4.0 * hbarp - 63.0 ) * kDegToRad );
	const double dTheta = 30.0 * std::exp( -std::pow( ( hbarp - 275.0 ) / 25.0, 2.0 ) );
	const double Cbarp7 = std::pow( Cbarp, 7.0 );
	const double RC = 2.0 * std::sqrt( Cbarp7 / ( Cbarp7 + k25_7 ) );
	const double Lm50Sq = ( Lbarp - 50.0 ) * ( Lbarp - 50.0 );
	const double SL = 1.0 + ( 0.015 * Lm50Sq ) / std::sqrt( 20.0 + Lm50Sq );
	const double SC = 1.0 + 0.045 * Cbarp;
	const double SH = 1.0 + 0.015 * Cbarp * T;
	const double RT = -std::sin( 2.0 * dTheta * kDegToRad ) * RC;

	const double tL = dLp / ( kL * SL );
	const double tC = dCp / ( kC * SC );
	const double tH = dHp / ( kH * SH );
	return std::sqrt( std::max( 0.0, tL * tL + tC * tC + tH * tH + RT * tC * tH ) );
}

// ============================================================================
// Compact Resident ColorManagementTable (< 2 KiB total, 128-byte aligned!)
// Precomputes all 10 RGB<->XYZ matrices once for O(1) zero-allocation lookups.
// ============================================================================
struct alignas( 128 ) ColorManagementTable {
	std::array<ColorMat3, kColorSpaceCount> rgbToXyz{};
	std::array<ColorMat3, kColorSpaceCount> xyzToRgb{};
	std::array<ColorF2, kColorSpaceCount> whitepoints{};
	ColorManagementConfig config{};

	void rebuild( const ColorManagementConfig& cfg ) noexcept {
		config = cfg;
		for ( uint32_t s = 0u; s < kColorSpaceCount; ++s ) {
			rgbToXyz[s] = colorSpaceRgbToXyzMatrix( s );
			xyzToRgb[s] = colorSpaceXyzToRgbMatrix( s );
			whitepoints[s] = ( s == kColorSpaceCieXyz ) ? standardWhitepointXy( kWhitepointD65 )
														: colorSpacePrimaries( s ).w;
		}
	}

	[[nodiscard]] ColorMat3 convertMatrix( ColorSpaceId src, ColorSpaceId dst,
										   ChromaticAdaptationMethod method ) const {
		if ( src == dst ) {
			return colorIdentityMat3();
		}
		if ( src == kColorSpaceCieXyz ) {
			return xyzToRgb[dst];
		}
		if ( dst == kColorSpaceCieXyz ) {
			return rgbToXyz[src];
		}
		const ColorMat3 cat = buildChromaticAdaptationMatrixXy( whitepoints[src], whitepoints[dst], method );
		return colorMulMat3( xyzToRgb[dst], colorMulMat3( cat, rgbToXyz[src] ) );
	}

	[[nodiscard]] ColorF3 convert( ColorF3 c, ColorSpaceId src, ColorSpaceId dst ) const {
		return colorMulMat3Vec( convertMatrix( src, dst, config.defaultAdaptationMethod ), c );
	}

	[[nodiscard]] ColorF3 xyzD65NitsToJzAzBzConfigured( ColorF3 xyzNits ) const noexcept {
		return xyzD65NitsToJzAzBz( xyzNits, config.jzAzBzReferencePeakNits );
	}

	[[nodiscard]] ColorF3 jzAzBzToXyzD65NitsConfigured( ColorF3 jab ) const noexcept {
		return jzAzBzToXyzD65Nits( jab, config.jzAzBzReferencePeakNits );
	}

	// Parallel 18-core batch color-space conversion on Apple Silicon CPU.
	void convertBatchCpu( std::span<const ColorF3> src, std::span<ColorF3> dst, ColorSpaceId srcSpace,
						  ColorSpaceId dstSpace, ChromaticAdaptationMethod method ) const {
		const size_t n = std::min( src.size(), dst.size() );
		if ( n == 0u ) {
			return;
		}
		const ColorMat3 m = convertMatrix( srcSpace, dstSpace, method );
		if ( n < 4096u ) {
			for ( size_t i = 0u; i < n; ++i ) {
				dst[i] = colorMulMat3Vec( m, src[i] );
			}
			return;
		}
		engine::core::allCoreTeam().parallelForRangesDynamic( n, 1024u,
															  [&]( size_t begin, size_t end, uint32_t ) {
																  for ( size_t i = begin; i < end; ++i ) {
																	  dst[i] = colorMulMat3Vec( m, src[i] );
																  }
															  } );
	}

	[[nodiscard]] static constexpr size_t residentBytes() noexcept { return sizeof( ColorManagementTable ); }
};

static_assert( sizeof( ColorManagementTable ) <= 2048u, "ColorManagementTable must stay < 2 KiB" );

#ifdef __OBJC__

// ============================================================================
// ColorManagementGpuEngine: Zero-Steady-State-Alloc Metal 40-Core Batch Driver
// ============================================================================
class ColorManagementGpuEngine {
	static constexpr uint32_t kMaxInFlightFrames = 3u;

	struct RingCursor {
		uint32_t nextSlot = 0u;
		uint32_t lastEncodedSlot = 0u;
		std::array<uint64_t, kMaxInFlightFrames> slotReadyTicket{};
		std::array<const void*, kMaxInFlightFrames> slotCmdPtr{};
	};

public:
	ColorManagementGpuEngine() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const ColorManagementConfig& cfg,
					 uint32_t initialBatchCapacityOverride = 0u, std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "ColorManagementGpuEngine requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		library_ = lib;
		table_.rebuild( cfg );
		const uint32_t desired =
			initialBatchCapacityOverride > 0u ? initialBatchCapacityOverride : cfg.defaultGpuBatchCapacity;
		maxBatch_ = std::max( desired, 1u );

		if ( !buildPipeline( @"colorSpaceConvertBatchKernel", psoConvert_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"colorPerceptualRoundTripKernel", psoPerceptual_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"colorDeltaE2000BatchKernel", psoDeltaE_, errorOut ) ) {
			return false;
		}
		if ( !buildPipeline( @"acesRgcBatchKernel", psoRgc_, errorOut ) ) {
			return false;
		}

		completionEvent_ = [device_ newSharedEvent];
		if ( completionEvent_ == nil ) {
			setError( errorOut, "Failed creating ColorManagementGpuEngine MTLSharedEvent" );
			return false;
		}
		completionEvent_.signaledValue = 0ull;
		nextTicket_ = 0ull;
		ring_ = RingCursor{};

		if ( !ensureBatchCapacity( maxBatch_, errorOut ) ) {
			return false;
		}
		return true;
	}

	// Cleanly grows ring-buffered GPU batch buffers upward on demand — zero arbitrary ceiling or silent
	// truncation, and zero overwrite hazards across pipelined in-flight command buffers.
	bool ensureBatchCapacity( uint32_t needed, std::string* errorOut = nullptr ) {
		if ( needed <= maxBatch_ && inBufAs_[0] != nil && inBufBs_[0] != nil && outBufs_[0] != nil ) {
			return true;
		}
		const uint32_t newCap = std::max( needed, maxBatch_ );
		const MTLResourceOptions shared = MTLResourceStorageModeShared;
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newA{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newB{};
		std::array<id<MTLBuffer>, kMaxInFlightFrames> newOut{};
		for ( uint32_t s = 0u; s < kMaxInFlightFrames; ++s ) {
			newA[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			newB[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			newOut[s] = [device_ newBufferWithLength:sizeof( ColorF4 ) * size_t( newCap ) options:shared];
			if ( !newA[s] || !newB[s] || !newOut[s] ) {
				setError( errorOut, "Failed allocating ColorManagementGpuEngine batch buffers" );
				return false;
			}
		}
		inBufAs_ = newA;
		inBufBs_ = newB;
		outBufs_ = newOut;
		ring_.slotReadyTicket.fill( 0ull );
		ring_.slotCmdPtr.fill( nullptr );
		maxBatch_ = newCap;
		return true;
	}

	uint32_t encodeConvertBatch( id<MTLCommandBuffer> cmd, std::span<const ColorF4> input,
								 ColorSpaceId srcSpace, ColorSpaceId dstSpace,
								 ChromaticAdaptationMethod catMethod ) {
		const uint32_t n = static_cast<uint32_t>( input.size() );
		uint32_t slot = 0u;
		if ( n == 0u || !ensureBatchCapacity( n ) || !acquireRingSlot( cmd, ring_, slot ) ) {
			return 0u;
		}
		std::memcpy( inBufAs_[slot].contents, input.data(), size_t( n ) * sizeof( ColorF4 ) );
		ColorBatchUniforms u{};
		u.meta = simd_make_uint4( n, static_cast<uint32_t>( srcSpace ), static_cast<uint32_t>( dstSpace ),
								  static_cast<uint32_t>( catMethod ) );
		u.rgc = table_.config.toRgcParams();

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ColorManagement.ConvertBatch";
		[enc setComputePipelineState:psoConvert_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:inBufAs_[slot] offset:0 atIndex:1];
		[enc setBuffer:outBufs_[slot] offset:0 atIndex:2];
		const uint32_t tg = std::min( table_.config.gpuBatchThreadgroupSize,
									  uint32_t( psoConvert_.maxTotalThreadsPerThreadgroup ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		retireRingSlot( cmd, ring_, slot );
		return n;
	}

	// mode: 0 = Oklab round-trip, 1 = JzAzBz round-trip (input in absolute XYZ D65 nits)
	uint32_t encodePerceptualRoundTrip( id<MTLCommandBuffer> cmd, std::span<const ColorF4> input,
										uint32_t mode ) {
		const uint32_t n = static_cast<uint32_t>( input.size() );
		uint32_t slot = 0u;
		if ( n == 0u || !ensureBatchCapacity( n ) || !acquireRingSlot( cmd, ring_, slot ) ) {
			return 0u;
		}
		std::memcpy( inBufAs_[slot].contents, input.data(), size_t( n ) * sizeof( ColorF4 ) );
		ColorBatchUniforms u{};
		u.meta = simd_make_uint4( n, mode, 0u, 0u );
		u.whitePoint = makeColorF4( 0.3127f, 0.3290f, table_.config.jzAzBzReferencePeakNits, 0.0f );
		u.rgc = table_.config.toRgcParams();

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ColorManagement.PerceptualRoundTrip";
		[enc setComputePipelineState:psoPerceptual_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:inBufAs_[slot] offset:0 atIndex:1];
		[enc setBuffer:outBufs_[slot] offset:0 atIndex:2];
		const uint32_t tg = std::min( table_.config.gpuBatchThreadgroupSize,
									  uint32_t( psoPerceptual_.maxTotalThreadsPerThreadgroup ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		retireRingSlot( cmd, ring_, slot );
		return n;
	}

	uint32_t encodeDeltaE2000Batch( id<MTLCommandBuffer> cmd, std::span<const ColorF4> labA,
									std::span<const ColorF4> labB ) {
		const uint32_t n = static_cast<uint32_t>( std::min( labA.size(), labB.size() ) );
		uint32_t slot = 0u;
		if ( n == 0u || !ensureBatchCapacity( n ) || !acquireRingSlot( cmd, ring_, slot ) ) {
			return 0u;
		}
		std::memcpy( inBufAs_[slot].contents, labA.data(), size_t( n ) * sizeof( ColorF4 ) );
		std::memcpy( inBufBs_[slot].contents, labB.data(), size_t( n ) * sizeof( ColorF4 ) );
		ColorBatchUniforms u{};
		u.meta = simd_make_uint4( n, 0u, 0u, 0u );
		u.extra = makeColorF4( 0.0f, table_.config.deltaE2000KL, table_.config.deltaE2000KC,
							   table_.config.deltaE2000KH );
		u.rgc = table_.config.toRgcParams();

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ColorManagement.DeltaE2000Batch";
		[enc setComputePipelineState:psoDeltaE_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:inBufAs_[slot] offset:0 atIndex:1];
		[enc setBuffer:inBufBs_[slot] offset:0 atIndex:2];
		[enc setBuffer:outBufs_[slot] offset:0 atIndex:3];
		const uint32_t tg = std::min( table_.config.gpuBatchThreadgroupSize,
									  uint32_t( psoDeltaE_.maxTotalThreadsPerThreadgroup ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		retireRingSlot( cmd, ring_, slot );
		return n;
	}

	// inverse == false: forward RGC; inverse == true: inverse RGC
	uint32_t encodeAcesRgcBatch( id<MTLCommandBuffer> cmd, std::span<const ColorF4> input, bool inverse ) {
		const uint32_t n = static_cast<uint32_t>( input.size() );
		uint32_t slot = 0u;
		if ( n == 0u || !ensureBatchCapacity( n ) || !acquireRingSlot( cmd, ring_, slot ) ) {
			return 0u;
		}
		std::memcpy( inBufAs_[slot].contents, input.data(), size_t( n ) * sizeof( ColorF4 ) );
		ColorBatchUniforms u{};
		u.meta = simd_make_uint4( n, inverse ? 1u : 0u, 0u, 0u );
		u.rgc = table_.config.toRgcParams();

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		enc.label = @"ColorManagement.AcesRgcBatch";
		[enc setComputePipelineState:psoRgc_];
		[enc setBytes:&u length:sizeof( u ) atIndex:0];
		[enc setBuffer:inBufAs_[slot] offset:0 atIndex:1];
		[enc setBuffer:outBufs_[slot] offset:0 atIndex:2];
		const uint32_t tg = std::min( table_.config.gpuBatchThreadgroupSize,
									  uint32_t( psoRgc_.maxTotalThreadsPerThreadgroup ) );
		[enc dispatchThreads:MTLSizeMake( n, 1u, 1u ) threadsPerThreadgroup:MTLSizeMake( tg, 1u, 1u )];
		[enc endEncoding];
		retireRingSlot( cmd, ring_, slot );
		return n;
	}

	uint32_t batchCapacity() const noexcept { return maxBatch_; }

	std::span<const ColorF4> outputResults( uint32_t count ) const noexcept {
		id<MTLBuffer> buf = outBufs_[ring_.lastEncodedSlot];
		if ( buf == nil ) {
			return {};
		}
		const uint32_t n = std::min( count, maxBatch_ );
		return std::span<const ColorF4>( static_cast<const ColorF4*>( buf.contents ), n );
	}

	const ColorManagementTable& table() const noexcept { return table_; }
	size_t residentCoreBytes() const noexcept { return ColorManagementTable::residentBytes(); }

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
			setError( errorOut, "Missing ColorManagement Metal function" );
			return false;
		}
		outPso = [device_ newComputePipelineStateWithFunction:fn error:&err];
		if ( outPso == nil ) {
			setError( errorOut, "Failed compiling ColorManagement pipeline", err );
			return false;
		}
		return true;
	}

	bool acquireRingSlot( id<MTLCommandBuffer> cmd, RingCursor& lane, uint32_t& outSlot ) noexcept {
		if ( cmd == nil || completionEvent_ == nil ) {
			return false;
		}
		const uint32_t slot = lane.nextSlot;
		const uint64_t needed = lane.slotReadyTicket[slot];
		const void* rawCmd = ( __bridge const void* )cmd;
		if ( needed > 0ull && completionEvent_.signaledValue < needed ) {
			if ( lane.slotCmdPtr[slot] == rawCmd && cmd.status == MTLCommandBufferStatusNotEnqueued ) {
				return false;
			}
			if ( @available( macOS 12.0, * ) ) {
				const BOOL ok = [completionEvent_ waitUntilSignaledValue:needed timeoutMS:5000ull];
				if ( !ok && completionEvent_.signaledValue < needed ) {
					return false;
				}
			} else {
				const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds( 5000 );
				while ( completionEvent_.signaledValue < needed ) {
					if ( std::chrono::steady_clock::now() >= deadline ) {
						return false;
					}
					std::this_thread::yield();
				}
			}
		}
		outSlot = slot;
		return true;
	}

	void retireRingSlot( id<MTLCommandBuffer> cmd, RingCursor& lane, uint32_t slot ) noexcept {
		const uint64_t ticket = ++nextTicket_;
		[cmd encodeSignalEvent:completionEvent_ value:ticket];
		lane.slotReadyTicket[slot] = ticket;
		lane.slotCmdPtr[slot] = ( __bridge const void* )cmd;
		lane.lastEncodedSlot = slot;
		lane.nextSlot = ( slot + 1u ) % kMaxInFlightFrames;
	}

	id<MTLDevice> device_ = nil;
	id<MTLLibrary> library_ = nil;
	ColorManagementTable table_{};
	id<MTLComputePipelineState> psoConvert_ = nil;
	id<MTLComputePipelineState> psoPerceptual_ = nil;
	id<MTLComputePipelineState> psoDeltaE_ = nil;
	id<MTLComputePipelineState> psoRgc_ = nil;
	std::array<id<MTLBuffer>, kMaxInFlightFrames> inBufAs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> inBufBs_{};
	std::array<id<MTLBuffer>, kMaxInFlightFrames> outBufs_{};
	id<MTLSharedEvent> completionEvent_ = nil;
	uint64_t nextTicket_ = 0ull;
	RingCursor ring_{};
	uint32_t maxBatch_ = 0u;
};

#endif // __OBJC__

} // namespace engine::color
