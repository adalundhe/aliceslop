// Verification suite for OrraMetal Non-Humanoid Creature Rigging, Procedural Gait Solvers,
// Stylized Animation Modifiers, FP16 VAT Crowd Sampler, and Procedural Secondary Dynamics:
//   - OrraMetal/Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.h
//   - OrraMetal/Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp
//   - OrraMetal/Engine/Config/Rigging/Creatures/non_humanoid_rigging_and_anim_config.json

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/Rigging/Creatures/NonHumanoidRiggingAndAnim.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <span>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gAllocCount{ 0ull };

void* trackedAlloc( std::size_t size, std::size_t alignment ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) ) {
		gAllocCount.fetch_add( 1ull, std::memory_order_relaxed );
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
	ScopedZeroAllocProbe() noexcept {
		gAllocCount.store( 0ull, std::memory_order_release );
		gTrackAllocs.store( true, std::memory_order_release );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_release ); }

	[[nodiscard]] uint64_t allocations() const noexcept {
		return gAllocCount.load( std::memory_order_acquire );
	}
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
using namespace engine::rigging::creatures;

int gFailures = 0;

#define CHECK( cond )                                                                                          \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> " << #cond << "\n";                  \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

#define CHECK_NEAR( a, b, eps )                                                                                \
	do {                                                                                                       \
		const double _a = static_cast<double>( a );                                                            \
		const double _b = static_cast<double>( b );                                                            \
		const double _e = static_cast<double>( eps );                                                          \
		if ( !std::isfinite( _a ) || !std::isfinite( _b ) || std::fabs( _a - _b ) > _e ) {                     \
			std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> |" << _a << " - " << _b << "| > "    \
					  << _e << " (" << #a << " vs " << #b << ")\n";                                            \
			++gFailures;                                                                                       \
		}                                                                                                      \
	} while ( 0 )

bool isFinite3( simd_float3 v ) noexcept {
	return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z );
}

float circularDist01( float a, float b ) noexcept {
	float d = std::fabs( a - b );
	return std::min( d, 1.0f - d );
}

// Suite 0: Mirrored Config, Negative Overrides, Opt-In Zero-Cost & Live Metal 3.1 ABI/VAT Parity.
NonHumanoidRiggingAndAnimConfig testConfigAndMetalAbi() {
	static_assert( sizeof( VatTexelFp16 ) == 16u );
	static_assert( sizeof( VatClipHeaderGpu ) == 64u );
	static_assert( sizeof( VatCrowdInstanceGpu ) == 48u );
	static_assert( sizeof( VatSampledVertex ) == 32u );
	static_assert( sizeof( SecondaryColliderGpu ) == 32u );

	ConfigRegistry reg;
	auto loaded = NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( reg );
	CHECK( bool( loaded ) );
	NonHumanoidRiggingAndAnimConfig cfg = loaded ? *loaded.value() : NonHumanoidRiggingAndAnimConfig{};

	CHECK_NEAR( cfg.quadWalkToTrotFroude, 0.45f, 1.0e-5f );
	CHECK_NEAR( cfg.quadTrotToCanterFroude, 1.25f, 1.0e-5f );
	CHECK_NEAR( cfg.quadCanterToGallopFroude, 2.05f, 1.0e-5f );
	CHECK_NEAR( cfg.arthropodTripodDutyFactor, 0.58f, 1.0e-5f );
	CHECK_NEAR( cfg.serpentAnisotropicFrictionRatio, 6.0f, 1.0e-5f );
	CHECK( cfg.steppedDefaultHoldFrames == 2u );
	CHECK( cfg.enableQuadrupedSolver && cfg.enableArthropodSolver && cfg.enableSerpentineSolver &&
		   cfg.enableAvianWingSolver && cfg.enableTentacleAndCentaurSolver && cfg.enableStylizedModifiers &&
		   cfg.enableVatCrowdSampler && cfg.enableSecondaryDynamics );

	// Valid programmatic partial override.
	{
		ConfigRegistry ovReg;
		ovReg.setEngineOverrideJson( "Rigging/Creatures/NonHumanoidRiggingAndAnim",
									 R"({"stepped_default_hold_frames":3,"enable_avian_wing_solver":false})" );
		auto ov = NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( ovReg );
		CHECK( bool( ov ) );
		if ( ov ) {
			CHECK( ov.value()->steppedDefaultHoldFrames == 3u );
			CHECK( !ov.value()->enableAvianWingSolver );
			CHECK( ov.value()->enableQuadrupedSolver );
		}
	}

	// Negative override 1: unknown key rejected loudly.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Rigging/Creatures/NonHumanoidRiggingAndAnim",
									  R"({"unexpected_typo_knob":42})" );
		auto res = NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( badReg );
		CHECK( !res && res.error().code == ConfigErrorCode::UnknownKey );
	}

	// Negative override 2: schema_version mismatch rejected loudly.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Rigging/Creatures/NonHumanoidRiggingAndAnim",
									  R"({"schema_version":2})" );
		auto res = NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( badReg );
		CHECK( !res && res.error().code == ConfigErrorCode::SchemaVersionMismatch );
	}

	// Negative override 3: duty factor out of range rejected loudly.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Rigging/Creatures/NonHumanoidRiggingAndAnim",
									  R"({"arthropod_tripod_duty_factor":0.25})" );
		auto res = NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( badReg );
		CHECK( !res && res.error().code == ConfigErrorCode::RangeViolation );
	}

	// Negative override 4: non-monotonic quadruped Froude thresholds rejected loudly.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Rigging/Creatures/NonHumanoidRiggingAndAnim",
									  R"({"quad_walk_to_trot_froude":1.5,"quad_trot_to_canter_froude":1.2})" );
		auto res = NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( badReg );
		CHECK( !res && res.error().code == ConfigErrorCode::RangeViolation );
	}

	// Negative override 5: wrong JSON type rejected loudly.
	{
		ConfigRegistry badReg;
		badReg.setEngineOverrideJson( "Rigging/Creatures/NonHumanoidRiggingAndAnim",
									  R"({"enable_quadruped_solver":"enabled"})" );
		auto res = NonHumanoidRiggingAndAnimConfig::loadDefaultConfig( badReg );
		CHECK( !res && res.error().code == ConfigErrorCode::TypeMismatch );
	}

	// Opt-in zero-cost toggles: disabling every feature produces clean no-ops.
	{
		NonHumanoidRiggingAndAnimConfig disabled = cfg;
		disabled.enableQuadrupedSolver = false;
		disabled.enableArthropodSolver = false;
		disabled.enableSerpentineSolver = false;
		disabled.enableAvianWingSolver = false;
		disabled.enableTentacleAndCentaurSolver = false;
		disabled.enableStylizedModifiers = false;
		disabled.enableVatCrowdSampler = false;
		disabled.enableSecondaryDynamics = false;

		const DigitigradeIkResult ikOff = solveDigitigrade3BoneIk( DigitigradeIkInput{}, disabled );
		CHECK( !ikOff.solved );
		const AvianWingPose wingOff = evaluateAvianWingRig( AvianWingInput{}, disabled );
		CHECK( !wingOff.valid );
		const SquashStretchResult ssOff = computeVolumePreservingSquashStretch( 2.0f, 2u, disabled );
		CHECK_NEAR( ssOff.scale.x, 1.0f, 1.0e-6f );
		CHECK_NEAR( ssOff.scale.y, 1.0f, 1.0e-6f );
		CHECK_NEAR( ssOff.scale.z, 1.0f, 1.0e-6f );
		const SteppedTimeResult stOff =
			evaluateSteppedTime( 0.055f, 1.0f, true, 2u, kSteppedCurveHold, disabled );
		CHECK_NEAR( stOff.quantizedTimeSec, 0.055f, 1.0e-6f );
	}

	// Live Metal 3.1 GPU ABI & FP16 VAT decode parity check.
	@autoreleasepool {
		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CHECK( device != nil );
		if ( device != nil ) {
			const auto root = engine::core::detail::discoverConfigRoot( {} );
			const auto headerPath = root / "Engine" / "Rigging" / "Creatures" / "NonHumanoidRiggingAndAnim.h";
			std::ifstream ifs( headerPath );
			CHECK( ifs.good() );
			std::ostringstream src;
			std::string line;
			while ( std::getline( ifs, line ) ) {
				if ( line.find( "#pragma once" ) != std::string::npos ) {
					continue;
				}
				src << line << "\n";
			}
			src << R"METAL(
kernel void verifyNonHumanoidAbiAndVat(
	device uint32_t* outSizes [[buffer(0)]],
	const device engine::rigging::creatures::VatClipHeaderGpu* headers [[buffer(1)]],
	const device engine::rigging::creatures::VatTexelFp16* texels [[buffer(2)]],
	constant uint32_t& texelCount [[buffer(3)]],
	device engine::rigging::creatures::VatSampledVertex* outVerts [[buffer(4)]],
	uint tid [[thread_position_in_grid]] ) {
	using namespace engine::rigging::creatures;
	if ( tid == 0u ) {
		outSizes[0] = static_cast<uint32_t>( sizeof( VatTexelFp16 ) );
		outSizes[1] = static_cast<uint32_t>( sizeof( VatClipHeaderGpu ) );
		outSizes[2] = static_cast<uint32_t>( sizeof( VatCrowdInstanceGpu ) );
		outSizes[3] = static_cast<uint32_t>( sizeof( VatSampledVertex ) );
		outSizes[4] = static_cast<uint32_t>( sizeof( SecondaryColliderGpu ) );
	}
	if ( tid < 4u ) {
		const float sampleTime = 0.05f + 0.07f * static_cast<float>( tid );
		outVerts[tid] = sampleVatClipAtTime( headers[0], texels, texelCount, tid, sampleTime, true );
	}
}
)METAL";

			MTLCompileOptions* opts = [[MTLCompileOptions alloc] init];
			opts.languageVersion = MTLLanguageVersion3_1;
			opts.mathMode = MTLMathModeSafe;
			opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
			NSError* err = nil;
			id<MTLLibrary> lib = [device newLibraryWithSource:[NSString stringWithUTF8String:src.str().c_str()]
													  options:opts
														error:&err];
			CHECK( lib != nil );
			if ( lib == nil && err != nil ) {
				std::cerr << "[FAIL] Metal 3.1 compile error: " << err.localizedDescription.UTF8String << "\n";
			}
			if ( lib != nil ) {
				id<MTLFunction> fn = [lib newFunctionWithName:@"verifyNonHumanoidAbiAndVat"];
				CHECK( fn != nil );
				id<MTLComputePipelineState> pso = [device newComputePipelineStateWithFunction:fn error:&err];
				CHECK( pso != nil );
				if ( pso != nil ) {
					VatCrowdAtlas atlas;
					constexpr uint32_t kFrames = 8u;
					constexpr uint32_t kVerts = 4u;
					std::vector<simd_float3> pos( kFrames * kVerts );
					std::vector<simd_float3> nrm( kFrames * kVerts );
					for ( uint32_t f = 0u; f < kFrames; ++f ) {
						const float ph = static_cast<float>( f ) / static_cast<float>( kFrames );
						for ( uint32_t v = 0u; v < kVerts; ++v ) {
							const float angle = kCreatureTwoPi * ( ph + 0.25f * static_cast<float>( v ) );
							pos[f * kVerts + v] =
								simd_float3{ 0.5f * std::cos( angle ), 0.4f * std::sin( angle ),
											 0.2f * static_cast<float>( v ) + 0.1f * std::sin( angle ) };
							nrm[f * kVerts + v] = engine::rigging::creatures::detail::safeNormalize(
								simd_float3{ std::cos( angle ), std::sin( angle ), 0.5f },
								simd_float3{ 0.0f, 0.0f, 1.0f } );
						}
					}
					const uint32_t clipIdx =
						bakeVatClip( atlas, 7u, kFrames, kVerts, 30.0f, true, pos, nrm, cfg );
					CHECK( clipIdx == 0u );

					id<MTLBuffer> sizesBuf = [device newBufferWithLength:sizeof( uint32_t ) * 8u
																 options:MTLResourceStorageModeShared];
					id<MTLBuffer> hdrBuf = [device newBufferWithBytes:atlas.clips.data()
															   length:sizeof( VatClipHeaderGpu )
															  options:MTLResourceStorageModeShared];
					id<MTLBuffer> texBuf =
						[device newBufferWithBytes:atlas.texels.data()
											length:sizeof( VatTexelFp16 ) * atlas.texels.size()
										   options:MTLResourceStorageModeShared];
					const uint32_t texCount = static_cast<uint32_t>( atlas.texels.size() );
					id<MTLBuffer> cntBuf = [device newBufferWithBytes:&texCount
															   length:sizeof( uint32_t )
															  options:MTLResourceStorageModeShared];
					id<MTLBuffer> outBuf = [device newBufferWithLength:sizeof( VatSampledVertex ) * 4u
															   options:MTLResourceStorageModeShared];

					id<MTLCommandQueue> q = [device newCommandQueue];
					id<MTLCommandBuffer> cb = [q commandBuffer];
					id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
					[enc setComputePipelineState:pso];
					[enc setBuffer:sizesBuf offset:0 atIndex:0];
					[enc setBuffer:hdrBuf offset:0 atIndex:1];
					[enc setBuffer:texBuf offset:0 atIndex:2];
					[enc setBuffer:cntBuf offset:0 atIndex:3];
					[enc setBuffer:outBuf offset:0 atIndex:4];
					[enc dispatchThreads:MTLSizeMake( 4u, 1u, 1u )
						threadsPerThreadgroup:MTLSizeMake( 4u, 1u, 1u )];
					[enc endEncoding];
					[cb commit];
					[cb waitUntilCompleted];

					const auto* gpuSizes = static_cast<const uint32_t*>( [sizesBuf contents] );
					CHECK( gpuSizes[0] == sizeof( VatTexelFp16 ) );
					CHECK( gpuSizes[1] == sizeof( VatClipHeaderGpu ) );
					CHECK( gpuSizes[2] == sizeof( VatCrowdInstanceGpu ) );
					CHECK( gpuSizes[3] == sizeof( VatSampledVertex ) );
					CHECK( gpuSizes[4] == sizeof( SecondaryColliderGpu ) );

					const auto* gpuVerts = static_cast<const VatSampledVertex*>( [outBuf contents] );
					VatCrowdSampler sampler( atlas );
					for ( uint32_t v = 0u; v < 4u; ++v ) {
						const float sampleTime = 0.05f + 0.07f * static_cast<float>( v );
						const VatSampledVertex cpuV = sampler.sampleVertex( 0u, v, sampleTime, true, cfg );
						CHECK_NEAR( gpuVerts[v].valid, 1.0f, 1.0e-5f );
						CHECK_NEAR( gpuVerts[v].posX, cpuV.posX, 1.0e-4f );
						CHECK_NEAR( gpuVerts[v].posY, cpuV.posY, 1.0e-4f );
						CHECK_NEAR( gpuVerts[v].posZ, cpuV.posZ, 1.0e-4f );
						CHECK_NEAR( gpuVerts[v].normX, cpuV.normX, 1.0e-4f );
						CHECK_NEAR( gpuVerts[v].normY, cpuV.normY, 1.0e-4f );
						CHECK_NEAR( gpuVerts[v].normZ, cpuV.normZ, 1.0e-4f );
					}
				}
			}
		}
	}

	return cfg;
}

