#pragma once
#ifndef ORRA_PIXEL_DEBUGGER_AND_PSO_GOVERNANCE_HPP_INCLUDED
#define ORRA_PIXEL_DEBUGGER_AND_PSO_GOVERNANCE_HPP_INCLUDED

// ============================================================================
// OrraPixelDebuggerAndPsoGovernance.hpp — Wave 3A:
//   1. OrraPixelDebugger:
//      - Click-Any-Pixel live GPU step debugger capturing complete 176-byte
//        PixelDebugCapture (baseColor, worldNormal, perceptualRoughness,
//        metallic, sheenLobe, coatLobe, fresnel, decayMask, wetFilmDepthMm,
//        diffuseIrradiance, specularRadiance, finalRadiance,
//        activeFunctionConstantMask, estimatedRegisters, energyViolationFlag,
//        nanInfFlag) + neon-magenta (1, 0, 1) NaN/Inf/energy-violation overlay.
//   2. TransactionalShaderHotReloader:
//      - < 10 ms transactional hot-reload guard that validates live edits
//        through OrraShaderChecker Gates 1-3 and keeps the last known-good PSO
//        active with zero dropped frames on failure, returning exact
//        file:line / node-ID diagnostics.
//   3. OrraPsoGovernance:
//      - Exact reachable feature-combination solver over FeatureShaderGraph +
//        scene feature sets to prune dead combinatorial variants
//        (prunedVariantCount), content-addressed SHA-256 binary archive warm
//        hit-rate tracker, and zero-hitch fallback PSO dispatch while
//        specialized variants warm asynchronously in background.
//
// Compiles cleanly in BOTH pure C++20 (-x c++ -std=c++20 -Wall -Wextra -Werror)
// AND Objective-C++ (-x objective-c++ -std=c++20 -fobjc-arc -Wall -Wextra -Werror).
// 100% engine-generic. Zero project-specific dependencies.
// ============================================================================

#include "Engine/Build/FeatureShaderGraph.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.h"
#include "Engine/Shaders/OrraShaderChecker.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <Availability.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::shaders {

// ============================================================================
// Strict Mirrored Engine-Only Config Schema
//   Engine/Config/Shaders/orra_pixel_debugger_and_pso_governance_config.json
// ============================================================================

struct OrraPixelDebuggerAndPsoGovernanceConfig {
	uint32_t schemaVersion = 1u;
	bool enabled = true;
	uint32_t maxCaptureWidth = 4096u;
	uint32_t maxCaptureHeight = 4096u;
	float energyViolationThreshold = 1.005f;
	bool highlightNanInfMagenta = true;
	bool highlightEnergyViolationMagenta = true;
	float overlayBlendAlpha = 0.85f;
	float hotReloadBudgetMs = 10.0f;
	bool hotReloadRequireGates1To3 = true;
	uint32_t psoMaxReachableVariants = 4096u;
	bool psoEnableDeadVariantPruning = true;
	bool psoEnforceZeroHitchFallback = true;
	float psoTargetWarmHitRate = 0.95f;
	uint32_t psoBinaryArchiveSchemaVersion = 1u;

	[[nodiscard]] bool operator==( const OrraPixelDebuggerAndPsoGovernanceConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<OrraPixelDebuggerAndPsoGovernanceConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		OrraPixelDebuggerAndPsoGovernanceConfig cfg{};
		cfg.schemaVersion = r.requireSchemaVersion( 1u );
		cfg.enabled = r.requireBool( "enabled" );
		cfg.maxCaptureWidth = r.requireUintAtLeast( "max_capture_width", 16u );
		cfg.maxCaptureHeight = r.requireUintAtLeast( "max_capture_height", 16u );
		cfg.energyViolationThreshold = r.requireFloat( "energy_violation_threshold", 0.5f, 4.0f );
		cfg.highlightNanInfMagenta = r.requireBool( "highlight_nan_inf_magenta" );
		cfg.highlightEnergyViolationMagenta = r.requireBool( "highlight_energy_violation_magenta" );
		cfg.overlayBlendAlpha = r.requireFloat( "overlay_blend_alpha", 0.0f, 1.0f );
		cfg.hotReloadBudgetMs = r.requireFloat( "hot_reload_budget_ms", 0.1f, 1000.0f );
		cfg.hotReloadRequireGates1To3 = r.requireBool( "hot_reload_require_gates_1_to_3" );
		cfg.psoMaxReachableVariants = r.requireUintAtLeast( "pso_max_reachable_variants", 1u );
		cfg.psoEnableDeadVariantPruning = r.requireBool( "pso_enable_dead_variant_pruning" );
		cfg.psoEnforceZeroHitchFallback = r.requireBool( "pso_enforce_zero_hitch_fallback" );
		cfg.psoTargetWarmHitRate = r.requireFloat( "pso_target_warm_hit_rate", 0.0f, 1.0f );
		cfg.psoBinaryArchiveSchemaVersion = r.requireUintAtLeast( "pso_binary_archive_schema_version", 1u );

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<OrraPixelDebuggerAndPsoGovernanceConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<OrraPixelDebuggerAndPsoGovernanceConfig>( cfg );
	}

	[[nodiscard]] static engine::core::ConfigResult<const OrraPixelDebuggerAndPsoGovernanceConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<OrraPixelDebuggerAndPsoGovernanceConfig>(
			"Shaders/OrraPixelDebuggerAndPsoGovernance" );
	}
};

namespace dbg_pso_detail {

[[nodiscard]] inline std::string jsonSafeFloat( double v ) {
	if ( !std::isfinite( v ) ) {
		return "null";
	}
	std::ostringstream oss;
	oss << std::setprecision( 7 ) << v;
	return oss.str();
}

[[nodiscard]] inline std::string jsonVec3( simd_float4 v ) {
	return "[" + jsonSafeFloat( v.x ) + ", " + jsonSafeFloat( v.y ) + ", " + jsonSafeFloat( v.z ) + "]";
}

[[nodiscard]] inline bool readSourceCandidate( std::string_view relPath, std::string& out ) {
	const std::string p( relPath );
	std::ifstream f( p, std::ios::binary );
	if ( !f ) {
		f.open( std::string( "OrraMetal/" ) + p, std::ios::binary );
	}
	if ( !f ) {
		f.open( std::string( "../" ) + p, std::ios::binary );
	}
	if ( !f ) {
		return false;
	}
	out.assign( std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() );
	return true;
}

[[nodiscard]] inline uint64_t saturatingMulU64( uint64_t a, uint64_t b ) noexcept {
	if ( a == 0ull || b == 0ull ) {
		return 0ull;
	}
	if ( a > ( std::numeric_limits<uint64_t>::max() / b ) ) {
		return std::numeric_limits<uint64_t>::max();
	}
	return a * b;
}

inline void hashFunctionConstant( engine::build::Sha256& h, engine::build::FunctionConstantType type,
								  const engine::build::FeatureFunctionConstantValue& val ) noexcept {
	h.updateU32( static_cast<uint32_t>( type ) );
	switch ( type ) {
		case engine::build::FunctionConstantType::Bool: {
			const bool b = std::holds_alternative<bool>( val ) ? std::get<bool>( val ) : false;
			h.updateBool( b );
			break;
		}
		case engine::build::FunctionConstantType::Int32: {
			const int32_t v = std::holds_alternative<int32_t>( val ) ? std::get<int32_t>( val ) : 0;
			h.updateI32( v );
			break;
		}
		case engine::build::FunctionConstantType::UInt32: {
			const uint32_t v = std::holds_alternative<uint32_t>( val ) ? std::get<uint32_t>( val ) : 0u;
			h.updateU32( v );
			break;
		}
		case engine::build::FunctionConstantType::Float32: {
			const float f = std::holds_alternative<float>( val ) ? std::get<float>( val ) : 0.0f;
			uint32_t bits = 0u;
			std::memcpy( &bits, &f, sizeof( bits ) );
			h.updateU32( bits );
			break;
		}
	}
}

} // namespace dbg_pso_detail

// ============================================================================
// Runtime Metal 3.1 Compiler Helper for OrraPixelDebuggerAndPsoGovernance.metal
// ============================================================================

#ifdef __OBJC__
[[nodiscard]] inline id<MTLLibrary> compilePixelDebuggerMetalLibrary(
	id<MTLDevice> device, std::string& outError,
	std::string_view headerRelPath = "Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.h",
	std::string_view metalRelPath = "Engine/Shaders/OrraPixelDebuggerAndPsoGovernance.metal" ) {
	outError.clear();
	if ( device == nil ) {
		outError = "MTLDevice is nil";
		return nil;
	}
	std::string headerSrc;
	std::string metalSrc;
	if ( !dbg_pso_detail::readSourceCandidate( headerRelPath, headerSrc ) ) {
		outError = std::string( "Failed to read pixel debugger header: " ) + std::string( headerRelPath );
		return nil;
	}
	if ( !dbg_pso_detail::readSourceCandidate( metalRelPath, metalSrc ) ) {
		outError = std::string( "Failed to read pixel debugger metal source: " ) + std::string( metalRelPath );
		return nil;
	}
	if ( headerSrc.starts_with( "#pragma once" ) ) {
		const size_t nl = headerSrc.find( '\n' );
		if ( nl != std::string::npos ) {
			headerSrc.erase( 0u, nl + 1u );
		}
	}
	const std::string combined = headerSrc + "\n#line 1\n" + metalSrc + "\n";

	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.languageVersion = MTLLanguageVersion3_1;
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
		opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsPrecise;
	}
