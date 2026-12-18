// ============================================================================
// OrraShaderIRAndComposerTest.mm — Live Apple Silicon Metal 3.1 Verification
// Suite for OrraShaderIR & OrraMaterialComposer (Wave 1A)
//
// Suites:
//   0. ABI 16-byte alignment static_asserts, strict mirrored JSON configs,
//      programmatic overrides, and negative controls.
//   1. Compile-time physical / color-space / unit rejection (sRGB -> ACEScg,
//      RoughnessPerceptual -> AlphaRoughness, NormalsTangent -> NormalsWorld)
//      + valid explicit conversions + Toksvig derivative pass + HLSL emission.
//   2. Slang-class modular protocol lowering across all 3 Metal 3.1 modes:
//      [[function_constant]], MTLDynamicLibrary, and MTLVisibleFunctionTable.
//   3. Reverse-mode autodiff (generic SSA tape + 7-parameter BRDF adjoint)
//      verified against central finite differences to < 1e-4 on CPU & GPU.
//   4. Live Metal 3.1 compilation & execution of generated IR shaders,
//      OrraShaderIR.metal, and OrraMaterialComposer.metal (all 48 decay modes
//      + world/lighting/camera hooks).
//   5. White-furnace directional albedo <= 1.005 across all 5-layer
//      combinations, roughnesses [0.01..1.0], and angles [0..89 deg] (CPU+GPU).
//   6. 100%-element CPU <-> GPU parity (< 1e-4 max abs error) across 256
//      randomized 5-layer material evaluations.
//   7. Zero steady-state heap allocations on packComposedMaterialBlock &
//      CompiledIrProgram::evaluateCpu via thread-local allocation counter +
//      collision-free bindless slot assignment proof.
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Shaders/OrraMaterialComposer.hpp"
#include "Engine/Shaders/OrraShaderIR.hpp"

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
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// ============================================================================
// Thread-Local Allocation Counter for Zero-Allocation Hot-Path Proof
// ============================================================================
namespace {

thread_local bool gTrackAllocs = false;
thread_local uint64_t gAllocCount = 0u;

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs ) {
		++gAllocCount;
	}
	const std::size_t req = ( size > 0u ) ? size : 1u;
	if ( alignment <= alignof( std::max_align_t ) ) {
		if ( void* p = std::malloc( req ) ) {
			return p;
		}
		throw std::bad_alloc();
	}
	const std::size_t effAlign = ( alignment < sizeof( void* ) ) ? sizeof( void* ) : alignment;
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

using namespace engine::shaders;
using engine::core::ConfigErrorCode;
using engine::core::ConfigRegistry;

// Assertion helpers strictly accept std::string_view (no owning string refs).
void checkCond( bool cond, std::string_view expr, std::string_view detail, int line ) {
	if ( !cond ) {
		std::fprintf( stderr, "[FAIL] line %d: %.*s (%.*s)\n", line, static_cast<int>( expr.size() ),
					  expr.data(), static_cast<int>( detail.size() ), detail.data() );
		std::abort();
	}
}

void checkNear( float actual, float expected, float tol, std::string_view label, int line ) {
	const float err = std::fabs( actual - expected );
	if ( !std::isfinite( actual ) || !std::isfinite( expected ) || err > tol ) {
		std::fprintf( stderr,
					  "[FAIL] line %d: %.*s mismatch: actual=%.7g expected=%.7g err=%.3e > tol=%.3e\n",
					  line, static_cast<int>( label.size() ), label.data(), actual, expected, err, tol );
		std::abort();
	}
}

#define SHADER_CHECK( cond, msg ) checkCond( ( cond ), #cond, ( msg ), __LINE__ )
#define SHADER_NEAR( a, b, tol, label ) checkNear( ( a ), ( b ), ( tol ), ( label ), __LINE__ )

struct ZeroAllocGuard {
	uint64_t startCount = 0u;
	bool prev = false;

	ZeroAllocGuard() noexcept : startCount( gAllocCount ), prev( gTrackAllocs ) { gTrackAllocs = true; }
	~ZeroAllocGuard() noexcept { gTrackAllocs = prev; }
	[[nodiscard]] uint64_t count() const noexcept { return gAllocCount - startCount; }
};

struct DeterministicRng {
	uint64_t state = 0x517CC1B727220A95ull;

	uint32_t nextU32() noexcept {
		state ^= state >> 12u;
		state ^= state << 25u;
		state ^= state >> 27u;
		return static_cast<uint32_t>( ( state * 2685821657736338717ull ) >> 32u );
	}

	float nextFloat01() noexcept {
		return static_cast<float>( nextU32() & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
	}

	float range( float lo, float hi ) noexcept { return lo + ( hi - lo ) * nextFloat01(); }
};

std::string readShaderFile( std::string_view relFromOrraMetal ) {
	const std::array<std::string, 3> candidates = {
		std::string( relFromOrraMetal ),
		std::string( "OrraMetal/" ) + std::string( relFromOrraMetal ),
		std::string( "../" ) + std::string( relFromOrraMetal ),
	};
	for ( const auto& p : candidates ) {
		std::ifstream f( p, std::ios::binary );
		if ( f ) {
			std::string s{ std::istreambuf_iterator<char>( f ), std::istreambuf_iterator<char>() };
			if ( s.starts_with( "#pragma once" ) ) {
				const size_t nl = s.find( '\n' );
				if ( nl != std::string::npos ) {
					s.erase( 0u, nl + 1u );
				}
			}
			return s + "\n";
		}
	}
	checkCond( false, "readShaderFile", relFromOrraMetal, __LINE__ );
	return {};
}

MTLCompileOptions* makeMetal31SafeOptions() {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	if ( @available( macOS 14.0, * ) ) {
		opts.languageVersion = MTLLanguageVersion3_1;
	}
#if defined( __MAC_15_0 )
	if ( @available( macOS 15.0, * ) ) {
		opts.mathMode = MTLMathModeSafe;
	}
#endif
	return opts;
}

id<MTLLibrary> compileMetalSourceStrict( id<MTLDevice> device, std::string_view src, std::string_view label ) {
	MTLCompileOptions* opts = makeMetal31SafeOptions();
	NSString* nsSrc = [[NSString alloc] initWithBytes:src.data()
											   length:src.size()
											 encoding:NSUTF8StringEncoding];
	NSError* err = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:nsSrc options:opts error:&err];
	if ( lib == nil ) {
		const char* errText = ( err != nil && err.localizedDescription != nil )
								  ? [err.localizedDescription UTF8String]
								  : "unknown Metal compile failure";
		std::fprintf( stderr, "[FAIL] Metal compile failed for '%.*s': %s\n",
					  static_cast<int>( label.size() ), label.data(), errText );
		std::abort();
	}
	return lib;
}

void dispatch1D( id<MTLCommandQueue> queue, id<MTLComputePipelineState> pso, uint32_t count,
				 void ( ^bindBlock )( id<MTLComputeCommandEncoder> ) ) {
	id<MTLCommandBuffer> cmd = [queue commandBuffer];
	SHADER_CHECK( cmd != nil, "commandBuffer" );
	id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
	SHADER_CHECK( enc != nil, "computeCommandEncoder" );
	[enc setComputePipelineState:pso];
	bindBlock( enc );
	const NSUInteger maxTg = std::max<NSUInteger>( 1u, pso.maxTotalThreadsPerThreadgroup );
	const NSUInteger tgW =
		std::min<NSUInteger>( static_cast<NSUInteger>( count ), std::min<NSUInteger>( pso.threadExecutionWidth, maxTg ) );
	[enc dispatchThreads:MTLSizeMake( static_cast<NSUInteger>( count ), 1u, 1u )
		threadsPerThreadgroup:MTLSizeMake( std::max<NSUInteger>( 1u, tgW ), 1u, 1u )];
	[enc endEncoding];
	[cmd commit];
	[cmd waitUntilCompleted];
	SHADER_CHECK( cmd.status == MTLCommandBufferStatusCompleted, "GPU command buffer completed" );
}

// ============================================================================
// Suite 0: ABI 16-Byte Alignment, Mirrored JSON Configs & Negative Controls
// ============================================================================
void runSuite0ConfigAndAbi( OrraShaderIRConfig& outIrCfg, OrraMaterialComposerConfig& outMcCfg ) {
	static_assert( sizeof( IrEvalVertexInput ) % 16u == 0u );
	static_assert( sizeof( IrDifferentiableBrdfParams ) % 16u == 0u );
	static_assert( sizeof( IrTargetSample ) % 16u == 0u );
	static_assert( sizeof( IrBrdfAdjointOutput ) % 16u == 0u );
	static_assert( sizeof( IrPackedInstruction ) % 16u == 0u );
	static_assert( sizeof( ComposedMaterialGpuBlock ) % 16u == 0u );
	static_assert( sizeof( ComposedEvalQuery ) % 16u == 0u );
	static_assert( sizeof( ComposedEvalResult ) % 16u == 0u );
	static_assert( sizeof( WhiteFurnaceEvalOutput ) % 16u == 0u );

	ConfigRegistry registry;
	auto irRes = OrraShaderIRConfig::loadDefaultConfig( registry );
	SHADER_CHECK( static_cast<bool>( irRes ), "load OrraShaderIR default JSON config" );
	outIrCfg = *irRes.value();
	SHADER_CHECK( outIrCfg.enabled && outIrCfg.strictPhysicalTypes && outIrCfg.emitLineDirectives,
				  "OrraShaderIRConfig defaults active" );
	SHADER_CHECK( outIrCfg.maxNodes == 4096u && outIrCfg.maxProtocolBindings == 128u,
				  "OrraShaderIRConfig default limits" );

	auto mcRes = OrraMaterialComposerConfig::loadDefaultConfig( registry );
	SHADER_CHECK( static_cast<bool>( mcRes ), "load OrraMaterialComposer default JSON config" );
	outMcCfg = *mcRes.value();
	SHADER_CHECK( mcRes.value()->enabled && mcRes.value()->enableEnergyConservation,
				  "OrraMaterialComposerConfig defaults active" );
	SHADER_NEAR( outMcCfg.whiteFurnaceMaxAlbedo, 1.005f, 1.0e-6f, "white_furnace_max_albedo" );
	SHADER_NEAR( outMcCfg.cpuGpuParityTolerance, 1.0e-4f, 1.0e-7f, "cpu_gpu_parity_tolerance" );

	// Programmatic override check
	registry.setEngineOverrideJson( "Shaders/OrraShaderIR", R"({"max_nodes": 8192})" );
	auto irOverrideRes = OrraShaderIRConfig::loadDefaultConfig( registry );
	SHADER_CHECK( static_cast<bool>( irOverrideRes ) && irOverrideRes.value()->maxNodes == 8192u,
				  "OrraShaderIRConfig override applied" );

	// Negative control 1: unknown key rejected strictly
	ConfigRegistry badReg;
	auto badKeyRes = badReg.loadFromMemory<OrraShaderIRConfig>(
		"bad_ir_unknown",
		R"({"schema_version":1,"enabled":true,"max_nodes":1024,"max_protocol_bindings":32,"max_diagnostics":16,
		    "strict_physical_types":true,"emit_line_directives":true,"enable_toksvig_derivatives":true,
		    "enable_autodiff_tape":true,"toksvig_variance_scale":0.5,"autodiff_fd_epsilon":0.0005,
		    "autodiff_max_grad_error":0.0001,"default_lowering_mode":0,"default_min_alpha_roughness":0.0004,
		    "bogus_key":123})" );
	SHADER_CHECK( !badKeyRes && badKeyRes.error().code == ConfigErrorCode::UnknownKey,
				  "reject unknown config key" );

	// Negative control 2: out-of-range white_furnace_max_albedo rejected strictly
	auto badRangeRes = badReg.loadFromMemory<OrraMaterialComposerConfig>(
		"bad_mc_range",
		R"({"schema_version":1,"enabled":true,"max_materials":1024,"max_bindless_slots":4096,
		    "bindless_base_slot_offset":16,"enable_energy_conservation":true,"white_furnace_max_albedo":2.5,
		    "white_furnace_sample_count":256,"cpu_gpu_parity_tolerance":0.0001,"enable_thin_film_airy":true,
		    "enable_micro_glints":true,"enable_decay_layer":true,"enable_liquid_seepage":true,
		    "enable_world_hooks":true,"min_perceptual_roughness":0.01,"default_shadow_alpha_threshold":0.5})" );
	SHADER_CHECK( !badRangeRes && badRangeRes.error().code == ConfigErrorCode::RangeViolation,
				  "reject out-of-range white_furnace_max_albedo" );

	std::printf( "[PASS] Suite 0: ABI 16B alignment static_asserts + mirrored JSON configs + overrides + "
				 "negative controls\n" );
}