// Suite 1: Quadruped Continuous Walk->Trot->Canter->Gallop, Spine Flex, Terrain Pitch/Roll & 3-Bone IK.
void testQuadrupedAndDigitigradeIk( const NonHumanoidRiggingAndAnimConfig& cfg ) {
	// 1a. Analytical 3-bone digitigrade IK accuracy (< 1e-4 m) across 64 reachable targets.
	float maxIkErrM = 0.0f;
	float maxBoneErrM = 0.0f;
	for ( uint32_t i = 0u; i < 64u; ++i ) {
		const float frac = static_cast<float>( i ) / 63.0f;
		const float dx = -0.25f + 0.50f * frac;
		const float dy = -0.15f + 0.30f * std::sin( 3.0f * frac );
		const float dz = -0.78f + 0.45f * std::cos( 2.0f * frac ) * 0.5f;

		DigitigradeIkInput in{};
		in.hipPos = simd_float3{ 0.0f, 0.0f, 0.90f };
		in.targetPos = in.hipPos + simd_float3{ dx, dy, dz };
		in.poleForwardHint = simd_float3{ 1.0f, 0.0f, 0.0f };
		in.femurLenM = 0.36f;
		in.tibiaLenM = 0.38f;
		in.metatarsalLenM = 0.24f;

		const DigitigradeIkResult res = solveDigitigrade3BoneIk( in, cfg );
		CHECK( res.solved );
		CHECK( res.reachable );
		CHECK( res.endEffectorErrorM < 1.0e-4f );
		CHECK( res.maxBoneLengthErrorM < 1.0e-4f );
		maxIkErrM = std::max( maxIkErrM, res.endEffectorErrorM );
		maxBoneErrM = std::max( maxBoneErrM, res.maxBoneLengthErrorM );
	}

	// Verify exact Z-shape digitigrade posture (knee forward +X, hock behind target -X) on vertical stance.
	{
		DigitigradeIkInput stance{};
		stance.hipPos = simd_float3{ 0.0f, 0.0f, 0.80f };
		stance.targetPos = simd_float3{ 0.0f, 0.0f, 0.0f };
		stance.poleForwardHint = simd_float3{ 1.0f, 0.0f, 0.0f };
		const DigitigradeIkResult res = solveDigitigrade3BoneIk( stance, cfg );
		CHECK( res.endEffectorErrorM < 1.0e-5f );
		CHECK( res.kneePos.x > res.hipPos.x );
		CHECK( res.hockPos.x < res.pawPos.x );
	}

	// Verify target directly at hip (D=0) and unreachable target clamp cleanly without NaN.
	{
		DigitigradeIkInput atHip{};
		atHip.hipPos = simd_float3{ 0.0f, 0.0f, 0.9f };
		atHip.targetPos = atHip.hipPos;
		const DigitigradeIkResult r0 = solveDigitigrade3BoneIk( atHip, cfg );
		CHECK( r0.solved && r0.reachable && r0.endEffectorErrorM < 1.0e-4f );

		DigitigradeIkInput farTarget = atHip;
		farTarget.targetPos = simd_float3{ 0.0f, 0.0f, -2.0f };
		const DigitigradeIkResult rFar = solveDigitigrade3BoneIk( farTarget, cfg );
		CHECK( rFar.solved && !rFar.reachable );
		CHECK_NEAR( simd_length( rFar.pawPos - rFar.hipPos ), 0.98f, 1.0e-4f );
	}

	// 1b. Continuous speed sweep: walk -> trot -> canter -> transverse gallop.
	QuadrupedState qs{};
	QuadrupedInput qi{};
	qi.hipHeightM = 0.85f;
	qi.wheelbaseM = 1.25f;
	qi.trackWidthM = 0.48f;

	std::array<bool, 4u> sawGait{ false, false, false, false };
	std::array<float, 4u> prevOffsets{};
	bool havePrev = false;
	float prevDuty = 1.0f;
	float maxPhaseJump = 0.0f;

	for ( uint32_t s = 0u; s <= 100u; ++s ) {
		qi.forwardSpeedMps = 0.2f + 0.085f * static_cast<float>( s ); // 0.2 -> 8.7 m/s (Froude ~0.07 -> ~3.0)
		stepQuadrupedLocomotion( qs, qi, 1.0f / 60.0f, cfg );

		const float weightSum = qs.gaitWeights[0] + qs.gaitWeights[1] + qs.gaitWeights[2] + qs.gaitWeights[3];
		CHECK_NEAR( weightSum, 1.0f, 1.0e-5f );
		CHECK( qs.dutyFactor <= prevDuty + 1.0e-5f );
		prevDuty = qs.dutyFactor;
		sawGait[static_cast<uint32_t>( qs.dominantGait )] = true;

		if ( havePrev ) {
			for ( uint32_t leg = 0u; leg < kQuadrupedLegCount; ++leg ) {
				maxPhaseJump =
					std::max( maxPhaseJump, circularDist01( qs.phaseOffsets[leg], prevOffsets[leg] ) );
			}
		}
		prevOffsets = qs.phaseOffsets;
		havePrev = true;
	}
	CHECK( sawGait[kQuadGaitWalk] && sawGait[kQuadGaitTrot] && sawGait[kQuadGaitCanter] &&
		   sawGait[kQuadGaitTransverseGallop] );
	CHECK( maxPhaseJump < 0.12f );

	// 1c. Spinal flexion amplitude grows strongly from walk to gallop.
	auto measurePeakSpineFlex = [&]( float speedMps ) {
		QuadrupedState st{};
		QuadrupedInput in = qi;
		in.forwardSpeedMps = speedMps;
		float peak = 0.0f;
		for ( uint32_t i = 0u; i < 120u; ++i ) {
			stepQuadrupedLocomotion( st, in, 1.0f / 60.0f, cfg );
			peak = std::max( peak, std::fabs( st.spinalFlexRad ) );
		}
		return peak;
	};
	const float walkFlex = measurePeakSpineFlex( 0.7f );
	const float gallopFlex = measurePeakSpineFlex( 7.8f );
	CHECK( gallopFlex > walkFlex * 5.0f );

	// 1d. Uneven terrain pelvic pitch & roll.
	{
		QuadrupedState st{};
		QuadrupedInput slope = qi;
		slope.forwardSpeedMps = 1.0f;
		// Front feet 0.30 m higher than hind, left feet 0.10 m higher than right.
		slope.groundHeightsM = { 0.35f, 0.25f, 0.05f, -0.05f };
		stepQuadrupedLocomotion( st, slope, 1.0f / 60.0f, cfg );
		CHECK_NEAR( st.pelvicPitchRad, std::atan2( 0.30f, slope.wheelbaseM ), 1.0e-4f );
		CHECK_NEAR( st.pelvicRollRad, std::atan2( 0.10f, slope.trackWidthM ), 1.0e-4f );
	}

	std::cout << "[PASS] Suite 1 Quadruped & Digitigrade IK: maxIkErr=" << maxIkErrM
			  << " m, maxBoneErr=" << maxBoneErrM << " m, walkFlex=" << walkFlex
			  << " rad, gallopFlex=" << gallopFlex << " rad\n";
}