#endif
	NSString* nsSrc = [[NSString alloc] initWithBytes:combined.data()
											   length:combined.size()
											 encoding:NSUTF8StringEncoding];
	NSError* err = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		outError = ( err != nil && err.localizedDescription != nil && err.localizedDescription.UTF8String != nullptr )
					   ? std::string( err.localizedDescription.UTF8String )
					   : std::string( "Unknown Metal 3.1 pixel debugger compilation error" );
	}
	return lib;
}
#endif // __OBJC__

// ============================================================================
// 1. OrraPixelDebugger — Click-Any-Pixel Live GPU Step Debugger + Overlay
// ============================================================================

struct PixelDebugResult {
	bool succeeded = false;
	bool disabledBypass = false;
	PixelDebugCapture capture{};
	PixelOverlayCounters counters{};
	std::vector<simd_float4> overlayImage{};
	uint32_t width = 0u;
	uint32_t height = 0u;
	double elapsedMs = 0.0;
	std::string errorMessage{};

	[[nodiscard]] simd_float4 overlayPixelAt( uint32_t x, uint32_t y ) const noexcept {
		if ( x >= width || y >= height ) {
			return simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
		}
		const size_t idx = static_cast<size_t>( y ) * static_cast<size_t>( width ) + static_cast<size_t>( x );
		return ( idx < overlayImage.size() ) ? overlayImage[idx] : simd_make_float4( 0.0f, 0.0f, 0.0f, 0.0f );
	}

	[[nodiscard]] static bool isNeonMagenta( simd_float4 rgba ) noexcept {
		return std::fabs( rgba.x - 1.0f ) < 1.0e-4f && std::fabs( rgba.y ) < 1.0e-4f &&
			   std::fabs( rgba.z - 1.0f ) < 1.0e-4f && rgba.w > 0.99f;
	}

	// Strict RFC 8259 JSON export (never emits raw NaN/Inf literals).
	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"schema_version\": 1,\n";
		oss << "  \"succeeded\": " << ( succeeded ? "true" : "false" ) << ",\n";
		oss << "  \"disabled_bypass\": " << ( disabledBypass ? "true" : "false" ) << ",\n";
		oss << "  \"pixel\": [" << capture.pixelX << ", " << capture.pixelY << "],\n";
		oss << "  \"captured_valid\": " << ( capture.capturedValid != 0u ? "true" : "false" ) << ",\n";
		oss << "  \"base_color\": " << dbg_pso_detail::jsonVec3( capture.baseColor ) << ",\n";
		oss << "  \"world_normal\": " << dbg_pso_detail::jsonVec3( capture.worldNormal ) << ",\n";
		oss << "  \"perceptual_roughness\": " << dbg_pso_detail::jsonSafeFloat( capture.perceptualRoughness ) << ",\n";
		oss << "  \"metallic\": " << dbg_pso_detail::jsonSafeFloat( capture.metallic ) << ",\n";
		oss << "  \"sheen_lobe\": " << dbg_pso_detail::jsonVec3( capture.sheenLobe ) << ",\n";
		oss << "  \"coat_lobe\": " << dbg_pso_detail::jsonVec3( capture.coatLobe ) << ",\n";
		oss << "  \"fresnel\": " << dbg_pso_detail::jsonVec3( capture.fresnel ) << ",\n";
		oss << "  \"decay_mask\": " << dbg_pso_detail::jsonSafeFloat( capture.decayMask ) << ",\n";
		oss << "  \"wet_film_depth_mm\": " << dbg_pso_detail::jsonSafeFloat( capture.wetFilmDepthMm ) << ",\n";
		oss << "  \"diffuse_irradiance\": " << dbg_pso_detail::jsonVec3( capture.diffuseIrradiance ) << ",\n";
		oss << "  \"specular_radiance\": " << dbg_pso_detail::jsonVec3( capture.specularRadiance ) << ",\n";
		oss << "  \"final_radiance\": " << dbg_pso_detail::jsonVec3( capture.finalRadiance ) << ",\n";
		oss << "  \"active_function_constant_mask\": " << capture.activeFunctionConstantMask << ",\n";
		oss << "  \"estimated_registers\": " << capture.estimatedRegisters << ",\n";
		oss << "  \"energy_violation_flag\": " << ( capture.energyViolationFlag != 0u ? "true" : "false" ) << ",\n";
		oss << "  \"nan_inf_flag\": " << ( capture.nanInfFlag != 0u ? "true" : "false" ) << ",\n";
		oss << "  \"overlay_counters\": {\n";
		oss << "    \"total_pixels\": " << counters.totalPixelsEvaluated << ",\n";
		oss << "    \"nan_inf_pixels\": " << counters.nanInfPixelCount << ",\n";
		oss << "    \"energy_violation_pixels\": " << counters.energyViolationPixelCount << ",\n";
		oss << "    \"highlighted_magenta_pixels\": " << counters.highlightedMagentaPixelCount << "\n";
		oss << "  }\n";
		oss << "}\n";
		return oss.str();
	}
};

class OrraPixelDebugger {
	OrraPixelDebuggerAndPsoGovernanceConfig cfg_{};
#ifdef __OBJC__
	struct MetalCaptureCache {
		id<MTLDevice> device = nil;
		id<MTLLibrary> library = nil;
		id<MTLComputePipelineState> shadePso = nil;
		id<MTLComputePipelineState> overlayPso = nil;
		id<MTLBuffer> surfBuf = nil;
		id<MTLBuffer> hdrBuf = nil;
		id<MTLBuffer> faultBuf = nil;
		id<MTLBuffer> capBuf = nil;
		id<MTLBuffer> ovBuf = nil;
		id<MTLBuffer> cntBuf = nil;
		size_t pixelCapacity = 0u;
	};
	mutable MetalCaptureCache metalCache_{};

	bool ensureMetalCaptureResources( id<MTLDevice> device, id<MTLLibrary> debugLib, size_t pixelCount,
									  std::string* errorOut ) const {
		auto setErr = [&]( const char* msg ) {
			if ( errorOut != nullptr ) {
				*errorOut = msg;
			}
		};

		if ( metalCache_.device != device ) {
			releaseMetalCache();
			metalCache_.device = device;
		}

		if ( metalCache_.library != debugLib || metalCache_.shadePso == nil || metalCache_.overlayPso == nil ) {
			id<MTLFunction> shadeFn = [debugLib newFunctionWithName:@"orraPixelDebugShadeAndCaptureKernel"];
			id<MTLFunction> ovFn = [debugLib newFunctionWithName:@"orraPixelDebugOverlayKernel"];
			if ( shadeFn == nil || ovFn == nil ) {
				setErr( "Pixel debugger Metal kernels missing from library" );
				return false;
			}
			NSError* err = nil;
			id<MTLComputePipelineState> shadePso = [device newComputePipelineStateWithFunction:shadeFn error:&err];
			id<MTLComputePipelineState> ovPso = [device newComputePipelineStateWithFunction:ovFn error:&err];
			if ( shadePso == nil || ovPso == nil ) {
				setErr( "Failed to build pixel debugger Metal compute pipelines" );
				return false;
			}
			metalCache_.library = debugLib;
			metalCache_.shadePso = shadePso;
			metalCache_.overlayPso = ovPso;
		}

		if ( metalCache_.capBuf == nil ) {
			metalCache_.capBuf = [device newBufferWithLength:sizeof( PixelDebugCapture )
													 options:MTLResourceStorageModeShared];
		}
		if ( metalCache_.cntBuf == nil ) {
			metalCache_.cntBuf = [device newBufferWithLength:sizeof( PixelOverlayCounters )
													 options:MTLResourceStorageModeShared];
		}

		if ( pixelCount > metalCache_.pixelCapacity || metalCache_.surfBuf == nil || metalCache_.hdrBuf == nil ||
			 metalCache_.faultBuf == nil || metalCache_.ovBuf == nil ) {
			const size_t safePixels = std::max<size_t>( pixelCount, 1u );
			id<MTLBuffer> newSurf = [device newBufferWithLength:safePixels * sizeof( PixelSurfaceInput )
														options:MTLResourceStorageModeShared];
			id<MTLBuffer> newHdr = [device newBufferWithLength:safePixels * sizeof( simd_float4 )
													   options:MTLResourceStorageModePrivate];
			id<MTLBuffer> newFault = [device newBufferWithLength:safePixels * sizeof( uint32_t )
														 options:MTLResourceStorageModePrivate];
			id<MTLBuffer> newOv = [device newBufferWithLength:safePixels * sizeof( simd_float4 )
													  options:MTLResourceStorageModeShared];
			if ( newSurf == nil || newHdr == nil || newFault == nil || newOv == nil ) {
				setErr( "Failed to allocate Metal buffers for pixel debug capture" );
				return false;
			}
			metalCache_.surfBuf = newSurf;
			metalCache_.hdrBuf = newHdr;
			metalCache_.faultBuf = newFault;
			metalCache_.ovBuf = newOv;
			metalCache_.pixelCapacity = safePixels;
		}

		if ( metalCache_.capBuf == nil || metalCache_.cntBuf == nil ) {
			setErr( "Failed to allocate Metal buffers for pixel debug capture" );
			return false;
		}
		return true;
	}
#endif