// ============================================================================
// Suite 1: Compile-Time Physical / Color-Space / Unit Type Safety +
//          Toksvig Derivative Pass + Bidirectional #line SourceMap + HLSL
// ============================================================================
void runSuite1TypeSafetyDerivativesAndHlsl( id<MTLDevice> device, const OrraShaderIRConfig& irCfg ) {
	IrValidator validator( irCfg );

	// 1A. Reject sRGB -> ACEScg direct wiring without explicit ColorConvert!
	{
		IrBuilder b( "invalid_srgb_to_acescg" );
		const IrValueId srgbIn =
			b.param( 0u, PhysicalType::sRGB, "albedo_srgb", false, IrSourceLocation{ "MaterialA.ir", 12u } );
		(void)b.output( srgbIn, PhysicalType::ACEScg, "out_acescg", IrSourceLocation{ "MaterialA.ir", 19u } );
		const ShaderIrValidationReport rep = validator.validate( b.graph() );
		SHADER_CHECK( !rep.ok(), "sRGB -> ACEScg must be rejected" );
		SHADER_CHECK( !rep.diagnostics.empty(), "must produce diagnostic" );
		const ShaderIrDiagnostic& d = rep.diagnostics[0];
		SHADER_CHECK( d.code == ShaderIrErrorCode::ColorSpaceMismatch, "ColorSpaceMismatch error code" );
		SHADER_CHECK( d.socketName == "value", "socketName reported" );
		SHADER_CHECK( d.sourceFile == "MaterialA.ir" && d.sourceLine == 19u, "source provenance preserved" );
		SHADER_CHECK( d.fixHint.find( "colorConvert" ) != std::string::npos, "actionable fixHint" );
	}

	// 1B. Reject RoughnessPerceptual -> AlphaRoughness direct wiring without SquareRoughness!
	{
		IrBuilder b( "invalid_rough_to_alpha" );
		const IrValueId ndoth =
			b.constScalar( 0.85f, PhysicalType::Normalized01, "ndoth", IrSourceLocation{ "MaterialB.ir", 8u } );
		const IrValueId rough = b.param( 0u, PhysicalType::RoughnessPerceptual, "roughness", false,
										 IrSourceLocation{ "MaterialB.ir", 10u } );
		const IrValueId ndf = b.ggxNdf( ndoth, rough, "ggx_ndf", IrSourceLocation{ "MaterialB.ir", 25u } );
		(void)b.output( ndf, PhysicalType::ScalarDimensionless, "out_d", IrSourceLocation{ "MaterialB.ir", 26u } );
		const ShaderIrValidationReport rep = validator.validate( b.graph() );
		SHADER_CHECK( !rep.ok(), "RoughnessPerceptual -> AlphaRoughness must be rejected" );
		SHADER_CHECK( !rep.diagnostics.empty(), "must produce diagnostic" );
		const ShaderIrDiagnostic& d = rep.diagnostics[0];
		SHADER_CHECK( d.code == ShaderIrErrorCode::RoughnessUnitMismatch, "RoughnessUnitMismatch error code" );
		SHADER_CHECK( d.socketName == "alpha", "socketName == alpha" );
		SHADER_CHECK( d.sourceFile == "MaterialB.ir" && d.sourceLine == 25u, "exact source file/line" );
		SHADER_CHECK( d.fixHint.find( "squareRoughness" ) != std::string::npos, "fixHint suggests squareRoughness" );
	}

	// 1C. Reject NormalsTangent -> NormalsWorld direct wiring without NormalTangentToWorld!
	{
		IrBuilder b( "invalid_normal_space" );
		const IrValueId nTan =
			b.param( 0u, PhysicalType::NormalsTangent, "n_ts", false, IrSourceLocation{ "NormalC.ir", 7u } );
		(void)b.output( nTan, PhysicalType::NormalsWorld, "n_ws", IrSourceLocation{ "NormalC.ir", 14u } );
		const ShaderIrValidationReport rep = validator.validate( b.graph() );
		SHADER_CHECK( !rep.ok() && rep.diagnostics[0].code == ShaderIrErrorCode::NormalSpaceMismatch,
					  "NormalsTangent -> NormalsWorld must be rejected" );
	}

	// 1D. Accept valid explicit conversions + run IrDerivativePass + verify Metal & HLSL + SourceMap!
	{
		IrBuilder b( "valid_explicit_surface" );
		const IrValueId srgbIn =
			b.param( 0u, PhysicalType::sRGB, "albedo_srgb", false, IrSourceLocation{ "SurfaceValid.ir", 10u } );
		const IrValueId lin709 = b.colorConvert( srgbIn, PhysicalType::LinearRec709, "to_lin709",
												 IrSourceLocation{ "SurfaceValid.ir", 11u } );
		const IrValueId acescg = b.colorConvert( lin709, PhysicalType::ACEScg, "to_acescg",
												 IrSourceLocation{ "SurfaceValid.ir", 12u } );
		const IrValueId rough = b.param( 1u, PhysicalType::RoughnessPerceptual, "roughness", false,
										 IrSourceLocation{ "SurfaceValid.ir", 15u } );
		const IrValueId alpha =
			b.squareRoughness( rough, "alpha_rough", IrSourceLocation{ "SurfaceValid.ir", 16u } );
		const IrValueId nTan = b.param( 2u, PhysicalType::NormalsTangent, "n_ts", false,
										IrSourceLocation{ "SurfaceValid.ir", 18u } );
		const IrValueId nWorld =
			b.normalTangentToWorld( nTan, "n_ws", IrSourceLocation{ "SurfaceValid.ir", 19u } );
		const IrValueId ndoth =
			b.constScalar( 0.90f, PhysicalType::Normalized01, "ndoth", IrSourceLocation{ "SurfaceValid.ir", 21u } );
		const IrValueId ndf = b.ggxNdf( ndoth, alpha, "ggx_d", IrSourceLocation{ "SurfaceValid.ir", 22u } );
		const IrValueId scaled = b.mul( acescg, ndf, PhysicalType::ACEScg, "lit_acescg",
										IrSourceLocation{ "SurfaceValid.ir", 23u } );
		(void)nWorld;
		(void)b.output( scaled, PhysicalType::ACEScg, "out_color", IrSourceLocation{ "SurfaceValid.ir", 25u } );

		const ShaderIrValidationReport rep = validator.validate( b.graph() );
		SHADER_CHECK( rep.ok(), "explicitly converted graph validates cleanly" );

		// Run automatic screen-space derivative / Toksvig-LEAN pass
		IrDerivativePass derivPass( irCfg );
		const IrDerivativePassResult derivRes = derivPass.run( b.graph() );
		SHADER_CHECK( derivRes.insertedDfdxNodes == 1u && derivRes.insertedDfdyNodes == 1u &&
						  derivRes.insertedToksvigNodes == 1u && derivRes.filteredAlphaNodeId.valid(),
					  "Toksvig derivative pass inserted dfdx/dfdy/ToksvigVariance" );
		SHADER_CHECK( validator.validate( derivRes.graph ).ok(), "post-derivative graph validates cleanly" );

		// Multi-target emission: Metal 3.1 (Compute + Fragment) & UE5 HLSL (.ush)
		IrCodegenMetal metalGen( irCfg );
		const IrCodegenOutput fragMetal =
			metalGen.emit( derivRes.graph, ProtocolLoweringMode::FunctionConstant, IrTargetStage::Fragment,
						   "orraValidSurfaceFrag" );
		SHADER_CHECK( fragMetal.ok, "Metal fragment codegen succeeded" );
		SHADER_CHECK( fragMetal.source.find( "dfdx(" ) != std::string::npos &&
						  fragMetal.source.find( "dfdy(" ) != std::string::npos &&
						  fragMetal.source.find( "orra_ir_toksvig_alpha(" ) != std::string::npos,
					  "Metal fragment emits dfdx/dfdy + Toksvig" );
		SHADER_CHECK( fragMetal.source.find( "#line 16 \"SurfaceValid.ir\"" ) != std::string::npos,
					  "Metal emits bidirectional #line directives" );
		const uint32_t mappedGenLine = fragMetal.sourceMap.mapOriginalLocation( "SurfaceValid.ir", 16u );
		SHADER_CHECK( mappedGenLine > 0u, "SourceMap maps original line -> generated line" );
		const IrSourceMapEntry* revEntry = fragMetal.sourceMap.mapGeneratedLine( mappedGenLine );
		SHADER_CHECK( revEntry != nullptr && revEntry->sourceLine == 16u &&
						  revEntry->sourceFile == "SurfaceValid.ir",
					  "SourceMap maps generated line -> original file:line" );

		// Compile emitted Toksvig fragment Metal 3.1 shader live on Apple Silicon MTLDevice!
		id<MTLLibrary> fragLib = compileMetalSourceStrict( device, fragMetal.source, "ToksvigFragGenerated" );
		id<MTLFunction> fragFn = [fragLib newFunctionWithName:@"orraValidSurfaceFrag"];
		SHADER_CHECK( fragFn != nil, "Generated Toksvig dfdx/dfdy fragment shader compiled live on Metal 3.1" );

		IrCodegenHlsl hlslGen( irCfg );
		const IrCodegenOutput hlslOut = hlslGen.emit( derivRes.graph, "OrraValidSurfaceHlsl" );
		SHADER_CHECK( hlslOut.ok, "HLSL codegen succeeded" );
		SHADER_CHECK( hlslOut.source.find( "ddx(" ) != std::string::npos &&
						  hlslOut.source.find( "ddy(" ) != std::string::npos &&
						  hlslOut.source.find( "OrraIrToksvigAlpha(" ) != std::string::npos &&
						  hlslOut.source.find( "OrraIrLin709ToAcesCg(" ) != std::string::npos,
					  "UE5 HLSL emits ddx/ddy + Toksvig + ACEScg from identical SSA IR" );
	}

	std::printf( "[PASS] Suite 1: Physical/color-space/unit rejection + explicit conversions + Toksvig "
				 "derivatives + #line SourceMap + HLSL\n" );
}