// Suite 2: Hexapod & Arachnid Tripod/Metachronal Gait, Stability Polygon & Wall/Ceiling Alignment.
void testArthropodGaitAndWallClimbing( const NonHumanoidRiggingAndAnimConfig& cfg ) {
	// 2a. Hexapod alternating tripod: >= 3 legs grounded at EVERY instant over full cycle.
	ArthropodState hex{};
	ArthropodInput hexIn{};
	hexIn.legCount = 6u;
	hexIn.gaitMode = kArthropodGaitAlternatingTripod;
	hexIn.forwardSpeedMps = 0.6f;

	uint32_t minHexGrounded = 6u;
	for ( uint32_t step = 0u; step < 240u; ++step ) {
		stepArthropodLocomotion( hex, hexIn, 1.0f / 120.0f, cfg );
		minHexGrounded = std::min( minHexGrounded, hex.groundedLegCount );
		CHECK( hex.groundedLegCount >= 3u );
		CHECK( hex.isStaticallyStable );
		CHECK( hex.stabilityMarginM >= cfg.arthropodStabilityMarginM );
	}
	CHECK_NEAR( hex.phaseOffsets[0], 0.0f, 1.0e-5f );
	CHECK_NEAR( hex.phaseOffsets[3], 0.0f, 1.0e-5f );
	CHECK_NEAR( hex.phaseOffsets[4], 0.0f, 1.0e-5f );
	CHECK_NEAR( hex.phaseOffsets[1], 0.5f, 1.0e-5f );
	CHECK_NEAR( hex.phaseOffsets[2], 0.5f, 1.0e-5f );
	CHECK_NEAR( hex.phaseOffsets[5], 0.5f, 1.0e-5f );

	// 2b. Stability-polygon CoM shift detection.
	{
		ArthropodState shifted = hex;
		ArthropodInput shiftedIn = hexIn;
		shiftedIn.comOffsetLocal = simd_float3{ 0.0f, 0.55f, 0.0f }; // outside 0.35 m stance width
		stepArthropodLocomotion( shifted, shiftedIn, 1.0f / 120.0f, cfg );
		CHECK( !shifted.isStaticallyStable );
		CHECK( shifted.stabilityMarginM < 0.0f );
		CHECK( simd_dot( shifted.comCorrectionWorld, shifted.bodyLeft ) < -0.1f );
	}

	// 2c. Arachnid (8 legs) metachronal wave: >= 4 legs grounded always, rear-to-front phase order.
	ArthropodState spider{};
	ArthropodInput spiderIn = hexIn;
	spiderIn.legCount = 8u;
	spiderIn.gaitMode = kArthropodGaitMetachronalWave;
	uint32_t minSpiderGrounded = 8u;
	for ( uint32_t step = 0u; step < 240u; ++step ) {
		stepArthropodLocomotion( spider, spiderIn, 1.0f / 120.0f, cfg );
		minSpiderGrounded = std::min( minSpiderGrounded, spider.groundedLegCount );
		CHECK( spider.groundedLegCount >= 4u );
	}
	CHECK( spider.phaseOffsets[6] < spider.phaseOffsets[4] && spider.phaseOffsets[4] < spider.phaseOffsets[2] &&
		   spider.phaseOffsets[2] < spider.phaseOffsets[0] );

	// 2d. Wall (1,0,0) and inverted Ceiling (0,0,-1) surface-normal alignment without gimbal lock.
	{
		ArthropodState climber{};
		ArthropodInput climbIn = hexIn;
		climbIn.targetSurfaceNormal = simd_float3{ 1.0f, 0.0f, 0.0f };
		climbIn.headingDir = simd_float3{ 0.0f, 0.0f, 1.0f };
		for ( uint32_t step = 0u; step < 90u; ++step ) {
			stepArthropodLocomotion( climber, climbIn, 1.0f / 60.0f, cfg );
		}
		CHECK( simd_dot( climber.bodyUp, simd_float3{ 1.0f, 0.0f, 0.0f } ) > 0.999f );
		CHECK( std::fabs( simd_dot( climber.bodyForward, climber.bodyUp ) ) < 1.0e-4f );
		CHECK( climber.groundedLegCount >= 3u );

		// Direct 180-degree floor-to-ceiling transition.
		ArthropodState ceilClimber{};
		ArthropodInput ceilIn = hexIn;
		ceilIn.targetSurfaceNormal = simd_float3{ 0.0f, 0.0f, -1.0f };
		ceilIn.headingDir = simd_float3{ 1.0f, 0.0f, 0.0f };
		for ( uint32_t step = 0u; step < 90u; ++step ) {
			stepArthropodLocomotion( ceilClimber, ceilIn, 1.0f / 60.0f, cfg );
		}
		CHECK( simd_dot( ceilClimber.bodyUp, simd_float3{ 0.0f, 0.0f, -1.0f } ) > 0.999f );
		CHECK( isFinite3( ceilClimber.bodyForward ) && isFinite3( ceilClimber.bodyLeft ) );
		CHECK( ceilClimber.groundedLegCount >= 3u && ceilClimber.isStaticallyStable );
	}

	std::cout << "[PASS] Suite 2 Arthropod & Wall/Ceiling: minHexGrounded=" << minHexGrounded
			  << ", minSpiderGrounded=" << minSpiderGrounded << "\n";
}