	[[nodiscard]] PixelDebugCaptureRequest buildRequest( uint32_t width, uint32_t height, uint32_t targetX,
														 uint32_t targetY, uint32_t activeFcMask,
														 uint32_t estimatedRegs, PixelDebugFaultMode faultMode,
														 uint32_t faultX, uint32_t faultY,
														 simd_float4 keyLightDirIntensity ) const noexcept {
		PixelDebugCaptureRequest req{};
		req.targetPixelX = targetX;
		req.targetPixelY = targetY;
		req.imageWidth = width;
		req.imageHeight = height;
		req.activeFunctionConstantMask = activeFcMask;
		req.estimatedRegisters = estimatedRegs;
		req.highlightFlags = ( cfg_.highlightNanInfMagenta ? static_cast<uint32_t>( PixelDebugHighlightBit::NanInfMagenta )
														   : 0u ) |
							 ( cfg_.highlightEnergyViolationMagenta
								   ? static_cast<uint32_t>( PixelDebugHighlightBit::EnergyViolationMagenta )
								   : 0u );
		req.injectFaultMode = static_cast<uint32_t>( faultMode );
		req.faultPixelX = faultX;
		req.faultPixelY = faultY;
		req.energyViolationThreshold = cfg_.energyViolationThreshold;
		req.overlayBlendAlpha = cfg_.overlayBlendAlpha;
		req.keyLightDirIntensity = keyLightDirIntensity;
		return req;
	}

public:
	explicit OrraPixelDebugger( const OrraPixelDebuggerAndPsoGovernanceConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	void configure( const OrraPixelDebuggerAndPsoGovernanceConfig& cfg ) noexcept {
		cfg_ = cfg;
#ifdef __OBJC__
		if ( !cfg_.enabled ) {
			releaseMetalCache();
		}
#endif
	}
	[[nodiscard]] const OrraPixelDebuggerAndPsoGovernanceConfig& config() const noexcept { return cfg_; }
#ifdef __OBJC__
	void releaseMetalCache() const noexcept {
		metalCache_.device = nil;
		metalCache_.library = nil;
		metalCache_.shadePso = nil;
		metalCache_.overlayPso = nil;
		metalCache_.surfBuf = nil;
		metalCache_.hdrBuf = nil;
		metalCache_.faultBuf = nil;
		metalCache_.capBuf = nil;
		metalCache_.ovBuf = nil;
		metalCache_.cntBuf = nil;
		metalCache_.pixelCapacity = 0u;
	}
#endif

	[[nodiscard]] PixelDebugResult capturePixelCpuReference(
		std::span<const PixelSurfaceInput> surfaces, uint32_t width, uint32_t height, uint32_t targetX,
		uint32_t targetY, uint32_t activeFcMask = 0x0Fu, uint32_t estimatedRegs = 48u,
		PixelDebugFaultMode faultMode = PixelDebugFaultMode::None, uint32_t faultX = 0u, uint32_t faultY = 0u,
		simd_float4 keyLightDirIntensity = simd_make_float4( 0.45f, 0.55f, 0.70f, 2.5f ) ) const {
		PixelDebugResult res{};
		if ( !cfg_.enabled ) {
			res.succeeded = true;
			res.disabledBypass = true;
			return res;
		}
		const uint64_t totalPixelsU64 = static_cast<uint64_t>( width ) * static_cast<uint64_t>( height );
		if ( width == 0u || height == 0u || width > cfg_.maxCaptureWidth || height > cfg_.maxCaptureHeight ||
			 totalPixelsU64 >= 0xFFFFFFFFull || targetX >= width || targetY >= height ||
			 surfaces.size() < static_cast<size_t>( totalPixelsU64 ) ) {
			res.errorMessage = "Invalid pixel debugger capture dimensions or target coordinates";
			return res;
		}
		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();
		const PixelDebugCaptureRequest req =
			buildRequest( width, height, targetX, targetY, activeFcMask, estimatedRegs, faultMode, faultX, faultY,
						  keyLightDirIntensity );

		res.width = width;
		res.height = height;
		res.overlayImage.resize( static_cast<size_t>( totalPixelsU64 ) );
		res.counters.firstFaultPixelX = 0xFFFFFFFFu;
		res.counters.firstFaultPixelY = 0xFFFFFFFFu;
		res.counters.firstFaultLinearIdx = 0xFFFFFFFFu;

		for ( uint32_t y = 0u; y < height; ++y ) {
			for ( uint32_t x = 0u; x < width; ++x ) {
				const size_t idx = static_cast<size_t>( y ) * static_cast<size_t>( width ) + static_cast<size_t>( x );
				const PixelDebugCapture cap = dbgEvaluatePixelLayers( surfaces[idx], req, x, y );
				++res.counters.totalPixelsEvaluated;
				if ( x == targetX && y == targetY ) {
					res.capture = cap;
					++res.counters.capturedHitCount;
				}
				const bool isNanInf = ( cap.nanInfFlag != 0u );
				const bool isEnergy = ( !isNanInf ) && ( cap.energyViolationFlag != 0u );
				if ( isNanInf ) {
					++res.counters.nanInfPixelCount;
					res.counters.firstFaultLinearIdx =
						std::min( res.counters.firstFaultLinearIdx, static_cast<uint32_t>( idx ) );
				}
				if ( isEnergy ) {
					++res.counters.energyViolationPixelCount;
					res.counters.firstFaultLinearIdx =
						std::min( res.counters.firstFaultLinearIdx, static_cast<uint32_t>( idx ) );
				}
				const bool hiNan = isNanInf && cfg_.highlightNanInfMagenta;
				const bool hiEng = isEnergy && cfg_.highlightEnergyViolationMagenta;
				if ( hiNan || hiEng ) {
					++res.counters.highlightedMagentaPixelCount;
					res.overlayImage[idx] = simd_make_float4( 1.0f, 0.0f, 1.0f, 1.0f );
				} else {
					const float r = dbgMax( cap.finalRadiance.x, 0.0f ) / ( 1.0f + dbgMax( cap.finalRadiance.x, 0.0f ) );
					const float g = dbgMax( cap.finalRadiance.y, 0.0f ) / ( 1.0f + dbgMax( cap.finalRadiance.y, 0.0f ) );
					const float b = dbgMax( cap.finalRadiance.z, 0.0f ) / ( 1.0f + dbgMax( cap.finalRadiance.z, 0.0f ) );
					res.overlayImage[idx] = simd_make_float4( r, g, b, 1.0f );
				}
			}
		}

		if ( res.counters.firstFaultLinearIdx != 0xFFFFFFFFu ) {
			res.counters.firstFaultPixelX = res.counters.firstFaultLinearIdx % width;
			res.counters.firstFaultPixelY = res.counters.firstFaultLinearIdx / width;
		}

		res.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		res.succeeded = true;
		return res;
	}

#ifdef __OBJC__
	// Async, zero-churn GPU encoding: caches compiled PSOs & persistent capture buffers across frames
	// (resizing only when dimensions grow) and fuses both passes into ONE MTLComputeCommandEncoder
	// separated by memoryBarrierWithScope:MTLBarrierScopeBuffers.
	[[nodiscard]] bool encodeCapture(
		id<MTLCommandBuffer> cmd, id<MTLDevice> device, id<MTLLibrary> debugLib,
		std::span<const PixelSurfaceInput> surfaces, uint32_t width, uint32_t height, uint32_t targetX,
		uint32_t targetY, uint32_t activeFcMask = 0x0Fu, uint32_t estimatedRegs = 48u,
		PixelDebugFaultMode faultMode = PixelDebugFaultMode::None, uint32_t faultX = 0u, uint32_t faultY = 0u,
		simd_float4 keyLightDirIntensity = simd_make_float4( 0.45f, 0.55f, 0.70f, 2.5f ),
		std::string* errorOut = nullptr ) const {
		auto setErr = [&]( const char* msg ) {
			if ( errorOut != nullptr ) {
				*errorOut = msg;
			}
		};
		if ( !cfg_.enabled ) {
			return true;
		}
		if ( cmd == nil || device == nil || debugLib == nil ) {
			setErr( "MTLCommandBuffer, MTLDevice, or debug MTLLibrary is nil" );
			return false;
		}
		const uint64_t totalPixelsU64 = static_cast<uint64_t>( width ) * static_cast<uint64_t>( height );
		if ( width == 0u || height == 0u || width > cfg_.maxCaptureWidth || height > cfg_.maxCaptureHeight ||
			 totalPixelsU64 >= 0xFFFFFFFFull || targetX >= width || targetY >= height ||
			 surfaces.size() < static_cast<size_t>( totalPixelsU64 ) ) {
			setErr( "Invalid capture dimensions or target pixel coordinates" );
			return false;
		}

		const size_t pixelCount = static_cast<size_t>( totalPixelsU64 );
		if ( !ensureMetalCaptureResources( device, debugLib, pixelCount, errorOut ) ) {
			return false;
		}

		const PixelDebugCaptureRequest req =
			buildRequest( width, height, targetX, targetY, activeFcMask, estimatedRegs, faultMode, faultX, faultY,
						  keyLightDirIntensity );

		std::memcpy( metalCache_.surfBuf.contents, surfaces.data(), pixelCount * sizeof( PixelSurfaceInput ) );
		std::memset( metalCache_.capBuf.contents, 0, sizeof( PixelDebugCapture ) );
		PixelOverlayCounters initCnt{};
		initCnt.firstFaultPixelX = 0xFFFFFFFFu;
		initCnt.firstFaultPixelY = 0xFFFFFFFFu;
		initCnt.firstFaultLinearIdx = 0xFFFFFFFFu;
		std::memcpy( metalCache_.cntBuf.contents, &initCnt, sizeof( PixelOverlayCounters ) );

		id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
		if ( enc == nil ) {
			setErr( "Failed to create MTLComputeCommandEncoder for pixel debug capture" );
			return false;
		}

		const NSUInteger shadeSide =
			( metalCache_.shadePso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;
		const NSUInteger ovSide =
			( metalCache_.overlayPso.maxTotalThreadsPerThreadgroup >= 256u ) ? 16u : 8u;

		// Pass 1: Shade + Target Pixel Capture
		[enc setComputePipelineState:metalCache_.shadePso];
		[enc setBuffer:metalCache_.surfBuf offset:0u atIndex:0u];
		[enc setBytes:&req length:sizeof( req ) atIndex:1u];
		[enc setBuffer:metalCache_.hdrBuf offset:0u atIndex:2u];
		[enc setBuffer:metalCache_.faultBuf offset:0u atIndex:3u];
		[enc setBuffer:metalCache_.capBuf offset:0u atIndex:4u];
		[enc setBuffer:metalCache_.cntBuf offset:0u atIndex:5u];
		[enc dispatchThreadgroups:MTLSizeMake( ( width + shadeSide - 1u ) / shadeSide,
											   ( height + shadeSide - 1u ) / shadeSide, 1u )
			threadsPerThreadgroup:MTLSizeMake( shadeSide, shadeSide, 1u )];

		[enc memoryBarrierWithScope:MTLBarrierScopeBuffers];

		// Pass 2: Fused Diagnostic Overlay + TG-Reduced Fault Counters
		[enc setComputePipelineState:metalCache_.overlayPso];
		[enc setBuffer:metalCache_.hdrBuf offset:0u atIndex:0u];
		[enc setBuffer:metalCache_.faultBuf offset:0u atIndex:1u];
		[enc setBytes:&req length:sizeof( req ) atIndex:2u];
		[enc setBuffer:metalCache_.ovBuf offset:0u atIndex:3u];
		[enc setBuffer:metalCache_.cntBuf offset:0u atIndex:4u];
		[enc dispatchThreadgroups:MTLSizeMake( ( width + ovSide - 1u ) / ovSide,
											   ( height + ovSide - 1u ) / ovSide, 1u )
			threadsPerThreadgroup:MTLSizeMake( ovSide, ovSide, 1u )];

		[enc endEncoding];
		return true;
	}

	// Reads back results after a command buffer encoded via encodeCapture() has completed.
	[[nodiscard]] bool readEncodedCaptureResult( uint32_t width, uint32_t height, PixelDebugResult& out ) const {
		const size_t pixelCount = static_cast<size_t>( width ) * static_cast<size_t>( height );
		if ( metalCache_.capBuf == nil || metalCache_.cntBuf == nil || metalCache_.ovBuf == nil ||
			 pixelCount > metalCache_.pixelCapacity ) {
			out.errorMessage = "Pixel debug capture buffers not populated for requested dimensions";
			return false;
		}
		std::memcpy( &out.capture, metalCache_.capBuf.contents, sizeof( PixelDebugCapture ) );
		std::memcpy( &out.counters, metalCache_.cntBuf.contents, sizeof( PixelOverlayCounters ) );
		if ( out.counters.firstFaultLinearIdx != 0xFFFFFFFFu && width > 0u ) {
			out.counters.firstFaultPixelX = out.counters.firstFaultLinearIdx % width;
			out.counters.firstFaultPixelY = out.counters.firstFaultLinearIdx / width;
		} else {
			out.counters.firstFaultPixelX = 0xFFFFFFFFu;
			out.counters.firstFaultPixelY = 0xFFFFFFFFu;
		}
		out.width = width;
		out.height = height;
		out.overlayImage.resize( pixelCount );
		if ( pixelCount > 0u ) {
			std::memcpy( out.overlayImage.data(), metalCache_.ovBuf.contents, pixelCount * sizeof( simd_float4 ) );
		}
		out.succeeded = ( out.capture.capturedValid != 0u );
		return out.succeeded;
	}

	[[nodiscard]] PixelDebugResult capturePixelAndOverlayMetal(
		id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> debugLib,
		std::span<const PixelSurfaceInput> surfaces, uint32_t width, uint32_t height, uint32_t targetX,
		uint32_t targetY, uint32_t activeFcMask = 0x0Fu, uint32_t estimatedRegs = 48u,
		PixelDebugFaultMode faultMode = PixelDebugFaultMode::None, uint32_t faultX = 0u, uint32_t faultY = 0u,
		simd_float4 keyLightDirIntensity = simd_make_float4( 0.45f, 0.55f, 0.70f, 2.5f ) ) const {
		PixelDebugResult res{};
		if ( !cfg_.enabled ) {
			res.succeeded = true;
			res.disabledBypass = true;
			return res;
		}
		if ( device == nil || queue == nil || debugLib == nil ) {
			res.errorMessage = "MTLDevice, MTLCommandQueue, or debug MTLLibrary is nil";
			return res;
		}

		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		if ( cmd == nil ) {
			res.errorMessage = "Failed to create MTLCommandBuffer";
			return res;
		}

		if ( !encodeCapture( cmd, device, debugLib, surfaces, width, height, targetX, targetY, activeFcMask,
							 estimatedRegs, faultMode, faultX, faultY, keyLightDirIntensity, &res.errorMessage ) ) {
			return res;
		}

		[cmd commit];
		[cmd waitUntilCompleted];
		if ( cmd.status != MTLCommandBufferStatusCompleted ) {
			res.errorMessage = "Pixel debugger GPU command buffer did not complete";
			return res;
		}

		(void)readEncodedCaptureResult( width, height, res );
		res.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		return res;
	}
#endif // __OBJC__
};

// ============================================================================
// 2. Transactional < 10 ms Hot-Reload Guard (Zero Dropped Frames on Failure)
// ============================================================================

struct HotReloadTransactionResult {
	bool committed = false;
	bool rolledBackToKnownGood = false;
	bool withinBudget = false;
	uint32_t failedGate = 0u; // 0 = none, 1 = Gate 1, 2 = Gate 2, 3 = Gate 3
	uint64_t activeGeneration = 0ull;
	engine::build::Digest256 activeBundleKey{};
	std::string offendingFeatureOrNodeId{};
	std::string file{};
	uint32_t line = 0u;
	uint32_t column = 0u;
	std::string diagnosticMessage{};
	std::string fixHint{};
	std::string diagnosticsJson{};
	double elapsedMs = 0.0;
};

class TransactionalShaderHotReloader {
	OrraPixelDebuggerAndPsoGovernanceConfig cfg_{};
	OrraShaderChecker checker_{};
	uint64_t activeGeneration_ = 0ull;
	engine::build::Digest256 activeBundleKey_{};
	std::string activeEntryPoint_{};
	std::string activeSourceSnapshot_{};
	uint64_t commitCount_ = 0ull;
	uint64_t rollbackCount_ = 0ull;
#ifdef __OBJC__
	id<MTLComputePipelineState> activePso_ = nil;
	id<MTLLibrary> activeLibrary_ = nil;
#endif

	void populateGate1Failure( const Gate1PreFlightReport& g1, HotReloadTransactionResult& out ) const {
		out.failedGate = 1u;
		if ( !g1.oslViolations.empty() ) {
			const auto& v = g1.oslViolations.front();
			out.offendingFeatureOrNodeId = v.nodeId.empty() ? v.nestedPath : v.nodeId;
			out.file = v.file;
			out.line = v.line;
			out.column = 1u;
			out.diagnosticMessage = v.message;
			out.fixHint = v.fixHint;
			std::ostringstream js;
			js << "{\"gate\":1,\"kind\":\"osl_ban\",\"node_id\":";
			engine::build::detail::appendJsonEscaped( js, out.offendingFeatureOrNodeId );
			js << ",\"nested_path\":";
			engine::build::detail::appendJsonEscaped( js, v.nestedPath );
			js << ",\"file\":";
			engine::build::detail::appendJsonEscaped( js, v.file );
			js << ",\"line\":" << v.line << ",\"message\":";
			engine::build::detail::appendJsonEscaped( js, v.message );
			js << "}";
			out.diagnosticsJson = js.str();
		} else if ( !g1.graphDiagnostics.diagnostics.empty() ) {
			const auto& d = g1.graphDiagnostics.diagnostics.front();
			out.offendingFeatureOrNodeId = d.feature;
			out.file = d.file;
			out.line = d.line;
			out.column = d.column;
			out.diagnosticMessage = d.rawMessage;
			out.fixHint = d.fixHint;
			out.diagnosticsJson = engine::build::DiagnosticRemapper::formatJson( g1.graphDiagnostics );
		} else {
			out.diagnosticMessage = "Gate 1 pre-flight validation failed";
			out.diagnosticsJson = "{\"gate\":1,\"message\":\"Gate 1 pre-flight validation failed\"}";
		}
	}

	void populateGate2Failure( const Gate2CompileReport& g2, HotReloadTransactionResult& out ) const {
		out.failedGate = 2u;
		out.diagnosticsJson = g2.diagnosticsJson;
		if ( !g2.remappedDiagnostics.diagnostics.empty() ) {
			const auto& d = g2.remappedDiagnostics.diagnostics.front();
			out.offendingFeatureOrNodeId = d.feature;
			out.file = d.file;
			out.line = d.line;
			out.column = d.column;
			out.diagnosticMessage = d.rawMessage;
			out.fixHint = d.fixHint;
		} else {
			out.diagnosticMessage = g2.rawCompilerOutput.empty() ? "Gate 2 Metal 3.1 compile failed" : g2.rawCompilerOutput;
			out.fixHint = "Fix Metal 3.1 compile error or warning";
		}
	}

	void populateGate3Failure( const Gate3PhysicsFuzzReport& g3, HotReloadTransactionResult& out ) const {
		out.failedGate = 3u;
		out.offendingFeatureOrNodeId = activeEntryPoint_;
		std::ostringstream msg;
		msg << "Gate 3 physical plausibility check failed (whiteFurnace=" << ( g3.whiteFurnacePassed ? "PASS" : "FAIL" )
			<< " maxAlbedo=" << g3.whiteFurnaceMaxAlbedo << ", helmholtz=" << ( g3.helmholtzPassed ? "PASS" : "FAIL" )
			<< " maxErr=" << g3.helmholtzMaxAbsError << ", fuzzNaNs=" << g3.cornerCounters.nanCount << ")";
		out.diagnosticMessage = msg.str();
		out.fixHint = "Restore energy conservation <= 1.005, Helmholtz reciprocity <= 1e-4, and finite corner math";
		out.diagnosticsJson = "{\"gate\":3,\"white_furnace_max_albedo\":" +
							  dbg_pso_detail::jsonSafeFloat( g3.whiteFurnaceMaxAlbedo ) + ",\"corner_nan_count\":" +
							  std::to_string( g3.cornerCounters.nanCount ) + "}";
	}

public:
	TransactionalShaderHotReloader( const OrraPixelDebuggerAndPsoGovernanceConfig& cfg = {},
									const OrraShaderCheckerConfig& checkerCfg = {} ) noexcept
		: cfg_( cfg ), checker_( checkerCfg ) {}

	void configure( const OrraPixelDebuggerAndPsoGovernanceConfig& cfg,
					const OrraShaderCheckerConfig& checkerCfg ) noexcept {
		cfg_ = cfg;
		checker_.configure( checkerCfg );
	}

	[[nodiscard]] uint64_t activeGeneration() const noexcept { return activeGeneration_; }
	[[nodiscard]] const engine::build::Digest256& activeBundleKey() const noexcept { return activeBundleKey_; }
	[[nodiscard]] uint64_t commitCount() const noexcept { return commitCount_; }
	[[nodiscard]] uint64_t rollbackCount() const noexcept { return rollbackCount_; }
	[[nodiscard]] const std::string& activeSourceSnapshot() const noexcept { return activeSourceSnapshot_; }

#ifdef __OBJC__
	[[nodiscard]] id<MTLComputePipelineState> activePipeline() const noexcept { return activePso_; }
	[[nodiscard]] id<MTLLibrary> activeLibrary() const noexcept { return activeLibrary_; }

	[[nodiscard]] HotReloadTransactionResult
	installInitialKnownGoodMetal( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> checkerLib,
								  const engine::build::FeatureCartridgeRegistry& registry,
								  std::span<const std::string> selectedFeatures, std::string_view entryPointName,
								  const engine::build::FeatureValidationEnvironment& env,
								  const CheckerMaterialParams& mat,
								  std::span<const ShaderGraphDocument> shaderGraphs = {} ) {
		activeGeneration_ = 0ull;
		activePso_ = nil;
		activeLibrary_ = nil;
		activeBundleKey_ = engine::build::Digest256{};
		activeEntryPoint_ = std::string( entryPointName );
		return attemptLiveEditMetal( device, queue, checkerLib, registry, selectedFeatures, entryPointName, env, mat,
									 shaderGraphs );
	}

	// Atomically validates a live edit across Gates 1-3. If ANY gate fails, keeps the last known-good
	// PSO & generation untouched (zero dropped frames) and returns exact file:line/node-ID diagnostics.
	[[nodiscard]] HotReloadTransactionResult
	attemptLiveEditMetal( id<MTLDevice> device, id<MTLCommandQueue> queue, id<MTLLibrary> checkerLib,
						  const engine::build::FeatureCartridgeRegistry& registry,
						  std::span<const std::string> selectedFeatures, std::string_view entryPointName,
						  const engine::build::FeatureValidationEnvironment& env, const CheckerMaterialParams& mat,
						  std::span<const ShaderGraphDocument> shaderGraphs = {} ) {
		HotReloadTransactionResult res{};
		const uint64_t t0Ns = engine::build::detail::monotonicNowNs();

		// Gate 1 (< 1 ms pre-flight + recursive OSL ban + lexical helper-body check)
		const Gate1PreFlightReport g1 = checker_.runGate1PreFlight( registry, selectedFeatures, env, shaderGraphs );
		if ( !g1.passed || !g1.resolvedBundle.has_value() ) {
			if ( activeGeneration_ > 0ull ) {
				++rollbackCount_;
				res.rolledBackToKnownGood = true;
			}
			res.activeGeneration = activeGeneration_;
			res.activeBundleKey = activeBundleKey_;
			populateGate1Failure( g1, res );
			res.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
			res.withinBudget = ( res.elapsedMs <= static_cast<double>( cfg_.hotReloadBudgetMs ) );
			return res;
		}

		// Gate 2 (strict Metal 3.1 compile + #line root-cause remapping)
		const Gate2CompileReport g2 =
			checker_.runGate2MetalCompile( device, g1.resolvedBundle.value(), entryPointName );
		if ( !g2.passed || g2.computePipeline == nil ) {
			if ( activeGeneration_ > 0ull ) {
				++rollbackCount_;
				res.rolledBackToKnownGood = true;
			}
			res.activeGeneration = activeGeneration_;
			res.activeBundleKey = activeBundleKey_;
			populateGate2Failure( g2, res );
			res.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
			res.withinBudget = ( res.elapsedMs <= static_cast<double>( cfg_.hotReloadBudgetMs ) );
			return res;
		}

		// Gate 3 (physical plausibility & corner-case fuzzing when configured)
		if ( cfg_.hotReloadRequireGates1To3 ) {
			const Gate3PhysicsFuzzReport g3 =
				( checkerLib != nil && queue != nil )
					? checker_.runGate3PhysicsAndCornerFuzzMetal( device, queue, checkerLib, mat )
					: checker_.runGate3CpuReference( mat );
			if ( !g3.passed ) {
				if ( activeGeneration_ > 0ull ) {
					++rollbackCount_;
					res.rolledBackToKnownGood = true;
				}
				res.activeGeneration = activeGeneration_;
				res.activeBundleKey = activeBundleKey_;
				populateGate3Failure( g3, res );
				res.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
				res.withinBudget = ( res.elapsedMs <= static_cast<double>( cfg_.hotReloadBudgetMs ) );
				return res;
			}
		}

		// Atomic commit of validated new PSO!
		activePso_ = g2.computePipeline;
		activeLibrary_ = g2.library;
		activeBundleKey_ = g1.resolvedBundle->bundleActionKey;
		activeEntryPoint_ = std::string( entryPointName );
		activeSourceSnapshot_ = g1.resolvedBundle->composedMetalSource;
		++activeGeneration_;
		++commitCount_;

		res.committed = true;
		res.rolledBackToKnownGood = false;
		res.failedGate = 0u;
		res.activeGeneration = activeGeneration_;
		res.activeBundleKey = activeBundleKey_;
		res.elapsedMs = static_cast<double>( engine::build::detail::monotonicNowNs() - t0Ns ) * 1e-6;
		res.withinBudget = ( res.elapsedMs <= static_cast<double>( cfg_.hotReloadBudgetMs ) );
		return res;
	}
#endif // __OBJC__
};

// ============================================================================
// 3. OrraPsoGovernance — Dead-Variant Pruning, Content-Addressed Binary Archive
//    Warm Hit-Rate Tracking & Zero-Hitch Fallback PSO Dispatch
// ============================================================================

enum class VariantConstraintKind : uint8_t {
	MutuallyExclusive = 0u,
	RequiresFeature = 1u,
};

struct VariantConstraintRule {
	VariantConstraintKind kind = VariantConstraintKind::MutuallyExclusive;
	std::string featureA{};
	std::string featureB{};
};

struct OptionalFeatureAxis {
	std::string axisName{};
	uint32_t domainCardinality = 2u; // e.g., 2 for bool toggle, 4 for 4-level quality enum
};

struct SceneMaterialFeatureSet {
	std::string materialId{};
	std::string entryPointName{};
	std::vector<std::string> selectedFeatures{};
	std::unordered_map<std::string, engine::build::FeatureFunctionConstantValue> constantOverrides{};
};

struct ReachableVariantDescriptor {
	engine::build::Digest256 archiveKey{};
	std::string entryPointName{};
	std::vector<std::string> resolvedTopoFeatures{};
	std::vector<std::string> consumerMaterials{};
	std::unordered_map<std::string, engine::build::FeatureFunctionConstantValue> effectiveConstants{};
	engine::build::ResolvedFeatureBundle resolvedBundle{};
};

struct VariantPruningReport {
	bool succeeded = true;
	uint64_t naiveCombinatorialVariantCount = 0ull;
	uint64_t reachableVariantCount = 0ull;
	uint64_t prunedVariantCount = 0ull;
	uint64_t deduplicatedAliasCount = 0ull;
	uint64_t rejectedInvalidSceneSetCount = 0ull;
	double pruningRatioPct = 0.0;
	std::vector<ReachableVariantDescriptor> reachableVariants{};
	std::vector<std::string> diagnostics{};
};

enum class GovernedPsoState : uint8_t {
	Unloaded = 0u,
	WarmingAsync = 1u,
	Resident = 2u,
	Failed = 3u,
};

struct PsoDispatchDecision {
	bool valid = false;
	bool usedFallback = false;
	bool stalledMainThread = false;
	GovernedPsoState variantState = GovernedPsoState::Unloaded;
	engine::build::Digest256 variantKey{};
#ifdef __OBJC__
	id<MTLComputePipelineState> pipeline = nil;
#endif
};

struct PsoGovernanceTelemetry {
	uint64_t naiveVariantCount = 0ull;
	uint64_t reachableVariantCount = 0ull;
	uint64_t prunedVariantCount = 0ull;
	uint64_t deduplicatedAliasCount = 0ull;
	uint64_t warmArchiveHits = 0ull;
	uint64_t warmArchiveMisses = 0ull;
	double warmHitRate = 0.0;
	bool meetsWarmHitTarget = false;
	uint64_t specializedDispatches = 0ull;
	uint64_t fallbackDispatches = 0ull;
	uint64_t mainThreadStalls = 0ull;
	uint64_t asyncWarmingQueued = 0ull;
	uint64_t asyncWarmingCompleted = 0ull;

	[[nodiscard]] std::string toJson() const {
		std::ostringstream oss;
		oss << "{\n";
		oss << "  \"schema_version\": 1,\n";
		oss << "  \"naive_variant_count\": " << naiveVariantCount << ",\n";
		oss << "  \"reachable_variant_count\": " << reachableVariantCount << ",\n";
		oss << "  \"pruned_variant_count\": " << prunedVariantCount << ",\n";
		oss << "  \"deduplicated_alias_count\": " << deduplicatedAliasCount << ",\n";
		oss << "  \"warm_archive_hits\": " << warmArchiveHits << ",\n";
		oss << "  \"warm_archive_misses\": " << warmArchiveMisses << ",\n";
		oss << "  \"warm_hit_rate\": " << dbg_pso_detail::jsonSafeFloat( warmHitRate ) << ",\n";
		oss << "  \"meets_warm_hit_target\": " << ( meetsWarmHitTarget ? "true" : "false" ) << ",\n";
		oss << "  \"specialized_dispatches\": " << specializedDispatches << ",\n";
		oss << "  \"fallback_dispatches\": " << fallbackDispatches << ",\n";
		oss << "  \"main_thread_stalls\": " << mainThreadStalls << ",\n";
		oss << "  \"async_warming_queued\": " << asyncWarmingQueued << ",\n";
		oss << "  \"async_warming_completed\": " << asyncWarmingCompleted << "\n";
		oss << "}\n";
		return oss.str();
	}
};

class OrraPsoGovernance {
	struct VariantSlot {
		ReachableVariantDescriptor desc{};
		GovernedPsoState state = GovernedPsoState::Unloaded;
		bool archiveWarm = false;
#ifdef __OBJC__
		id<MTLComputePipelineState> specializedPso = nil;
#endif
	};

	struct ResidentEntry {
		engine::build::Digest256 key{};
#ifdef __OBJC__
		id<MTLComputePipelineState> pso = nil;
#endif
		bool resident = false;
		bool archiveWarm = false;
	};
	struct ResidentTable {
		std::vector<ResidentEntry> sorted{};

		[[nodiscard]] const ResidentEntry* find( const engine::build::Digest256& key ) const noexcept {
			auto it = std::lower_bound(
				sorted.begin(), sorted.end(), key,
				[]( const ResidentEntry& e, const engine::build::Digest256& k ) { return e.key < k; } );
			return ( it != sorted.end() && it->key == key ) ? &*it : nullptr;
		}
	};

	struct AsyncState {
		std::mutex mutex{};
		std::condition_variable cv{};
		std::unordered_map<engine::build::Digest256, VariantSlot, engine::build::Digest256Hash> variants{};
		std::unordered_set<engine::build::Digest256, engine::build::Digest256Hash> warmArchiveKeys{};
		std::vector<std::unique_ptr<ResidentTable>> tableHistory{};
		std::atomic<const ResidentTable*> activeTable{ nullptr };
		uint64_t asyncWarmingCompleted = 0ull;
		uint32_t inFlight = 0u;
		bool alive = true;

		void publishResidentTableLocked() {
			auto tbl = std::make_unique<ResidentTable>();
			tbl->sorted.reserve( variants.size() + warmArchiveKeys.size() );
			for ( const auto& [k, slot] : variants ) {
				ResidentEntry e{};
				e.key = k;
#ifdef __OBJC__
				e.pso = slot.specializedPso;
#endif
				e.resident = ( slot.state == GovernedPsoState::Resident );
				e.archiveWarm = slot.archiveWarm || warmArchiveKeys.contains( k );
				tbl->sorted.push_back( std::move( e ) );
			}
			for ( const auto& wk : warmArchiveKeys ) {
				if ( variants.find( wk ) == variants.end() ) {
					ResidentEntry e{};
					e.key = wk;
					e.resident = false;
					e.archiveWarm = true;
					tbl->sorted.push_back( std::move( e ) );
				}
			}
			std::sort( tbl->sorted.begin(), tbl->sorted.end(),
					   []( const ResidentEntry& a, const ResidentEntry& b ) { return a.key < b.key; } );
			const ResidentTable* raw = tbl.get();
			tableHistory.push_back( std::move( tbl ) );
			activeTable.store( raw, std::memory_order_release );
		}
	};

	OrraPixelDebuggerAndPsoGovernanceConfig cfg_{};
	std::shared_ptr<AsyncState> asyncState_ = std::make_shared<AsyncState>();

	uint64_t lastNaiveCount_ = 0ull;
	uint64_t lastReachableCount_ = 0ull;
	uint64_t lastPrunedCount_ = 0ull;
	uint64_t lastDedupAliasCount_ = 0ull;
	uint64_t warmArchiveHits_ = 0ull;
	uint64_t warmArchiveMisses_ = 0ull;
	uint64_t specializedDispatches_ = 0ull;
	uint64_t fallbackDispatches_ = 0ull;
	uint64_t mainThreadStalls_ = 0ull;
	uint64_t asyncWarmingQueued_ = 0ull;

	bool hasFallback_ = false;
#ifdef __OBJC__
	id<MTLComputePipelineState> fallbackPso_ = nil;
	id<MTLBinaryArchive> binaryArchive_ = nil;
#endif

public:
	explicit OrraPsoGovernance( const OrraPixelDebuggerAndPsoGovernanceConfig& cfg = {} ) noexcept : cfg_( cfg ) {}

	~OrraPsoGovernance() noexcept {
		if ( asyncState_ ) {
			std::lock_guard<std::mutex> lock( asyncState_->mutex );
			asyncState_->alive = false;
		}
	}

	OrraPsoGovernance( const OrraPsoGovernance& ) = delete;
	OrraPsoGovernance& operator=( const OrraPsoGovernance& ) = delete;

	void configure( const OrraPixelDebuggerAndPsoGovernanceConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const OrraPixelDebuggerAndPsoGovernanceConfig& config() const noexcept { return cfg_; }

	// Deterministic content-addressed SHA-256 binary archive key combining bundleActionKey,
	// entryPointName, archive schema version, and canonical sorted active function constants.
	[[nodiscard]] engine::build::Digest256
	computeContentAddressedArchiveKey( const engine::build::ResolvedFeatureBundle& bundle,
									   std::string_view entryPointName,
									   const std::unordered_map<std::string, engine::build::FeatureFunctionConstantValue>&
										   constantOverrides ) const noexcept {
		engine::build::Sha256 h;
		h.updateString( "OrraMetal.PsoGovernance.BinaryArchiveKey.v1" );
		h.updateU32( cfg_.psoBinaryArchiveSchemaVersion );
		h.updateDigest( bundle.bundleActionKey );
		h.updateString( entryPointName );
		h.updateU64( static_cast<uint64_t>( bundle.activeFunctionConstants.size() ) );
		for ( const auto& rfc : bundle.activeFunctionConstants ) {
			engine::build::FeatureFunctionConstantValue eff = rfc.spec.defaultValue;
			if ( const auto it = constantOverrides.find( rfc.spec.name ); it != constantOverrides.end() ) {
				eff = it->second;
			}
			h.updateString( rfc.spec.name );
			h.updateU32( rfc.spec.index );
			dbg_pso_detail::hashFunctionConstant( h, rfc.spec.type, eff );
		}
		return h.finish();
	}

	// Computes exact reachable PSO variants from FeatureShaderGraph + scene feature sets,
	// pruning unreachable combinatorial permutations before a single GPU compile runs!
	[[nodiscard]] VariantPruningReport
	analyzeAndRegisterReachableVariants( const engine::build::FeatureCartridgeRegistry& registry,
										 std::span<const SceneMaterialFeatureSet> sceneSets,
										 std::span<const OptionalFeatureAxis> optionalAxes,
										 std::span<const VariantConstraintRule> rules = {},
										 const engine::build::FeatureValidationEnvironment& env = {} ) {
		VariantPruningReport rep{};
		if ( !cfg_.enabled ) {
			rep.succeeded = true;
			return rep;
		}

		// Compute naive UE-style Cartesian product permutation space.
		uint64_t naiveSpace = 1ull;
		if ( !optionalAxes.empty() ) {
			for ( const auto& axis : optionalAxes ) {
				const uint64_t card = std::max<uint64_t>( axis.domainCardinality, 1ull );
				naiveSpace = dbg_pso_detail::saturatingMulU64( naiveSpace, card );
			}
		} else {
			// Fallback: 2^(registered feature count)
			const size_t nFeat = std::min<size_t>( registry.size(), 60u );
			naiveSpace = ( nFeat > 0u ) ? ( 1ull << nFeat ) : 1ull;
		}
		rep.naiveCombinatorialVariantCount = naiveSpace;

		engine::build::FeatureShaderGraphConfig fsgCfg{};
		fsgCfg.strictSymbolBodyVerification = true;
		fsgCfg.strictSlotCollisionCheck = true;
		engine::build::FeatureGraphResolver resolver( fsgCfg );

		std::unordered_map<engine::build::Digest256, size_t, engine::build::Digest256Hash> keyToReportIdx;

		for ( const auto& sceneSet : sceneSets ) {
			auto resolved = resolver.resolve( registry, sceneSet.selectedFeatures, env );
			if ( !resolved ) {
				++rep.rejectedInvalidSceneSetCount;
				rep.diagnostics.push_back( "Scene material '" + sceneSet.materialId + "' failed FeatureShaderGraph resolution" );
				continue;
			}
			const engine::build::ResolvedFeatureBundle& bundle = resolved.value();

			// Enforce explicit constraint rules (e.g., mutual exclusions / implications).
			std::unordered_set<std::string> activeSet( bundle.resolvedTopoOrder.begin(),
													   bundle.resolvedTopoOrder.end() );
			bool ruleViolated = false;
			for ( const auto& rule : rules ) {
				if ( rule.kind == VariantConstraintKind::MutuallyExclusive ) {
					if ( activeSet.contains( rule.featureA ) && activeSet.contains( rule.featureB ) ) {
						ruleViolated = true;
						rep.diagnostics.push_back( "Pruned invalid material '" + sceneSet.materialId +
												   "': mutually exclusive features '" + rule.featureA + "' and '" +
												   rule.featureB + "'" );
						break;
					}
				} else if ( rule.kind == VariantConstraintKind::RequiresFeature ) {
					if ( activeSet.contains( rule.featureA ) && !activeSet.contains( rule.featureB ) ) {
						ruleViolated = true;
						rep.diagnostics.push_back( "Pruned invalid material '" + sceneSet.materialId + "': feature '" +
												   rule.featureA + "' requires '" + rule.featureB + "'" );
						break;
					}
				}
			}
			if ( ruleViolated ) {
				++rep.rejectedInvalidSceneSetCount;
				continue;
			}

			const engine::build::Digest256 archiveKey =
				computeContentAddressedArchiveKey( bundle, sceneSet.entryPointName, sceneSet.constantOverrides );

			if ( const auto it = keyToReportIdx.find( archiveKey ); it != keyToReportIdx.end() ) {
				++rep.deduplicatedAliasCount;
				rep.reachableVariants[it->second].consumerMaterials.push_back( sceneSet.materialId );
				continue;
			}

			if ( rep.reachableVariants.size() >= cfg_.psoMaxReachableVariants ) {
				rep.succeeded = false;
				rep.diagnostics.push_back( "Reachable variant count exceeded pso_max_reachable_variants (" +
										   std::to_string( cfg_.psoMaxReachableVariants ) + ")" );
				break;
			}

			ReachableVariantDescriptor desc{};
			desc.archiveKey = archiveKey;
			desc.entryPointName = sceneSet.entryPointName;
			desc.resolvedTopoFeatures = bundle.resolvedTopoOrder;
			desc.consumerMaterials.push_back( sceneSet.materialId );
			desc.effectiveConstants = sceneSet.constantOverrides;
			desc.resolvedBundle = bundle;

			keyToReportIdx.emplace( archiveKey, rep.reachableVariants.size() );
			rep.reachableVariants.push_back( std::move( desc ) );
		}

		rep.reachableVariantCount = static_cast<uint64_t>( rep.reachableVariants.size() );
		if ( cfg_.psoEnableDeadVariantPruning && rep.naiveCombinatorialVariantCount > rep.reachableVariantCount ) {
			rep.prunedVariantCount = rep.naiveCombinatorialVariantCount - rep.reachableVariantCount;
		} else {
			rep.prunedVariantCount = 0ull;
		}
		rep.pruningRatioPct =
			( rep.naiveCombinatorialVariantCount > 0ull )
				? ( 100.0 * static_cast<double>( rep.prunedVariantCount ) /
					static_cast<double>( rep.naiveCombinatorialVariantCount ) )
				: 0.0;

		// Register reachable variants in governance table (preserving any already-resident entries).
		{
			std::lock_guard<std::mutex> lock( asyncState_->mutex );
			for ( const auto& rv : rep.reachableVariants ) {
				auto it = asyncState_->variants.find( rv.archiveKey );
				if ( it == asyncState_->variants.end() ) {
					VariantSlot slot{};
					slot.desc = rv;
					slot.archiveWarm = asyncState_->warmArchiveKeys.contains( rv.archiveKey );
					slot.state = GovernedPsoState::Unloaded;
					asyncState_->variants.emplace( rv.archiveKey, std::move( slot ) );
				} else {
					it->second.desc = rv;
				}
			}
		}

		lastNaiveCount_ = rep.naiveCombinatorialVariantCount;
		lastReachableCount_ = rep.reachableVariantCount;
		lastPrunedCount_ = rep.prunedVariantCount;
		lastDedupAliasCount_ = rep.deduplicatedAliasCount;
		return rep;
	}

	void markArchiveKeyWarm( const engine::build::Digest256& archiveKey ) {
		std::lock_guard<std::mutex> lock( asyncState_->mutex );
		asyncState_->warmArchiveKeys.insert( archiveKey );
		if ( auto it = asyncState_->variants.find( archiveKey ); it != asyncState_->variants.end() ) {
			it->second.archiveWarm = true;
		}
		asyncState_->publishResidentTableLocked();
	}

	// Lock-free hot-path archive warm lookup (zero mutex, zero allocation).
	[[nodiscard]] bool lookupArchiveWarm( const engine::build::Digest256& archiveKey ) noexcept {
		const ResidentTable* tbl = asyncState_->activeTable.load( std::memory_order_acquire );
		const ResidentEntry* e = tbl ? tbl->find( archiveKey ) : nullptr;
		const bool hit = ( e != nullptr && e->archiveWarm );
		if ( hit ) {
			++warmArchiveHits_;
		} else {
			++warmArchiveMisses_;
		}
		return hit;
	}

	void installFallbackReadyCpu() noexcept { hasFallback_ = true; }

	void markVariantResidentCpu( const engine::build::Digest256& archiveKey ) {
		std::lock_guard<std::mutex> lock( asyncState_->mutex );
		if ( auto it = asyncState_->variants.find( archiveKey ); it != asyncState_->variants.end() ) {
			it->second.state = GovernedPsoState::Resident;
			it->second.archiveWarm = true;
			asyncState_->warmArchiveKeys.insert( archiveKey );
			++asyncState_->asyncWarmingCompleted;
			asyncState_->publishResidentTableLocked();
		}
	}

#ifdef __OBJC__
	void installFallbackPsoMetal( id<MTLComputePipelineState> fallbackPso ) noexcept {
		std::lock_guard<std::mutex> lock( asyncState_->mutex );
		fallbackPso_ = fallbackPso;
		hasFallback_ = ( fallbackPso_ != nil );
	}

	void attachBinaryArchive( id<MTLBinaryArchive> archive ) noexcept {
		std::lock_guard<std::mutex> lock( asyncState_->mutex );
		binaryArchive_ = archive;
	}

	// Lock-free fast-path zero-hitch dispatch: returns resident specialized PSO with ZERO mutexes
	// and ZERO allocations; only touches cold state on first-time async warming miss.
	[[nodiscard]] PsoDispatchDecision
	dispatchVariantOrFallbackMetal( const engine::build::Digest256& archiveKey, id<MTLDevice> device = nil,
									id<MTLLibrary> shaderLib = nil ) {
		PsoDispatchDecision dec{};
		dec.variantKey = archiveKey;

		if ( const ResidentTable* tbl = asyncState_->activeTable.load( std::memory_order_acquire ) ) {
			if ( const ResidentEntry* e = tbl->find( archiveKey );
				 e != nullptr && e->resident && e->pso != nil ) {
				dec.valid = true;
				dec.usedFallback = false;
				dec.stalledMainThread = false;
				dec.variantState = GovernedPsoState::Resident;
				dec.pipeline = e->pso;
				++specializedDispatches_;
				return dec;
			}
		}

		bool shouldLaunchAsync = false;
		ReachableVariantDescriptor launchDesc{};
		id<MTLBinaryArchive> archSnap = nil;

		{
			std::lock_guard<std::mutex> lock( asyncState_->mutex );
			auto it = asyncState_->variants.find( archiveKey );
			if ( it == asyncState_->variants.end() ) {
				if ( hasFallback_ && fallbackPso_ != nil ) {
					dec.valid = true;
					dec.usedFallback = true;
					dec.stalledMainThread = false;
					dec.variantState = GovernedPsoState::Unloaded;
					dec.pipeline = fallbackPso_;
					++fallbackDispatches_;
				}
				return dec;
			}

			VariantSlot& slot = it->second;
			if ( slot.state == GovernedPsoState::Resident && slot.specializedPso != nil ) {
				dec.valid = true;
				dec.usedFallback = false;
				dec.stalledMainThread = false;
				dec.variantState = GovernedPsoState::Resident;
				dec.pipeline = slot.specializedPso;
				++specializedDispatches_;
				return dec;
			}

			// Not yet resident: serve Tier-0 fallback PSO IMMEDIATELY (zero main-thread stall!).
			if ( slot.state == GovernedPsoState::Unloaded && device != nil && shaderLib != nil ) {
				slot.state = GovernedPsoState::WarmingAsync;
				shouldLaunchAsync = true;
				launchDesc = slot.desc;
				archSnap = binaryArchive_;
				++asyncWarmingQueued_;
			}

			dec.variantState = slot.state;
			if ( cfg_.psoEnforceZeroHitchFallback && hasFallback_ && fallbackPso_ != nil ) {
				dec.valid = true;
				dec.usedFallback = true;
				dec.stalledMainThread = false;
				dec.pipeline = fallbackPso_;
				++fallbackDispatches_;
			}
		}

		if ( shouldLaunchAsync ) {
			launchAsyncWarmMetal( device, shaderLib, archSnap, launchDesc );
		}
		return dec;
	}

	void waitForAsyncWarmingIdle() {
		std::unique_lock<std::mutex> lock( asyncState_->mutex );
		asyncState_->cv.wait( lock, [&]() { return asyncState_->inFlight == 0u; } );
	}
#endif // __OBJC__

	[[nodiscard]] PsoDispatchDecision dispatchVariantOrFallbackCpu( const engine::build::Digest256& archiveKey ) {
		PsoDispatchDecision dec{};
		dec.variantKey = archiveKey;
		if ( const ResidentTable* tbl = asyncState_->activeTable.load( std::memory_order_acquire ) ) {
			if ( const ResidentEntry* e = tbl->find( archiveKey ); e != nullptr && e->resident ) {
				dec.valid = true;
				dec.usedFallback = false;
				dec.stalledMainThread = false;
				dec.variantState = GovernedPsoState::Resident;
				++specializedDispatches_;
				return dec;
			}
		}
		std::lock_guard<std::mutex> lock( asyncState_->mutex );
		auto it = asyncState_->variants.find( archiveKey );
		if ( it != asyncState_->variants.end() && it->second.state == GovernedPsoState::Resident ) {
			dec.valid = true;
			dec.usedFallback = false;
			dec.stalledMainThread = false;
			dec.variantState = GovernedPsoState::Resident;
			++specializedDispatches_;
			return dec;
		}
		if ( it != asyncState_->variants.end() && it->second.state == GovernedPsoState::Unloaded ) {
			it->second.state = GovernedPsoState::WarmingAsync;
			++asyncWarmingQueued_;
		}
		if ( cfg_.psoEnforceZeroHitchFallback && hasFallback_ ) {
			dec.valid = true;
			dec.usedFallback = true;
			dec.stalledMainThread = false;
			dec.variantState = ( it != asyncState_->variants.end() ) ? it->second.state : GovernedPsoState::Unloaded;
			++fallbackDispatches_;
		}
		return dec;
	}

	[[nodiscard]] PsoGovernanceTelemetry telemetry() const {
		std::lock_guard<std::mutex> lock( asyncState_->mutex );
		PsoGovernanceTelemetry t{};
		t.naiveVariantCount = lastNaiveCount_;
		t.reachableVariantCount = lastReachableCount_;
		t.prunedVariantCount = lastPrunedCount_;
		t.deduplicatedAliasCount = lastDedupAliasCount_;
		t.warmArchiveHits = warmArchiveHits_;
		t.warmArchiveMisses = warmArchiveMisses_;
		const uint64_t totalLookups = warmArchiveHits_ + warmArchiveMisses_;
		t.warmHitRate = ( totalLookups > 0ull )
							? ( static_cast<double>( warmArchiveHits_ ) / static_cast<double>( totalLookups ) )
							: 1.0;
		t.meetsWarmHitTarget = ( t.warmHitRate >= static_cast<double>( cfg_.psoTargetWarmHitRate ) );
		t.specializedDispatches = specializedDispatches_;
		t.fallbackDispatches = fallbackDispatches_;
		t.mainThreadStalls = mainThreadStalls_;
		t.asyncWarmingQueued = asyncWarmingQueued_;
		t.asyncWarmingCompleted = asyncState_->asyncWarmingCompleted;
		return t;
	}

private:
#ifdef __OBJC__
	void launchAsyncWarmMetal( id<MTLDevice> device, id<MTLLibrary> shaderLib, id<MTLBinaryArchive> arch,
							   const ReachableVariantDescriptor& desc ) {
		NSString* fnName = [[NSString alloc] initWithBytes:desc.entryPointName.data()
													length:desc.entryPointName.size()
												  encoding:NSUTF8StringEncoding];
		id<MTLFunction> fn = nil;
		if ( !desc.resolvedBundle.activeFunctionConstants.empty() ) {
			MTLFunctionConstantValues* cv = engine::build::FeatureMetalRuntimeCompiler::buildFunctionConstantValues(
				desc.resolvedBundle, desc.effectiveConstants );
			NSError* fnErr = nil;
			fn = [shaderLib newFunctionWithName:fnName constantValues:cv error:&fnErr];
		} else {
			fn = [shaderLib newFunctionWithName:fnName];
		}

		if ( fn == nil ) {
			std::lock_guard<std::mutex> lock( asyncState_->mutex );
			if ( auto it = asyncState_->variants.find( desc.archiveKey ); it != asyncState_->variants.end() ) {
				it->second.state = GovernedPsoState::Failed;
			}
			return;
		}

		MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
		cpd.computeFunction = fn;
		if ( arch != nil ) {
			cpd.binaryArchives = @[ arch ];
		}

		std::shared_ptr<AsyncState> stateRef = asyncState_;
		const engine::build::Digest256 keyCopy = desc.archiveKey;
		{
			std::lock_guard<std::mutex> lock( stateRef->mutex );
			++stateRef->inFlight;
		}

		[device newComputePipelineStateWithDescriptor:cpd
											  options:MTLPipelineOptionNone
									completionHandler:^( id<MTLComputePipelineState> pso,
														 MTLComputePipelineReflection* refl, NSError* err ) {
									  (void)refl;
									  (void)err;
									  {
										  std::lock_guard<std::mutex> lock( stateRef->mutex );
										  if ( stateRef->alive ) {
											  if ( auto it = stateRef->variants.find( keyCopy );
												   it != stateRef->variants.end() ) {
												  if ( pso != nil ) {
													  it->second.specializedPso = pso;
													  it->second.state = GovernedPsoState::Resident;
													  it->second.archiveWarm = true;
													  stateRef->warmArchiveKeys.insert( keyCopy );
													  ++stateRef->asyncWarmingCompleted;
													  stateRef->publishResidentTableLocked();
												  } else {
													  it->second.state = GovernedPsoState::Failed;
												  }
											  }
										  }
										  if ( stateRef->inFlight > 0u ) {
											  --stateRef->inFlight;
										  }
									  }
									  stateRef->cv.notify_all();
									}];
	}
#endif // __OBJC__
};

} // namespace engine::shaders

#endif // ORRA_PIXEL_DEBUGGER_AND_PSO_GOVERNANCE_HPP_INCLUDED