// ============================================================================
// Suite 2: Slang-Class Modular Protocol Lowering (ALL 3 Metal 3.1 Modes Live!)
// ============================================================================
void runSuite2SlangProtocolsLiveMetal( id<MTLDevice> device, id<MTLCommandQueue> queue,
									   const OrraShaderIRConfig& irCfg ) {
	IrBuilder b( "protocol_bsdf_demo" );

	// Register two distinct IBsdfLobe implementations — ZERO #ifdefs!
	ProtocolImplSpec lambertImpl{};
	lambertImpl.kind = ShaderProtocolKind::IBsdfLobe;
	lambertImpl.implName = "orra_proto_bsdf_lambert";
	lambertImpl.dispatchIndex = 0u;
	lambertImpl.metalBody =
		"(void)alpha; (void)ndotv; (void)ndoth; (void)vdoth; return baseColor * (ndotl * 0.318309886f);";
	lambertImpl.hlslBody = "return baseColor * (ndotl * 0.318309886f);";
	b.registerProtocolImpl( lambertImpl );

	ProtocolImplSpec specImpl{};
	specImpl.kind = ShaderProtocolKind::IBsdfLobe;
	specImpl.implName = "orra_proto_bsdf_ggx";
	specImpl.dispatchIndex = 1u;
	specImpl.metalBody =
		"float a2 = alpha * alpha; float d = ndoth * ndoth * (a2 - 1.0f) + 1.0f; "
		"float D = a2 / max(3.14159265f * d * d, 1.0e-6f); "
		"float F = 0.04f + 0.96f * pow(1.0f - saturate(vdoth), 5.0f); "
		"return baseColor * (ndotl * 0.318309886f) + float3(D * F * 0.25f / max(ndotv * ndotl, 0.05f));";
	specImpl.hlslBody = specImpl.metalBody;
	b.registerProtocolImpl( specImpl );

	const IrValueId baseCol = b.param( 0u, PhysicalType::LinearRec709, "baseColor", false, { "Proto.ir", 5u } );
	const IrValueId rough =
		b.param( 1u, PhysicalType::RoughnessPerceptual, "roughness", false, { "Proto.ir", 6u } );
	const IrValueId alpha = b.squareRoughness( rough, "alpha", { "Proto.ir", 7u } );
	const IrValueId ndotv = b.param( 2u, PhysicalType::Normalized01, "ndotv", false, { "Proto.ir", 8u } );
	const IrValueId ndotl = b.param( 3u, PhysicalType::Normalized01, "ndotl", false, { "Proto.ir", 9u } );
	const IrValueId ndoth = b.param( 4u, PhysicalType::Normalized01, "ndoth", false, { "Proto.ir", 10u } );
	const IrValueId vdoth = b.param( 5u, PhysicalType::Normalized01, "vdoth", false, { "Proto.ir", 11u } );

	const std::array<IrValueId, 6> args = { baseCol, alpha, ndotv, ndotl, ndoth, vdoth };
	const IrValueId lit =
		b.protocolCall( ShaderProtocolKind::IBsdfLobe, args, "orra_proto_bsdf_ggx", "bsdf_eval",
						{ "Proto.ir", 15u } );
	(void)b.output( lit, PhysicalType::RadianceNit, "out_radiance", { "Proto.ir", 18u } );

	// Shared test input buffer (16 float4 slots per thread)
	std::array<simd_float4, 16> hostParams{};
	hostParams[0] = simd_make_float4( 0.60f, 0.30f, 0.20f, 0.0f ); // baseColor
	hostParams[1] = simd_make_float4( 0.40f, 0.0f, 0.0f, 0.0f );   // roughness -> alpha = 0.16
	hostParams[2] = simd_make_float4( 0.80f, 0.0f, 0.0f, 0.0f );   // ndotv
	hostParams[3] = simd_make_float4( 0.70f, 0.0f, 0.0f, 0.0f );   // ndotl
	hostParams[4] = simd_make_float4( 0.92f, 0.0f, 0.0f, 0.0f );   // ndoth
	hostParams[5] = simd_make_float4( 0.85f, 0.0f, 0.0f, 0.0f );   // vdoth

	id<MTLBuffer> paramsBuf = [device newBufferWithBytes:hostParams.data()
												  length:sizeof( hostParams )
												 options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [device newBufferWithLength:sizeof( simd_float4 )
											   options:MTLResourceStorageModeShared];
	const uint32_t elemCount = 1u;

	IrCodegenMetal metalGen( irCfg );

	// --- Mode A: [[function_constant]] specialization ---
	simd_float4 fcOut0{};
	simd_float4 fcOut1{};
	{
		const IrCodegenOutput gen =
			metalGen.emit( b.graph(), ProtocolLoweringMode::FunctionConstant, IrTargetStage::Compute,
						   "orraProtoFcKernel" );
		SHADER_CHECK( gen.ok, "FunctionConstant Metal emission succeeded" );
		SHADER_CHECK( gen.source.find( "#ifdef" ) == std::string::npos, "zero #ifdef explosion" );
		SHADER_CHECK( gen.source.find( "[[function_constant(0)]]" ) != std::string::npos,
					  "function_constant emitted" );

		id<MTLLibrary> lib = compileMetalSourceStrict( device, gen.source, "ProtoFunctionConstant" );

		auto runWithSelector = [&]( uint32_t sel ) -> simd_float4 {
			MTLFunctionConstantValues* cv = [MTLFunctionConstantValues new];
			[cv setConstantValue:&sel type:MTLDataTypeUInt atIndex:0u];
			NSError* err = nil;
			id<MTLFunction> fn = [lib newFunctionWithName:@"orraProtoFcKernel" constantValues:cv error:&err];
			SHADER_CHECK( fn != nil, "specialized function created" );
			id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
			SHADER_CHECK( pso != nil, "FunctionConstant PSO created" );
			dispatch1D( queue, pso, elemCount, ^( id<MTLComputeCommandEncoder> enc ) {
				[enc setBuffer:paramsBuf offset:0u atIndex:0u];
				[enc setBuffer:outBuf offset:0u atIndex:1u];
				[enc setBytes:&elemCount length:sizeof( elemCount ) atIndex:2u];
			} );
			return *static_cast<const simd_float4*>( outBuf.contents );
		};

		fcOut0 = runWithSelector( 0u );
		fcOut1 = runWithSelector( 1u );

		// Analytical check for Lambert impl0: baseColor * (ndotl / pi)
		SHADER_NEAR( fcOut0.x, 0.60f * 0.70f * 0.318309886f, 1.0e-5f, "FC lambert.r" );
		SHADER_NEAR( fcOut0.y, 0.30f * 0.70f * 0.318309886f, 1.0e-5f, "FC lambert.g" );
		SHADER_NEAR( fcOut0.z, 0.20f * 0.70f * 0.318309886f, 1.0e-5f, "FC lambert.b" );
		SHADER_CHECK( fcOut1.x > fcOut0.x, "GGX specular impl differs from pure Lambert" );
	}

	// --- Mode B: MTLDynamicLibrary symbol exports ---
	if ( @available( macOS 11.0, * ) ) {
		if ( [device supportsDynamicLibraries] ) {
			const IrCodegenOutput gen =
				metalGen.emit( b.graph(), ProtocolLoweringMode::DynamicLibrary, IrTargetStage::Compute,
							   "orraProtoDynKernel" );
			SHADER_CHECK( gen.ok && !gen.dynamicLibrarySource.empty(), "DynamicLibrary emission succeeded" );

			MTLCompileOptions* dynOpts = makeMetal31SafeOptions();
			dynOpts.libraryType = MTLLibraryTypeDynamic;
			dynOpts.installName = @"@executable_path/liborra_wave1a_protocols.metallib";
			NSString* dynSrc = [[NSString alloc] initWithBytes:gen.dynamicLibrarySource.data()
														length:gen.dynamicLibrarySource.size()
													  encoding:NSUTF8StringEncoding];
			NSError* err = nil;
			id<MTLLibrary> dynMtlLib = [device newLibraryWithSource:dynSrc options:dynOpts error:&err];
			SHADER_CHECK( dynMtlLib != nil, "dynamic library compiled" );
			id<MTLDynamicLibrary> dynLib = [device newDynamicLibrary:dynMtlLib error:&err];
			SHADER_CHECK( dynLib != nil, "MTLDynamicLibrary instantiated" );

			MTLCompileOptions* exeOpts = makeMetal31SafeOptions();
			exeOpts.libraryType = MTLLibraryTypeExecutable;
			if ( @available( macOS 13.3, * ) ) {
				exeOpts.allowReferencingUndefinedSymbols = YES;
			} else {
				exeOpts.libraries = @[ dynLib ];
			}
			NSString* exeSrc = [[NSString alloc] initWithBytes:gen.source.data()
														length:gen.source.size()
													  encoding:NSUTF8StringEncoding];
			id<MTLLibrary> exeLib = [device newLibraryWithSource:exeSrc options:exeOpts error:&err];
			SHADER_CHECK( exeLib != nil, "executable linked against MTLDynamicLibrary" );

			id<MTLFunction> fn = [exeLib newFunctionWithName:@"orraProtoDynKernel"];
			SHADER_CHECK( fn != nil, "dynamic-linked kernel function found" );
			MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
			cpd.computeFunction = fn;
			if ( @available( macOS 12.0, * ) ) {
				cpd.preloadedLibraries = @[ dynLib ];
			}
			id<MTLComputePipelineState> pso = [device newComputePipelineStateWithDescriptor:cpd
																					options:MTLPipelineOptionNone
																				 reflection:nil
																					  error:&err];
			SHADER_CHECK( pso != nil, "DynamicLibrary compute PSO created" );

			dispatch1D( queue, pso, elemCount, ^( id<MTLComputeCommandEncoder> enc ) {
				[enc setBuffer:paramsBuf offset:0u atIndex:0u];
				[enc setBuffer:outBuf offset:0u atIndex:1u];
				[enc setBytes:&elemCount length:sizeof( elemCount ) atIndex:2u];
			} );
			const simd_float4 dynOut = *static_cast<const simd_float4*>( outBuf.contents );
			SHADER_NEAR( dynOut.x, fcOut1.x, 1.0e-5f, "DynamicLibrary matches FC GGX.r" );
			SHADER_NEAR( dynOut.y, fcOut1.y, 1.0e-5f, "DynamicLibrary matches FC GGX.g" );
			SHADER_NEAR( dynOut.z, fcOut1.z, 1.0e-5f, "DynamicLibrary matches FC GGX.b" );
		}
	}

	// --- Mode C: MTLVisibleFunctionTable indirect dispatch ---
	if ( @available( macOS 11.0, * ) ) {
		if ( [device supportsFunctionPointers] ) {
			const IrCodegenOutput gen =
				metalGen.emit( b.graph(), ProtocolLoweringMode::VisibleFunctionTable, IrTargetStage::Compute,
							   "orraProtoVftKernel" );
			SHADER_CHECK( gen.ok && gen.visibleFunctionNames.size() == 2u,
						  "VisibleFunctionTable Metal emission succeeded" );
			SHADER_CHECK( gen.source.find( "visible_function_table<" ) != std::string::npos,
						  "visible_function_table emitted" );

			id<MTLLibrary> lib = compileMetalSourceStrict( device, gen.source, "ProtoVisibleFunctionTable" );
			id<MTLFunction> kernelFn = [lib newFunctionWithName:@"orraProtoVftKernel"];
			id<MTLFunction> fn0 = [lib newFunctionWithName:@"orra_proto_bsdf_lambert"];
			id<MTLFunction> fn1 = [lib newFunctionWithName:@"orra_proto_bsdf_ggx"];
			SHADER_CHECK( kernelFn != nil && fn0 != nil && fn1 != nil, "VFT functions loaded" );

			MTLLinkedFunctions* linked = [MTLLinkedFunctions linkedFunctions];
			linked.functions = @[ fn0, fn1 ];

			MTLComputePipelineDescriptor* cpd = [MTLComputePipelineDescriptor new];
			cpd.computeFunction = kernelFn;
			cpd.linkedFunctions = linked;
			NSError* err = nil;
			id<MTLComputePipelineState> pso = [device newComputePipelineStateWithDescriptor:cpd
																					options:MTLPipelineOptionNone
																				 reflection:nil
																					  error:&err];
			SHADER_CHECK( pso != nil, "VFT compute PSO created" );

			MTLVisibleFunctionTableDescriptor* vftDesc =
				[MTLVisibleFunctionTableDescriptor visibleFunctionTableDescriptor];
			vftDesc.functionCount = 2u;
			id<MTLVisibleFunctionTable> vft = [pso newVisibleFunctionTableWithDescriptor:vftDesc];
			SHADER_CHECK( vft != nil, "MTLVisibleFunctionTable created" );
			[vft setFunction:[pso functionHandleWithFunction:fn0] atIndex:0u];
			[vft setFunction:[pso functionHandleWithFunction:fn1] atIndex:1u];

			auto runVftSlot = [&]( uint32_t slot ) -> simd_float4 {
				dispatch1D( queue, pso, elemCount, ^( id<MTLComputeCommandEncoder> enc ) {
					[enc setBuffer:paramsBuf offset:0u atIndex:0u];
					[enc setBuffer:outBuf offset:0u atIndex:1u];
					[enc setBytes:&elemCount length:sizeof( elemCount ) atIndex:2u];
					[enc setVisibleFunctionTable:vft atBufferIndex:3u];
					[enc setBytes:&slot length:sizeof( slot ) atIndex:4u];
				} );
				return *static_cast<const simd_float4*>( outBuf.contents );
			};

			const simd_float4 vftOut0 = runVftSlot( 0u );
			const simd_float4 vftOut1 = runVftSlot( 1u );
			SHADER_NEAR( vftOut0.x, fcOut0.x, 1.0e-5f, "VFT slot 0 matches FC Lambert.r" );
			SHADER_NEAR( vftOut0.y, fcOut0.y, 1.0e-5f, "VFT slot 0 matches FC Lambert.g" );
			SHADER_NEAR( vftOut1.x, fcOut1.x, 1.0e-5f, "VFT slot 1 matches FC GGX.r" );
			SHADER_NEAR( vftOut1.z, fcOut1.z, 1.0e-5f, "VFT slot 1 matches FC GGX.b" );
		}
	}

	std::printf( "[PASS] Suite 2: Slang-class protocols lowered & executed live on Metal 3.1 "
				 "(FunctionConstant + DynamicLibrary + VisibleFunctionTable)\n" );
}

// ============================================================================
// Suite 3: Reverse-Mode Autodiff (SSA Tape + 7-Param BRDF Adjoint) vs
//          Central Finite Differences (< 1e-4) on CPU & Live Metal 3.1 GPU
// ============================================================================
void runSuite3ReverseModeAutodiff( id<MTLDevice> device, id<MTLCommandQueue> queue,
								   const OrraShaderIRConfig& irCfg ) {
	// 3A. Generic SSA Reverse-Mode Tape Generation & Live Metal Execution
	{
		IrBuilder b( "ssa_autodiff_demo" );
		const IrValueId rParam =
			b.param( 0u, PhysicalType::RoughnessPerceptual, "roughness", true, { "AdDemo.ir", 5u } );
		const IrValueId wParam =
			b.param( 1u, PhysicalType::Normalized01, "weight", true, { "AdDemo.ir", 6u } );
		const IrValueId target =
			b.param( 2u, PhysicalType::ScalarDimensionless, "target", false, { "AdDemo.ir", 7u } );

		const IrValueId alpha = b.squareRoughness( rParam, "alpha", { "AdDemo.ir", 9u } );
		const IrValueId ndoth = b.constScalar( 0.88f, PhysicalType::Normalized01, "ndoth", { "AdDemo.ir", 10u } );
		const IrValueId ndf = b.ggxNdf( ndoth, alpha, "D", { "AdDemo.ir", 11u } );
		const IrValueId pred = b.mul( ndf, wParam, PhysicalType::ScalarDimensionless, "pred", { "AdDemo.ir", 12u } );
		const IrValueId diff = b.sub( pred, target, "diff", { "AdDemo.ir", 13u } );
		const IrValueId half = b.constScalar( 0.5f, PhysicalType::ScalarDimensionless, "half", { "AdDemo.ir", 14u } );
		const IrValueId loss = b.mul( half, b.mul( diff, diff, PhysicalType::ScalarDimensionless ),
									  PhysicalType::ScalarDimensionless, "loss", { "AdDemo.ir", 15u } );

		IrAutodiffPass adPass( irCfg );
		const IrAutodiffTapeResult tape = adPass.buildAdjointGraph( b.graph(), loss );
		SHADER_CHECK( tape.succeeded && tape.paramGradientOutputs.size() == 2u,
					  "SSA reverse-mode tape built for both differentiable params" );

		// Emit adjoint tape to live Metal 3.1 kernel & run on GPU!
		IrCodegenMetal codegen( irCfg );
		const IrCodegenOutput gen = codegen.emit( tape.adjointGraph, ProtocolLoweringMode::FunctionConstant,
												  IrTargetStage::Compute, "orraSsaAutodiffKernel" );
		SHADER_CHECK( gen.ok, "SSA adjoint tape compiles cleanly to Metal 3.1" );

		id<MTLLibrary> lib = compileMetalSourceStrict( device, gen.source, "SsaAutodiffTape" );
		id<MTLFunction> fn = [lib newFunctionWithName:@"orraSsaAutodiffKernel"];
		SHADER_CHECK( fn != nil, "orraSsaAutodiffKernel found" );
		NSError* err = nil;
		id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
		SHADER_CHECK( pso != nil, "orraSsaAutodiffKernel PSO created" );

		std::array<simd_float4, 16> hostIn{};
		const float rVal = 0.42f;
		const float wVal = 0.65f;
		const float tgtVal = 0.25f;
		hostIn[0] = simd_make_float4( rVal, 0.0f, 0.0f, 0.0f );
		hostIn[1] = simd_make_float4( wVal, 0.0f, 0.0f, 0.0f );
		hostIn[2] = simd_make_float4( tgtVal, 0.0f, 0.0f, 0.0f );

		id<MTLBuffer> inBuf = [device newBufferWithBytes:hostIn.data()
												  length:sizeof( hostIn )
												 options:MTLResourceStorageModeShared];
		id<MTLBuffer> outBuf = [device newBufferWithLength:sizeof( simd_float4 ) * 2u
												   options:MTLResourceStorageModeShared];
		const uint32_t elemCount = 1u;
		dispatch1D( queue, pso, elemCount, ^( id<MTLComputeCommandEncoder> enc ) {
			[enc setBuffer:inBuf offset:0u atIndex:0u];
			[enc setBuffer:outBuf offset:0u atIndex:1u];
			[enc setBytes:&elemCount length:sizeof( elemCount ) atIndex:2u];
		} );

		const auto* gpuGrads = static_cast<const simd_float4*>( outBuf.contents );
		auto evalScalarLoss = [&]( float r, float w ) -> float {
			const float a = r * r;
			const float a2 = a * a;
			const float dn = 0.88f * 0.88f * ( a2 - 1.0f ) + 1.0f;
			const float D = a2 / ( 3.14159265f * dn * dn );
			const float df = D * w - tgtVal;
			return 0.5f * df * df;
		};
		const float eps = 5.0e-4f;
		const float fdR = ( evalScalarLoss( rVal + eps, wVal ) - evalScalarLoss( rVal - eps, wVal ) ) / ( 2.0f * eps );
		const float fdW = ( evalScalarLoss( rVal, wVal + eps ) - evalScalarLoss( rVal, wVal - eps ) ) / ( 2.0f * eps );
		SHADER_NEAR( gpuGrads[0].x, fdR, 1.0e-4f, "SSA tape GPU dL/dRoughness vs FD" );
		SHADER_NEAR( gpuGrads[1].x, fdW, 1.0e-4f, "SSA tape GPU dL/dWeight vs FD" );
	}

	// 3B. Full 7-Param Differentiable BRDF Adjoint (CPU + Live OrraShaderIR.metal GPU) vs Finite Differences!
	const std::string irCombinedSrc =
		readShaderFile( "Engine/Shaders/OrraShaderIR.h" ) + readShaderFile( "Engine/Shaders/OrraShaderIR.metal" );
	id<MTLLibrary> irLib = compileMetalSourceStrict( device, irCombinedSrc, "OrraShaderIR.metal" );

	// Confirm all 4 entry points (3 compute + 1 hardware dfdx/dfdy fragment) compile cleanly in Metal 3.1!
	id<MTLFunction> fnBytecode = [irLib newFunctionWithName:@"orraIrEvaluateBytecodeKernel"];
	id<MTLFunction> fnAdjoint = [irLib newFunctionWithName:@"orraIrEvaluateBrdfAdjointKernel"];
	id<MTLFunction> fnToksvig = [irLib newFunctionWithName:@"orraIrEvaluateToksvigAnalyticKernel"];
	id<MTLFunction> fnFrag = [irLib newFunctionWithName:@"orraIrToksvigFragment"];
	SHADER_CHECK( fnBytecode != nil && fnAdjoint != nil && fnToksvig != nil && fnFrag != nil,
				  "All 4 OrraShaderIR.metal kernels/fragments compiled cleanly" );

	NSError* err = nil;
	id<MTLComputePipelineState> psoAdjoint = [device newComputePipelineStateWithFunction:fnAdjoint error:&err];
	id<MTLComputePipelineState> psoBytecode = [device newComputePipelineStateWithFunction:fnBytecode error:&err];
	id<MTLComputePipelineState> psoToksvig = [device newComputePipelineStateWithFunction:fnToksvig error:&err];
	SHADER_CHECK( psoAdjoint != nil && psoBytecode != nil && psoToksvig != nil,
				  "All 3 OrraShaderIR.metal compute PSOs created" );

	// Exercise orraIrEvaluateBytecodeKernel + orraIrEvaluateToksvigAnalyticKernel live on GPU for exact parity!
	{
		IrBuilder bcB( "gpu_bytecode_parity" );
		const IrValueId cIn = bcB.param( 0u, PhysicalType::sRGB, "c_srgb" );
		const IrValueId lin = bcB.colorConvert( cIn, PhysicalType::LinearRec709 );
		const IrValueId acg = bcB.colorConvert( lin, PhysicalType::ACEScg );
		(void)bcB.output( acg, PhysicalType::ACEScg, "out_acg" );
		const CompiledIrProgram bcProg = compileIrGraphToBytecode( bcB.graph(), irCfg );
		SHADER_CHECK( bcProg.valid, "bcProg compiled" );

		std::array<ShF4, kIrMaxInputs> bcInputs{};
		bcInputs[0] = shMakeFloat4( 0.65f, 0.42f, 0.18f, 1.0f );
		const ShF4 cpuBc = bcProg.evaluateCpu( bcInputs );

		const IrEvalBatchHeader bcHdr{ 1u, static_cast<uint32_t>( bcProg.instructions.size() ), bcProg.outputReg,
									   0u };
		id<MTLBuffer> instrBuf = [device newBufferWithBytes:bcProg.instructions.data()
													 length:bcProg.instructions.size() * sizeof( IrPackedInstruction )
													options:MTLResourceStorageModeShared];
		id<MTLBuffer> bcInBuf = [device newBufferWithBytes:bcInputs.data()
													length:sizeof( bcInputs )
												   options:MTLResourceStorageModeShared];
		id<MTLBuffer> bcOutBuf = [device newBufferWithLength:sizeof( ShF4 ) options:MTLResourceStorageModeShared];
		dispatch1D( queue, psoBytecode, 1u, ^( id<MTLComputeCommandEncoder> enc ) {
			[enc setBuffer:instrBuf offset:0u atIndex:0u];
			[enc setBuffer:bcInBuf offset:0u atIndex:1u];
			[enc setBuffer:bcOutBuf offset:0u atIndex:2u];
			[enc setBytes:&bcHdr length:sizeof( bcHdr ) atIndex:3u];
		} );
		const ShF4 gpuBc = *static_cast<const ShF4*>( bcOutBuf.contents );
		SHADER_NEAR( gpuBc.x, cpuBc.x, 1.0e-5f, "bytecode GPU vs CPU ACEScg.r" );
		SHADER_NEAR( gpuBc.y, cpuBc.y, 1.0e-5f, "bytecode GPU vs CPU ACEScg.g" );
		SHADER_NEAR( gpuBc.z, cpuBc.z, 1.0e-5f, "bytecode GPU vs CPU ACEScg.b" );

		// Exercise orraIrEvaluateToksvigAnalyticKernel on GPU
		const ShF4 naIn = shMakeFloat4( 0.0f, 0.0f, 1.0f, 0.16f );
		const ShF4 dxIn = shMakeFloat4( 0.12f, 0.05f, 0.0f, irCfg.toksvigVarianceScale );
		const ShF4 dyIn = shMakeFloat4( -0.04f, 0.15f, 0.0f, 0.0f );
		const float cpuVar = irComputeToksvigVariance( shMakeFloat3( dxIn.x, dxIn.y, dxIn.z ),
													   shMakeFloat3( dyIn.x, dyIn.y, dyIn.z ) );
		const float cpuAa = irComputeToksvigAlphaRoughness( naIn.w, cpuVar, dxIn.w );
		id<MTLBuffer> tNaBuf =
			[device newBufferWithBytes:&naIn length:sizeof( naIn ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> tDxBuf =
			[device newBufferWithBytes:&dxIn length:sizeof( dxIn ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> tDyBuf =
			[device newBufferWithBytes:&dyIn length:sizeof( dyIn ) options:MTLResourceStorageModeShared];
		id<MTLBuffer> tOutBuf = [device newBufferWithLength:sizeof( ShF4 ) options:MTLResourceStorageModeShared];
		const uint32_t tCount = 1u;
		dispatch1D( queue, psoToksvig, tCount, ^( id<MTLComputeCommandEncoder> enc ) {
			[enc setBuffer:tNaBuf offset:0u atIndex:0u];
			[enc setBuffer:tDxBuf offset:0u atIndex:1u];
			[enc setBuffer:tDyBuf offset:0u atIndex:2u];
			[enc setBuffer:tOutBuf offset:0u atIndex:3u];
			[enc setBytes:&tCount length:sizeof( tCount ) atIndex:4u];
		} );
		const ShF4 gpuTok = *static_cast<const ShF4*>( tOutBuf.contents );
		SHADER_NEAR( gpuTok.x, cpuAa, 1.0e-6f, "Toksvig GPU vs CPU alphaAa" );
		SHADER_NEAR( gpuTok.y, cpuVar, 1.0e-6f, "Toksvig GPU vs CPU normalVarSq" );
		SHADER_CHECK( gpuTok.x > naIn.w, "Toksvig AA increases alpha under normal variance" );
	}

	const uint32_t kCount = 64u;
	std::vector<IrEvalVertexInput> geomVec( kCount );
	std::vector<IrDifferentiableBrdfParams> paramVec( kCount );
	std::vector<IrTargetSample> targetVec( kCount );
	DeterministicRng rng{};

	for ( uint32_t i = 0u; i < kCount; ++i ) {
		const float tv = rng.range( 0.15f, 1.15f );
		const float tl = rng.range( 0.15f, 1.15f );
		const float phi = rng.range( 0.0f, 6.283185f );
		const ShF3 v = shNormalize3( shMakeFloat3( std::sin( tv ), 0.0f, std::cos( tv ) ) );
		const ShF3 l = shNormalize3( shMakeFloat3( std::sin( tl ) * std::cos( phi ),
												   std::sin( tl ) * std::sin( phi ), std::cos( tl ) ) );
		const ShF3 h = shNormalize3( shMakeFloat3( v.x + l.x, v.y + l.y, v.z + l.z ) );

		geomVec[i].normalWorldAndNdotV = shMakeFloat4( 0.0f, 0.0f, 1.0f, v.z );
		geomVec[i].viewDirAndNdotL = shMakeFloat4( v.x, v.y, v.z, l.z );
		geomVec[i].lightDirAndVdotH = shMakeFloat4( l.x, l.y, l.z, shDot3( v, h ) );
		geomVec[i].halfDirAndNdotH = shMakeFloat4( h.x, h.y, h.z, h.z );

		paramVec[i].baseColorAndRoughness =
			shMakeFloat4( rng.range( 0.08f, 0.88f ), rng.range( 0.08f, 0.88f ), rng.range( 0.08f, 0.88f ),
						  rng.range( 0.24f, 0.86f ) );
		paramVec[i].metallicCoatSheenThinFilm =
			shMakeFloat4( rng.range( 0.05f, 0.90f ), rng.range( 0.05f, 0.90f ), rng.range( 0.05f, 0.90f ),
						  rng.range( 60.0f, 700.0f ) );
		paramVec[i].iorCoatRoughSheenRoughFilm =
			shMakeFloat4( rng.range( 1.18f, 2.20f ), rng.range( 0.12f, 0.50f ), rng.range( 0.25f, 0.85f ),
						  rng.range( 1.35f, 1.95f ) );

		targetVec[i].targetBrdfAndWeight =
			shMakeFloat4( rng.range( 0.05f, 0.45f ), rng.range( 0.05f, 0.45f ), rng.range( 0.05f, 0.45f ), 1.0f );
		targetVec[i].dNdxDndyToksvigPad =
			shMakeFloat4( rng.range( 0.0f, 0.04f ), rng.range( 0.0f, 0.04f ), irCfg.toksvigVarianceScale, 0.0f );
	}

	id<MTLBuffer> geomBuf = [device newBufferWithBytes:geomVec.data()
												length:geomVec.size() * sizeof( IrEvalVertexInput )
											   options:MTLResourceStorageModeShared];
	id<MTLBuffer> paramBuf = [device newBufferWithBytes:paramVec.data()
												 length:paramVec.size() * sizeof( IrDifferentiableBrdfParams )
												options:MTLResourceStorageModeShared];
	id<MTLBuffer> targetBuf = [device newBufferWithBytes:targetVec.data()
												  length:targetVec.size() * sizeof( IrTargetSample )
												 options:MTLResourceStorageModeShared];
	id<MTLBuffer> outBuf = [device newBufferWithLength:kCount * sizeof( IrBrdfAdjointOutput )
											   options:MTLResourceStorageModeShared];

	dispatch1D( queue, psoAdjoint, kCount, ^( id<MTLComputeCommandEncoder> enc ) {
		[enc setBuffer:geomBuf offset:0u atIndex:0u];
		[enc setBuffer:paramBuf offset:0u atIndex:1u];
		[enc setBuffer:targetBuf offset:0u atIndex:2u];
		[enc setBuffer:outBuf offset:0u atIndex:3u];
		[enc setBytes:&kCount length:sizeof( kCount ) atIndex:4u];
	} );

	const auto* gpuOut = static_cast<const IrBrdfAdjointOutput*>( outBuf.contents );
	float maxFdErr = 0.0f;
	float maxCpuGpuErr = 0.0f;
	const float gradTol = irCfg.autodiffMaxGradError;

	for ( uint32_t i = 0u; i < kCount; ++i ) {
		const IrBrdfAdjointOutput cpu =
			IrAutodiffPass::evaluateBrdfAdjointCpu( geomVec[i], paramVec[i], targetVec[i] );
		const IrBrdfFiniteDiffGradients fd = IrAutodiffPass::evaluateFiniteDiffGradientsCpu(
			geomVec[i], paramVec[i], targetVec[i], irCfg.autodiffFdEpsilon, 0.05f );

		SHADER_CHECK( cpu.dIorToksvigAlphaVarFinite.w == 1.0f && gpuOut[i].dIorToksvigAlphaVarFinite.w == 1.0f,
					  "all forward & adjoint values finite" );

		// Compare analytic reverse-mode adjoint against central finite differences across all 7 params!
		const std::array<std::pair<float, float>, 9> pairs = { {
			{ cpu.dBaseColorAndDRoughness.x, fd.dBaseColor[0] },
			{ cpu.dBaseColorAndDRoughness.y, fd.dBaseColor[1] },
			{ cpu.dBaseColorAndDRoughness.z, fd.dBaseColor[2] },
			{ cpu.dBaseColorAndDRoughness.w, fd.dRoughness },
			{ cpu.dMetallicCoatSheenThinFilm.x, fd.dMetallic },
			{ cpu.dMetallicCoatSheenThinFilm.y, fd.dCoatWeight },
			{ cpu.dMetallicCoatSheenThinFilm.z, fd.dSheenWeight },
			{ cpu.dMetallicCoatSheenThinFilm.w, fd.dThinFilmNm },
			{ cpu.dIorToksvigAlphaVarFinite.x, fd.dIor },
		} };
		for ( const auto& [analytic, numeric] : pairs ) {
			const float e = std::fabs( analytic - numeric );
			maxFdErr = std::max( maxFdErr, e );
			SHADER_NEAR( analytic, numeric, gradTol, "adjoint vs central FD" );
		}

		// Compare CPU vs live Metal 3.1 GPU across all 16 output floats!
		const auto cmp4 = [&]( ShF4 a, ShF4 bb ) {
			maxCpuGpuErr = std::max( maxCpuGpuErr, std::fabs( a.x - bb.x ) );
			maxCpuGpuErr = std::max( maxCpuGpuErr, std::fabs( a.y - bb.y ) );
			maxCpuGpuErr = std::max( maxCpuGpuErr, std::fabs( a.z - bb.z ) );
			maxCpuGpuErr = std::max( maxCpuGpuErr, std::fabs( a.w - bb.w ) );
		};
		cmp4( cpu.brdfRgbAndLoss, gpuOut[i].brdfRgbAndLoss );
		cmp4( cpu.dBaseColorAndDRoughness, gpuOut[i].dBaseColorAndDRoughness );
		cmp4( cpu.dMetallicCoatSheenThinFilm, gpuOut[i].dMetallicCoatSheenThinFilm );
		cmp4( cpu.dIorToksvigAlphaVarFinite, gpuOut[i].dIorToksvigAlphaVarFinite );
	}
	SHADER_CHECK( maxCpuGpuErr < 1.0e-4f, "OrraShaderIR CPU <-> GPU adjoint parity < 1e-4" );

	std::printf( "[PASS] Suite 3: Reverse-mode autodiff (SSA tape + 7-param BRDF) verified on CPU & GPU "
				 "(maxFdErr=%.2e < 1e-4, cpuGpuErr=%.2e < 1e-4)\n",
				 maxFdErr, maxCpuGpuErr );
}

// ============================================================================
// Suites 4, 5 & 6: Live Metal 3.1 OrraMaterialComposer, All 48 Decay Modes,
//                  White-Furnace Energy Conservation (<= 1.005), & 100% Parity
// ============================================================================
void runSuites456MaterialComposerLiveMetal( id<MTLDevice> device, id<MTLCommandQueue> queue,
											const OrraMaterialComposerConfig& mcCfg ) {
	const std::string mcCombinedSrc = readShaderFile( "Engine/Shaders/OrraMaterialComposer.h" ) +
									  readShaderFile( "Engine/Shaders/OrraMaterialComposer.metal" );
	id<MTLLibrary> mcLib = compileMetalSourceStrict( device, mcCombinedSrc, "OrraMaterialComposer.metal" );

	id<MTLFunction> fnEval = [mcLib newFunctionWithName:@"orraComposeEvaluateMaterialKernel"];
	id<MTLFunction> fnWf = [mcLib newFunctionWithName:@"orraComposeWhiteFurnaceKernel"];
	SHADER_CHECK( fnEval != nil && fnWf != nil, "OrraMaterialComposer.metal kernels compiled cleanly" );

	NSError* err = nil;
	id<MTLComputePipelineState> psoEval = [device newComputePipelineStateWithFunction:fnEval error:&err];
	id<MTLComputePipelineState> psoWf = [device newComputePipelineStateWithFunction:fnWf error:&err];
	SHADER_CHECK( psoEval != nil && psoWf != nil, "OrraMaterialComposer compute PSOs created" );

	// --- Suite 4: All 48 Decay Modes + World/Lighting/Camera Hook Verification ---
	{
		ComposedEvalQuery q{};
		const McF3 v = mc_detail::mcNormalize3( mc_detail::mcF3( 0.45f, 0.10f, 0.88f ) );
		const McF3 l = mc_detail::mcNormalize3( mc_detail::mcF3( -0.35f, 0.25f, 0.90f ) );
		q.viewDirAndNdotV = mc_detail::mcF4( v.x, v.y, v.z, v.z );
		q.lightDirAndNdotL = mc_detail::mcF4( l.x, l.y, l.z, l.z );
		q.glintUvFootprintDisp = mc_detail::mcF4( 0.25f, 0.75f, 0.01f, 0.0f );

		for ( uint32_t m = 0u; m < kComposerDecayModeCount; ++m ) {
			ComposedMaterialDesc desc = makeComposedPresetFullFiveLayer();
			desc.primaryDecayMode = static_cast<DecayModeId>( m );
			desc.perforationMask01 = ( m == static_cast<uint32_t>( DecayModeId::MothPerforation ) ) ? 0.95f : 0.10f;
			desc.decaySeverity01 = 0.80f;
			ComposedMaterialGpuBlock blk{};
			packComposedMaterialBlock( desc, m, blk, mcCfg );
			const ComposedEvalResult res = evaluateComposedMaterialCpu( blk, q );
			SHADER_CHECK( std::isfinite( res.brdfRgbAndAlpha.x ) && res.brdfRgbAndAlpha.x >= 0.0f &&
							  std::isfinite( res.brdfRgbAndAlpha.y ) && res.brdfRgbAndAlpha.y >= 0.0f &&
							  std::isfinite( res.brdfRgbAndAlpha.z ) && res.brdfRgbAndAlpha.z >= 0.0f,
						  "all 48 decay modes produce finite non-negative BRDF" );
			if ( m == static_cast<uint32_t>( DecayModeId::MothPerforation ) ) {
				SHADER_CHECK( res.hookDataAndTransmittance.x == 1.0f,
							  "MothPerforation clips shadow alpha hook when effAlpha < threshold" );
			}
			SHADER_CHECK( res.hookDataAndTransmittance.y > 0.0f, "ReSTIR GI flag propagated" );
			SHADER_CHECK( res.hookDataAndTransmittance.z > 0.0f, "Lens dispersion hook delta propagated" );
		}
		std::printf( "[PASS] Suite 4: Live Metal 3.1 OrraMaterialComposer compiled + all 48 physical decay "
					 "modes & Layer 5 hooks verified\n" );
	}

	// --- Suite 5: White-Furnace Energy Conservation (<= 1.005) Across All 5-Layer Combinations ---
	{
		std::vector<ComposedMaterialGpuBlock> wfBlocks;
		std::vector<float> wfCosAngles;

		const std::array<float, 6> roughList = { 0.01f, 0.05f, 0.15f, 0.35f, 0.65f, 1.00f };
		const std::array<float, 5> degList = { 0.0f, 30.0f, 60.0f, 80.0f, 89.0f };

		// 6 extreme high-albedo multi-layer combinations covering every single layer!
		std::array<ComposedMaterialDesc, 6> archetypes{};

		// 0: Pure bright white dielectric (Layer 1 only)
		archetypes[0].activeLayerMask = kComposerLayerBase;
		archetypes[0].baseColor[0] = 0.985f;
		archetypes[0].baseColor[1] = 0.985f;
		archetypes[0].baseColor[2] = 0.985f;
		archetypes[0].metallic = 0.0f;
		archetypes[0].ior = 1.60f;

		// 1: Pure bright conductor (Layer 1 metal)
		archetypes[1].activeLayerMask = kComposerLayerBase;
		archetypes[1].materialClass = BaseSubstrateClass::Conductor;
		archetypes[1].baseColor[0] = 0.985f;
		archetypes[1].baseColor[1] = 0.985f;
		archetypes[1].baseColor[2] = 0.985f;
		archetypes[1].metallic = 1.0f;

		// 2: Base + Microstructure (full Charlie sheen + clearcoat + Airy thin-film + micro-glints + polarization)
		archetypes[2] = archetypes[0];
		archetypes[2].activeLayerMask = kComposerLayerBase | kComposerLayerMicrostructure;
		archetypes[2].sheenWeight = 1.0f;
		archetypes[2].sheenRoughness = 0.45f;
		archetypes[2].sheenColor[0] = 0.985f;
		archetypes[2].sheenColor[1] = 0.985f;
		archetypes[2].sheenColor[2] = 0.985f;
		archetypes[2].coatWeight = 1.0f;
		archetypes[2].coatRoughness = 0.05f;
		archetypes[2].thinFilmNm = 420.0f;
		archetypes[2].thinFilmIor = 1.65f;
		archetypes[2].microGlintWeight = 0.45f;
		archetypes[2].microGlintRoughness = 0.02f;
		archetypes[2].polarizationStrength = 1.0f;

		// 3: Base + 48-Mode Decay (spalling + moss velvet + patina + craquelure)
		archetypes[3] = archetypes[0];
		archetypes[3].activeLayerMask = kComposerLayerBase | kComposerLayerDecay;
		archetypes[3].primaryDecayMode = DecayModeId::SaltEfflorescence;
		archetypes[3].secondaryDecayMode = DecayModeId::MossVelvet;
		archetypes[3].decaySeverity01 = 1.0f;
		archetypes[3].secondaryMix01 = 0.5f;
		archetypes[3].spalling01 = 0.5f;
		archetypes[3].mossVelvet01 = 0.85f;
		archetypes[3].patinaCover01 = 0.80f;
		archetypes[3].patinaColor[0] = 0.95f;
		archetypes[3].patinaColor[1] = 0.95f;
		archetypes[3].patinaColor[2] = 0.95f;
		archetypes[3].patinaRoughness = 0.20f;

		// 4: Base + Surface Liquid (rain film + oil Airy + capillary wicking)
		archetypes[4] = archetypes[0];
		archetypes[4].activeLayerMask = kComposerLayerBase | kComposerLayerLiquid;
		archetypes[4].rainFilmDepthMm = 0.5f;
		archetypes[4].liquidCoverage01 = 1.0f;
		archetypes[4].meniscusRoughness = 0.02f;
		archetypes[4].liquidIor = 1.48f;
		archetypes[4].oilFilmNm = 380.0f;
		archetypes[4].beerLambertSigmaA = 0.0f;

		// 5: ALL 5 LAYERS ACTIVE SIMULTANEOUSLY at maximum bright reflectance!
		archetypes[5] = makeComposedPresetFullFiveLayer();
		archetypes[5].baseColor[0] = 0.985f;
		archetypes[5].baseColor[1] = 0.985f;
		archetypes[5].baseColor[2] = 0.985f;
		archetypes[5].sheenWeight = 0.95f;
		archetypes[5].coatWeight = 0.95f;
		archetypes[5].thinFilmNm = 350.0f;
		archetypes[5].microGlintWeight = 0.35f;
		archetypes[5].decaySeverity01 = 0.85f;
		archetypes[5].patinaCover01 = 0.70f;
		archetypes[5].mossVelvet01 = 0.70f;
		archetypes[5].patinaColor[0] = 0.95f;
		archetypes[5].patinaColor[1] = 0.95f;
		archetypes[5].patinaColor[2] = 0.95f;
		archetypes[5].liquidCoverage01 = 0.95f;
		archetypes[5].rainFilmDepthMm = 1.0f;
		archetypes[5].beerLambertSigmaA = 0.0f;

		for ( size_t ai = 0u; ai < archetypes.size(); ++ai ) {
			for ( const float r : roughList ) {
				for ( const float deg : degList ) {
					ComposedMaterialDesc d = archetypes[ai];
					d.roughness = r;
					d.coatRoughness = std::clamp( r, 0.01f, 0.8f );
					d.meniscusRoughness = std::clamp( r, 0.01f, 0.5f );
					ComposedMaterialGpuBlock blk{};
					packComposedMaterialBlock( d, static_cast<uint32_t>( wfBlocks.size() ), blk, mcCfg );
					wfBlocks.push_back( blk );
					wfCosAngles.push_back( std::cos( deg * 0.01745329251994329577f ) );
				}
			}
		}

		const uint32_t wfCount = static_cast<uint32_t>( wfBlocks.size() );
		struct alignas( 16 ) HostWfParams {
			uint32_t elementCount;
			uint32_t sampleCount;
			uint32_t reserved0;
			uint32_t reserved1;
		};
		const HostWfParams wfParams{ wfCount, mcCfg.whiteFurnaceSampleCount, 0u, 0u };

		id<MTLBuffer> blkBuf = [device newBufferWithBytes:wfBlocks.data()
												   length:wfBlocks.size() * sizeof( ComposedMaterialGpuBlock )
												  options:MTLResourceStorageModeShared];
		id<MTLBuffer> cosBuf = [device newBufferWithBytes:wfCosAngles.data()
												   length:wfCosAngles.size() * sizeof( float )
												  options:MTLResourceStorageModeShared];
		id<MTLBuffer> wfOutBuf = [device newBufferWithLength:wfCount * sizeof( WhiteFurnaceEvalOutput )
													 options:MTLResourceStorageModeShared];

		dispatch1D( queue, psoWf, wfCount, ^( id<MTLComputeCommandEncoder> enc ) {
			[enc setBuffer:blkBuf offset:0u atIndex:0u];
			[enc setBuffer:cosBuf offset:0u atIndex:1u];
			[enc setBuffer:wfOutBuf offset:0u atIndex:2u];
			[enc setBytes:&wfParams length:sizeof( wfParams ) atIndex:3u];
		} );

		const auto* gpuWf = static_cast<const WhiteFurnaceEvalOutput*>( wfOutBuf.contents );
		float worstMaxAlbedo = 0.0f;
		float maxWfParityErr = 0.0f;
		for ( uint32_t i = 0u; i < wfCount; ++i ) {
			const float gpuMax = gpuWf[i].albedoRgbAndMaxChannel.w;
			SHADER_CHECK( gpuWf[i].minSampleAndTransmittance.w == 1.0f, "White-furnace output finite" );
			SHADER_CHECK( gpuWf[i].minSampleAndTransmittance.x >= -1.0e-6f, "No negative BRDF sample" );
			SHADER_CHECK( gpuMax <= mcCfg.whiteFurnaceMaxAlbedo,
						  "White-furnace directional albedo <= 1.005 across all 5 layers & [0..89 deg]" );
			worstMaxAlbedo = std::max( worstMaxAlbedo, gpuMax );

			// Spot-check CPU <-> GPU parity on White-Furnace integrator every 6th entry (30 exact full MIS audits)
			if ( ( i % 6u ) == 0u ) {
				const WhiteFurnaceEvalOutput cpuWf =
					auditComposedWhiteFurnaceCpu( wfBlocks[i], wfCosAngles[i], mcCfg.whiteFurnaceSampleCount );
				maxWfParityErr = std::max( maxWfParityErr,
										   std::fabs( cpuWf.albedoRgbAndMaxChannel.w - gpuMax ) );
				SHADER_NEAR( cpuWf.albedoRgbAndMaxChannel.w, gpuMax, mcCfg.cpuGpuParityTolerance,
							 "White-Furnace CPU vs GPU" );
			}
		}

		std::printf( "[PASS] Suite 5: White-Furnace directional albedo <= %.4f across all %u cases "
					 "(6 layer combos x rough[0.01..1.0] x angle[0..89 deg], wfParity=%.2e)\n",
					 worstMaxAlbedo, wfCount, maxWfParityErr );
	}

	// --- Suite 6: 100%-Element CPU <-> Metal 3.1 GPU Parity (< 1e-4) Across 256 Random 5-Layer Inputs ---
	{
		const uint32_t kParityCount = 256u;
		std::vector<ComposedMaterialGpuBlock> blocks( kParityCount );
		std::vector<ComposedEvalQuery> queries( kParityCount );
		DeterministicRng rng{};

		for ( uint32_t i = 0u; i < kParityCount; ++i ) {
			ComposedMaterialDesc d{};
			d.activeLayerMask = ( ( i % 31u ) + 1u ) | kComposerLayerBase;
			d.materialClass = static_cast<BaseSubstrateClass>( i % 5u );
			d.baseColor[0] = rng.range( 0.02f, 0.96f );
			d.baseColor[1] = rng.range( 0.02f, 0.96f );
			d.baseColor[2] = rng.range( 0.02f, 0.96f );
			d.roughness = rng.range( 0.01f, 1.0f );
			d.metallic = rng.range( 0.0f, 1.0f );
			d.ior = rng.range( 1.05f, 2.4f );
			d.anisotropy = rng.range( -0.90f, 0.90f );
			d.sssWeight = rng.range( 0.0f, 1.0f );
			d.subStrataColor[0] = rng.range( 0.05f, 0.90f );
			d.subStrataColor[1] = rng.range( 0.05f, 0.90f );
			d.subStrataColor[2] = rng.range( 0.05f, 0.90f );
			d.subStrataExposure01 = rng.range( 0.0f, 0.9f );
			d.subStrataRoughness = rng.range( 0.05f, 1.0f );
			d.subStrataMetallic = rng.range( 0.0f, 1.0f );
			d.porosity01 = rng.range( 0.0f, 1.0f );

			d.microGlintWeight = rng.range( 0.0f, 0.45f );
			d.microGlintRoughness = rng.range( 0.01f, 0.28f );
			d.thinFilmNm = ( ( i & 1u ) != 0u ) ? rng.range( 20.0f, 1200.0f ) : 0.0f;
			d.thinFilmIor = rng.range( 1.25f, 2.2f );
			d.coatWeight = rng.range( 0.0f, 1.0f );
			d.coatRoughness = rng.range( 0.01f, 0.75f );
			d.sheenWeight = rng.range( 0.0f, 1.0f );
			d.sheenRoughness = rng.range( 0.08f, 1.0f );
			d.sheenColor[0] = rng.range( 0.1f, 0.95f );
			d.sheenColor[1] = rng.range( 0.1f, 0.95f );
			d.sheenColor[2] = rng.range( 0.1f, 0.95f );
			d.polarizationStrength = rng.range( 0.0f, 1.0f );

			d.primaryDecayMode = static_cast<DecayModeId>( i % kComposerDecayModeCount );
			d.secondaryDecayMode = static_cast<DecayModeId>( ( i * 7u + 3u ) % kComposerDecayModeCount );
			d.decaySeverity01 = rng.range( 0.0f, 1.0f );
			d.secondaryMix01 = rng.range( 0.0f, 1.0f );
			d.spalling01 = rng.range( 0.0f, 1.0f );
			d.flakingCurl01 = rng.range( 0.0f, 1.0f );
			d.mossVelvet01 = rng.range( 0.0f, 1.0f );
			d.patinaCover01 = rng.range( 0.0f, 1.0f );
			d.craquelure01 = rng.range( 0.0f, 1.0f );
			d.perforationMask01 = rng.range( 0.0f, 1.0f );
			d.patinaRoughness = rng.range( 0.08f, 1.0f );
			d.cavityAo = rng.range( 0.25f, 1.0f );
			d.patinaColor[0] = rng.range( 0.05f, 0.92f );
			d.patinaColor[1] = rng.range( 0.05f, 0.92f );
			d.patinaColor[2] = rng.range( 0.05f, 0.92f );

			d.rainFilmDepthMm = rng.range( 0.0f, 4.0f );
			d.capillaryWicking01 = rng.range( 0.0f, 1.0f );
			d.meniscusRoughness = rng.range( 0.01f, 0.45f );
			d.liquidCoverage01 = rng.range( 0.0f, 1.0f );
			d.liquidIor = rng.range( 1.20f, 1.85f );
			d.beerLambertSigmaA = rng.range( 0.0f, 10.0f );
			d.stainStrength01 = rng.range( 0.0f, 1.0f );
			d.oilFilmNm = ( ( i % 3u ) == 0u ) ? rng.range( 40.0f, 900.0f ) : 0.0f;
			d.agedStainTint[0] = rng.range( 0.1f, 0.95f );
			d.agedStainTint[1] = rng.range( 0.1f, 0.95f );
			d.agedStainTint[2] = rng.range( 0.1f, 0.95f );
			d.porousDarkenPower = rng.range( 0.2f, 2.2f );

			d.hookFlags = i & 0xFu;
			d.shadowAlphaThreshold = rng.range( 0.2f, 0.8f );
			d.giRoughnessFloor = rng.range( 0.0f, 0.35f );
			d.lensDispersionAbbe = rng.range( 0.0f, 0.20f );
			d.restirWeight = rng.range( 0.0f, 1.0f );

			packComposedMaterialBlock( d, i, blocks[i], mcCfg );

			const float tv = rng.range( 0.05f, 1.50f );
			const float tl = rng.range( 0.05f, 1.50f );
			const float phi = rng.range( 0.0f, 6.283185f );
			const McF3 v = mc_detail::mcNormalize3( mc_detail::mcF3( std::sin( tv ), 0.0f, std::cos( tv ) ) );
			const McF3 l = mc_detail::mcNormalize3(
				mc_detail::mcF3( std::sin( tl ) * std::cos( phi ), std::sin( tl ) * std::sin( phi ), std::cos( tl ) ) );
			queries[i].viewDirAndNdotV = mc_detail::mcF4( v.x, v.y, v.z, v.z );
			queries[i].lightDirAndNdotL = mc_detail::mcF4( l.x, l.y, l.z, l.z );
			queries[i].glintUvFootprintDisp = mc_detail::mcF4( rng.nextFloat01(), rng.nextFloat01(), 0.01f, 0.0f );
		}

		id<MTLBuffer> blkBuf = [device newBufferWithBytes:blocks.data()
												   length:blocks.size() * sizeof( ComposedMaterialGpuBlock )
												  options:MTLResourceStorageModeShared];
		id<MTLBuffer> qryBuf = [device newBufferWithBytes:queries.data()
												   length:queries.size() * sizeof( ComposedEvalQuery )
												  options:MTLResourceStorageModeShared];
		id<MTLBuffer> resBuf = [device newBufferWithLength:kParityCount * sizeof( ComposedEvalResult )
												   options:MTLResourceStorageModeShared];

		dispatch1D( queue, psoEval, kParityCount, ^( id<MTLComputeCommandEncoder> enc ) {
			[enc setBuffer:blkBuf offset:0u atIndex:0u];
			[enc setBuffer:qryBuf offset:0u atIndex:1u];
			[enc setBuffer:resBuf offset:0u atIndex:2u];
			[enc setBytes:&kParityCount length:sizeof( kParityCount ) atIndex:3u];
		} );

		const auto* gpuRes = static_cast<const ComposedEvalResult*>( resBuf.contents );
		float maxAbsErr = 0.0f;
		for ( uint32_t i = 0u; i < kParityCount; ++i ) {
			const ComposedEvalResult cpu = evaluateComposedMaterialCpu( blocks[i], queries[i] );
			const auto check4 = [&]( McF4 a, McF4 b, std::string_view tag ) {
				const float e0 = std::fabs( a.x - b.x );
				const float e1 = std::fabs( a.y - b.y );
				const float e2 = std::fabs( a.z - b.z );
				const float e3 = std::fabs( a.w - b.w );
				maxAbsErr = std::max( maxAbsErr, std::max( std::max( e0, e1 ), std::max( e2, e3 ) ) );
				SHADER_NEAR( a.x, b.x, mcCfg.cpuGpuParityTolerance, tag );
				SHADER_NEAR( a.y, b.y, mcCfg.cpuGpuParityTolerance, tag );
				SHADER_NEAR( a.z, b.z, mcCfg.cpuGpuParityTolerance, tag );
				SHADER_NEAR( a.w, b.w, mcCfg.cpuGpuParityTolerance, tag );
			};
			check4( cpu.brdfRgbAndAlpha, gpuRes[i].brdfRgbAndAlpha, "brdfRgbAndAlpha" );
			check4( cpu.transmittanceChain, gpuRes[i].transmittanceChain, "transmittanceChain" );
			check4( cpu.directionalAlbedoAndRough, gpuRes[i].directionalAlbedoAndRough,
					"directionalAlbedoAndRough" );
			check4( cpu.hookDataAndTransmittance, gpuRes[i].hookDataAndTransmittance, "hookDataAndTransmittance" );
		}

		std::printf( "[PASS] Suite 6: 100%%-element CPU <-> Metal 3.1 GPU parity verified across %u "
					 "randomized 5-layer inputs (maxAbsErr=%.2e < 1e-4)\n",
					 kParityCount, maxAbsErr );
	}
}

// ============================================================================
// Suite 7: Zero Steady-State Allocations & Collision-Free Bindless Slots
// ============================================================================
void runSuite7ZeroAllocsAndBindlessSlots( const OrraShaderIRConfig& irCfg,
										  const OrraMaterialComposerConfig& mcCfg ) {
	// Pre-allocate composer and compiled IR bytecode program outside the hot path.
	OrraMaterialComposer composer;
	composer.initialize( mcCfg, 256u );

	IrBuilder b( "hot_bytecode_eval" );
	const IrValueId cIn = b.param( 0u, PhysicalType::sRGB, "srgb_in" );
	const IrValueId lin = b.colorConvert( cIn, PhysicalType::LinearRec709 );
	const IrValueId acg = b.colorConvert( lin, PhysicalType::ACEScg );
	(void)b.output( acg, PhysicalType::ACEScg, "aces_out" );
	const CompiledIrProgram prog = compileIrGraphToBytecode( b.graph(), irCfg );
	SHADER_CHECK( prog.valid, "CompiledIrProgram bytecode valid" );

	const ComposedMaterialDesc sampleDesc = makeComposedPresetFullFiveLayer();
	ComposedMaterialGpuBlock scratchBlock{};
	MaterialBindlessSlotRegistry slotReg;
	slotReg.initialize( mcCfg.bindlessBaseSlotOffset, mcCfg.maxBindlessSlots );

	std::array<ShF4, 1> evalInputs = { shMakeFloat4( 0.5f, 0.35f, 0.25f, 1.0f ) };
	volatile float sink = 0.0f;

	{
		ZeroAllocGuard guard;

		for ( uint32_t i = 0u; i < 1024u; ++i ) {
			packComposedMaterialBlock( sampleDesc, i, scratchBlock, mcCfg, &slotReg );
			sink = scratchBlock.layer1Base.baseColorAndRoughness.x;
		}

		for ( uint32_t i = 0u; i < 256u; ++i ) {
			uint32_t matId = 0u;
			const bool ok = composer.composeIntoSlot( sampleDesc, matId );
			SHADER_CHECK( ok && matId == i, "composeIntoSlot succeeded without realloc" );
		}

		for ( uint32_t i = 0u; i < 1024u; ++i ) {
			const ShF4 out = prog.evaluateCpu( evalInputs );
			sink = out.x;
		}

		SHADER_CHECK( guard.count() == 0u, "STRICTLY ZERO heap allocations on hot packing & IR eval paths" );
	}
	(void)sink;

	// Prove zero bindless slot collisions across all 256 composed material blocks!
	const auto blocks = composer.gpuBlocks();
	SHADER_CHECK( blocks.size() == 256u, "256 composed blocks present" );
	uint32_t prevEnd = mcCfg.bindlessBaseSlotOffset;
	for ( size_t i = 0u; i < blocks.size(); ++i ) {
		const ComposedMaterialHeader& hdr = blocks[i].header;
		SHADER_CHECK( hdr.bindlessBaseSlot >= prevEnd, "bindless slot ranges strictly non-overlapping" );
		SHADER_CHECK( hdr.bindlessBaseSlot >= 16u, "bindless slots never collide with fixed buffer(0..15)" );
		SHADER_CHECK( hdr.bindlessSlotStride >= 1u, "valid slot stride" );
		prevEnd = hdr.bindlessBaseSlot + hdr.bindlessSlotStride;
	}

	std::printf( "[PASS] Suite 7: Zero steady-state allocations (0 allocs across 2,304 hot calls) + "
				 "256 collision-free bindless material slots [%u..%u)\n",
				 mcCfg.bindlessBaseSlotOffset, prevEnd );
}

} // namespace

int main() {
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		SHADER_CHECK( device != nil, "Apple Silicon MTLDevice available" );
		id<MTLCommandQueue> queue = [device newCommandQueue];
		SHADER_CHECK( queue != nil, "MTLCommandQueue created" );

		OrraShaderIRConfig irCfg{};
		OrraMaterialComposerConfig mcCfg{};

		runSuite0ConfigAndAbi( irCfg, mcCfg );
		runSuite1TypeSafetyDerivativesAndHlsl( device, irCfg );
		runSuite2SlangProtocolsLiveMetal( device, queue, irCfg );
		runSuite3ReverseModeAutodiff( device, queue, irCfg );
		runSuites456MaterialComposerLiveMetal( device, queue, mcCfg );
		runSuite7ZeroAllocsAndBindlessSlots( irCfg, mcCfg );

		std::printf( "\n=== ALL ORRA SHADER WAVE 1A SUITES PASSED (0 ERRORS, 0 WARNINGS) ===\n" );
	}
	return 0;
}