// Suite 3: Serpentine / Slithering & Aquatic Undulation with Anisotropic Ventral Friction.
void testSerpentineUndulation( const NonHumanoidRiggingAndAnimConfig& cfg ) {
	SerpentineState snake{};
	SerpentineInput in{};
	in.headingDir = simd_float3{ 1.0f, 0.0f, 0.0f };
	in.segmentCount = 24u;
	in.bodyLengthM = 2.0f;

	// Track wave crest arrival times at segment 4 vs segment 10 to prove head-to-tail propagation.
	float prevK4 = -1.0f;
	float prevK10 = -1.0f;
	float peakTime4 = -1.0f;
	float peakTime10 = -1.0f;
	constexpr float kDt = 1.0f / 60.0f;
	for ( uint32_t step = 0u; step < 240u; ++step ) {
		stepSerpentineLocomotion( snake, in, kDt, cfg );
		if ( step >= 10u && peakTime4 < 0.0f && snake.curvatureRadPerM[4] > 0.0f && prevK4 <= 0.0f ) {
			peakTime4 = snake.simTimeSec;
		}
		if ( peakTime4 >= 0.0f && peakTime10 < 0.0f && snake.curvatureRadPerM[10] > 0.0f && prevK10 <= 0.0f ) {
			peakTime10 = snake.simTimeSec;
		}
		prevK4 = snake.curvatureRadPerM[4];
		prevK10 = snake.curvatureRadPerM[10];
	}
	CHECK( peakTime4 >= 0.0f && peakTime10 > peakTime4 );
	CHECK( snake.totalForwardDisplacementM > 1.5f );
	CHECK( snake.forwardSpeedMps > 0.4f );
	CHECK( std::fabs( snake.comWorldPos.y ) < 0.25f );

	// Physical control: isotropic friction (ratio = 1.0) destroys anisotropic forward propulsion.
	NonHumanoidRiggingAndAnimConfig isoCfg = cfg;
	isoCfg.serpentAnisotropicFrictionRatio = 1.0f;
	SerpentineState isoSnake{};
	for ( uint32_t step = 0u; step < 240u; ++step ) {
		stepSerpentineLocomotion( isoSnake, in, kDt, isoCfg );
	}
	CHECK( std::fabs( isoSnake.totalForwardDisplacementM ) < 0.15f * snake.totalForwardDisplacementM );

	// Aquatic mode: tail curvature envelope exceeds head curvature envelope & propels forward.
	SerpentineState eel{};
	SerpentineInput aqIn = in;
	aqIn.aquaticMode = true;
	float maxHeadKappa = 0.0f;
	float maxTailKappa = 0.0f;
	for ( uint32_t step = 0u; step < 180u; ++step ) {
		stepSerpentineLocomotion( eel, aqIn, kDt, cfg );
		maxHeadKappa = std::max( maxHeadKappa, std::fabs( eel.curvatureRadPerM[1] ) );
		maxTailKappa = std::max( maxTailKappa, std::fabs( eel.curvatureRadPerM[eel.segmentCount - 2u] ) );
	}
	CHECK( maxTailKappa > maxHeadKappa * 1.5f );
	CHECK( eel.totalForwardDisplacementM > 0.5f );

	std::cout << "[PASS] Suite 3 Serpentine: anisoDisp=" << snake.totalForwardDisplacementM
			  << " m, isoDisp=" << isoSnake.totalForwardDisplacementM
			  << " m, waveDelay=" << ( peakTime10 - peakTime4 ) << " s\n";
}

