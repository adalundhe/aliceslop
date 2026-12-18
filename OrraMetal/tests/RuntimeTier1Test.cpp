#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Audio/SpatialAudioEngine.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Navigation/DynamicNavMesh.hpp"
#include "Engine/Persistence/SaveReplaySystem.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

// ============================================================================
// Global Allocation Counter for Strict Zero-Allocation Hot-Loop Verification
// ============================================================================

namespace {
thread_local uint64_t gHeapAllocCount = 0;
} // namespace

void* operator new( std::size_t size ) {
	++gHeapAllocCount;
	if ( void* p = std::malloc( size ? size : 1 ) )
		return p;
	throw std::bad_alloc();
}

void* operator new( std::size_t size, std::align_val_t align ) {
	++gHeapAllocCount;
	const std::size_t a = std::max<std::size_t>( static_cast<std::size_t>( align ), sizeof( void* ) );
	const std::size_t sz = size ? size : 1;
	void* p = nullptr;
	if ( ::posix_memalign( &p, a, sz ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void* operator new[]( std::size_t size ) {
	return ::operator new( size );
}
void* operator new[]( std::size_t size, std::align_val_t align ) {
	return ::operator new( size, align );
}
void operator delete( void* p ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::align_val_t ) noexcept {
	std::free( p );
}
void operator delete[]( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::core;
using namespace engine::ecs;
namespace fx = engine::fx;
namespace events = engine::events;
namespace combat = engine::combat;
using Clock = std::chrono::steady_clock;

#define REQUIRE( cond )                                                                                        \
	do {                                                                                                       \
		if ( !( cond ) ) {                                                                                     \
			std::fprintf( stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, #cond );                           \
			std::abort();                                                                                      \
		}                                                                                                      \
	} while ( false )

struct ScopedNoAlloc {
	uint64_t start = 0;
	const char* label = "";

	explicit ScopedNoAlloc( const char* name ) noexcept : start( gHeapAllocCount ), label( name ) {}

	void checkZero() const {
		if ( gHeapAllocCount != start ) {
			std::fprintf( stderr, "[FAIL] %s triggered %llu unexpected heap allocations!\n", label,
						  static_cast<unsigned long long>( gHeapAllocCount - start ) );
			std::abort();
		}
	}
};

uint32_t nextPrng( uint32_t& s ) noexcept {
	s = s * 1664525u + 1013904223u;
	return s;
}

float randUnit( uint32_t& s ) noexcept {
	return float( nextPrng( s ) >> 8 ) * ( 1.f / 16777216.f );
}

float randSigned( uint32_t& s ) noexcept {
	return randUnit( s ) * 2.f - 1.f;
}

// ============================================================================
// 1. SpatialAudioEngine Tests, Negative Controls & M5 Max Benchmark
// ============================================================================

void testSpatialAudioEngine() {
	using namespace engine::audio;

	constexpr uint32_t kSr = 48000u;
	constexpr uint32_t kBlock = 256u;

	// 1A. Physics-Driven Modal Synthesis across all 6 material classes & StockKind
	float steelTailRatio = 0.f;
	float fabricTailRatio = 0.f;
	for ( uint32_t m = 0; m < uint32_t( ModalMaterialClass::Count ); ++m ) {
		const auto cls = static_cast<ModalMaterialClass>( m );
		const ModalProfile prof = modalProfileFromClass( cls, 0.40f, 35.f, 0.29f, 0.f );
		ModalBank8 bank{};
		bank.excite( prof, float( kSr ), 1.f, 1.f, 100u + m );

		double earlySq = 0.0;
		double lateSq = 0.0;
		constexpr uint32_t kEarlyN = 1200u;		// 25 ms
		constexpr uint32_t kLateStart = 12000u; // 250 ms
		constexpr uint32_t kTotalN = 24000u;	// 500 ms

		for ( uint32_t i = 0; i < kTotalN; ++i ) {
			const float s = bank.nextSample();
			REQUIRE( std::isfinite( s ) );
			if ( i < kEarlyN )
				earlySq += double( s ) * double( s );
			else if ( i >= kLateStart )
				lateSq += double( s ) * double( s );
		}
		const float earlyRms = float( std::sqrt( earlySq / double( kEarlyN ) ) );
		const float lateRms = float( std::sqrt( lateSq / double( kTotalN - kLateStart ) ) );
		REQUIRE( earlyRms > 0.01f );
		REQUIRE( lateRms < earlyRms );

		if ( cls == ModalMaterialClass::Steel )
			steelTailRatio = lateRms / earlyRms;
		if ( cls == ModalMaterialClass::Fabric )
			fabricTailRatio = lateRms / earlyRms;
	}
	// Steel rings vastly longer (higher Q) than heavily damped fabric!
	REQUIRE( steelTailRatio > fabricTailRatio * 10.f );

	// MaterialTraits StockKind bridge + nodal impact position physics
	const ModalProfile ironCenter =
		modalProfileFromStock( engine::materials::StockIron, 0.40f, 30.f, 0.50f, 0.f );
	const ModalProfile ironQuarter =
		modalProfileFromStock( engine::materials::StockIron, 0.40f, 30.f, 0.25f, 0.f );
	REQUIRE( ironQuarter.modes[1].amplitude > ironCenter.modes[1].amplitude * 10.f );

	// 1B. Binaural ITD + ILD + Head-Shadow & Doppler
	auto engine = std::make_unique<SpatialAudioEngine>( 16u );
	ListenerState listener{};
	listener.posCm = V3{ 0.f, 0.f, 140.f };
	listener.forward = V3{ 1.f, 0.f, 0.f };
	listener.up = V3{ 0.f, 0.f, 1.f };
	listener.right = V3{ 0.f, -1.f, 0.f };
	REQUIRE( engine->setListener( listener ) );
	REQUIRE( engine->setRoomAcoustics( RoomAcoustics{ 180.f, 0.40f, 0.f, 8.f } ) );

	// Dry binaural impulse to the RIGHT (-Y = -300 cm in right-handed Z-up): right ear arrives earlier &
	// louder!
	VoiceSpatialParams rightSp{};
	rightSp.posCm = V3{ 0.f, -300.f, 140.f };
	rightSp.volume = 0.8f;
	rightSp.reverbSend = 0.f;
	const auto modalHit = engine->playModalImpact(
		modalProfileFromClass( ModalMaterialClass::Steel, 0.35f, 45.f ), rightSp, 77u );
	REQUIRE( modalHit );

	std::array<float, kBlock * 2> stereo{};
	int firstL = -1;
	int firstR = -1;
	double energyL = 0.0;
	double energyR = 0.0;
	for ( int b = 0; b < 4; ++b ) {
		(void)engine->renderBlock( stereo.data(), kBlock, kSr );
		for ( uint32_t i = 0; i < kBlock; ++i ) {
			const float l = stereo[i * 2u];
			const float r = stereo[i * 2u + 1u];
			const int sampleIdx = b * int( kBlock ) + int( i );
			if ( firstL < 0 && std::fabs( l ) > 0.005f )
				firstL = sampleIdx;
			if ( firstR < 0 && std::fabs( r ) > 0.005f )
				firstR = sampleIdx;
			energyL += double( l ) * double( l );
			energyR += double( r ) * double( r );
		}
	}
	REQUIRE( firstR >= 0 && firstL > firstR );
	REQUIRE( ( firstL - firstR ) >= 15 && ( firstL - firstR ) <= 40 ); // Woodworth ITD ~31 samples @ 48 kHz
	REQUIRE( energyR > energyL * 2.0 );

	// Doppler frequency shift check: approaching vs receding source
	auto measureZeroCrossings = [&]( float velXMps ) -> uint32_t {
		REQUIRE( engine->stopAll() );
		(void)engine->renderBlock( stereo.data(), kBlock, kSr );
		VoiceSpatialParams sp{};
		sp.posCm = V3{ 500.f, 0.f, 160.f };
		sp.velMps = V3{ velXMps, 0.f, 0.f };
		sp.volume = 0.7f;
		sp.reverbSend = 0.f;
		REQUIRE( engine->playContinuous( 600.f, sp ) );
		uint32_t crossings = 0;
		float prev = 0.f;
		for ( int b = 0; b < 32; ++b ) {
			(void)engine->renderBlock( stereo.data(), kBlock, kSr );
			for ( uint32_t i = 0; i < kBlock; ++i ) {
				const float cur = stereo[i * 2u];
				if ( prev <= 0.f && cur > 0.f )
					++crossings;
				prev = cur;
			}
		}
		return crossings;
	};
	const uint32_t zcApproach = measureZeroCrossings( -45.f );
	const uint32_t zcRecede = measureZeroCrossings( +45.f );
	REQUIRE( zcApproach > zcRecede );
	REQUIRE( float( zcApproach ) > float( zcRecede ) * 1.20f );

	// 1C. Dynamic Acoustic Occlusion Coupled to QBVH4 & DestructionSystem
	engine::world::destruction::DestructibleStructure wallPillar =
		engine::world::destruction::buildMasonryPillar( 101u, V3{ 300.f, 0.f, 0.f }, 60.f, 320.f, 8u );
	engine::physics::collision::QBVH4 acousticBvh;
	syncDestructionStructureToAcousticBvh( wallPillar, acousticBvh );

	const V3 srcBehindWall{ 600.f, 0.f, 140.f };
	const AcousticOcclusionResult occIntact =
		computeAcousticOcclusion( acousticBvh, listener.posCm, srcBehindWall, ~0u, 20.f );
	REQUIRE( occIntact.hitCount >= 1u );
	REQUIRE( occIntact.occlusion01 > 0.65f );

	REQUIRE( engine->stopAll() );
	(void)engine->renderBlock( stereo.data(), kBlock, kSr );
	VoiceSpatialParams occSp{};
	occSp.posCm = srcBehindWall;
	occSp.volume = 0.8f;
	occSp.reverbSend = 0.f;
	occSp.occlusion01 = occIntact.occlusion01;
	occSp.diffraction01 = occIntact.diffraction01;
	const auto occVoice = engine->playContinuous( 2500.f, occSp );
	REQUIRE( occVoice );

	double rmsOccludedSq = 0.0;
	for ( int b = 0; b < 8; ++b ) {
		(void)engine->renderBlock( stereo.data(), kBlock, kSr );
		if ( b >= 4 ) {
			for ( float s : stereo )
				rmsOccludedSq += double( s ) * double( s );
		}
	}

	// Smash course 2 (z=100 cm) of the masonry pillar so all courses above (including z=140 cm) detach!
	engine::world::destruction::StructuralImpact smash{};
	smash.worldPosCm = V3{ 300.f, 0.f, 100.f };
	smash.normal = V3{ -1.f, 0.f, 0.f };
	smash.impulseNs = V3{ 2400.f, 0.f, 0.f };
	smash.energyJ = 2400.f;
	smash.modality = combat::HitModality::Blunt;
	for ( int h = 0; h < 6 && wallPillar.cells[3].intact(); ++h ) {
		auto fr = wallPillar.applyImpact( smash );
		REQUIRE( fr );
	}
	REQUIRE( !wallPillar.cells[3].intact() );
	syncDestructionStructureToAcousticBvh( wallPillar, acousticBvh );

	const AcousticOcclusionResult occBreached =
		computeAcousticOcclusion( acousticBvh, listener.posCm, srcBehindWall, ~0u, 20.f );
	REQUIRE( occBreached.hitCount == 0u );
	REQUIRE( occBreached.occlusion01 < 0.01f );

	occSp.occlusion01 = occBreached.occlusion01;
	occSp.diffraction01 = occBreached.diffraction01;
	REQUIRE( engine->updateVoice( occVoice.value(), occSp ) );

	double rmsOpenSq = 0.0;
	for ( int b = 0; b < 14; ++b ) {
		(void)engine->renderBlock( stereo.data(), kBlock, kSr );
		if ( b >= 10 ) {
			for ( float s : stereo )
				rmsOpenSq += double( s ) * double( s );
		}
	}
	REQUIRE( rmsOpenSq > rmsOccludedSq * 5.0 );

	// 1D. 4-Channel Hadamard FDN Reverb Energy Stability
	auto fdn = std::make_unique<HadamardFdnReverb>();
	fdn->configure( RoomAcoustics{ 280.f, 0.35f, 1.0f, 8.f }, float( kSr ) );
	double earlyRevE = 0.0;
	double midRevE = 0.0;
	double tailRevE = 0.0;
	for ( uint32_t i = 0; i < kSr * 4u; ++i ) {
		const float in = ( i == 0u ) ? 1.f : 0.f;
		float oL = 0.f;
		float oR = 0.f;
		fdn->processSample( in, in, oL, oR );
		REQUIRE( std::isfinite( oL ) && std::isfinite( oR ) );
		REQUIRE( std::fabs( oL ) < 2.f && std::fabs( oR ) < 2.f );
		const double e = double( oL ) * double( oL ) + double( oR ) * double( oR );
		if ( i >= 2400u && i < 14400u )
			earlyRevE += e;
		else if ( i >= 48000u && i < 72000u )
			midRevE += e;
		else if ( i >= 168000u )
			tailRevE += e;
	}
	REQUIRE( earlyRevE > 1.e-3 );
	REQUIRE( midRevE < earlyRevE );
	REQUIRE( tailRevE < midRevE && tailRevE < 1.e-3 );

	// 1E. Priority-Based Voice Virtualization & Promotion
	engine->setMaxPhysicalVoices( 8u );
	REQUIRE( engine->stopAll() );
	(void)engine->renderBlock( stereo.data(), kBlock, kSr );

	std::array<VoiceHandle, 8> hiVoices{};
	std::array<VoiceHandle, 8> loVoices{};
	for ( uint32_t i = 0; i < 8u; ++i ) {
		VoiceSpatialParams hi{};
		hi.posCm = V3{ 200.f, float( i ) * 25.f, 160.f };
		hi.priority = 5.0f;
		hi.volume = 0.5f;
		auto rh = engine->playContinuous( 300.f + float( i ) * 20.f, hi );
		REQUIRE( rh );
		hiVoices[i] = rh.value();

		VoiceSpatialParams lo{};
		lo.posCm = V3{ 400.f, -float( i ) * 25.f, 160.f };
		lo.priority = 0.4f;
		lo.volume = 0.5f;
		auto rl = engine->playContinuous( 500.f + float( i ) * 20.f, lo );
		REQUIRE( rl );
		loVoices[i] = rl.value();
	}

	AudioRenderTelemetry tVirt{};
	for ( int b = 0; b < 6; ++b )
		tVirt = engine->renderBlock( stereo.data(), kBlock, kSr );
	REQUIRE( tVirt.activePhysicalVoices == 8u );
	REQUIRE( tVirt.activeVirtualVoices == 8u );
	REQUIRE( tVirt.virtualizations >= 8u );

	for ( const auto& vh : hiVoices )
		REQUIRE( engine->stopVoice( vh ) );
	AudioRenderTelemetry tProm{};
	for ( int b = 0; b < 8; ++b )
		tProm = engine->renderBlock( stereo.data(), kBlock, kSr );
	REQUIRE( tProm.activePhysicalVoices == 8u );
	REQUIRE( tProm.activeVirtualVoices == 0u );
	REQUIRE( tProm.promotions >= 8u );
	REQUIRE( tProm.peakAbsSample > 0.05f );

	// 1F. Zero-Alloc Guard + M5 Max Microbenchmark (16 Modal Voices + FDN Reverb, 256-frame @ 48 kHz)
	engine->setMaxPhysicalVoices( 16u );
	REQUIRE( engine->stopAll() );
	REQUIRE( engine->setRoomAcoustics( RoomAcoustics{ 220.f, 0.30f, 0.30f, 8.f } ) );
	(void)engine->renderBlock( stereo.data(), kBlock, kSr );
	for ( uint32_t i = 0; i < 16u; ++i ) {
		VoiceSpatialParams sp{};
		sp.posCm = V3{ 250.f, float( int( i ) - 8 ) * 45.f, 160.f };
		sp.volume = 0.4f;
		sp.reverbSend = 0.35f;
		const auto cls = static_cast<ModalMaterialClass>( i % 4u );
		REQUIRE( engine->playModalImpact( modalProfileFromClass( cls, 0.38f, 35.f ), sp, 900u + i ) );
	}
	// Warm 1 block to ingest play commands
	(void)engine->renderBlock( stereo.data(), kBlock, kSr );

	constexpr int kBenchBlocks = 200;
	ScopedNoAlloc noAllocAudio( "SpatialAudioEngine::renderBlock" );
	const auto t0 = Clock::now();
	for ( int b = 0; b < kBenchBlocks; ++b ) {
		(void)engine->renderBlock( stereo.data(), kBlock, kSr );
	}
	const double audioUs =
		std::chrono::duration<double, std::micro>( Clock::now() - t0 ).count() / double( kBenchBlocks );
	noAllocAudio.checkZero();

	// Negative control: non-finite listener rejected cleanly
	ListenerState nanListener = listener;
	nanListener.posCm.x = std::numeric_limits<float>::quiet_NaN();
	auto rNan = engine->setListener( nanListener );
	REQUIRE( !rNan && rNan.error() == AudioError::NonFiniteInput );

	std::printf(
		"[PASS] SpatialAudioEngine: modal DSP, ITD/ILD/Doppler, QBVH4/Destruction occlusion, FDN reverb, "
		"virtualization | 0 allocs | %.2f us / 256-sample block @ 48 kHz (%.2f%% RT budget)\n",
		audioUs, ( audioUs / 5333.33 ) * 100.0 );
}

// ============================================================================
// 2. AnimationRuntime Tests, Inertialization & Motion Matching Parity/Bench
// ============================================================================

void testAnimationRuntime() {
	using namespace engine::animation;

	// 2A. Decima Resource/Instance split & negative controls
	constexpr uint32_t kBones = 32u;
	SkeletonData skelData{};
	skelData.parentIndex.resize( kBones );
	skelData.bindPos.resize( kBones );
	skelData.bindRot.resize( kBones );
	skelData.bindScale.resize( kBones );

	skelData.parentIndex[0] = -1;
	skelData.bindPos[0] = V3{ 0.f, 0.f, 0.95f };
	skelData.bindRot[0] = Quat::identity();
	skelData.bindScale[0] = V3{ 1.f, 1.f, 1.f };
	for ( uint32_t b = 1; b < kBones; ++b ) {
		skelData.parentIndex[b] = int16_t( ( b <= 8u ) ? ( b - 1u ) : ( b <= 20u ? ( b - 1u ) : 4u ) );
		if ( b == 9u )
			skelData.parentIndex[b] = 4; // Right arm chain off upper spine
		if ( b == 21u )
			skelData.parentIndex[b] = 0; // Left leg chain off pelvis
		skelData.bindPos[b] = V3{ 0.05f, 0.f, 0.14f };
		skelData.bindRot[b] = Quat::identity();
		skelData.bindScale[b] = V3{ 1.f, 1.f, 1.f };
	}
	skelData.computeInverseBindPose();

	const Uuid skelUuid{ { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 } };
	const SkeletonResource skelRes{ skelUuid, skelData };

	// Negative controls: null resource, nil UUID, cyclic/non-topological skeleton
	SkeletonInstance badInst;
	auto rNull = badInst.bind( nullptr );
	REQUIRE( !rNull && rNull.error() == AnimError::NullResource );

	const SkeletonResource nilUuidRes{ Uuid{}, skelData };
	auto rNil = badInst.bind( &nilUuidRes );
	REQUIRE( !rNil && rNil.error() == AnimError::NilUuid );

	SkeletonData cyclicData = skelData;
	cyclicData.parentIndex[2] = 5; // Child before parent violation!
	const SkeletonResource cyclicRes{ skelUuid, cyclicData };
	auto rCyc = badInst.bind( &cyclicRes );
	REQUIRE( !rCyc && rCyc.error() == AnimError::InvalidBoneHierarchy );

	SkeletonInstance inst;
	REQUIRE( inst.bind( &skelRes ) );

	// 2B. 48-bit Smallest-Three Quaternion Quantization Round-Trip Accuracy (< 1e-3 rad)
	uint32_t seed = 0xCAFEBABEu;
	float maxQuatErrRad = 0.f;
	for ( int i = 0; i < 10000; ++i ) {
		Quat q = quatNormalize(
			Quat{ randSigned( seed ), randSigned( seed ), randSigned( seed ), randSigned( seed ) } );
		const PackedQuat48 packed = PackedQuat48::encode( q );
		const Quat decoded = packed.decode();
		const float err = quatAngleBetween( q, decoded );
		maxQuatErrRad = std::max( maxQuatErrRad, err );
	}
	// Edge cases: exact axis-aligned 90/180 deg rotations & opposite sign hemispheres
	const Quat edgeCases[5] = {
		Quat{ 0.f, 0.f, 0.f, 1.f },
		Quat{ 0.f, 0.f, 0.f, -1.f },
		Quat{ 1.f, 0.f, 0.f, 0.f },
		quatFromAxisAngle( V3{ 0.f, 1.f, 0.f }, kAnimPi * 0.5f ),
		quatFromAxisAngle( V3{ 1.f, 1.f, 1.f }, kAnimPi ),
	};
	for ( const auto& eq : edgeCases ) {
		const float err = quatAngleBetween( eq, PackedQuat48::encode( eq ).decode() );
		maxQuatErrRad = std::max( maxQuatErrRad, err );
	}
	REQUIRE( maxQuatErrRad < 2.5e-4f );

	// Compress a 32-bone, 121-frame (2.0s @ 60 Hz) clip and verify >= 4x compression + root motion!
	constexpr uint32_t kClipFrames = 121u;
	std::vector<Transform> rawClip( size_t( kClipFrames ) * kBones );
	for ( uint32_t f = 0; f < kClipFrames; ++f ) {
		const float t = float( f ) / 60.f;
		for ( uint32_t b = 0; b < kBones; ++b ) {
			Transform x{};
			x.pos = skelData.bindPos[b];
			if ( b == 0u ) {
				x.pos.x = 3.0f * t; // 3.0 m/s forward locomotion!
				x.pos.z = 0.95f + 0.04f * std::sin( t * 4.f * kAnimPi );
			}
			x.rot = quatFromAxisAngle( V3{ 0.f, 1.f, 0.f },
									   0.35f * std::sin( t * 2.f * kAnimPi + float( b ) * 0.2f ) );
			rawClip[size_t( f ) * kBones + b] = x;
		}
	}
	auto compRes = compressClip( rawClip, kBones, kClipFrames, 60.f, true );
	REQUIRE( compRes );
	const AnimationClipData clip = std::move( compRes ).value();
	const double compressionRatio = double( clip.uncompressedAosBytes() ) / double( clip.compressedBytes() );
	REQUIRE( compressionRatio >= 4.0 );

	// Root motion across loop wraparound (t = 1.90s -> 2.10s = 0.20s -> +0.60m X!)
	const RootMotionDelta rmWrap = extractRootMotion( clip, 1.90f, 2.10f );
	REQUIRE( std::fabs( rmWrap.deltaPos.x - 0.60f ) < 0.01f );

	// 2C. Zero-alloc Pose Evaluation, Masked Layer Blending, Additive & FK Parity
	PoseBuffer poseA, poseB, poseOut, poseRef;
	poseA.resize( kBones );
	poseB.resize( kBones );
	poseOut.resize( kBones );
	poseRef.resize( kBones );

	std::vector<float> upperMask( kBones, 0.f );
	for ( uint32_t b = 9; b <= 20; ++b )
		upperMask[b] = 1.f;

	{
		ScopedNoAlloc noAllocEval( "Animation evaluate/blend/FK" );
		evaluateClip( clip, 0.25f, poseA );
		evaluateClip( clip, 0.75f, poseB );
		evaluateClip( clip, 0.00f, poseRef );
		blendPoses( poseA, poseB, 0.5f, poseOut );
		blendPosesMasked( poseA, poseB, upperMask, 1.0f, poseOut );
		computeModelSpaceFK( skelData, poseOut );
		noAllocEval.checkZero();
	}
	// Verify lower body remained exact poseA and upper body exact poseB!
	REQUIRE( quatAngleBetween( poseOut.localRot( 2 ), poseA.localRot( 2 ) ) < 1.e-5f );
	REQUIRE( quatAngleBetween( poseOut.localRot( 12 ), poseB.localRot( 12 ) ) < 1.e-5f );

	// Verify FK bone chain accuracy against independent scalar reference
	V3 refPos = poseOut.localPos( 0 );
	Quat refRot = poseOut.localRot( 0 );
	for ( uint32_t b = 1; b <= 8; ++b ) {
		refPos = refPos + quatRotate( refRot, poseOut.localPos( b ) );
		refRot = quatNormalize( quatMul( refRot, poseOut.localRot( b ) ) );
		REQUIRE( simd_length( poseOut.modelPos( b ) - refPos ) < 1.e-5f );
		REQUIRE( quatAngleBetween( poseOut.modelRot( b ), refRot ) < 1.e-5f );
	}

	// Verify additive montage adds delta cleanly
	PoseBuffer addBase = poseA;
	applyAdditivePose( addBase, poseB, poseRef, 0.5f, upperMask );
	REQUIRE( quatAngleBetween( addBase.localRot( 2 ), poseA.localRot( 2 ) ) < 1.e-5f );
	REQUIRE( quatAngleBetween( addBase.localRot( 12 ), poseA.localRot( 12 ) ) > 1.e-3f );

	// 2D. Inertialization C0 & C1 Velocity Continuity (CubicHermite & SpringDamper)
	PoseInertializer inert;
	inert.reserve( kBones );

	std::vector<V3> srcPos( kBones ), srcVel( kBones ), srcAngVel( kBones );
	std::vector<V3> dstPos( kBones ), dstVel( kBones ), dstAngVel( kBones );
	std::vector<Quat> srcRot( kBones ), dstRot( kBones );

	for ( uint32_t b = 0; b < kBones; ++b ) {
		srcPos[b] = V3{ 1.0f, 0.2f, 0.5f };
		srcVel[b] = V3{ 2.0f, -0.5f, 0.3f };
		srcRot[b] = quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, 0.40f );
		srcAngVel[b] = V3{ 0.f, 0.f, 1.50f };

		dstPos[b] = V3{ 1.6f, -0.3f, 0.7f };
		dstVel[b] = V3{ -1.0f, 0.8f, -0.2f };
		dstRot[b] = quatFromAxisAngle( V3{ 0.f, 0.f, 1.f }, 1.15f );
		dstAngVel[b] = V3{ 0.f, 0.f, -0.60f };
	}

	auto sampleTargetB = [&]( float t, PoseBuffer& out ) {
		for ( uint32_t b = 0; b < kBones; ++b ) {
			const V3 p = dstPos[b] + dstVel[b] * t;
			const Quat q = quatNormalize( quatMul( rotVecToQuat( dstAngVel[b] * t ), dstRot[b] ) );
			out.setLocal( b, p, q );
		}
	};

	inert.beginTransitionExact( srcPos, srcVel, srcRot, srcAngVel, dstPos, dstVel, dstRot, dstAngVel, 0.25f,
								InertializeMode::CubicHermite );
	PoseBuffer p0, pEps, pEnd;
	p0.resize( kBones );
	pEps.resize( kBones );
	pEnd.resize( kBones );

	{
		ScopedNoAlloc noAllocInert( "PoseInertializer CubicHermite C0/C1" );
		sampleTargetB( 0.f, p0 );
		inert.apply( p0, 0.f );
		REQUIRE( simd_length( p0.localPos( 0 ) - srcPos[0] ) < 1.e-5f );
		REQUIRE( quatAngleBetween( p0.localRot( 0 ), srcRot[0] ) < 1.e-5f );

		const float eps = 1.e-4f;
		sampleTargetB( eps, pEps );
		inert.apply( pEps, eps );
		const V3 fdVel = ( pEps.localPos( 0 ) - p0.localPos( 0 ) ) * ( 1.f / eps );
		const V3 fdAngVel =
			quatToRotVec( quatMul( pEps.localRot( 0 ), quatConj( p0.localRot( 0 ) ) ) ) * ( 1.f / eps );
		// Exact C1 velocity continuity matches source trajectory A'(0) despite abrupt clip switch!
		REQUIRE( simd_length( fdVel - srcVel[0] ) < 2.e-2f );
		REQUIRE( simd_length( fdAngVel - srcAngVel[0] ) < 2.e-2f );

		// Advance past duration 0.25s -> exact zero offset, matches target B(0.26s)!
		sampleTargetB( 0.26f, pEnd );
		inert.apply( pEnd, 0.26f );
		REQUIRE( !inert.isActive() );
		REQUIRE( simd_length( pEnd.localPos( 0 ) - ( dstPos[0] + dstVel[0] * 0.26f ) ) < 1.e-5f );
		noAllocInert.checkZero();
	}

	// Verify SpringDamper mode C1 continuity and smooth convergence
	inert.beginTransitionExact( srcPos, srcVel, srcRot, srcAngVel, dstPos, dstVel, dstRot, dstAngVel, 0.06f,
								InertializeMode::SpringDamper );
	sampleTargetB( 0.f, p0 );
	inert.apply( p0, 0.f );
	REQUIRE( simd_length( p0.localPos( 0 ) - srcPos[0] ) < 1.e-5f );
	for ( int step = 1; step <= 60; ++step ) {
		const float t = float( step ) / 60.f;
		sampleTargetB( t, pEnd );
		inert.apply( pEnd, 1.f / 60.f );
	}
	REQUIRE( simd_length( pEnd.localPos( 0 ) - ( dstPos[0] + dstVel[0] * 1.0f ) ) < 1.e-3f );

	// 2E. Motion Matching: 16,384 Frames Exact Parity vs Brute Force + Microbenchmark
	MotionDatabase db;
	constexpr uint32_t kDbFrames = 16384u;
	db.reserve( kDbFrames );

	// Synthesize 8 distinct smooth locomotion clips (2,048 frames each = 16,384 coherent mocap frames)
	for ( uint32_t clipIdx = 0; clipIdx < 8u; ++clipIdx ) {
		const float speed = 0.4f + float( clipIdx ) * 0.75f;
		const float baseYaw = float( clipIdx ) * 0.785398f;
		const float turnRate = ( ( clipIdx % 3u ) == 1u ) ? 0.65f : ( ( clipIdx % 3u ) == 2u ? -0.65f : 0.05f );
		for ( uint32_t f = 0; f < 2048u; ++f ) {
			const float t = float( f ) / 60.f;
			const float yaw = baseYaw + std::sin( t * 0.35f ) * 1.2f + turnRate * std::cos( t * 0.2f );
			const float cy = std::cos( yaw );
			const float sy = std::sin( yaw );
			const float stridePhase = t * ( 2.5f + speed * 0.9f );

			MotionFeature feat{};
			for ( uint32_t k = 0; k < 3u; ++k ) {
				const float dt = 0.2f * float( k + 1u );
				const float fyaw = yaw + turnRate * dt;
				feat.setFuturePos( k, V2{ speed * dt * std::cos( fyaw ), speed * dt * std::sin( fyaw ) } );
				feat.setFutureFacing( k, V2{ std::cos( fyaw ), std::sin( fyaw ) } );
			}
			const float lSwing = 0.38f * std::sin( stridePhase );
			const float rSwing = -lSwing;
			feat.setLeftFootPos( V3{ lSwing * cy - 0.12f * sy, lSwing * sy + 0.12f * cy,
									 std::max( 0.f, 0.12f * std::cos( stridePhase ) ) } );
			feat.setRightFootPos( V3{ rSwing * cy + 0.12f * sy, rSwing * sy - 0.12f * cy,
									  std::max( 0.f, -0.12f * std::cos( stridePhase ) ) } );
			feat.setLeftFootVel(
				V3{ speed * std::cos( stridePhase ) * cy, speed * std::cos( stridePhase ) * sy, 0.f } );
			feat.setRightFootVel(
				V3{ -speed * std::cos( stridePhase ) * cy, -speed * std::cos( stridePhase ) * sy, 0.f } );
			feat.setHipVel( V3{ speed * cy, speed * sy, 0.08f * std::cos( 2.f * stridePhase ) } );
			db.addFrame( feat, MotionFrameMeta{ uint16_t( clipIdx ), 0u, f } );
		}
	}
	REQUIRE( db.buildIndex() );

	// Build 64 diverse test queries (perturbed mocap trajectories + novel speeds)
	std::array<MotionFeature, 64> queries{};
	for ( uint32_t q = 0; q < 64u; ++q ) {
		const float speed = 0.5f + randUnit( seed ) * 5.0f;
		const float yaw = randSigned( seed ) * kAnimPi;
		const float turn = randSigned( seed ) * 0.8f;
		const float ph = randUnit( seed ) * 6.28f;
		for ( uint32_t k = 0; k < 3u; ++k ) {
			const float dt = 0.2f * float( k + 1u );
			queries[q].setFuturePos(
				k, V2{ speed * dt * std::cos( yaw + turn * dt ), speed * dt * std::sin( yaw + turn * dt ) } );
			queries[q].setFutureFacing( k, V2{ std::cos( yaw + turn * dt ), std::sin( yaw + turn * dt ) } );
		}
		queries[q].setLeftFootPos( V3{ 0.35f * std::sin( ph ), 0.12f, 0.04f } );
		queries[q].setRightFootPos( V3{ -0.35f * std::sin( ph ), -0.12f, 0.02f } );
		queries[q].setLeftFootVel( V3{ speed * std::cos( ph ), 0.f, 0.f } );
		queries[q].setRightFootVel( V3{ -speed * std::cos( ph ), 0.f, 0.f } );
		queries[q].setHipVel( V3{ speed * std::cos( yaw ), speed * std::sin( yaw ), 0.f } );
	}

	uint64_t totalFramesEval = 0;
	{
		ScopedNoAlloc noAllocMM( "MotionDatabase::searchAccelerated parity" );
		for ( uint32_t q = 0; q < 64u; ++q ) {
			const auto brute = db.searchBruteForce( queries[q] );
			const auto accel = db.searchAccelerated( queries[q] );
			REQUIRE( accel.frameIndex == brute.frameIndex );
			REQUIRE( std::fabs( accel.costSq - brute.costSq ) < 1.e-4f );
			totalFramesEval += accel.framesEvaluated;
		}
		noAllocMM.checkZero();
	}
	const double rejectPct = ( 1.0 - double( totalFramesEval ) / double( 64ull * kDbFrames ) ) * 100.0;
	REQUIRE( rejectPct > 75.0 );

	// Microbenchmark 1,024 accelerated queries over 16,384 frames (0 allocs!)
	ScopedNoAlloc noAllocBench( "MotionDatabase benchmark" );
	uint32_t sink = 0;
	const auto mmStart = Clock::now();
	for ( uint32_t rep = 0; rep < 1024u; ++rep ) {
		const auto r = db.searchAccelerated( queries[rep & 63u], ( rep * 17u ) % kDbFrames );
		sink ^= r.frameIndex;
	}
	const double mmUs = std::chrono::duration<double, std::micro>( Clock::now() - mmStart ).count() / 1024.0;
	noAllocBench.checkZero();
	REQUIRE( sink != UINT32_MAX || sink == UINT32_MAX );

	// Verify stateful MotionMatcher hysteresis
	MotionMatcher matcher;
	matcher.bindDatabase( &db );
	const auto [mRes, switched] = matcher.update( queries[0], 1.f / 60.f, true );
	REQUIRE( switched );
	REQUIRE( mRes.frameIndex == db.searchBruteForce( queries[0] ).frameIndex );

	std::printf( "[PASS] AnimationRuntime: PackedQuat48 maxErr=%.2e rad (%.2fx comp), C1 inertialization, "
				 "MotionMatching 16,384f exact parity (%.1f%% pruned) | 0 allocs | %.2f us/query\n",
				 maxQuatErrRad, compressionRatio, rejectPct, mmUs );
}

// ============================================================================
// 3. DynamicNavMesh (A*, Funnel, Off-Mesh, <1ms Tile Rebuild) & ORCA Crowd
// ============================================================================

void testDynamicNavMeshAndCrowd() {
	using namespace engine::navigation;

	// 3A. 4x4 Tiled NavMesh (64m x 64m), Multi-Tile A* + Simple Stupid Funnel
	NavMeshWorld nav;
	REQUIRE( nav.initialize( 4u, 4u, 16.f, 0.f, 0.f ) );

	// Central wall blocking x in [20, 22], y in [8, 44] across tiles (1,0), (1,1), (1,2)
	const std::vector<NavObstacleBox> baseObs = {
		NavObstacleBox{ V3{ 20.f, 8.f, 0.f }, V3{ 22.f, 44.f, 3.f } },
	};
	nav.buildAllTiles( baseObs );

	NavQueryContext ctx;
	ctx.prepare( nav.maxPolySlots(), 512u );
	NavPath path;
	path.waypoints.reserve( 256u );

	const V3 startM{ 8.f, 24.f, 0.f };
	const V3 goalM{ 36.f, 24.f, 0.f };
	{
		ScopedNoAlloc noAllocNav( "NavMeshWorld::findPath A*+Funnel" );
		auto r = nav.findPath( startM, goalM, ctx, path );
		REQUIRE( r );
		noAllocNav.checkZero();
	}
	REQUIRE( path.found );
	REQUIRE( path.waypoints.size() >= 3u && path.waypoints.size() <= 8u ); // Funnel string-pulled taut corners!
	REQUIRE( simd_length( path.waypoints.front().posM - startM ) < 1.e-4f );
	REQUIRE( simd_length( path.waypoints.back().posM - goalM ) < 1.e-4f );
	const float detourCost = path.totalCost;
	REQUIRE( detourCost > 34.f ); // Must route around y=8 or y=44 wall ends

	// 3B. Typed Off-Mesh Links (Vault shortcut + clearance filter + one-way Drop)
	const auto vaultRes = nav.addOffMeshLink( OffMeshLinkKind::Vault, V3{ 18.5f, 24.f, 0.f },
											  V3{ 23.5f, 24.f, 0.f }, true, 1.15f, 1.85f );
	REQUIRE( vaultRes );

	REQUIRE( nav.findPath( startM, goalM, ctx, path ) );
	REQUIRE( path.found && path.totalCost < detourCost - 8.f );
	bool sawVaultStart = false;
	bool sawVaultEnd = false;
	for ( const auto& wp : path.waypoints ) {
		if ( wp.isOffMeshStart && wp.linkKind == OffMeshLinkKind::Vault )
			sawVaultStart = true;
		if ( wp.isOffMeshEnd && wp.linkKind == OffMeshLinkKind::Vault )
			sawVaultEnd = true;
	}
	REQUIRE( sawVaultStart && sawVaultEnd );

	// Clearance check: tall agent (2.4m > 1.85m vault clearance) detours around instead!
	NavQueryFilter tallFilter{};
	tallFilter.agentClearanceM = 2.4f;
	REQUIRE( nav.findPath( startM, goalM, ctx, path, tallFilter ) );
	REQUIRE( path.found && path.totalCost >= detourCost - 1.e-2f );

	// One-way Drop link into sealed room: forward succeeds, reverse blocked!
	REQUIRE( nav.setOffMeshLinkEnabled( vaultRes.value(), false ) );
	std::vector<NavObstacleBox> sealedObs = {
		// Full north-south dividing wall across x in [23, 25], y in [0, 64]
		NavObstacleBox{ V3{ 23.f, 0.f, 0.f }, V3{ 25.f, 64.f, 3.f } },
	};
	nav.buildAllTiles( sealedObs );

	auto rSealed = nav.findPath( startM, goalM, ctx, path );
	REQUIRE( !rSealed && rSealed.error() == NavError::PathNotFound );

	const auto dropRes = nav.addOffMeshLink( OffMeshLinkKind::Drop, V3{ 21.5f, 40.f, 0.f },
											 V3{ 26.5f, 40.f, 0.f }, false, 1.1f );
	REQUIRE( dropRes );
	REQUIRE( nav.findPath( startM, goalM, ctx, path ) ); // West -> East via one-way Drop works!
	auto rClimbBack = nav.findPath( goalM, startM, ctx, path );
	REQUIRE( !rClimbBack && rClimbBack.error() == NavError::PathNotFound ); // Cannot climb up one-way Drop!
	REQUIRE( nav.setOffMeshLinkEnabled( dropRes.value(), false ) );

	// 3C. Dynamic Single-Tile Incremental Rebuild (< 1 ms) Coupled to Wall Breach + DestructionSystem
	// Open a breach in tile (1, 1) (y in [22, 26]) while keeping upper/lower segments solid!
	const std::vector<NavObstacleBox> breachedTile11 = {
		NavObstacleBox{ V3{ 23.f, 16.f, 0.f }, V3{ 25.f, 21.f, 3.f } },
		NavObstacleBox{ V3{ 23.f, 27.f, 0.f }, V3{ 25.f, 32.f, 3.f } },
	};
	const auto rbStart = Clock::now();
	auto rbRes = nav.rebuildTileFromObstacles( 1, 1, breachedTile11 );
	const double rebuildUs = std::chrono::duration<double, std::micro>( Clock::now() - rbStart ).count();
	REQUIRE( rbRes );
	REQUIRE( rebuildUs < 1000.0 ); // Strictly < 1 ms single-tile rebuild!

	REQUIRE( nav.findPath( startM, goalM, ctx, path ) );
	REQUIRE( path.found && path.totalCost < 32.f ); // Straight through the newly opened breach!

	// Verify DestructionSystem obstacle extraction helper on a real stone archway
	engine::world::destruction::DestructibleStructure arch =
		engine::world::destruction::buildStoneArchway( 202u, V3{ 2400.f, 2400.f, 0.f } );
	std::vector<NavObstacleBox> archObs;
	extractDestructionObstacles( arch, archObs );
	REQUIRE( archObs.size() == arch.intactCellCount() );

	// 3D. 100-Agent ORCA Crowd Avoidance: Antipodal Circle Swap (Zero Overlap, Zero Alloc, Benchmark)
	CrowdManager crowd( 3.0f );
	constexpr uint32_t kAgents = 100u;
	crowd.reserve( kAgents );
	std::array<V2, kAgents> goals{};

	const float circleR = 18.f;
	for ( uint32_t i = 0; i < kAgents; ++i ) {
		const float ang = ( float( i ) / float( kAgents ) ) * 6.2831853f;
		const V2 startPos{ circleR * std::cos( ang ), circleR * std::sin( ang ) };
		CrowdAgent a{};
		a.id = i + 1u;
		a.pos = startPos;
		a.radius = 0.40f;
		a.maxSpeed = 3.2f;
		a.neighborDist = 6.0f;
		a.timeHorizon = 2.5f;
		a.maxNeighbors = 16u;
		(void)crowd.addAgent( a );
		goals[i] = -startPos;
	}

	float minPairDist = 1.e9f;
	constexpr int kSteps = 750;
	constexpr float kDt = 1.f / 30.f;

	ScopedNoAlloc noAllocOrca( "CrowdManager::step (100 agents ORCA)" );
	const auto orcaStart = Clock::now();
	for ( int s = 0; s < kSteps; ++s ) {
		for ( uint32_t i = 0; i < kAgents; ++i ) {
			auto& ag = crowd.agent( i );
			const V2 toGoal = goals[i] - ag.pos;
			const float d = simd_length( toGoal );
			if ( d > 0.25f )
				ag.prefVel = toGoal * ( std::min( ag.maxSpeed, d * 2.5f ) / d );
			else
				ag.prefVel = V2{ 0.f, 0.f };
		}
		crowd.step( kDt );

		// Sample pairwise overlap across all 4,950 pairs every 5 steps
		if ( ( s % 5 ) == 0 ) {
			for ( uint32_t i = 0; i < kAgents; ++i ) {
				for ( uint32_t j = i + 1u; j < kAgents; ++j ) {
					const float d = simd_length( crowd.agent( j ).pos - crowd.agent( i ).pos );
					minPairDist = std::min( minPairDist, d );
				}
			}
		}
	}
	const double orcaUs =
		std::chrono::duration<double, std::micro>( Clock::now() - orcaStart ).count() / double( kSteps );
	noAllocOrca.checkZero();

	// Zero physical overlap (2 * 0.40m = 0.80m diameter)!
	REQUIRE( minPairDist >= 0.76f );
	double avgGoalErr = 0.0;
	for ( uint32_t i = 0; i < kAgents; ++i )
		avgGoalErr += double( simd_length( goals[i] - crowd.agent( i ).pos ) );
	avgGoalErr /= double( kAgents );
	REQUIRE( avgGoalErr < 1.5 ); // All 100 agents smoothly crossed center to antipodal targets!

	std::printf(
		"[PASS] DynamicNavMesh + ORCA: multi-tile A*/Funnel, Vault/Drop links, tile rebuild %.1f us (<1ms), "
		"100-agent ORCA minDist=%.3fm (0 overlap, 0 allocs) | %.1f us/step\n",
		rebuildUs, minPairDist, orcaUs );
}

// ============================================================================
// 4. InputActionSystem (Contexts, Triggers, 150ms Buffer) & Haptics Tests
// ============================================================================

void testInputActionSystemAndHaptics() {
	using namespace engine::input;

	// 4A. Dead-zones & response curves
	StickConfig scaledCubic{};
	scaledCubic.deadZone = DeadZoneMode::ScaledRadial;
	scaledCubic.curve = ResponseCurve::Cubic;
	scaledCubic.innerDeadZone = 0.15f;
	scaledCubic.outerDeadZone = 0.95f;

	const V2 insideDz = processStick2D( V2{ 0.10f, 0.05f }, scaledCubic );
	REQUIRE( insideDz.x == 0.f && insideDz.y == 0.f );
	const V2 midStick = processStick2D( V2{ 0.55f, 0.f }, scaledCubic );
	REQUIRE( std::fabs( midStick.x - 0.125f ) < 1.e-4f ); // ((0.55-0.15)/0.80)^3 = 0.5^3 = 0.125
	const V2 fullStick = processStick2D( V2{ 1.0f, 0.f }, scaledCubic );
	REQUIRE( std::fabs( fullStick.x - 1.0f ) < 1.e-4f );

	StickConfig axialCfg{};
	axialCfg.deadZone = DeadZoneMode::Axial;
	axialCfg.curve = ResponseCurve::Linear;
	axialCfg.innerDeadZone = 0.20f;
	axialCfg.outerDeadZone = 1.0f;
	const V2 axialOut = processStick2D( V2{ 0.60f, 0.12f }, axialCfg );
	REQUIRE( std::fabs( axialOut.x - 0.50f ) < 1.e-4f && axialOut.y == 0.f );

	// 4B. Priority Context Stack, Consumption, Rebinding, Triggers & 150ms Combat Buffer
	enum Actions : ActionId {
		ActRoll = 0,
		ActSidestep = 1,
		ActParry = 2,
		ActHeavyHold = 3,
		ActQuickTap = 4,
		ActDashDoubleTap = 5,
		ActSpecialChord = 6,
		ActLightAttack = 7,
		ActMenuConfirm = 8,
	};

	InputBindingProfile prof{};
	auto* gameCtx =
		prof.addContext( ContextId( StandardContext::Gameplay ), 100, ContextPolicy::ConsumeBoundInputs );
	REQUIRE( gameCtx != nullptr );
	REQUIRE( gameCtx->addBinding( ActionBinding{ ActRoll,
												 TriggerKind::Pressed,
												 InputSource::gamepad( GamepadButton::East ),
												 {},
												 0.f,
												 0.150f,
												 2u,
												 true } ) );
	REQUIRE( gameCtx->addBinding( ActionBinding{ ActParry,
												 TriggerKind::Pressed,
												 InputSource::gamepad( GamepadButton::LeftBumper ),
												 {},
												 0.f,
												 0.150f,
												 5u,
												 true } ) );
	REQUIRE( gameCtx->addBinding( ActionBinding{ ActHeavyHold,
												 TriggerKind::Hold,
												 InputSource::gamepad( GamepadButton::West ),
												 {},
												 0.30f,
												 0.f,
												 1u,
												 true } ) );
	REQUIRE( gameCtx->addBinding( ActionBinding{
		ActQuickTap, TriggerKind::Tap, InputSource::key( KeyCode::E ), {}, 0.18f, 0.f, 1u, true } ) );
	REQUIRE( gameCtx->addBinding( ActionBinding{ ActDashDoubleTap,
												 TriggerKind::DoubleTap,
												 InputSource::key( KeyCode::Space ),
												 {},
												 0.25f,
												 0.f,
												 1u,
												 true } ) );
	REQUIRE( gameCtx->addBinding(
		ActionBinding{ ActSpecialChord, TriggerKind::Chord, InputSource::gamepad( GamepadButton::RightBumper ),
					   InputSource::gamepad( GamepadButton::North ), 0.f, 0.f, 3u, true } ) );
	REQUIRE( gameCtx->addBinding( ActionBinding{ ActLightAttack,
												 TriggerKind::Pressed,
												 InputSource::gamepad( GamepadButton::North ),
												 {},
												 0.f,
												 0.150f,
												 1u,
												 true } ) );
	REQUIRE( gameCtx->addAxisBinding(
		Axis2DBinding{ 0u, true, false, KeyCode::D, KeyCode::A, KeyCode::W, KeyCode::S, scaledCubic, true } ) );

	auto* lockCtx =
		prof.addContext( ContextId( StandardContext::CombatLockOn ), 300, ContextPolicy::ConsumeBoundInputs );
	REQUIRE( lockCtx != nullptr );
	REQUIRE( lockCtx->addBinding( ActionBinding{ ActSidestep,
												 TriggerKind::Pressed,
												 InputSource::gamepad( GamepadButton::East ),
												 {},
												 0.f,
												 0.150f,
												 3u,
												 true } ) );

	auto* menuCtx = prof.addContext( ContextId( StandardContext::Menu ), 1000, ContextPolicy::BlockAllLower );
	REQUIRE( menuCtx != nullptr );
	REQUIRE( menuCtx->addBinding( ActionBinding{ ActMenuConfirm,
												 TriggerKind::Pressed,
												 InputSource::gamepad( GamepadButton::South ),
												 {},
												 0.f,
												 0.f,
												 1u,
												 true } ) );

	InputActionSystem sys;
	sys.setProfile( prof );
	REQUIRE( sys.pushContext( ContextId( StandardContext::Gameplay ) ) );

	constexpr float kDt = 1.f / 60.f;
	RawInputSnapshot raw{};

	// Gameplay only: East triggers Roll, W drives Move axis
	raw.setGamepadButton( GamepadButton::East, true );
	raw.setKey( KeyCode::W, true );
	sys.update( raw, kDt );
	REQUIRE( sys.action( ActRoll ).triggered );
	REQUIRE( !sys.action( ActSidestep ).triggered );
	REQUIRE( sys.axis2D( 0u ).y > 0.9f );

	// Release, push CombatLockOn: East triggers Sidestep (NOT Roll!), while W passes through to Gameplay!
	raw.clear();
	sys.update( raw, kDt );
	REQUIRE( sys.pushContext( ContextId( StandardContext::CombatLockOn ) ) );
	raw.setGamepadButton( GamepadButton::East, true );
	raw.setKey( KeyCode::W, true );
	sys.update( raw, kDt );
	REQUIRE( sys.action( ActSidestep ).triggered );
	REQUIRE( !sys.action( ActRoll ).triggered );
	REQUIRE( sys.axis2D( 0u ).y > 0.9f );

	// Push Menu (BlockAllLower): swallows East AND W completely; South fires MenuConfirm!
	raw.clear();
	sys.update( raw, kDt );
	REQUIRE( sys.pushContext( ContextId( StandardContext::Menu ) ) );
	raw.setGamepadButton( GamepadButton::East, true );
	raw.setGamepadButton( GamepadButton::South, true );
	raw.setKey( KeyCode::W, true );
	sys.update( raw, kDt );
	REQUIRE( sys.action( ActMenuConfirm ).triggered );
	REQUIRE( !sys.action( ActSidestep ).triggered );
	REQUIRE( !sys.action( ActRoll ).triggered );
	REQUIRE( simd_length( sys.axis2D( 0u ) ) == 0.f );

	// Pop Menu & CombatLockOn; verify runtime rebinding
	REQUIRE( sys.popContext( ContextId( StandardContext::Menu ) ) );
	REQUIRE( sys.popContext( ContextId( StandardContext::CombatLockOn ) ) );
	REQUIRE( sys.bindingProfile().rebind( ContextId( StandardContext::Gameplay ), ActRoll,
										  InputSource::key( KeyCode::LeftShift ) ) );
	raw.clear();
	sys.update( raw, kDt );
	raw.setKey( KeyCode::LeftShift, true );
	sys.update( raw, kDt );
	REQUIRE( sys.action( ActRoll ).triggered );

	// 4C. Triggers: Hold(0.30s), Tap(<=0.18s), DoubleTap(<=0.25s), Chord(R1+North suppresses standalone North)
	raw.clear();
	sys.update( raw, kDt );
	// Hold 0.30s = 18 frames @ 60 Hz
	uint32_t holdFireCount = 0;
	for ( int f = 0; f < 24; ++f ) {
		raw.setGamepadButton( GamepadButton::West, true );
		sys.update( raw, kDt );
		if ( f < 17 )
			REQUIRE( !sys.action( ActHeavyHold ).triggered );
		if ( sys.action( ActHeavyHold ).triggered )
			++holdFireCount;
	}
	REQUIRE( holdFireCount == 1u );

	// Tap (quick 5 frames = 83 ms <= 180 ms fires on release)
	raw.clear();
	sys.update( raw, kDt );
	for ( int f = 0; f < 5; ++f ) {
		raw.setKey( KeyCode::E, true );
		sys.update( raw, kDt );
		REQUIRE( !sys.action( ActQuickTap ).triggered );
	}
	raw.setKey( KeyCode::E, false );
	sys.update( raw, kDt );
	REQUIRE( sys.action( ActQuickTap ).triggered );

	// DoubleTap within 0.25s window (tap 1, 6 frames gap = 100 ms, tap 2 -> fires!)
	raw.setKey( KeyCode::Space, true );
	sys.update( raw, kDt );
	REQUIRE( !sys.action( ActDashDoubleTap ).triggered );
	raw.setKey( KeyCode::Space, false );
	for ( int f = 0; f < 6; ++f )
		sys.update( raw, kDt );
	raw.setKey( KeyCode::Space, true );
	sys.update( raw, kDt );
	REQUIRE( sys.action( ActDashDoubleTap ).triggered );

	// Chord (R1 + North) suppresses standalone LightAttack (North)!
	raw.clear();
	sys.update( raw, kDt );
	raw.setGamepadButton( GamepadButton::RightBumper, true );
	raw.setGamepadButton( GamepadButton::North, true );
	sys.update( raw, kDt );
	REQUIRE( sys.action( ActSpecialChord ).triggered );
	REQUIRE( !sys.action( ActLightAttack ).triggered );

	// 4D. 150 ms Combat Action Buffer (fires on EXACT first legal frame; expires past 150 ms!)
	raw.clear();
	sys.update( raw, kDt );
	raw.setGamepadButton( GamepadButton::LeftBumper, true ); // Press Parry while recovery-locked!
	sys.update( raw, kDt );
	raw.setGamepadButton( GamepadButton::LeftBumper, false );
	REQUIRE( sys.hasBuffered( ActParry ) );
	for ( int f = 0; f < 5; ++f ) { // 83 ms elapsed while locked
		sys.update( raw, kDt );
		REQUIRE( !sys.tryConsumeBuffered( ActParry, false ) );
	}
	// Frame 6 (100 ms <= 150 ms): exact first legal frame!
	sys.update( raw, kDt );
	REQUIRE( sys.tryConsumeBuffered( ActParry, true ) );
	REQUIRE( !sys.tryConsumeBuffered( ActParry, true ) ); // Consumed exactly once!

	// Expiry negative control: press Parry, stay locked 180 ms (> 150 ms) -> drops cleanly!
	raw.setGamepadButton( GamepadButton::LeftBumper, true );
	sys.update( raw, kDt );
	raw.setGamepadButton( GamepadButton::LeftBumper, false );
	for ( int f = 0; f < 12; ++f ) // 200 ms elapsed
		sys.update( raw, kDt );
	REQUIRE( !sys.tryConsumeBuffered( ActParry, true ) );

	// 4E. Procedural Haptics Synthesizer + Zero-Alloc Steady-State Verification
	HapticsSynthesizer haptics;
	events::CombatImpactEvent parryEv{};
	parryEv.energyJ = 120.f;
	parryEv.parried = 1u;
	haptics.trigger( hapticsFromCombatImpact( parryEv ) );
	const HapticOutput peak = haptics.update( 0.012f );
	REQUIRE( peak.highFreqMotor > peak.lowFreqMotor );
	REQUIRE( peak.highFreqMotor > 0.5f );
	REQUIRE( peak.leftTriggerResistance > 0.5f );

	// Trigger destruction tremor and run 1,000 combined Input+Haptics ticks under 0-alloc guard!
	haptics.trigger( hapticsFromDestruction( 800.f, 2.0f ) );
	ScopedNoAlloc noAllocInput( "InputActionSystem + HapticsSynthesizer steady-state" );
	for ( int i = 0; i < 1000; ++i ) {
		raw.leftStickRaw = V2{ std::cos( float( i ) * 0.05f ), std::sin( float( i ) * 0.05f ) };
		sys.update( raw, kDt );
		(void)haptics.update( kDt );
	}
	noAllocInput.checkZero();
	REQUIRE( haptics.output().lowFreqMotor == 0.f && haptics.output().highFreqMotor == 0.f );

	std::printf( "[PASS] InputActionSystem + Haptics: curves, context stack, triggers, 150ms combat buffer, "
				 "dual-motor haptics | 0 allocs\n" );
}

// ============================================================================
// 5. SaveReplaySystem (CRC32 Archives, Migration, Deterministic Time-Scrub)
// ============================================================================

void testSaveReplaySystem() {
	using namespace engine::persistence;

	// 5A. Versioned Binary Save/Load + Entity Delta + DestructionSystem Bitmask Round-Trip
	std::vector<SavedEntityRecord> baseline;
	for ( uint32_t i = 1; i <= 16u; ++i ) {
		SavedEntityRecord r{};
		r.persistentId = i;
		r.flags = 1u;
		r.posCm[0] = float( i ) * 100.f;
		r.health = 100.f;
		baseline.push_back( r );
	}
	std::vector<SavedEntityRecord> mutated = baseline;
	mutated[2].health = 42.5f;
	mutated[2].posCm[0] = 385.25f;
	mutated[7].stateTag = 9u;
	mutated.erase( mutated.begin() + 10 ); // Remove entity 11
	SavedEntityRecord spawned{};
	spawned.persistentId = 99u;
	spawned.flags = 3u;
	spawned.posCm[0] = 999.f;
	spawned.health = 75.f;
	mutated.push_back( spawned );

	const std::vector<uint8_t> deltaBytes = encodeEntityDelta( baseline, mutated );
	REQUIRE( deltaBytes.size() < 120u ); // Tiny delta vs 16 full entities!

	engine::world::destruction::DestructibleStructure archLive =
		engine::world::destruction::buildStoneArchway( 77u, V3{ 0.f, 0.f, 0.f } );
	engine::world::destruction::StructuralImpact smash{};
	smash.worldPosCm = V3{ 120.f, 0.f, 137.5f };
	smash.normal = V3{ -1.f, 0.f, 0.f };
	smash.impulseNs = V3{ 1650.f, 0.f, 0.f };
	smash.energyJ = 1100.f;
	smash.modality = combat::HitModality::Blunt;
	REQUIRE( archLive.applyImpact( smash ) );
	REQUIRE( archLive.intactCellCount() < archLive.cellCount );
	const std::vector<uint8_t> destMask = encodeDestructionBitmask( archLive );
	REQUIRE( destMask.size() == 80u ); // Exact compact 1-bit-per-cell/bond layout!

	SaveArchiveWriter writer( 1u, 0xDECAFBAD12345678ull, 0xABCD0001ull, 4200u, 0x55AA55AAull,
							  kSaveFlagDeltaEntities | kSaveFlagDestructionMask );
	writer.addChunk( kTagEntityDelta, 1u, deltaBytes );
	writer.addChunk( kTagDestructionMask, 1u, destMask );
	const std::vector<uint8_t> archive = writer.finalize();

	auto parsed = SaveArchiveReader::parseAndVerify( archive );
	REQUIRE( parsed );
	REQUIRE( parsed.value().header.schemaVersion == 1u );
	REQUIRE( parsed.value().header.worldSeed == 0xDECAFBAD12345678ull );
	REQUIRE( parsed.value().header.simTick == 4200u );

	// Reconstruct entities & fractured archway from baseline + archive chunks!
	std::vector<SavedEntityRecord> restoredEnts = baseline;
	const auto* entChunk = parsed.value().findChunk( kTagEntityDelta );
	REQUIRE( entChunk != nullptr );
	REQUIRE( applyEntityDelta( restoredEnts, entChunk->payload ) );
	REQUIRE( restoredEnts == mutated );

	engine::world::destruction::DestructibleStructure archRestored =
		engine::world::destruction::buildStoneArchway( 77u, V3{ 0.f, 0.f, 0.f } );
	const auto* destChunk = parsed.value().findChunk( kTagDestructionMask );
	REQUIRE( destChunk != nullptr );
	REQUIRE( applyDestructionBitmask( archRestored, destChunk->payload ) );
	REQUIRE( archRestored.intactCellCount() == archLive.intactCellCount() );
	for ( uint32_t i = 0; i < archLive.cellCount; ++i )
		REQUIRE( archRestored.cells[i].intact() == archLive.cells[i].intact() );
	for ( uint32_t i = 0; i < archLive.bondCount; ++i )
		REQUIRE( archRestored.bonds[i].intact() == archLive.bonds[i].intact() );

	// 5B. Negative Controls: Corrupt Byte CRC32, Truncation, Bad Magic, Chunk CRC Mismatch
	{
		auto corruptHdr = archive;
		corruptHdr[20] ^= 0x01u; // Flip 1 bit in worldSeed
		auto r = SaveArchiveReader::parseAndVerify( corruptHdr );
		REQUIRE( !r && r.error() == SaveError::ChecksumMismatch );
	}
	{
		auto corruptPayload = archive;
		corruptPayload.back() ^= 0x80u; // Flip 1 bit in payload
		auto r = SaveArchiveReader::parseAndVerify( corruptPayload );
		REQUIRE( !r && r.error() == SaveError::ChecksumMismatch );
	}
	{
		auto truncated = archive;
		truncated.pop_back();
		auto r = SaveArchiveReader::parseAndVerify( truncated );
		REQUIRE( !r && r.error() == SaveError::Truncated );
	}
	{
		auto badMagic = archive;
		badMagic[0] = 'X';
		auto r = SaveArchiveReader::parseAndVerify( badMagic );
		REQUIRE( !r && r.error() == SaveError::InvalidMagic );
	}
	{
		// Flip payload byte AND forge outer header CRC -> per-chunk CRC MUST still catch it!
		auto forged = archive;
		forged.back() ^= 0x04u;
		for ( int i = 0; i < 4; ++i )
			forged[60u + size_t( i )] = 0u;
		const uint32_t newOuterCrc = resources::checksum( forged );
		for ( int i = 0; i < 4; ++i )
			forged[60u + size_t( i )] = uint8_t( ( newOuterCrc >> ( i * 8 ) ) & 0xFFu );
		auto r = SaveArchiveReader::parseAndVerify( forged );
		REQUIRE( !r && r.error() == SaveError::ChunkChecksumMismatch );
	}

	// 5C. Chained Schema Migration (v1 -> v2 -> v3) + Negative Controls
	BinaryWriter v1Payload;
	v1Payload.writeF32( 88.5f ); // hp
	v1Payload.writeU32( 350u );	 // coins
	SaveArchiveWriter v1Writer( 1u, 999ull, 100ull, 50u );
	v1Writer.addChunk( kTagWorldState, 1u, v1Payload.view() );
	const std::vector<uint8_t> v1Archive = v1Writer.finalize();

	SchemaMigrationRegistry migrator;
	REQUIRE( migrator.registerMigrator(
		1u, 2u, []( const SaveArchiveView& v1 ) -> fx::Result<std::vector<uint8_t>, SaveError> {
			const auto* c = v1.findChunk( kTagWorldState );
			if ( !c )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( SaveError::CorruptChunk );
			BinaryReader rd( c->payload );
			auto hp = rd.readFiniteF32();
			auto coins = rd.readU32();
			if ( !hp || !coins )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( SaveError::Truncated );
			BinaryWriter out;
			out.writeF32( hp.value() );
			out.writeU32( coins.value() );
			out.writeF32( 100.f ); // Added in v2: posture reserve
			SaveArchiveWriter w( 2u, v1.header.worldSeed, v1.header.buildHash, v1.header.simTick );
			w.addChunk( kTagWorldState, 2u, out.view() );
			return fx::Result<std::vector<uint8_t>, SaveError>::success( w.finalize() );
		} ) );
	REQUIRE( migrator.registerMigrator(
		2u, 3u, []( const SaveArchiveView& v2 ) -> fx::Result<std::vector<uint8_t>, SaveError> {
			const auto* c = v2.findChunk( kTagWorldState );
			if ( !c )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( SaveError::CorruptChunk );
			BinaryReader rd( c->payload );
			auto hp = rd.readFiniteF32();
			auto coins = rd.readU32();
			auto posture = rd.readFiniteF32();
			if ( !hp || !coins || !posture )
				return fx::Result<std::vector<uint8_t>, SaveError>::failure( SaveError::Truncated );
			BinaryWriter out;
			out.writeF32( hp.value() );
			out.writeU32( coins.value() );
			out.writeF32( posture.value() );
			out.writeString( "BellStreet" ); // Added in v3: district label
			SaveArchiveWriter w( 3u, v2.header.worldSeed, v2.header.buildHash, v2.header.simTick );
			w.addChunk( kTagWorldState, 3u, out.view() );
			return fx::Result<std::vector<uint8_t>, SaveError>::success( w.finalize() );
		} ) );

	auto v3Res = migrator.migrateToVersion( v1Archive, 3u );
	REQUIRE( v3Res );
	auto v3Parsed = SaveArchiveReader::parseAndVerify( v3Res.value() );
	REQUIRE( v3Parsed && v3Parsed.value().header.schemaVersion == 3u );
	{
		const auto* wc = v3Parsed.value().findChunk( kTagWorldState );
		REQUIRE( wc != nullptr );
		BinaryReader rd( wc->payload );
		REQUIRE( std::fabs( rd.readFiniteF32().value() - 88.5f ) < 1.e-5f );
		REQUIRE( rd.readU32().value() == 350u );
		REQUIRE( std::fabs( rd.readFiniteF32().value() - 100.f ) < 1.e-5f );
		REQUIRE( rd.readString().value() == "BellStreet" );
	}
	// Missing migrator v3 -> v4 fails loudly
	auto rMissing = migrator.migrateToVersion( v1Archive, 4u );
	REQUIRE( !rMissing && rMissing.error() == SaveError::MissingMigrator );
	// Corrupt v1 fails BEFORE migration runs!
	auto badV1 = v1Archive;
	badV1[20] ^= 0x20u; // Flip 1 bit in worldSeed
	auto rBadV1 = migrator.migrateToVersion( badV1, 3u );
	REQUIRE( !rBadV1 && rBadV1.error() == SaveError::ChecksumMismatch );

	// 5D. Deterministic Ring-Buffered Record/Replay & Time-Scrubbing (0 Allocs + Bitwise Digest Match!)
	struct SimWorld {
		uint32_t tick = 0;
		std::array<float, 4> posX{ 0.f, 2.f, -3.f, 5.f };
		std::array<float, 4> posY{ 0.f, -1.f, 4.f, 2.f };
		std::array<float, 4> velX{};
		std::array<float, 4> velY{};
		float stamina = 100.f;

		void step( const QuantizedInputFrame& in ) noexcept {
			tick = in.tick;
			const float mx = QuantizedInputFrame::dequantizeAxis( in.moveX );
			const float my = QuantizedInputFrame::dequantizeAxis( in.moveY );
			const bool dash = ( in.actionMask & 1u ) != 0u;
			const float accel = dash ? 14.f : 6.f;
			constexpr float dt = 1.f / 60.f;
			velX[0] = ( velX[0] + mx * accel * dt ) * 0.96f;
			velY[0] = ( velY[0] + my * accel * dt ) * 0.96f;
			posX[0] += velX[0] * dt;
			posY[0] += velY[0] * dt;
			stamina = std::clamp( stamina + ( dash ? -1.5f : 0.4f ), 0.f, 100.f );
			for ( size_t i = 1; i < 4; ++i ) {
				const float dx = posX[0] - posX[i];
				const float dy = posY[0] - posY[i];
				velX[i] = velX[i] * 0.94f + dx * 0.08f * dt;
				velY[i] = velY[i] * 0.94f + dy * 0.08f * dt;
				posX[i] += velX[i] * dt;
				posY[i] += velY[i] * dt;
			}
		}

		uint64_t digest() const noexcept {
			uint64_t h = 14695981039346656037ull;
			h = digestMix64( h, tick );
			h = digestMixFloat( h, stamina );
			for ( size_t i = 0; i < 4; ++i ) {
				h = digestMixFloat( h, posX[i] );
				h = digestMixFloat( h, posY[i] );
				h = digestMixFloat( h, velX[i] );
				h = digestMixFloat( h, velY[i] );
			}
			return h;
		}

		size_t serialize( std::span<uint8_t> dst ) const noexcept {
			FixedBinaryWriter fw( dst );
			fw.writeU32( tick );
			fw.writeF32( stamina );
			for ( size_t i = 0; i < 4; ++i ) {
				fw.writeF32( posX[i] );
				fw.writeF32( posY[i] );
				fw.writeF32( velX[i] );
				fw.writeF32( velY[i] );
			}
			return fw.ok() ? fw.writtenBytes() : 0u;
		}

		bool deserialize( std::span<const uint8_t> src ) noexcept {
			BinaryReader rd( src );
			auto t = rd.readU32();
			auto st = rd.readFiniteF32();
			if ( !t || !st )
				return false;
			tick = t.value();
			stamina = st.value();
			for ( size_t i = 0; i < 4; ++i ) {
				auto px = rd.readFiniteF32();
				auto py = rd.readFiniteF32();
				auto vx = rd.readFiniteF32();
				auto vy = rd.readFiniteF32();
				if ( !px || !py || !vx || !vy )
					return false;
				posX[i] = px.value();
				posY[i] = py.value();
				velX[i] = vx.value();
				velY[i] = vy.value();
			}
			return rd.done();
		}
	};

	TimeScrubRing ring( 1024u, 32u, 256u );
	SimWorld liveWorld{};
	std::array<uint64_t, 300> liveDigests{};
	std::array<uint8_t, 256> kfBuf{};

	{
		ScopedNoAlloc noAllocReplay( "TimeScrubRing 300-tick record + deterministic scrub" );
		for ( uint32_t t = 0; t < 300u; ++t ) {
			const float ang = float( t ) * 0.09f;
			const uint32_t act = ( ( t % 17u ) < 4u ) ? 1u : 0u;
			const auto in = QuantizedInputFrame::make( t, act, std::cos( ang ), std::sin( ang ) );
			liveWorld.step( in );
			const uint64_t dg = liveWorld.digest();
			liveDigests[t] = dg;
			ring.recordTick( in, dg );

			if ( ( t % 30u ) == 0u ) {
				const size_t nBytes = liveWorld.serialize( kfBuf );
				REQUIRE( nBytes > 0u );
				REQUIRE( ring.recordKeyframe( t, std::span<const uint8_t>( kfBuf.data(), nBytes ), dg ) );
			}
		}

		// Instant deterministic rewind & scrub to arbitrary past ticks with bitwise digest proof!
		const uint32_t scrubTargets[4] = { 173u, 42u, 299u, 0u };
		SimWorld scrubWorld{};
		for ( uint32_t target : scrubTargets ) {
			auto rep = ring.scrubToTick(
				target, [&]( std::span<const uint8_t> kf ) { return scrubWorld.deserialize( kf ); },
				[&]( const QuantizedInputFrame& in ) { scrubWorld.step( in ); },
				[&]() { return scrubWorld.digest(); } );
			REQUIRE( rep );
			REQUIRE( rep.value().actualDigest == liveDigests[target] );
			REQUIRE( rep.value().ticksReplayed < 30u );
		}
		noAllocReplay.checkZero();
	}

	// Export & import replay archive with CRC32 verification -> re-scrub matches bitwise!
	const std::vector<uint8_t> replayBlob = ring.exportReplayArchive( 12345ull, 67890ull );
	TimeScrubRing importedRing( 1024u, 32u, 256u );
	REQUIRE( importedRing.importReplayArchive( replayBlob ) );
	{
		SimWorld importedWorld{};
		auto rep = importedRing.scrubToTick(
			173u, [&]( std::span<const uint8_t> kf ) { return importedWorld.deserialize( kf ); },
			[&]( const QuantizedInputFrame& in ) { importedWorld.step( in ); },
			[&]() { return importedWorld.digest(); } );
		REQUIRE( rep && rep.value().actualDigest == liveDigests[173u] );
	}

	// Negative control: tamper 1 bit in recorded replay input -> DigestMismatch caught loudly!
	QuantizedInputFrame* tampered = ring.findInputMutable( 160u );
	REQUIRE( tampered != nullptr );
	tampered->actionMask ^= 1u;
	{
		SimWorld tamperWorld{};
		auto rep = ring.scrubToTick(
			173u, [&]( std::span<const uint8_t> kf ) { return tamperWorld.deserialize( kf ); },
			[&]( const QuantizedInputFrame& in ) { tamperWorld.step( in ); },
			[&]() { return tamperWorld.digest(); } );
		REQUIRE( !rep && rep.error() == SaveError::DigestMismatch );
	}

	std::printf(
		"[PASS] SaveReplaySystem: CRC32 archives, entity delta, Destruction bitmask, v1->v3 migration, "
		"300-tick deterministic time-scrub | 0 allocs\n" );
}

} // namespace

int main() {
	testSpatialAudioEngine();
	testAnimationRuntime();
	testDynamicNavMeshAndCrowd();
	testInputActionSystemAndHaptics();
	testSaveReplaySystem();
	std::printf( "ALL RuntimeTier1Test CHECKS PASSED\n" );
	return 0;
}