// Suite 4: Avian / Winged Flight Rig (Figure-8 Downstroke, Folded-Wrist Upstroke, Feather Splay).
void testAvianWingRig( const NonHumanoidRiggingAndAnimConfig& cfg ) {
	AvianWingInput in{};
	in.primaryFeatherCount = 8u;

	float downSpanSum = 0.0f;
	uint32_t downCount = 0u;
	float upSpanSum = 0.0f;
	uint32_t upCount = 0u;
	float peakDownSpan = 0.0f;
	float minUpSpan = 1.0e9f;
	float peakDownSplay = 0.0f;
	float minUpSplay = 1.0e9f;
	float maxSweep = -1.0e9f;
	float minSweep = 1.0e9f;
	float maxElev = -1.0e9f;
	float minElev = 1.0e9f;

	for ( uint32_t i = 0u; i < 100u; ++i ) {
		in.wingPhase01 = static_cast<float>( i ) / 100.0f;
		const AvianWingPose pose = evaluateAvianWingRig( in, cfg );
		CHECK( pose.valid );
		maxSweep = std::max( maxSweep, pose.figure8SweepRad );
		minSweep = std::min( minSweep, pose.figure8SweepRad );
		maxElev = std::max( maxElev, pose.elevationRad );
		minElev = std::min( minElev, pose.elevationRad );

		if ( pose.isDownstroke ) {
			downSpanSum += pose.wingspanM;
			++downCount;
			peakDownSpan = std::max( peakDownSpan, pose.wingspanM );
			peakDownSplay = std::max( peakDownSplay, pose.featherSplayRad );
		} else {
			upSpanSum += pose.wingspanM;
			++upCount;
			minUpSpan = std::min( minUpSpan, pose.wingspanM );
			minUpSplay = std::min( minUpSplay, pose.featherSplayRad );
		}
		for ( uint32_t f = 1u; f < pose.left.primaryFeatherCount; ++f ) {
			CHECK( pose.left.primaryFeatherAnglesRad[f] >= pose.left.primaryFeatherAnglesRad[f - 1u] );
		}
	}

	const float meanDownSpan = downSpanSum / static_cast<float>( std::max( downCount, 1u ) );
	const float meanUpSpan = upSpanSum / static_cast<float>( std::max( upCount, 1u ) );
	CHECK( meanDownSpan > meanUpSpan * 1.3f );
	CHECK( peakDownSpan > minUpSpan * 2.0f );
	CHECK( peakDownSplay > minUpSplay * 3.0f );
	CHECK( ( maxElev - minElev ) > 1.2f );
	CHECK( maxSweep > 0.15f && minSweep < -0.15f );

	std::cout << "[PASS] Suite 4 Avian Wing: meanDownSpan=" << meanDownSpan << " m, meanUpSpan=" << meanUpSpan
			  << " m, peakDownSplay=" << peakDownSplay << " rad, minUpSplay=" << minUpSplay << " rad\n";
}

// Suite 5: Multi-Segment Tentacles / Tails (FABRIK + Verlet + Grasp Curl) & Centaur Hybrid Spine.
void testTentacleAndCentaurSpine( const NonHumanoidRiggingAndAnimConfig& cfg ) {
	// 5a. Verlet follow-through on moving tail root.
	TentacleChainState tail{};
	tail.initStraight( simd_float3{ 0.0f, 0.0f, 1.0f }, simd_float3{ -1.0f, 0.0f, 0.0f }, 12u, 0.12f );
	TentacleStepInput tIn{};
	tIn.externalAccelMps2 = simd_float3{ 0.0f, 0.0f, -2.0f };
	tIn.reachBlend01 = 0.0f;
	for ( uint32_t i = 0u; i < 20u; ++i ) {
		tIn.rootPos = simd_float3{ 0.0f, 0.02f * static_cast<float>( i ), 1.0f };
		stepTentacleChain( tail, tIn, 1.0f / 60.0f, cfg );
		CHECK( tail.maxSegmentLengthErrorM < 1.0e-4f );
	}
	CHECK( tail.positions[tail.nodeCount - 1u].y < tail.positions[0].y );

	// 5b. FABRIK reach + reach-grasp curl.
	TentacleChainState tentacle{};
	tentacle.initStraight( simd_float3{ 0.0f, 0.0f, 1.0f }, simd_float3{ 1.0f, 0.0f, 0.0f }, 12u, 0.15f );
	TentacleStepInput reachIn{};
	reachIn.rootPos = simd_float3{ 0.0f, 0.0f, 1.0f };
	reachIn.externalAccelMps2 = simd_float3{ 0.0f, 0.0f, 0.0f };
	reachIn.reachTargetPos = simd_float3{ 0.9f, 0.45f, 1.25f };
	reachIn.reachBlend01 = 1.0f;
	reachIn.graspCurl01 = 0.0f;
	for ( uint32_t i = 0u; i < 6u; ++i ) {
		stepTentacleChain( tentacle, reachIn, 1.0f / 60.0f, cfg );
	}
	CHECK( tentacle.tipErrorM < 1.0e-3f );
	CHECK( tentacle.maxSegmentLengthErrorM < 1.0e-4f );

	reachIn.graspCurl01 = 1.0f;
	reachIn.graspSegmentCount = 5u;
	reachIn.graspAxis = simd_float3{ 0.0f, 0.0f, 1.0f };
	stepTentacleChain( tentacle, reachIn, 1.0f / 60.0f, cfg );
	CHECK( tentacle.cumulativeCurlRad > 2.0f );
	CHECK( tentacle.maxSegmentLengthErrorM < 1.0e-4f );

	// 5c. Centaur hybrid spine counter-stabilizes tilted quadruped pelvis + aims upper torso yaw.
	QuadrupedState qs{};
	QuadrupedInput qi{};
	qi.groundHeightsM = { 0.38f, 0.22f, 0.04f, -0.10f };
	stepQuadrupedLocomotion( qs, qi, 1.0f / 60.0f, cfg );

	CentaurSpineInput ci{};
	ci.upperBodyAimYawRad = 0.65f;
	ci.torsoSegmentCount = 6u;
	const CentaurSpineResult centaur = evaluateCentaurHybridSpine( qs, ci, cfg );
	CHECK( centaur.valid && centaur.segmentCount == 6u );
	CHECK( std::fabs( centaur.upperResidualPitchRad ) < std::fabs( centaur.lowerPitchRad ) * 0.5f );
	CHECK( std::fabs( centaur.upperResidualRollRad ) < std::fabs( centaur.lowerRollRad ) * 0.4f );
	CHECK_NEAR( centaur.upperYawRad, 0.65f, 1.0e-5f );
	CHECK( centaur.spineJointPositions[5].z > centaur.spineJointPositions[0].z + 0.5f );

	std::cout << "[PASS] Suite 5 Tentacle & Centaur: tipErr=" << tentacle.tipErrorM
			  << " m, curl=" << tentacle.cumulativeCurlRad
			  << " rad, centaurResidualPitch=" << centaur.upperResidualPitchRad << " rad\n";
}

// Suite 6: Stylized Modifiers (Exact Volume Squash-Stretch, Smear-Frame, Stepped-2s/3s).
void testStylizedModifiers( const NonHumanoidRiggingAndAnimConfig& cfg ) {
	// 6a. Exact volume preservation (|det - 1| < 1e-5) for axis-aligned and arbitrary 3D stretch axes.
	float maxDetErr = 0.0f;
	for ( uint32_t i = 0u; i <= 50u; ++i ) {
		const float s = 0.4f + ( 2.1f * static_cast<float>( i ) / 50.0f );
		for ( uint32_t axis = 0u; axis < 3u; ++axis ) {
			const SquashStretchResult ss = computeVolumePreservingSquashStretch( s, axis, cfg );
			const float detErr = std::fabs( ss.scale.x * ss.scale.y * ss.scale.z - 1.0f );
			maxDetErr = std::max( maxDetErr, detErr );
			CHECK( detErr < 1.0e-5f );
		}
		const simd_float3 diagAxis{ std::cos( s ), std::sin( s * 1.3f ), 0.65f };
		const Mat3Rows m = computeArbitraryAxisSquashStretchMatrix( s, diagAxis, cfg );
		const float matDetErr = std::fabs( engine::rigging::creatures::detail::det3x3( m ) - 1.0f );
		maxDetErr = std::max( maxDetErr, matDetErr );
		CHECK( matDetErr < 1.0e-5f );
	}

	// 6b. Velocity-driven motion smear-frame elongation.
	std::array<simd_float3, 3u> restVerts{
		simd_float3{ -0.4f, 0.0f, 0.0f }, // trailing
		simd_float3{ 0.0f, 0.0f, 0.0f },  // pivot
		simd_float3{ 0.4f, 0.0f, 0.0f },  // leading
	};
	auto slowVerts = restVerts;
	const float slowElong = applyVelocitySmearFrame( slowVerts, simd_float3{ 0.0f, 0.0f, 0.0f },
													 simd_float3{ 3.0f, 0.0f, 0.0f }, 0.5f, cfg );
	CHECK_NEAR( slowElong, 0.0f, 1.0e-6f );
	CHECK_NEAR( slowVerts[0].x, restVerts[0].x, 1.0e-6f );

	auto fastVerts = restVerts;
	const float fastElong = applyVelocitySmearFrame( fastVerts, simd_float3{ 0.0f, 0.0f, 0.0f },
													 simd_float3{ 16.0f, 0.0f, 0.0f }, 0.5f, cfg );
	CHECK( fastElong > 0.3f && fastElong <= cfg.smearMaxElongationM + 1.0e-5f );
	CHECK( fastVerts[0].x < restVerts[0].x - 0.25f ); // trailing edge smears backward along -X
	CHECK( fastVerts[2].x > restVerts[2].x );		  // leading edge extends slightly forward

	// 6c. Stepped animation quantization on 2s & 3s + anticipation hold curve.
	for ( uint32_t frame = 0u; frame < 24u; ++frame ) {
		const float t = ( static_cast<float>( frame ) + 0.25f ) / 24.0f;
		const SteppedTimeResult on2s = evaluateSteppedTime( t, 1.0f, true, 2u, kSteppedCurveHold, cfg );
		const uint32_t expectedFrame2 = ( frame / 2u ) * 2u;
		CHECK( on2s.quantizedFrameIndex == expectedFrame2 );
		CHECK_NEAR( on2s.quantizedTimeSec, static_cast<float>( expectedFrame2 ) / 24.0f, 1.0e-5f );

		const SteppedTimeResult on3s = evaluateSteppedTime( t, 1.0f, true, 3u, kSteppedCurveHold, cfg );
		const uint32_t expectedFrame3 = ( frame / 3u ) * 3u;
		CHECK( on3s.quantizedFrameIndex == expectedFrame3 );
	}
	const SteppedTimeResult anticEarly =
		evaluateSteppedTime( 0.02f, 1.0f, true, 2u, kSteppedCurveAnticipationHold, cfg );
	const SteppedTimeResult anticLate =
		evaluateSteppedTime( 0.080f, 1.0f, true, 2u, kSteppedCurveAnticipationHold, cfg );
	CHECK_NEAR( anticEarly.quantizedTimeSec, 0.0f, 1.0e-5f );
	CHECK( anticLate.quantizedTimeSec > anticEarly.quantizedTimeSec );

	std::cout << "[PASS] Suite 6 Stylized Modifiers: maxVolumeDetErr=" << maxDetErr
			  << ", fastSmearElong=" << fastElong << " m\n";
}

// Suite 7: FP16 VAT Crowd Baker & Runtime Sampler (< 1e-2 round-trip + 10,000+ crowd instances).
void testVatCrowdBakerAndSampler( const NonHumanoidRiggingAndAnimConfig& cfg, VatCrowdAtlas& outAtlas,
								  std::vector<VatCrowdInstanceGpu>& outInstances,
								  std::vector<VatSampledVertex>& outBatchVerts ) {
	constexpr uint32_t kFrames = 32u;
	constexpr uint32_t kVerts = 64u;
	constexpr float kFps = 30.0f;

	std::vector<simd_float3> srcPos( kFrames * kVerts );
	std::vector<simd_float3> srcNrm( kFrames * kVerts );
	for ( uint32_t f = 0u; f < kFrames; ++f ) {
		const float u = static_cast<float>( f ) / static_cast<float>( kFrames );
		for ( uint32_t v = 0u; v < kVerts; ++v ) {
			const float a = kCreatureTwoPi * ( static_cast<float>( v ) / static_cast<float>( kVerts ) );
			const float wave = 0.25f * std::sin( kCreatureTwoPi * u + a );
			srcPos[f * kVerts + v] = simd_float3{ 1.2f * std::cos( a ) + wave, 0.9f * std::sin( a ),
												  0.8f + 0.3f * std::cos( 2.0f * a ) };
			srcNrm[f * kVerts + v] = engine::rigging::creatures::detail::safeNormalize(
				simd_float3{ std::cos( a ), std::sin( a ), 0.35f * std::sin( kCreatureTwoPi * u ) },
				simd_float3{ 0.0f, 0.0f, 1.0f } );
		}
	}

	outAtlas.clear();
	const uint32_t clipIdx = bakeVatClip( outAtlas, 101u, kFrames, kVerts, kFps, true, srcPos, srcNrm, cfg );
	CHECK( clipIdx == 0u );

	VatCrowdSampler sampler( outAtlas );
	float maxPosErr = 0.0f;
	float maxNrmErr = 0.0f;
	for ( uint32_t f = 0u; f < kFrames; ++f ) {
		const float t = static_cast<float>( f ) / kFps;
		for ( uint32_t v = 0u; v < kVerts; ++v ) {
			const VatSampledVertex dec = sampler.sampleVertex( clipIdx, v, t, true, cfg );
			CHECK( dec.valid > 0.5f );
			const simd_float3 pRef = srcPos[f * kVerts + v];
			const simd_float3 nRef = srcNrm[f * kVerts + v];
			const float pErr = simd_length( simd_float3{ dec.posX, dec.posY, dec.posZ } - pRef );
			const float nErr = simd_length( simd_float3{ dec.normX, dec.normY, dec.normZ } - nRef );
			maxPosErr = std::max( maxPosErr, pErr );
			maxNrmErr = std::max( maxNrmErr, nErr );
		}
	}
	CHECK( maxPosErr < 1.0e-2f );
	CHECK( maxNrmErr < 1.0e-2f );

	// 10,000+ animated crowd instances sampled with zero skeletal skinning overhead.
	constexpr uint32_t kCrowdCount = 10240u;
	outInstances.resize( kCrowdCount );
	outBatchVerts.resize( kCrowdCount );
	for ( uint32_t i = 0u; i < kCrowdCount; ++i ) {
		VatCrowdInstanceGpu inst{};
		inst.worldPosX = static_cast<float>( i % 128u ) * 1.5f;
		inst.worldPosY = static_cast<float>( i / 128u ) * 1.5f;
		inst.worldPosZ = 0.0f;
		inst.uniformScale = 0.8f + 0.4f * static_cast<float>( i % 5u ) * 0.25f;
		const Quat4 q = engine::rigging::creatures::detail::quatFromAxisAngle(
			simd_float3{ 0.0f, 0.0f, 1.0f }, 0.01f * static_cast<float>( i ) );
		inst.rotQuatX = q.x;
		inst.rotQuatY = q.y;
		inst.rotQuatZ = q.z;
		inst.rotQuatW = q.w;
		inst.animTimeSec = 0.013f * static_cast<float>( i );
		inst.playbackRate = 1.0f;
		inst.clipIndex = clipIdx;
		inst.flags = kVatInstanceFlagActive | kVatInstanceFlagLooping;
		outInstances[i] = inst;
	}

	const uint32_t sampled = sampler.sampleCrowdVertexBatch( outInstances, 17u, outBatchVerts, cfg );
	CHECK( sampled == kCrowdCount );
	for ( uint32_t i = 0u; i < kCrowdCount; i += 257u ) {
		CHECK( outBatchVerts[i].valid > 0.5f );
		const simd_float3 wn{ outBatchVerts[i].normX, outBatchVerts[i].normY, outBatchVerts[i].normZ };
		CHECK_NEAR( simd_length( wn ), 1.0f, 1.0e-3f );
	}

	std::cout << "[PASS] Suite 7 VAT Crowd: maxPosErr=" << maxPosErr << " m, maxNrmErr=" << maxNrmErr
			  << ", crowdInstancesSampled=" << sampled << "\n";
}

// Suite 8: Procedural Secondary Spring-Damper Dynamics (Stability, Wind, Sphere & Capsule Push-Out).
void testSecondaryDynamics( const NonHumanoidRiggingAndAnimConfig& cfg ) {
	std::array<simd_float3, 8u> capeRest{};
	for ( uint32_t i = 0u; i < capeRest.size(); ++i ) {
		capeRest[i] = simd_float3{ -0.05f * static_cast<float>( i ), 0.0f, -0.14f * static_cast<float>( i ) };
	}
	SecondaryChainState cape{};
	cape.initChain( simd_float3{ 0.0f, 0.0f, 1.5f }, Quat4::identity(), capeRest, 0.03f, 0.12f );

	SecondaryChainParams capeParams{};
	capeParams.stiffness = 22.0f;
	capeParams.damping = 8.0f;
	capeParams.gravityScale = 1.0f;
	capeParams.windDragScale = 1.2f;

	// Torso capsule + shoulder sphere positioned directly in the cape's windward path.
	std::array<SecondaryColliderGpu, 2u> colliders{};
	colliders[0].ax = 0.05f;
	colliders[0].ay = 0.0f;
	colliders[0].az = 0.75f;
	colliders[0].bx = 0.05f;
	colliders[0].by = 0.0f;
	colliders[0].bz = 1.38f;
	colliders[0].radius = 0.24f;
	colliders[0].kind = kSecondaryColliderCapsule;

	colliders[1].ax = 0.08f;
	colliders[1].ay = 0.0f;
	colliders[1].az = 1.34f;
	colliders[1].radius = 0.12f;
	colliders[1].kind = kSecondaryColliderSphere;

	uint64_t totalPushes = 0ull;
	float worstPen = 0.0f;
	for ( uint32_t step = 0u; step < 1000u; ++step ) {
		const float t = static_cast<float>( step ) / 60.0f;
		// Strong +X wind blows the cape forward directly into the torso capsule, then switches -X.
		const simd_float3 wind = ( step < 500u ) ? simd_float3{ 16.0f, 1.5f * std::sin( t ), 0.0f }
												 : simd_float3{ -14.0f, -1.0f * std::cos( t ), 0.5f };
		const simd_float3 root{ 0.08f * std::sin( 4.0f * t ), 0.04f * std::cos( 3.0f * t ), 1.5f };
		stepSecondaryChain( cape, capeParams, root, Quat4::identity(), wind, colliders, 1.0f / 60.0f, cfg );
		totalPushes += cape.collisionPushCount;
		worstPen = std::max( worstPen, cape.maxColliderPenetrationM );
		for ( uint32_t i = 0u; i < cape.nodeCount; ++i ) {
			CHECK( isFinite3( cape.positions[i] ) && isFinite3( cape.velocities[i] ) );
			CHECK( simd_length( cape.velocities[i] ) <= cfg.secondaryMaxVelocityMps + 1.0e-3f );
		}
	}
	CHECK( totalPushes > 0ull );
	CHECK( worstPen < 1.0e-4f );
	// At end of -X wind phase, cape tip blows strongly downwind (-X).
	CHECK( cape.positions[cape.nodeCount - 1u].x < cape.positions[0].x - 0.35f );

	std::cout << "[PASS] Suite 8 Secondary Dynamics: totalColliderPushes=" << totalPushes
			  << ", maxResidualPen=" << worstPen << " m, maxLenErr=" << cape.maxConstraintLengthErrorM
			  << " m\n";
}

// Suite 9: Zero Steady-State Allocations & Hostile NaN/Inf Immunity.
void testZeroSteadyStateAllocsAndNanImmunity( const NonHumanoidRiggingAndAnimConfig& cfg,
											  const VatCrowdAtlas& atlas,
											  std::span<const VatCrowdInstanceGpu> instances,
											  std::span<VatSampledVertex> outBatchVerts ) {
	QuadrupedState qs{};
	QuadrupedInput qi{};
	qi.forwardSpeedMps = 3.2f;

	ArthropodState as{};
	ArthropodInput ai{};
	ai.legCount = 6u;

	SerpentineState ss{};
	SerpentineInput si{};

	TentacleChainState ts{};
	ts.initStraight( simd_float3{ 0.0f, 0.0f, 1.0f }, simd_float3{ 1.0f, 0.0f, 0.0f }, 10u, 0.14f );
	TentacleStepInput ti{};
	ti.reachTargetPos = simd_float3{ 0.8f, 0.3f, 1.1f };
	ti.reachBlend01 = 0.8f;

	std::array<simd_float3, 6u> earRest{};
	for ( uint32_t i = 0u; i < earRest.size(); ++i ) {
		earRest[i] = simd_float3{ 0.0f, 0.05f * static_cast<float>( i ), 0.08f * static_cast<float>( i ) };
	}
	SecondaryChainState ear{};
	ear.initChain( simd_float3{ 0.0f, 0.0f, 1.8f }, Quat4::identity(), earRest );
	SecondaryChainParams earParams{};
	std::array<SecondaryColliderGpu, 1u> headCol{};
	headCol[0].ax = 0.0f;
	headCol[0].ay = 0.0f;
	headCol[0].az = 1.75f;
	headCol[0].radius = 0.12f;
	headCol[0].kind = kSecondaryColliderSphere;

	std::array<simd_float3, 8u> smearVerts{};
	for ( uint32_t i = 0u; i < smearVerts.size(); ++i ) {
		smearVerts[i] = simd_float3{ -0.4f + 0.1f * static_cast<float>( i ), 0.0f, 0.0f };
	}
	VatCrowdSampler sampler( atlas );

	// Warm up one step before opening zero-alloc probe.
	stepSerpentineLocomotion( ss, si, 1.0f / 60.0f, cfg );

	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t tick = 0u; tick < 30u; ++tick ) {
			stepQuadrupedLocomotion( qs, qi, 1.0f / 60.0f, cfg );
			stepArthropodLocomotion( as, ai, 1.0f / 60.0f, cfg );
			stepSerpentineLocomotion( ss, si, 1.0f / 60.0f, cfg );
			const AvianWingPose wp = evaluateAvianWingRig( AvianWingInput{}, cfg );
			(void)wp;
			stepTentacleChain( ts, ti, 1.0f / 60.0f, cfg );
			const CentaurSpineResult cs = evaluateCentaurHybridSpine( qs, CentaurSpineInput{}, cfg );
			(void)cs;
			const SquashStretchResult sq = computeVolumePreservingSquashStretch( 1.5f, 2u, cfg );
			(void)sq;
			(void)applyVelocitySmearFrame( smearVerts, simd_float3{ 0.0f, 0.0f, 0.0f },
										   simd_float3{ 12.0f, 0.0f, 0.0f }, 0.5f, cfg );
			const SteppedTimeResult st = evaluateSteppedTime( 0.04f * static_cast<float>( tick ), 1.0f, true,
															  2u, kSteppedCurveHold, cfg );
			(void)st;
			stepSecondaryChain( ear, earParams, simd_float3{ 0.0f, 0.0f, 1.8f }, Quat4::identity(),
								simd_float3{ 6.0f, 0.0f, 0.0f }, headCol, 1.0f / 60.0f, cfg );
		}
		const uint32_t crowdSampled = sampler.sampleCrowdVertexBatch( instances, 3u, outBatchVerts, cfg );
		CHECK( crowdSampled == instances.size() );
		CHECK( probe.allocations() == 0ull );
	}

	// Hostile NaN / Inf / negative-dt / degenerate input immunity.
	const float qNan = std::numeric_limits<float>::quiet_NaN();
	const float pInf = std::numeric_limits<float>::infinity();
	const simd_float3 nanVec{ qNan, pInf, -pInf };

	DigitigradeIkInput badIk{};
	badIk.hipPos = nanVec;
	badIk.targetPos = nanVec;
	badIk.poleForwardHint = nanVec;
	badIk.femurLenM = -5.0f;
	badIk.tibiaLenM = qNan;
	badIk.metatarsalLenM = 0.0f;
	const DigitigradeIkResult badIkRes = solveDigitigrade3BoneIk( badIk, cfg );
	CHECK( isFinite3( badIkRes.hipPos ) && isFinite3( badIkRes.kneePos ) && isFinite3( badIkRes.hockPos ) &&
		   isFinite3( badIkRes.pawPos ) && std::isfinite( badIkRes.endEffectorErrorM ) );

	QuadrupedState badQs{};
	QuadrupedInput badQi{};
	badQi.forwardSpeedMps = qNan;
	badQi.groundHeightsM = { qNan, pInf, -pInf, 0.0f };
	stepQuadrupedLocomotion( badQs, badQi, qNan, cfg );
	CHECK( std::isfinite( badQs.pelvicPitchRad ) && std::isfinite( badQs.pelvicRollRad ) &&
		   std::isfinite( badQs.spinalFlexRad ) && isFinite3( badQs.pelvisPos ) );

	ArthropodState badAs{};
	ArthropodInput badAi{};
	badAi.targetSurfaceNormal = nanVec;
	badAi.headingDir = nanVec;
	badAi.comOffsetLocal = nanVec;
	stepArthropodLocomotion( badAs, badAi, pInf, cfg );
	CHECK( isFinite3( badAs.bodyUp ) && isFinite3( badAs.bodyForward ) &&
		   std::isfinite( badAs.stabilityMarginM ) );

	SerpentineState badSs{};
	SerpentineInput badSi{};
	badSi.headingDir = nanVec;
	badSi.bodyLengthM = qNan;
	stepSerpentineLocomotion( badSs, badSi, -1.0f, cfg );
	CHECK( isFinite3( badSs.comWorldPos ) && isFinite3( badSs.comWorldVel ) &&
		   std::isfinite( badSs.forwardSpeedMps ) );

	AvianWingInput badWi{};
	badWi.wingPhase01 = qNan;
	badWi.bodyPos = nanVec;
	const AvianWingPose badWp = evaluateAvianWingRig( badWi, cfg );
	CHECK( std::isfinite( badWp.wingspanM ) && isFinite3( badWp.left.wingtip ) &&
		   isFinite3( badWp.right.wingtip ) );

	const SquashStretchResult badSq = computeVolumePreservingSquashStretch( qNan, 2u, cfg );
	CHECK( isFinite3( badSq.scale ) && std::isfinite( badSq.volumeDeterminant ) );

	const SteppedTimeResult badSt =
		evaluateSteppedTime( qNan, -1.0f, true, 0u, kSteppedCurveAnticipationHold, cfg );
	CHECK( std::isfinite( badSt.quantizedTimeSec ) && std::isfinite( badSt.intraStepPhase01 ) );

	const VatSampledVertex badVat = sampler.sampleVertex( 0u, 0u, qNan, true, cfg );
	CHECK( std::isfinite( badVat.posX ) && std::isfinite( badVat.posY ) && std::isfinite( badVat.posZ ) &&
		   std::isfinite( badVat.normX ) && std::isfinite( badVat.normY ) && std::isfinite( badVat.normZ ) );

	SecondaryColliderGpu badCol{};
	badCol.ax = qNan;
	badCol.ay = pInf;
	badCol.az = -pInf;
	badCol.radius = 0.2f;
	badCol.kind = kSecondaryColliderCapsule;
	std::array<SecondaryColliderGpu, 1u> badCols{ badCol };
	stepSecondaryChain( ear, earParams, nanVec, Quat4{ qNan, pInf, 0.0f, qNan }, nanVec, badCols, 1.0f / 60.0f,
						cfg );
	for ( uint32_t i = 0u; i < ear.nodeCount; ++i ) {
		CHECK( isFinite3( ear.positions[i] ) && isFinite3( ear.velocities[i] ) );
	}
	CHECK( std::isfinite( ear.maxColliderPenetrationM ) && std::isfinite( ear.maxConstraintLengthErrorM ) );

	std::cout << "[PASS] Suite 9 Zero Steady-State Allocs (0) & NaN/Inf Immunity\n";
}

} // namespace

int main() {
	const NonHumanoidRiggingAndAnimConfig cfg = testConfigAndMetalAbi();
	testQuadrupedAndDigitigradeIk( cfg );
	testArthropodGaitAndWallClimbing( cfg );
	testSerpentineUndulation( cfg );
	testAvianWingRig( cfg );
	testTentacleAndCentaurSpine( cfg );
	testStylizedModifiers( cfg );

	VatCrowdAtlas atlas;
	std::vector<VatCrowdInstanceGpu> crowdInstances;
	std::vector<VatSampledVertex> batchVerts;
	testVatCrowdBakerAndSampler( cfg, atlas, crowdInstances, batchVerts );

	testSecondaryDynamics( cfg );
	testZeroSteadyStateAllocsAndNanImmunity( cfg, atlas, crowdInstances, batchVerts );

	if ( gFailures != 0 ) {
		std::cerr << "[FAIL] NonHumanoidRiggingAndAnimTest failed with " << gFailures << " failure(s).\n";
		return 1;
	}
	std::cout << "[OK] NonHumanoidRiggingAndAnimTest passed all 10 suites.\n";
	return 0;
}
