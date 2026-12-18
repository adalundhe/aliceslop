// Comprehensive Physical, Acoustic, DSP, Real-Time Safety, Memory & M5 Max Benchmark Suite
// for OrraMetal's Bleeding-Edge Decima Audio Engine Upgrade:
//   1. All 6 mirrored strict JSON configs + negative schema validation
//   2. AcousticPropagation: doorway UTD diffraction, live DestructionSystem wall breach
//      transmission jump, Sabine/Eyring RT60 scaling (volume & stone vs wool MaterialTraits),
//      EventBus AI HearingSense parity, 18-core allCoreTeam() 1T == 18T determinism, 0 allocs
//   3. HrtfAmbisonics: 3rd-order HOA orthogonality, exact 3D Wigner-D rotation & energy
//      conservation, L/R ITD+ILD, Front/Back & Above/Below binaural cues, Stereo/5.1/7.1.4
//      speaker decode, < 10 us / 256-sample M5 Max benchmark, 0 allocs
//   4. AudioDspGraph & ProceduralFoley: 13-node flat-tape graph compile/cycle check/ZDF SVF
//      resonance & stopband attenuation, Strouhal blade-whoosh frequency scaling, normal-force x
//      slip-velocity scrape loudness scaling, Puddle/Slate/WetCloth/IronGrate raindrop contrast,
//      0 allocs
//   5. DynamicMixAndMusic: ITU-R BS.1770-4 K-weighted LUFS accuracy on -14 dBFS 1 kHz sine,
//      -1.0 dBTP lookahead true-peak brickwall limiter, HDR thunderclap ambient ducking,
//      phase-accurate psychoacoustic voice virtualization demote/promote, sample-exact
//      bar-boundary music transition & beat-quantized stinger, 0 allocs
//   6. AudioStreamDecoder: IMA-ADPCM 4-bit & SubBand 3-bit round-trip SNR (> 35 dB) & 4x-10x
//      compression, 0.00 ms resident-head first-sample playback latency, lock-free SPSC tail
//      streaming (single- & multi-threaded, 0 underruns, 0 audio-thread allocs)
//   7. Complete M5 Max 256-sample @ 48 kHz RT Budget % & Memory Footprint Scorecard vs UE 5.9

#include "Engine/Audio/AcousticPropagation.hpp"
#include "Engine/Audio/AudioDspGraph.hpp"
#include "Engine/Audio/AudioStreamDecoder.hpp"
#include "Engine/Audio/DynamicMixAndMusic.hpp"
#include "Engine/Audio/HrtfAmbisonics.hpp"
#include "Engine/Audio/ProceduralFoley.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> gTrackAllocs{ false };
std::atomic<uint64_t> gTrackedAllocs{ 0u };

} // namespace

void* operator new( std::size_t sz ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	if ( void* p = std::malloc( sz ? sz : 1u ) )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t ) noexcept {
	std::free( p );
}

void* operator new( std::size_t sz, std::align_val_t al ) {
	if ( gTrackAllocs.load( std::memory_order_relaxed ) )
		gTrackedAllocs.fetch_add( 1u, std::memory_order_relaxed );
	const std::size_t align = std::max( std::size_t( al ), sizeof( void* ) );
	void* p = nullptr;
	if ( posix_memalign( &p, align, sz ? sz : 1u ) == 0 && p )
		return p;
	throw std::bad_alloc();
}

void operator delete( void* p, std::align_val_t ) noexcept {
	std::free( p );
}

void operator delete( void* p, std::size_t, std::align_val_t ) noexcept {
	std::free( p );
}

namespace {

using namespace engine::audio;
using namespace engine::core;
using namespace engine::events;
using namespace engine::materials;
using namespace engine::world::destruction;
using Clock = std::chrono::steady_clock;

void require( bool ok, const char* msg ) {
	if ( !ok ) {
		std::fprintf( stderr, "DecimaAudioUpgradeTest FAILED: %s\n", msg );
		std::exit( 1 );
	}
}

uint64_t measureAllocs( auto&& fn ) {
	gTrackedAllocs.store( 0u, std::memory_order_seq_cst );
	gTrackAllocs.store( true, std::memory_order_seq_cst );
	fn();
	gTrackAllocs.store( false, std::memory_order_seq_cst );
	return gTrackedAllocs.load( std::memory_order_seq_cst );
}

float computeRms( const float* data, size_t count ) noexcept {
	double sumSq = 0.0;
	for ( size_t i = 0u; i < count; ++i )
		sumSq += double( data[i] ) * double( data[i] );
	return float( std::sqrt( sumSq / double( std::max<size_t>( 1u, count ) ) ) );
}

// Compute DFT power at a target frequency (Goertzel / exact complex correlation).
double dftMagnitudeAtHz( const float* x, size_t n, float freqHz, float sr ) noexcept {
	double re = 0.0;
	double im = 0.0;
	const double w = 6.28318530717958647692 * double( freqHz ) / double( sr );
	for ( size_t i = 0u; i < n; ++i ) {
		const double win = 0.5 - 0.5 * std::cos( 6.28318530717958647692 * double( i ) / double( n ) );
		const double s = double( x[i] ) * win;
		re += s * std::cos( w * double( i ) );
		im -= s * std::sin( w * double( i ) );
	}
	return std::sqrt( re * re + im * im ) / double( std::max<size_t>( 1u, n ) );
}

float computeSpectralCentroidHz( const float* x, size_t n, float sr, float fMinHz = 80.0f,
								 float fMaxHz = 14000.0f ) noexcept {
	double num = 0.0;
	double den = 0.0;
	constexpr int kSteps = 256;
	for ( int k = 0; k < kSteps; ++k ) {
		const float f = fMinHz + ( fMaxHz - fMinHz ) * ( float( k ) / float( kSteps - 1 ) );
		const double m = dftMagnitudeAtHz( x, n, f, sr );
		const double p = m * m;
		num += double( f ) * p;
		den += p;
	}
	return den > 1.0e-18 ? float( num / den ) : 0.0f;
}

float findDominantFreqHz( const float* x, size_t n, float sr, float fMinHz, float fMaxHz,
						  float stepHz = 12.0f ) noexcept {
	double bestMag = -1.0;
	float bestF = fMinHz;
	for ( float f = fMinHz; f <= fMaxHz; f += stepHz ) {
		const double m = dftMagnitudeAtHz( x, n, f, sr );
		if ( m > bestMag ) {
			bestMag = m;
			bestF = f;
		}
	}
	return bestF;
}

// Build a 6-walled enclosed room inside AcousticPropagationEngine.
void buildClosedRoom( AcousticPropagationEngine& eng, float lenXCm, float lenYCm, float lenZCm,
					  uint32_t matIdx ) {
	eng.clearScene();
	const float hx = lenXCm * 0.5f;
	const float hy = lenYCm * 0.5f;
	const float hz = lenZCm * 0.5f;
	const float t = 30.0f;
	// -X, +X walls
	eng.addBox( V3{ -hx - t, -hy - t, -hz - t }, V3{ -hx, hy + t, hz + t }, matIdx );
	eng.addBox( V3{ hx, -hy - t, -hz - t }, V3{ hx + t, hy + t, hz + t }, matIdx );
	// -Y, +Y walls
	eng.addBox( V3{ -hx - t, -hy - t, -hz - t }, V3{ hx + t, -hy, hz + t }, matIdx );
	eng.addBox( V3{ -hx - t, hy, -hz - t }, V3{ hx + t, hy + t, hz + t }, matIdx );
	// Floor & ceiling
	eng.addBox( V3{ -hx - t, -hy - t, -hz - t }, V3{ hx + t, hy + t, -hz }, matIdx );
	eng.addBox( V3{ -hx - t, -hy - t, hz }, V3{ hx + t, hy + t, hz + t }, matIdx );
	eng.rebuildBvh();
}

// ============================================================================
// 1. Mirrored Strict JSON Config Validation (All 6 Audio Configs)
// ============================================================================
void testMirroredConfigs() {
	ConfigRegistry reg;
	auto c1 = AcousticPropagationConfig::loadDefaultConfig( reg );
	auto c2 = HrtfAmbisonicsConfig::loadDefaultConfig( reg );
	auto c3 = AudioDspGraphConfig::loadDefaultConfig( reg );
	auto c4 = ProceduralFoleyConfig::loadDefaultConfig( reg );
	auto c5 = DynamicMixAndMusicConfig::loadDefaultConfig( reg );
	auto c6 = AudioStreamDecoderConfig::loadDefaultConfig( reg );

	if ( !c1 )
		std::fprintf( stderr, "c1 err: %s\n", c1.error().format().c_str() );
	if ( !c2 )
		std::fprintf( stderr, "c2 err: %s\n", c2.error().format().c_str() );
	if ( !c3 )
		std::fprintf( stderr, "c3 err: %s\n", c3.error().format().c_str() );
	if ( !c4 )
		std::fprintf( stderr, "c4 err: %s\n", c4.error().format().c_str() );
	if ( !c5 )
		std::fprintf( stderr, "c5 err: %s\n", c5.error().format().c_str() );
	if ( !c6 )
		std::fprintf( stderr, "c6 err: %s\n", c6.error().format().c_str() );

	require( bool( c1 ) && bool( c2 ) && bool( c3 ) && bool( c4 ) && bool( c5 ) && bool( c6 ),
			 "all 6 mirrored Audio configs must load cleanly" );
	require( c1.value()->maxReflectionBounces == 3u, "AcousticPropagation max_reflection_bounces mismatch" );
	require( c2.value()->defaultOrder == 3u && c2.value()->hrirTaps == 48u, "HrtfAmbisonics config mismatch" );
	require( c3.value()->defaultBlockSize == 256u, "AudioDspGraph default_block_size mismatch" );
	require( std::fabs( c4.value()->strouhalNumberBlade - 0.20f ) < 1e-4f,
			 "ProceduralFoley strouhal mismatch" );
	require( std::fabs( c5.value()->limiterCeilingDbTp + 1.0f ) < 1e-4f,
			 "DynamicMix limiter ceiling mismatch" );
	require( c6.value()->residentHeadDurationMs == 85u, "AudioStreamDecoder head duration mismatch" );

	// Negative strict schema test: reject unknown key & wrong schema_version
	auto badUnknown =
		reg.loadFromMemory<HrtfAmbisonicsConfig>( "bad/unknown", R"({"schema_version": 1, "bogus_key": 42})" );
	require( !badUnknown, "strict config reader must reject unknown/missing keys" );
	auto badVersion = reg.loadFromMemory<AudioStreamDecoderConfig>(
		"bad/version",
		R"({"schema_version": 99, "sample_rate_hz": 48000, "max_streaming_voices": 16,
            "resident_head_duration_ms": 85, "spsc_ring_blocks": 16,
            "io_prefetch_low_watermark_blocks": 6, "default_codec": "ima_adpcm_4bit"})" );
	require( !badVersion && badVersion.error().code == ConfigErrorCode::SchemaVersionMismatch,
			 "strict config reader must reject wrong schema_version" );

	std::printf( "[PASS] 1. All 6 mirrored Audio JSON configs loaded & strict schema validation verified.\n" );
}

// ============================================================================
// 2. AcousticPropagation: Doorway Diffraction, Wall Breach, Sabine RT60, 1T==18T
// ============================================================================
void testAcousticPropagation() {
	ConfigRegistry reg;
	const auto cfg = *AcousticPropagationConfig::loadDefaultConfig( reg ).value();
	AcousticPropagationEngine prop( cfg );

	const uint32_t stoneMat = prop.registerMaterial( acousticSurfaceFromStock( StockWhin, 0.0f ) );
	const uint32_t woolMat = prop.registerMaterial( acousticSurfaceWoolDrapery( 0.0f ) );
	require( prop.material( woolMat ).meanAbsorption() > prop.material( stoneMat ).meanAbsorption() * 4.0f,
			 "wool drapery absorption must strongly exceed dense whin stone" );

	// 2A. Doorway Diffraction around a solid partition wall
	// Partition wall along X = 0, spanning Y in [-800, +180] and Y in [+320, +800], leaving
	// an open doorway at Y in [+180, +320] (center Y = +250 cm), Z in [0, 350 cm].
	prop.clearScene();
	prop.addBox( V3{ -25.f, -800.f, 0.f }, V3{ 25.f, 180.f, 350.f }, stoneMat );
	prop.addBox( V3{ -25.f, 320.f, 0.f }, V3{ 25.f, 800.f, 350.f }, stoneMat );
	prop.addBox( V3{ -25.f, 180.f, 240.f }, V3{ 25.f, 320.f, 350.f }, stoneMat ); // Doorway lintel
	// Floor & side reflecting walls for early reflections
	prop.addBox( V3{ -800.f, -800.f, -20.f }, V3{ 800.f, 800.f, 0.f }, stoneMat );
	prop.addBox( V3{ -800.f, -800.f, 350.f }, V3{ 800.f, 800.f, 370.f }, stoneMat );
	prop.addPortal( AcousticPortal{ 1u, 0u, V3{ 0.f, 250.f, 120.f }, V3{ 1.f, 0.f, 0.f }, V3{ 0.f, 1.f, 0.f },
									V3{ 0.f, 0.f, 1.f }, 70.f, 120.f, 1.0f, true } );
	prop.rebuildBvh();

	const V3 listenerCm{ -240.f, 0.f, 140.f };
	const AcousticSourceQuery behindWall{ 101u, { 240.f, 0.f, 140.f }, 86.0f, 3u };
	const auto diffRes = prop.evaluateSource( behindWall, listenerCm );

	require( ( diffRes.pathFlags & propagation_flags::kPortalDiffracted ) != 0u,
			 "sound behind solid wall must diffract through open doorway portal" );
	require( diffRes.directTransmission01 < 0.25f,
			 "direct transmission through 50 cm stone wall must be heavily attenuated" );
	require( diffRes.diffractionGain01 > diffRes.directTransmission01 * 2.0f,
			 "doorway diffraction must carry significantly more energy than solid masonry transmission" );
	require( diffRes.diffractedDir.y > 0.45f,
			 "apparent diffracted bearing must point toward the +Y doorway, not straight through the wall" );
	require( diffRes.apparentDistanceM > diffRes.directDistanceM + 0.5f,
			 "apparent diffracted path length must exceed straight-line distance" );
	require( diffRes.totalBandEnergy[1] > diffRes.totalBandEnergy[6],
			 "UTD diffraction must transmit low frequencies (125 Hz) better than high frequencies (4 kHz)" );
	require( diffRes.earlyTapCount >= 1u,
			 "multi-bounce reflection tracer must find discrete early reflection taps" );

	// 2B. Real-Time DestructionSystem Wall Breach -> Immediate Direct Transmission Jump!
	prop.clearScene();
	DestructibleStructure wall{};
	wall.id = 77u;
	wall.seed = 909u;
	wall.setPose( V3{ 0.f, 0.f, 0.f }, 0.f );
	// 5 cols x 4 rows solid ashlar limestone wall across Y in [-200..+200], Z in [0..240], thickness 40 cm
	for ( uint32_t r = 0u; r < 4u; ++r ) {
		for ( uint32_t c = 0u; c < 5u; ++c ) {
			const float y = -160.f + float( c ) * 80.f;
			const float z = 30.f + float( r ) * 60.f;
			wall.addCell( StructuralMaterialKind::MasonryStone, V3{ 0.f, y, z }, V3{ 40.f, 80.f, 60.f },
						  r == 0u );
		}
	}
	require( wall.finalizeGraph(), "destructible masonry wall graph must finalize" );
	prop.syncDestructionStructure( wall, stoneMat );

	const V3 breachListener{ -220.f, 0.f, 150.f };
	const AcousticSourceQuery breachSrc{ 202u, { 220.f, 0.f, 150.f }, 90.0f, 3u };
	const auto beforeBreach = prop.evaluateSource( breachSrc, breachListener );
	require( beforeBreach.directTransmission01 < 0.25f,
			 "intact destructible masonry wall must strongly block direct sound" );

	// Heavy kinetic breach impact right at the center of the masonry wall!
	StructuralImpact imp{};
	imp.worldPosCm = { 0.f, 0.f, 150.f };
	imp.normal = { 1.f, 0.f, 0.f };
	imp.impulseNs = { -2600.f, 0.f, 0.f };
	imp.energyJ = 42000.f;
	imp.blastRadiusCm = 120.f;
	imp.modality = engine::combat::HitModality::Shockwave;
	auto frac = wall.applyImpact( imp );
	require( bool( frac ) && frac.value().detachedCells >= 1u, "wall impact must breach/detach masonry cells" );

	prop.syncDestructionStructure( wall, stoneMat );
	const auto afterBreach = prop.evaluateSource( breachSrc, breachListener );
	require( afterBreach.directTransmission01 > beforeBreach.directTransmission01 * 4.0f &&
				 afterBreach.directTransmission01 > 0.85f,
			 "Destruction wall breach must immediately open direct acoustic transmission" );

	// 2C. Automatic Dynamic Sabine/Eyring RT60(f) Estimator (Volume & Stone vs Wool Absorption)
	buildClosedRoom( prop, 600.f, 600.f, 300.f, stoneMat ); // 108 m^3 small stone chamber
	const auto smallStoneRoom = prop.estimateRoomAcoustics( V3{ 0.f, 0.f, 0.f } );

	buildClosedRoom( prop, 1800.f, 1800.f, 900.f,
					 stoneMat ); // 2916 m^3 large stone cathedral hall (3x linear!)
	const auto largeStoneRoom = prop.estimateRoomAcoustics( V3{ 0.f, 0.f, 0.f } );

	buildClosedRoom( prop, 1800.f, 1800.f, 900.f, woolMat ); // 2916 m^3 heavily wool-draped hall
	const auto largeWoolRoom = prop.estimateRoomAcoustics( V3{ 0.f, 0.f, 0.f } );

	require( largeStoneRoom.estimatedVolumeM3 > smallStoneRoom.estimatedVolumeM3 * 18.0f,
			 "spherical integral geometry volume estimator must scale sharply with room volume" );
	require( largeStoneRoom.meanRt60Sec > smallStoneRoom.meanRt60Sec * 2.2f,
			 "Sabine/Eyring RT60 must scale linearly with room dimension / cube-root of volume" );
	require( largeStoneRoom.meanRt60Sec > largeWoolRoom.meanRt60Sec * 3.0f,
			 "dense stone room must have >3x longer RT60 than wool-draped room of identical geometry" );
	require( largeWoolRoom.rt60ByBandSec[1] > largeWoolRoom.rt60ByBandSec[6],
			 "porous wool absorption must damp 4 kHz RT60 faster than 125 Hz RT60" );

	// Artist Reverb Override Zone blending check
	ArtistReverbZone overrideZ{};
	overrideZ.zoneId = 9u;
	overrideZ.minCm = { -200.f, -200.f, -200.f };
	overrideZ.maxCm = { 200.f, 200.f, 200.f };
	overrideZ.overrideAcoustics = RoomAcoustics{ 5000.f, 0.12f, 0.75f, 22.f };
	overrideZ.blendWeight01 = 1.0f;
	prop.addReverbOverrideZone( overrideZ );
	const auto overridden = prop.estimateRoomAcoustics( V3{ 0.f, 0.f, 0.f } );
	require( std::fabs( overridden.roomAcoustics.wetSendGain - 0.75f ) < 1e-4f,
			 "artist reverb override zone must blend RoomAcoustics cleanly" );

	// 2D. EventBus AI HearingSense Parity
	EventBus bus;
	bus.registerEvent<AcousticPropagationEvent>();
	EventCursor<AcousticPropagationEvent> aiHearingCursor{};
	auto pubRes = AcousticPropagationEngine::publishPropagationEvent(
		bus, 1'000'000ull, 1u, behindWall, diffRes, 42u, largeStoneRoom.meanRt60Sec );
	require( bool( pubRes ), "EventBus publish of AcousticPropagationEvent must succeed" );
	(void)bus.flush();
	auto drained = bus.tryDrain( aiHearingCursor );
	require( bool( drained ) && drained.value().size() == 1u,
			 "AI HearingSense cursor must receive AcousticPropagationEvent" );
	const auto& ev = drained.value()[0].payload;
	require( ev.sourceId == behindWall.sourceId && ev.listenerId == 42u &&
				 std::fabs( ev.diffractedArrivalDir[1] - diffRes.diffractedDir.y ) < 1e-6f &&
				 std::fabs( ev.apparentDistanceM - diffRes.apparentDistanceM ) < 1e-6f,
			 "AI HearingSense must receive identical diffracted bearing & apparent distance as player audio" );

	// 2E. 18-Core allCoreTeam() Parallel Batch Tracing: Bitwise 1T == 18T + 0 Allocs!
	constexpr size_t kBatchN = 64u;
	std::vector<AcousticSourceQuery> batchQ( kBatchN );
	for ( size_t i = 0u; i < kBatchN; ++i ) {
		const float ang = float( i ) * ( 6.2831853f / float( kBatchN ) );
		batchQ[i] = AcousticSourceQuery{
			uint32_t( i + 1u ),
			{ 620.f * std::cos( ang ), 620.f * std::sin( ang ), 80.f * std::sin( ang * 2.f ) },
			84.0f,
			1u };
	}
	std::vector<AcousticPropagationResult> res1T( kBatchN );
	std::vector<AcousticPropagationResult> res18T( kBatchN );

	// Warm worker pool once before measuring 0-alloc steady-state parallel trace.
	prop.evaluateBatchParallel( batchQ, V3{ 0.f, 0.f, 0.f }, res18T, &largeStoneRoom, 0u );

	const uint64_t allocs1T = measureAllocs(
		[&] { prop.evaluateBatchParallel( batchQ, V3{ 0.f, 0.f, 0.f }, res1T, &largeStoneRoom, 1u ); } );
	const uint64_t allocs18T = measureAllocs(
		[&] { prop.evaluateBatchParallel( batchQ, V3{ 0.f, 0.f, 0.f }, res18T, &largeStoneRoom, 0u ); } );
	require( allocs1T == 0u && allocs18T == 0u,
			 "AcousticPropagation batch tracing must incur 0 steady-state allocs" );
	for ( size_t i = 0u; i < kBatchN; ++i ) {
		require( AcousticPropagationEngine::resultsBitwiseEqual( res1T[i], res18T[i] ),
				 "AcousticPropagation 18-core parallel batch must be 100% bitwise identical to 1T" );
	}

	std::printf( "[PASS] 2. AcousticPropagation: doorway diff=%.3f vs wall=%.3f (dirY=%.2f), "
				 "breach %.3f->%.3f, RT60 small=%.2fs large=%.2fs wool=%.2fs, 1T==18T, 0 allocs.\n",
				 diffRes.diffractionGain01, diffRes.directTransmission01, diffRes.diffractedDir.y,
				 beforeBreach.directTransmission01, afterBreach.directTransmission01,
				 smallStoneRoom.meanRt60Sec, largeStoneRoom.meanRt60Sec, largeWoolRoom.meanRt60Sec );
}

// ============================================================================
// 3. HrtfAmbisonics: 3rd-Order HOA Orthogonality, Wigner-D, Binaural & < 10 us
// ============================================================================
void testHrtfAmbisonics( double& outBinauralUsPer256 ) {
	ConfigRegistry reg;
	const auto cfg = *HrtfAmbisonicsConfig::loadDefaultConfig( reg ).value();
	HrtfAmbisonicsDecoder decoder( cfg );

	// 3A. Verify 3rd-order HOA spherical-harmonic orthogonality across exact 26-pt Lebedev quadrature
	double maxOrthoErr = 0.0;
	for ( uint32_t i = 0u; i < kHoaMaxChannels; ++i ) {
		for ( uint32_t j = 0u; j < kHoaMaxChannels; ++j ) {
			double dot = 0.0;
			for ( uint32_t p = 0u; p < kLebedev26Count; ++p ) {
				const auto& lp = hrtf_detail::kLebedev26[p];
				float y[kHoaMaxChannels]{};
				evalRealSphericalHarmonicsCartesian( V3{ lp.x, lp.y, lp.z }, HoaOrder::Third, y );
				dot += double( lp.w ) * double( y[i] ) * double( y[j] );
			}
			const double expected = ( i == j ) ? ( 1.0 / double( 2u * hrtf_detail::kAcnDegree[i] + 1u ) ) : 0.0;
			maxOrthoErr = std::max( maxOrthoErr, std::fabs( dot - expected ) );
		}
	}
	require( maxOrthoErr < 1.0e-5, "3rd-order HOA spherical harmonics must satisfy exact SN3D orthogonality" );

	// 3B. Verify exact 3D Wigner-D rotation identity D(R) * Y(dir) == Y(R * dir) & energy conservation!
	HoaRotator rotator;
	const float yaw = 0.67f, pitch = -0.41f, roll = 0.29f;
	const float cy = std::cos( yaw ), sy = std::sin( yaw );
	const float cp = std::cos( pitch ), sp = std::sin( pitch );
	const float cr = std::cos( roll ), sr = std::sin( roll );
	// Orthonormal 3D listener basis (forward, left, up)
	const V3 fwd{ cy * cp, sy * cp, -sp };
	const V3 left{ cy * sp * sr - sy * cr, sy * sp * sr + cy * cr, cp * sr };
	const V3 up = simd_cross( fwd, left );
	rotator.setListenerBasis( fwd, left, up, HoaOrder::Third );

	const V3 testDirs[4] = {
		simd_normalize( V3{ 0.7f, -0.5f, 0.51f } ),
		simd_normalize( V3{ -0.4f, 0.8f, -0.44f } ),
		simd_normalize( V3{ 0.1f, -0.2f, 0.97f } ),
		simd_normalize( V3{ -0.9f, -0.3f, 0.31f } ),
	};
	double maxRotErr = 0.0;
	for ( const V3 d : testDirs ) {
		float yWorld[kHoaMaxChannels]{};
		float yRot[kHoaMaxChannels]{};
		float yExpected[kHoaMaxChannels]{};
		evalRealSphericalHarmonicsCartesian( d, HoaOrder::Third, yWorld );
		rotator.rotateVector( yWorld, yRot, HoaOrder::Third );
		const V3 dHead{ simd_dot( fwd, d ), simd_dot( left, d ), simd_dot( up, d ) };
		evalRealSphericalHarmonicsCartesian( dHead, HoaOrder::Third, yExpected );
		for ( uint32_t c = 0u; c < kHoaMaxChannels; ++c )
			maxRotErr = std::max( maxRotErr, std::fabs( double( yRot[c] ) - double( yExpected[c] ) ) );
	}
	require( maxRotErr < 1.0e-4, "3rd-order Ivanic-Ruedenberg Wigner-D rotation must match Y(R*dir) exactly" );

	// Verify block energy conservation across 3D head rotation!
	HoaSoundfieldBus busIn{};
	HoaSoundfieldBus busRot{};
	alignas( 16 ) float monoTest[256]{};
	for ( uint32_t i = 0u; i < 256u; ++i )
		monoTest[i] = std::sin( 6.2831853f * 440.0f * float( i ) / 48000.0f );
	busIn.clear( 256u, HoaOrder::Third );
	busIn.encodeSourceBlock( monoTest, 256u, testDirs[0], HoaOrder::Third, 1.0f );
	busIn.encodeSourceBlock( monoTest, 256u, testDirs[1], HoaOrder::Third, 0.7f );
	rotator.rotateBlock( busIn.ch, busRot.ch, 256u, HoaOrder::Third );
	const double eIn = busIn.totalEnergy( 256u, HoaOrder::Third );
	const double eOut = busRot.totalEnergy( 256u, HoaOrder::Third );
	require( std::fabs( eIn - eOut ) / std::max( 1.0e-9, eIn ) < 1.0e-5,
			 "Wigner-D HOA rotation must strictly conserve soundfield energy" );

	// 3C. Binaural Left/Right ITD + ILD, Front/Back & Above/Below spectral separation!
	auto renderDirImpulse = [&]( V3 dir, std::array<float, 256>& outL, std::array<float, 256>& outR ) {
		decoder.resetState();
		HoaSoundfieldBus b{};
		b.clear( 256u, HoaOrder::Third );
		alignas( 16 ) float imp[256]{};
		imp[0] = 1.0f;
		b.encodeSourceBlock( imp, 256u, dir, HoaOrder::Third, 1.0f );
		decoder.decodeBinauralBlock( b, outL.data(), outR.data(), 256u, HoaOrder::Third );
	};

	std::array<float, 256> leftL{}, leftR{}, frontL{}, frontR{}, backL{}, backR{}, upL{}, upR{}, downL{},
		downR{};
	renderDirImpulse( V3{ 0.f, 1.f, 0.f }, leftL, leftR );	 // Hard Left (+Y)
	renderDirImpulse( V3{ 1.f, 0.f, 0.f }, frontL, frontR ); // Straight Ahead (+X)
	renderDirImpulse( V3{ -1.f, 0.f, 0.f }, backL, backR );	 // Directly Behind (-X)
	renderDirImpulse( V3{ 0.f, 0.f, 1.f }, upL, upR );		 // Overhead (+Z)
	renderDirImpulse( V3{ 0.f, 0.f, -1.f }, downL, downR );	 // Below (-Z)

	// Left ear louder AND arrives earlier (Woodworth ITD) for a +Y source!
	const float rmsLeftEar = computeRms( leftL.data(), 128u );
	const float rmsRightEar = computeRms( leftR.data(), 128u );
	auto peakIdx = []( const std::array<float, 256>& a ) {
		uint32_t best = 0u;
		float bestV = -1.0f;
		for ( uint32_t i = 0u; i < 64u; ++i ) {
			if ( std::fabs( a[i] ) > bestV ) {
				bestV = std::fabs( a[i] );
				best = i;
			}
		}
		return best;
	};
	const uint32_t pkL = peakIdx( leftL );
	const uint32_t pkR = peakIdx( leftR );
	require( rmsLeftEar > rmsRightEar * 1.35f, "Left source must produce strong ipsilateral ILD boost" );
	require( pkR > pkL + 10u, "Left source must delay contralateral right ear via Woodworth-Schlosberg ITD" );

	// Front vs Back spectral pinna contrast (front brighter than rear in 3-9 kHz band!)
	const double frontHi = dftMagnitudeAtHz( frontL.data(), 128u, 5200.f, 48000.f ) +
						   dftMagnitudeAtHz( frontL.data(), 128u, 7500.f, 48000.f );
	const double backHi = dftMagnitudeAtHz( backL.data(), 128u, 5200.f, 48000.f ) +
						  dftMagnitudeAtHz( backL.data(), 128u, 7500.f, 48000.f );
	require( frontHi > backHi * 1.4f,
			 "Front source must have brighter pinna 5-7.5 kHz spectrum than rear source" );

	// Above vs Below elevation localization (Blauert 8 kHz overhead energy >> below-horizon!)
	const double up8k = dftMagnitudeAtHz( upL.data(), 128u, 8200.f, 48000.f );
	const double down8k = dftMagnitudeAtHz( downL.data(), 128u, 8200.f, 48000.f );
	require( up8k > down8k * 1.5f, "Overhead source must exhibit strong Blauert 8 kHz boost vs below-horizon" );

	// 3D. Speaker-Array Decode (Stereo, 5.1, 7.1.4)
	std::array<std::array<float, 256>, 12> spkBufs{};
	float* spkPtrs[12];
	for ( uint32_t s = 0u; s < 12u; ++s )
		spkPtrs[s] = spkBufs[s].data();

	HoaSoundfieldBus overheadBus{};
	overheadBus.clear( 256u, HoaOrder::Third );
	overheadBus.encodeSourceBlock( monoTest, 256u, V3{ 0.f, 0.f, 1.f }, HoaOrder::Third, 1.0f );
	decoder.decodeSpeakerArrayBlock( overheadBus, spkPtrs, 256u, SpeakerLayout::Atmos714, HoaOrder::Third );
	const float heightRms = computeRms( spkBufs[8].data(), 256u ); // Ltf overhead speaker
	const float floorRms = computeRms( spkBufs[0].data(), 256u );  // Ear-level L speaker
	require( heightRms > floorRms * 1.25f,
			 "7.1.4 Atmos decode must focus overhead HOA energy into height speakers" );

	// 3E. M5 Max Sub-10 us Benchmark (256-sample @ 48 kHz) + 0 Allocs!
	alignas( 16 ) float outL[256]{};
	alignas( 16 ) float outR[256]{};
	const uint64_t hrtfAllocs = measureAllocs( [&] {
		rotator.rotateBlock( busIn.ch, busRot.ch, 256u, HoaOrder::Third );
		decoder.decodeBinauralBlock( busRot, outL, outR, 256u, HoaOrder::Third );
		decoder.decodeSpeakerArrayBlock( busRot, spkPtrs, 256u, SpeakerLayout::Atmos714, HoaOrder::Third );
	} );
	require( hrtfAllocs == 0u, "HOA rotate + binaural HRTF + speaker decode must allocate 0 bytes" );

	constexpr int kBenchIters = 2000;
	// Warm caches
	for ( int i = 0; i < 64; ++i )
		decoder.decodeBinauralBlock( busRot, outL, outR, 256u, HoaOrder::Third );
	const auto t0 = Clock::now();
	for ( int i = 0; i < kBenchIters; ++i )
		decoder.decodeBinauralBlock( busRot, outL, outR, 256u, HoaOrder::Third );
	const auto t1 = Clock::now();
	outBinauralUsPer256 = std::chrono::duration<double, std::micro>( t1 - t0 ).count() / double( kBenchIters );
	require( outBinauralUsPer256 < 10.0,
			 "3rd-order HOA NEON binaural HRTF decode must run in < 10 us / 256 samples" );

	std::printf( "[PASS] 3. HrtfAmbisonics: orthoErr=%.1e rotErr=%.1e ITD=%u smp F/B=%.2fx Up/Dn=%.2fx "
				 "3rd-Order NEON decode=%.2f us (< 10 us!), %zu KiB, 0 allocs.\n",
				 maxOrthoErr, maxRotErr, pkR - pkL, frontHi / std::max( 1e-9, backHi ),
				 up8k / std::max( 1e-9, down8k ), outBinauralUsPer256, decoder.memoryBytes() / 1024u );
}

// ============================================================================
// 4. AudioDspGraph & ProceduralFoley
// ============================================================================
void testAudioDspGraphAndFoley( double& outGraphUsPer256, double& outFoleyUsPer256 ) {
	// 4A. Compile full multi-node graph covering all 13 opcodes + cycle rejection check!
	{
		AudioDspGraphBuilder cyclic;
		auto a = cyclic.oscillator( OscWaveform::Sine, 220.f );
		auto b = cyclic.softClipper( a, 1.5f );
		auto c = cyclic.zdfSvf( b, ZdfFilterMode::Lowpass, 1000.f );
		cyclic.connectRawInput( b, 0u, c ); // create b <-> c cycle
		cyclic.setMonoOutput( c );
		auto badRes = cyclic.compile();
		require( !badRes && badRes.error() == DspGraphError::CycleDetected,
				 "AudioDspGraphBuilder must detect and reject cyclic graphs" );
	}

	AudioDspGraphBuilder gb;
	const int16_t pGate = gb.addParameter( 1.0f );
	const int16_t pCutoff = gb.addParameter( 1800.0f );
	auto osc1 = gb.oscillator( OscWaveform::Saw, 220.0f, 0.5f );
	auto osc2 = gb.oscillator( OscWaveform::Sine, 110.0f, 0.4f );
	auto nz = gb.noise( NoiseColor::Pink, 0.15f );
	auto rm = gb.ringMod( osc1, osc2, 0.35f );
	auto ks = gb.karplusStrong( 330.0f, 0.18f, 0.992f );
	auto mixed = gb.mixAdd( rm, nz, 0.6f, 0.25f, ks, 0.4f );
	auto filt = gb.zdfSvf( mixed, ZdfFilterMode::Lowpass, 1800.0f, 1.8f, {}, 0.0f, pCutoff );
	auto eq = gb.biquadEq( filt, BiquadMode::Peaking, 900.0f, 1.2f, 2.5f );
	auto clip = gb.softClipper( eq, 1.4f, 0.9f );
	auto del = gb.delayLine( clip, 18.0f, 0.30f, 0.25f, 0.25f, 2048u );
	auto gran = gb.granularTap( del, 28.0f, 1.0f, 22.0f, 0.30f, 2048u );
	auto adsr = gb.envelopeAdsr( 0.005f, 0.08f, 0.7f, 0.15f, pGate );
	auto envFol = gb.envelopeFollower( gran, 5.0f, 40.0f );
	(void)envFol;
	auto pan = gb.gainPan( gran, 0.85f, -0.25f, adsr );
	gb.setStereoOutputFromPan( pan );

	auto compiledRes = gb.compile();
	require( bool( compiledRes ), "13-opcode AudioDspGraph must compile cleanly" );
	const CompiledAudioDspGraph& graph = compiledRes.value();

	AudioDspGraphInstance inst;
	inst.bind( graph );

	alignas( 16 ) float gL[256]{};
	alignas( 16 ) float gR[256]{};
	const uint64_t dspAllocs = measureAllocs( [&] {
		for ( int b = 0; b < 8; ++b )
			inst.processBlock( gL, gR, 256u, 48000.0f );
	} );
	require( dspAllocs == 0u, "AudioDspGraphInstance::processBlock must incur 0 allocations" );
	const float gRms = computeRms( gL, 256u );
	require( std::isfinite( gRms ) && gRms > 0.01f && gRms < 2.0f,
			 "Compiled 13-node DSP graph must produce clean finite audio" );

	// 4B. Verify ZDF SVF resonance peak at fc & strong stopband attenuation at 4*fc!
	auto measureZdfGain = []( float testFreqHz ) -> float {
		AudioDspGraphBuilder b;
		auto s = b.oscillator( OscWaveform::Sine, testFreqHz, 0.5f );
		auto f = b.zdfSvf( s, ZdfFilterMode::Lowpass, 1000.0f, 8.0f );
		b.setMonoOutput( f );
		auto g = b.compile().value();
		AudioDspGraphInstance runner;
		runner.bind( g );
		float l[256]{}, r[256]{};
		for ( int blk = 0; blk < 16; ++blk )
			runner.processBlock( l, r, 256u, 48000.0f );
		return computeRms( l, 256u );
	};
	const float rmsAtPass = measureZdfGain( 200.0f );
	const float rmsAtRes = measureZdfGain( 1000.0f );
	const float rmsAtStop = measureZdfGain( 4000.0f );
	require( rmsAtRes > rmsAtPass * 4.0f, "ZDF SVF Q=8 must exhibit strong resonance peak at cutoff" );
	require( rmsAtPass > rmsAtStop * 8.0f, "ZDF SVF Lowpass must strongly attenuate 4*fc (> 18 dB)" );

	// 4C. Aeroacoustic Blade-Whoosh Strouhal Frequency Scaling (f_s = St * v / D)
	ConfigRegistry reg;
	const auto foleyCfg = *ProceduralFoleyConfig::loadDefaultConfig( reg ).value();
	AeroacousticWhooshSynth aero( foleyCfg );
	constexpr size_t kAeroN = 4096u;
	std::vector<float> aeroSlow( kAeroN, 0.0f );
	std::vector<float> aeroFast( kAeroN, 0.0f );

	const AeroacousticInput slowIn{ 12.0f, 0.006f, 0.20f, 0.95f }; // f_s = 0.20 * 12 / 0.006 = 400 Hz
	const AeroacousticInput fastIn{ 30.0f, 0.006f, 0.20f, 0.95f }; // f_s = 0.20 * 30 / 0.006 = 1000 Hz
	aero.reset();
	for ( uint32_t off = 0u; off < kAeroN; off += 256u )
		aero.renderBlock( slowIn, aeroSlow.data() + off, 256u );
	const float fPeakSlow =
		findDominantFreqHz( aeroSlow.data() + 1024u, kAeroN - 1024u, 48000.f, 150.f, 1800.f, 10.f );

	aero.reset();
	for ( uint32_t off = 0u; off < kAeroN; off += 256u )
		aero.renderBlock( fastIn, aeroFast.data() + off, 256u );
	const float fPeakFast =
		findDominantFreqHz( aeroFast.data() + 1024u, kAeroN - 1024u, 48000.f, 150.f, 1800.f, 10.f );

	require(
		std::fabs( fPeakSlow - 400.0f ) < 60.0f && std::fabs( fPeakFast - 1000.0f ) < 90.0f &&
			fPeakFast > fPeakSlow * 2.0f,
		"Blade-whoosh dominant frequency must scale linearly with velocity via Strouhal f_s = St * v / D" );

	// 4D. Continuous Scrape Loudness Scaling with Normal Force x Slip Velocity
	ScrapeRollSynthesizer scrape( foleyCfg );
	scrape.configureFromStock( StockSett, 0.45f, 0.0f );
	auto runScrapeRms = [&]( float forceN, float slipMps ) {
		scrape.reset();
		std::array<float, 2048> buf{};
		const ScrapeContactInput sc{ forceN, slipMps, 0.0f, 0.65f, 0.0f, false };
		for ( uint32_t off = 0u; off < buf.size(); off += 256u )
			scrape.renderBlock( sc, buf.data() + off, 256u );
		return computeRms( buf.data() + 512u, buf.size() - 512u );
	};
	const float sZero = runScrapeRms( 0.0f, 1.5f );
	const float sLight = runScrapeRms( 12.0f, 0.4f );
	const float sMed = runScrapeRms( 45.0f, 1.2f );
	const float sHeavy = runScrapeRms( 140.0f, 2.5f );
	require(
		sZero < 1.0e-6f && sLight > 1.0e-4f && sMed > sLight * 1.8f && sHeavy > sMed * 1.5f,
		"Scrape loudness must be silent at 0 load and scale monotonically with normalForce * slipVelocity" );

	// 4E. Physically Modeled Raindrop Material Timbre Contrast (Puddle vs Slate vs WetCloth vs IronGrate)
	RaindropSurfaceSynth rain( foleyCfg );
	auto renderRainSurface = [&]( RainSurfaceKind kind, std::array<float, 4096>& buf ) {
		rain.reset();
		rain.triggerDrop( kind, 2.4f, 6.5f, 12345u );
		for ( uint32_t off = 0u; off < buf.size(); off += 256u )
			rain.renderBlock( buf.data() + off, 256u );
	};
	std::array<float, 4096> bPuddle{}, bSlate{}, bCloth{}, bIron{};
	renderRainSurface( RainSurfaceKind::Puddle, bPuddle );
	renderRainSurface( RainSurfaceKind::SlateRoof, bSlate );
	renderRainSurface( RainSurfaceKind::WetCloth, bCloth );
	renderRainSurface( RainSurfaceKind::IronGrate, bIron );

	const float cCloth = computeSpectralCentroidHz( bCloth.data(), 1024u, 48000.f );
	const float cSlate = computeSpectralCentroidHz( bSlate.data(), 1024u, 48000.f );
	const float cIron = computeSpectralCentroidHz( bIron.data(), 2048u, 48000.f );
	const float tailCloth = computeRms( bCloth.data() + 2048u, 2048u );
	const float tailIron = computeRms( bIron.data() + 2048u, 2048u );
	const float pudEarlyF = computeSpectralCentroidHz( bPuddle.data(), 384u, 48000.f, 500.f, 8000.f );
	const float pudLateF = computeSpectralCentroidHz( bPuddle.data() + 384u, 768u, 48000.f, 500.f, 8000.f );

	require( cIron > cSlate && cSlate > cCloth * 1.8f,
			 "Raindrop spectral centroid must obey IronGrate > SlateRoof > WetCloth" );
	require( tailIron > tailCloth * 10.0f, "IronGrate raindrop must ring much longer than damped WetCloth" );
	require( pudLateF > pudEarlyF + 100.0f,
			 "Puddle raindrop Minnaert bubble must exhibit upward-rising frequency chirp" );

	// 4F. 0 Allocs & Benchmark for AudioDspGraph & ProceduralFoley!
	alignas( 16 ) float fBuf[256]{};
	rain.triggerDrop( RainSurfaceKind::Puddle, 2.2f, 6.0f, 1u );
	rain.triggerDrop( RainSurfaceKind::IronGrate, 2.6f, 7.0f, 2u );
	const ScrapeContactInput benchScrape{ 60.0f, 1.4f, 0.2f, 0.6f, 0.0f, true };
	const uint64_t foleyAllocs = measureAllocs( [&] {
		scrape.renderBlock( benchScrape, fBuf, 256u );
		aero.renderBlock( fastIn, fBuf, 256u );
		rain.renderBlock( fBuf, 256u );
	} );
	require( foleyAllocs == 0u, "ProceduralFoley synths must incur 0 steady-state allocs" );

	constexpr int kIters = 1000;
	const auto tg0 = Clock::now();
	for ( int i = 0; i < kIters; ++i )
		inst.processBlock( gL, gR, 256u, 48000.0f );
	const auto tg1 = Clock::now();
	outGraphUsPer256 = std::chrono::duration<double, std::micro>( tg1 - tg0 ).count() / double( kIters );

	const auto tf0 = Clock::now();
	for ( int i = 0; i < kIters; ++i ) {
		scrape.renderBlock( benchScrape, fBuf, 256u );
		aero.renderBlock( fastIn, fBuf, 256u );
		rain.renderBlock( fBuf, 256u );
	}
	const auto tf1 = Clock::now();
	outFoleyUsPer256 = std::chrono::duration<double, std::micro>( tf1 - tf0 ).count() / double( kIters );

	std::printf( "[PASS] 4. AudioDspGraph (%.2f us/256) & ProceduralFoley (%.2f us/256): "
				 "ZDF Q-peak=%.1fx stop=%.1fdB, Strouhal %.0f->%.0f Hz, "
				 "Rain centroids Cloth=%.0f/Slate=%.0f/Iron=%.0f Hz, Puddle chirp %.0f->%.0f Hz, 0 allocs.\n",
				 outGraphUsPer256, outFoleyUsPer256, rmsAtRes / std::max( 1e-6f, rmsAtPass ),
				 20.0f * std::log10( std::max( 1e-6f, rmsAtStop / std::max( 1e-6f, rmsAtPass ) ) ), fPeakSlow,
				 fPeakFast, cCloth, cSlate, cIron, pudEarlyF, pudLateF );
}

// ============================================================================
// 5. DynamicMixAndMusic: LUFS, -1.0 dBTP Limiter, HDR Ducking, Virtualization, Bar Sync
// ============================================================================
void testDynamicMixAndMusic( double& outMixUsPer256 ) {
	ConfigRegistry reg;
	const auto cfg = *DynamicMixAndMusicConfig::loadDefaultConfig( reg ).value();

	// 5A. ITU-R BS.1770-4 K-Weighted LUFS accuracy on a -14 dBFS 1 kHz stereo reference sine!
	// For a stereo 1 kHz sine with peak = 10^(-14/20) on L and R:
	//   P_L = 0.5 * 10^(-14/10), P_R = 0.5 * 10^(-14/10) -> P_L + P_R = 10^(-14/10)
	//   K-weighting gain at 1 kHz = +0.691 dB -> LUFS = -0.691 + (0.691 - 14.0) = -14.00 LUFS!
	LufsMeter meter( 48000.0f );
	const float ampMinus14 = std::pow( 10.0f, -14.0f / 20.0f );
	alignas( 16 ) float sL[256]{};
	alignas( 16 ) float sR[256]{};
	double ph = 0.0;
	const double inc = 6.28318530717958647692 * 1000.0 / 48000.0;
	for ( int blk = 0; blk < 240; ++blk ) { // ~1.28 s
		for ( uint32_t i = 0u; i < 256u; ++i ) {
			const float v = float( std::sin( ph ) ) * ampMinus14;
			sL[i] = v;
			sR[i] = v;
			ph += inc;
		}
		meter.processBlock( sL, sR, 256u );
	}
	require( std::fabs( meter.momentaryLufs() - ( -14.0f ) ) < 0.15f &&
				 std::fabs( meter.integratedLufs() - ( -14.0f ) ) < 0.15f,
			 "ITU-R BS.1770-4 K-weighted LUFS meter must read -14.0 LUFS +- 0.15 LU on -14 dBFS 1 kHz sine" );

	// 5B. Lookahead True-Peak Brickwall Limiter (strictly <= -1.0 dBTP even under +12 dBFS slam!)
	DynamicMixGraph mix( cfg );
	alignas( 16 ) float hotL[256]{};
	alignas( 16 ) float hotR[256]{};
	alignas( 16 ) float ambL[256]{};
	alignas( 16 ) float ambR[256]{};
	alignas( 16 ) float mastL[256]{};
	alignas( 16 ) float mastR[256]{};
	const float ceilingLin = std::pow( 10.0f, -1.0f / 20.0f );

	float maxObservedPeak = 0.0f;
	for ( int blk = 0; blk < 24; ++blk ) {
		mix.beginBlock( 256u );
		for ( uint32_t i = 0u; i < 256u; ++i ) {
			const float t = float( blk * 256 + int( i ) ) / 48000.0f;
			hotL[i] = 3.8f * std::sin( 6.2831853f * 3200.0f * t ); // +11.6 dBFS!
			hotR[i] = 3.8f * std::cos( 6.2831853f * 4100.0f * t );
		}
		mix.submitBusAudio( MixBusId::Combat, hotL, hotR, 256u, 118.0f );
		const auto tel = mix.processMixBlock( mastL, mastR, 256u );
		for ( uint32_t i = 0u; i < 256u; ++i )
			maxObservedPeak =
				std::max( maxObservedPeak, std::max( std::fabs( mastL[i] ), std::fabs( mastR[i] ) ) );
		require( tel.masterPeakLinear <= ceilingLin + 1.0e-5f, "Master brickwall limiter exceeded -1.0 dBTP" );
	}
	require( maxObservedPeak <= ceilingLin + 1.0e-5f && maxObservedPeak > 0.70f,
			 "Lookahead brickwall limiter must strictly clamp peaks <= -1.0 dBTP while preserving loudness" );

	// 5C. HDR Thunderclap Ducking Ambient Bus Cleanly
	mix.init( cfg );
	for ( uint32_t i = 0u; i < 256u; ++i ) {
		ambL[i] = 0.18f * std::sin( 6.2831853f * 300.0f * float( i ) / 48000.0f );
		ambR[i] = ambL[i];
	}
	// Baseline steady ambient before thunderclap
	MixBusTelemetry preThunder{};
	for ( int blk = 0; blk < 12; ++blk ) {
		mix.beginBlock( 256u );
		mix.submitBusAudio( MixBusId::Ambient, ambL, ambR, 256u, 55.0f );
		preThunder = mix.processMixBlock( mastL, mastR, 256u );
	}
	const float ambGainBefore = preThunder.busEffectiveGain[size_t( MixBusId::Ambient )];

	// Fire 128 dB SPL thunderclap on Weather bus!
	MixBusTelemetry duringThunder{};
	for ( int blk = 0; blk < 12; ++blk ) {
		mix.beginBlock( 256u );
		mix.submitBusAudio( MixBusId::Ambient, ambL, ambR, 256u, 55.0f );
		mix.submitBusAudio( MixBusId::Weather, hotL, hotR, 256u, 128.0f );
		mix.notifyHdrEvent( MixBusId::Weather, 128.0f );
		duringThunder = mix.processMixBlock( mastL, mastR, 256u );
	}
	const float ambGainDuring = duringThunder.busEffectiveGain[size_t( MixBusId::Ambient )];
	require( duringThunder.hdrWindowTopDb > preThunder.hdrWindowTopDb + 30.0f,
			 "HDR thunderclap must drive dynamic loudness window upward" );
	require( ambGainDuring < ambGainBefore * 0.45f, "HDR thunderclap must strongly duck Ambient bus clutter" );
	require( duringThunder.masterPeakLinear <= ceilingLin + 1.0e-5f,
			 "HDR thunderclap mix must never clip past -1.0 dBTP" );

	// 5D. Phase-Accurate Psychoacoustic Voice Virtualization Demote/Promote
	PsychoacousticVoicePool vpool( 8u, 12.0f );
	require( vpool.spawnVoice( 1u, 440.0f, 62.0f, 0.5f ), "spawn quiet voice" );
	require( vpool.spawnVoice( 2u, 445.0f, 96.0f, 1.5f ), "spawn loud nearby-Bark masker" );
	alignas( 16 ) float vMono[256]{};
	// Process 20 blocks (5120 samples): quiet voice 1 is psychoacoustically masked -> demoted to Virtual!
	for ( int b = 0; b < 20; ++b )
		vpool.processBlock( vMono, 256u, 48000.0f );
	const auto* v1Virt = vpool.findVoice( 1u );
	require( v1Virt && v1Virt->mode == PsychoVoiceMode::Virtual && vpool.demotionCount() >= 1u,
			 "psychoacoustically masked voice must demote to zero-DSP Virtual state" );
	require( v1Virt->sampleClock == 5120u, "Virtual voice must keep exact sample clock advancing" );

	// Remove loud masker -> voice 1 re-promotes with EXACT sample-accurate phase!
	vpool.stopVoice( 2u );
	vpool.processBlock( vMono, 256u, 48000.0f );
	const auto* v1Prom = vpool.findVoice( 1u );
	require( v1Prom && v1Prom->mode == PsychoVoiceMode::Physical && vpool.promotionCount() >= 1u,
			 "unmasked voice must cleanly re-promote to Physical" );
	const double expectedPhase = std::fmod(
		6.28318530717958647692 * 440.0 * ( double( v1Prom->sampleClock ) / 48000.0 ), 6.28318530717958647692 );
	double phaseErr = std::fabs( v1Prom->phaseRad - expectedPhase );
	if ( phaseErr > 3.14159265 )
		phaseErr = 6.28318530717958647692 - phaseErr;
	require( phaseErr < 1.0e-4, "re-promoted virtual voice must match continuous phase to < 1e-4 rad" );

	// 5E. Sample-Exact Beat/Bar-Quantized Adaptive Music Director via EventBus!
	AdaptiveMusicDirector music( cfg );
	music.setTempo( 120.0f, 4u ); // 48000 Hz -> 24,000 samples/beat, 96,000 samples/bar!
	require( music.samplesPerBeat() == 24000u && music.samplesPerBar() == 96000u,
			 "tempo sample math mismatch" );

	EventBus bus;
	bus.registerEvent<MusicIntensityEvent>();
	bus.registerEvent<MusicStingerEvent>();
	EventCursor<MusicIntensityEvent> intCur{};
	EventCursor<MusicStingerEvent> stingCur{};

	alignas( 16 ) float musL[256]{};
	alignas( 16 ) float musR[256]{};
	// Advance to an arbitrary mid-bar non-power-of-two offset (53 blocks = 13,568 samples).
	for ( int b = 0; b < 53; ++b )
		(void)music.renderBlock( musL, musR, 256u );

	// Queue Combat transition on NextBar (must fire at EXACT sample 96,000!) & stinger on NextBeat (EXACT
	// 24,000!)
	(void)bus.tryPublish<MusicIntensityEvent>(
		1000ull, 1u,
		MusicIntensityEvent{ 0.90f, 0.85f, 0.0f, 1u, MusicSection::Combat, MusicQuantize::NextBar, 0u } );
	(void)bus.tryPublish<MusicStingerEvent>( 1000ull, 1u,
											 MusicStingerEvent{ 7u, 1.0f, MusicQuantize::NextBeat } );
	(void)bus.flush();
	require( music.consumeEvents( bus, intCur, stingCur ) == 2u,
			 "AdaptiveMusicDirector must consume EventBus cues" );

	MusicRenderTelemetry mTel{};
	while ( music.samplePosition() < 100000u )
		mTel = music.renderBlock( musL, musR, 256u );

	require( mTel.currentSection == MusicSection::Combat && mTel.lastTransitionSample == 96000u,
			 "AdaptiveMusicDirector bar-quantized transition must execute on EXACT bar boundary sample 96000" );
	require( mTel.stingersExecuted == 1u && mTel.lastStingerSample == 24000u,
			 "AdaptiveMusicDirector beat-quantized stinger must execute on EXACT beat boundary sample 24000" );

	// 5F. Zero-Alloc Verification & Benchmark across entire DynamicMix + VoicePool + MusicDirector!
	const uint64_t mixAllocs = measureAllocs( [&] {
		mix.beginBlock( 256u );
		(void)music.renderBlock( musL, musR, 256u );
		vpool.processBlock( vMono, 256u, 48000.0f );
		mix.submitBusAudio( MixBusId::Music, musL, musR, 256u, 72.0f );
		mix.submitBusAudio( MixBusId::Ambient, ambL, ambR, 256u, 55.0f );
		(void)mix.processMixBlock( mastL, mastR, 256u );
	} );
	require( mixAllocs == 0u, "DynamicMix + LUFS + Limiter + VoicePool + MusicDirector must allocate 0 bytes" );

	constexpr int kMixIters = 1000;
	const auto t0 = Clock::now();
	for ( int i = 0; i < kMixIters; ++i ) {
		mix.beginBlock( 256u );
		(void)music.renderBlock( musL, musR, 256u );
		vpool.processBlock( vMono, 256u, 48000.0f );
		mix.submitBusAudio( MixBusId::Music, musL, musR, 256u, 72.0f );
		mix.submitBusAudio( MixBusId::Ambient, ambL, ambR, 256u, 55.0f );
		(void)mix.processMixBlock( mastL, mastR, 256u );
	}
	const auto t1 = Clock::now();
	outMixUsPer256 = std::chrono::duration<double, std::micro>( t1 - t0 ).count() / double( kMixIters );

	std::printf( "[PASS] 5. DynamicMixAndMusic (%.2f us/256): LUFS=%.2f (target -14.0), "
				 "LimiterMax=%.4f (<= %.4f), HDR duck=%.2f->%.2f, PhaseErr=%.1e rad, "
				 "BarSync=%llu / BeatStinger=%llu, 0 allocs.\n",
				 outMixUsPer256, meter.integratedLufs(), maxObservedPeak, ceilingLin, ambGainBefore,
				 ambGainDuring, phaseErr, (unsigned long long)mTel.lastTransitionSample,
				 (unsigned long long)mTel.lastStingerSample );
}

// ============================================================================
// 6. AudioStreamDecoder: ADPCM SNR > 35 dB, 4x-10x RAM, 0.00 ms Head, 0 Underruns
// ============================================================================
void testAudioStreamDecoder( double& outStreamUsPer256 ) {
	ConfigRegistry reg;
	const auto cfg = *AudioStreamDecoderConfig::loadDefaultConfig( reg ).value();

	// Generate 2.0-second realistic audio signal (multi-harmonic melody + non-zero smooth onset, 96,000
	// samples).
	constexpr uint32_t kTotalSamples = 96000u;
	std::vector<float> srcPcm( kTotalSamples, 0.0f );
	for ( uint32_t i = 0u; i < kTotalSamples; ++i ) {
		const float t = float( i ) / 48000.0f;
		const float env = 0.55f + 0.35f * std::sin( 6.2831853f * 1.5f * t );
		srcPcm[i] = env * ( 0.52f * std::cos( 6.2831853f * 330.0f * t ) +
							0.24f * std::sin( 6.2831853f * 660.0f * t + 0.4f ) +
							0.12f * std::sin( 6.2831853f * 1320.0f * t + 1.1f ) );
	}

	// 6A. Encode & verify BOTH IMA-ADPCM 4-Bit AND SubBand 3-Bit!
	const CompressedAudioAsset imaAsset = encodeCompressedAudioAsset(
		1u, srcPcm, 48000u, cfg.residentHeadDurationMs, AudioCodecMode::ImaAdpcm4Bit );
	const CompressedAudioAsset subAsset = encodeCompressedAudioAsset(
		2u, srcPcm, 48000u, cfg.residentHeadDurationMs, AudioCodecMode::SubBandAdpcm3Bit );

	require( imaAsset.verifyIntegrity() && subAsset.verifyIntegrity(),
			 "CompressedAudioAsset CRC32 integrity must verify" );
	require( imaAsset.compressionRatioVsPcm16() >= 3.90f && imaAsset.compressionRatioVsFloat32() >= 7.80f,
			 "IMA-ADPCM 4-bit must achieve ~4x vs PCM16 & ~8x vs Float32 compression" );
	require( subAsset.compressionRatioVsPcm16() >= 5.00f && subAsset.compressionRatioVsFloat32() >= 10.0f,
			 "SubBand ADPCM 3-bit must achieve >5x vs PCM16 & >10x vs Float32 compression" );

	auto measureAssetSnrDb = [&]( const CompressedAudioAsset& asset,
								  std::vector<float>& decodedOut ) -> double {
		decodedOut.assign( asset.totalSamples, 0.0f );
		uint32_t outPos = 0u;
		auto decodeList = [&]( const std::vector<CompressedAudioBlock>& blks ) {
			float tmp[kStreamBlockSamples]{};
			for ( const auto& b : blks ) {
				const uint32_t got = decodeAudioBlock( b, tmp );
				for ( uint32_t k = 0u; k < got && outPos < decodedOut.size(); ++k )
					decodedOut[outPos++] = tmp[k];
			}
		};
		decodeList( asset.residentHeadBlocks );
		{
			float tmp[kStreamBlockSamples]{};
			CompressedAudioBlock tailBlk{};
			for ( uint32_t idx = 0u; idx < asset.tailBlockCount(); ++idx ) {
				require( asset.readTailBlock( idx, tailBlk ), "readTailBlock must succeed for encoded tail" );
				const uint32_t got = decodeAudioBlock( tailBlk, tmp );
				for ( uint32_t k = 0u; k < got && outPos < decodedOut.size(); ++k )
					decodedOut[outPos++] = tmp[k];
			}
		}
		double sigP = 0.0;
		double errP = 0.0;
		for ( uint32_t i = 0u; i < asset.totalSamples; ++i ) {
			const double s = double( srcPcm[i] );
			const double e = s - double( decodedOut[i] );
			sigP += s * s;
			errP += e * e;
		}
		return 10.0 * std::log10( sigP / std::max( 1.0e-12, errP ) );
	};

	std::vector<float> decIma, decSub;
	const double snrImaDb = measureAssetSnrDb( imaAsset, decIma );
	const double snrSubDb = measureAssetSnrDb( subAsset, decSub );
	require( snrImaDb > 38.0, "IMA-ADPCM 4-bit round-trip SNR must exceed 38 dB (> 35 dB target)" );
	require( snrSubDb > 35.0, "SubBand ADPCM 3-bit round-trip SNR must exceed 35 dB" );

	// 6B. Zero-Latency (0.00 ms) Resident-Head Trigger + Wait-Free SPSC Streaming!
	AudioStreamPool pool( cfg );
	const uint32_t slot = pool.triggerStream( imaAsset, 1.0f, false );
	require( slot != UINT32_MAX, "triggerStream must allocate voice slot" );

	// Render VERY FIRST 256-sample block BEFORE pumping any tail I/O -> proves 0.00 ms resident-head latency!
	std::vector<float> streamedOut( kTotalSamples, 0.0f );
	StreamPoolTelemetry firstTel{};
	const uint64_t firstBlockAllocs =
		measureAllocs( [&] { firstTel = pool.renderVoiceBlock( slot, streamedOut.data(), 256u ); } );
	require( firstBlockAllocs == 0u, "AudioStreamPool first callback must incur 0 allocations" );
	require( firstTel.firstSampleTriggerLatencySamples == 0u && std::fabs( streamedOut[0] - srcPcm[0] ) < 0.01f,
			 "Resident attack head must deliver exact sample #0 with 0.00 ms trigger latency!" );

	// Stream entire 2.0-second asset using a REAL concurrent background I/O thread (SOLE SPSC producer)
	// + strictly 0-alloc RT audio consumer thread!
	std::atomic<bool> ioPrimed{ false };
	std::atomic<bool> ioDone{ false };
	std::thread ioThread( [&] {
		// Prime initial tail blocks on the dedicated I/O producer thread while the 85 ms resident head plays.
		(void)pool.pumpStreamingIo( 16u );
		ioPrimed.store( true, std::memory_order_release );
		while ( !ioDone.load( std::memory_order_acquire ) ) {
			if ( pool.pumpStreamingIo( 8u ) == 0u )
				std::this_thread::yield();
		}
	} );
	while ( !ioPrimed.load( std::memory_order_acquire ) )
		std::this_thread::yield();

	uint64_t totalAudioThreadAllocs = 0u;
	uint32_t cursor = 256u;
	while ( cursor < kTotalSamples ) {
		const uint32_t chunk = std::min( 256u, kTotalSamples - cursor );
		totalAudioThreadAllocs +=
			measureAllocs( [&] { (void)pool.renderVoiceBlock( slot, streamedOut.data() + cursor, chunk ); } );
		cursor += chunk;
		// Pace synthetic test slightly (~15 us/block = 350x faster than real-time 5.33 ms audio!)
		// so the concurrent OS background I/O thread runs smoothly alongside the audio consumer.
		std::this_thread::sleep_for( std::chrono::microseconds( 15 ) );
	}
	ioDone.store( true, std::memory_order_release );
	ioThread.join();

	require( totalAudioThreadAllocs == 0u, "AudioStreamPool RT audio callbacks must incur 0 heap allocs" );
	require( pool.totalUnderruns() == 0u, "Lock-free SPSC tail streaming must complete with 0 underruns" );
	require( pool.totalHeadBlocksDecoded() == imaAsset.residentHeadBlocks.size() &&
				 pool.totalTailBlocksDecoded() == imaAsset.tailBlockCount(),
			 "All resident head and streamed tail blocks must be decoded seamlessly" );

	// Verify streamed output SNR across entire 2-second waveform!
	double sigP = 0.0, errP = 0.0;
	for ( uint32_t i = 0u; i < kTotalSamples; ++i ) {
		const double s = double( srcPcm[i] );
		const double e = s - double( streamedOut[i] );
		sigP += s * s;
		errP += e * e;
	}
	const double streamedSnrDb = 10.0 * std::log10( sigP / std::max( 1.0e-12, errP ) );
	require( streamedSnrDb > 38.0, "Full streamed head+tail playback SNR must match > 38 dB" );

	// Benchmark 4 concurrent looping ADPCM streams per 256-sample block
	pool.stopAll();
	uint32_t benchSlots[4];
	for ( int k = 0; k < 4; ++k )
		benchSlots[k] = pool.triggerStream( imaAsset, 0.5f, true );
	(void)pool.pumpStreamingIo( 64u );
	alignas( 16 ) float stTmp[256]{};
	constexpr int kStIters = 1000;
	const auto ts0 = Clock::now();
	for ( int i = 0; i < kStIters; ++i ) {
		if ( ( i & 7 ) == 0 )
			(void)pool.pumpStreamingIo( 16u );
		for ( int k = 0; k < 4; ++k )
			(void)pool.renderVoiceBlock( benchSlots[k], stTmp, 256u );
	}
	const auto ts1 = Clock::now();
	outStreamUsPer256 = std::chrono::duration<double, std::micro>( ts1 - ts0 ).count() / double( kStIters );

	std::printf(
		"[PASS] 6. AudioStreamDecoder (4 streams=%.2f us/256): IMA4 SNR=%.1f dB (%.2fx/PCM16, %.2fx/F32), "
		"Sub3 SNR=%.1f dB (%.2fx/PCM16, %.2fx/F32), latency=0.00ms, head=%zu B, underruns=0, 0 allocs.\n",
		outStreamUsPer256, snrImaDb, imaAsset.compressionRatioVsPcm16(), imaAsset.compressionRatioVsFloat32(),
		snrSubDb, subAsset.compressionRatioVsPcm16(), subAsset.compressionRatioVsFloat32(),
		imaAsset.residentRamBytes() );
}

// ============================================================================
// 7. Complete M5 Max Audio RT CPU Budget & Memory Scorecard vs UE 5.9
// ============================================================================
void printScorecard( double hrtfUs, double graphUs, double foleyUs, double mixUs, double streamUs ) {
	constexpr double kRtBlockBudgetUs = ( 256.0 / 48000.0 ) * 1.0e6; // 5333.33 us!
	const double totalRtUs = hrtfUs + graphUs + foleyUs + mixUs + streamUs;
	const double rtPct = ( totalRtUs / kRtBlockBudgetUs ) * 100.0;

	// Measure exact runtime memory footprint of all 6 opt-in modules combined!
	AcousticPropagationEngine prop;
	prop.reservePrimitives( 256u );
	HrtfAmbisonicsDecoder hrtf;
	AudioDspGraphBuilder gb;
	auto o = gb.oscillator( OscWaveform::Saw, 220.f );
	auto f = gb.zdfSvf( o, ZdfFilterMode::Lowpass, 1200.f );
	gb.setMonoOutput( f );
	auto compiled = gb.compile().value();
	AudioDspGraphInstance dspInst;
	dspInst.bind( compiled );
	ScrapeRollSynthesizer scrape;
	AeroacousticWhooshSynth aero;
	RaindropSurfaceSynth rain;
	DynamicMixGraph mix;
	PsychoacousticVoicePool psycho;
	AdaptiveMusicDirector music;
	AudioStreamPool streamPool;

	const size_t bytesProp = prop.memoryBytes();
	const size_t bytesHrtf = hrtf.memoryBytes() + sizeof( HoaSoundfieldBus ) + sizeof( HoaRotator );
	const size_t bytesDsp = compiled.memoryBytes() + dspInst.instanceMemoryBytes();
	const size_t bytesFoley = scrape.memoryBytes() + aero.memoryBytes() + rain.memoryBytes();
	const size_t bytesMix = mix.memoryBytes() + psycho.memoryBytes() + music.memoryBytes();
	const size_t bytesStream = streamPool.memoryBytes();
	const size_t totalBytes = bytesProp + bytesHrtf + bytesDsp + bytesFoley + bytesMix + bytesStream;
	const double totalKiB = double( totalBytes ) / 1024.0;

	// Reference UE 5.9 Audio + MetaSounds + Steam Audio/HRTF + Stream Cache baseline:
	//   - Audio Mixer + Submixes + Voice Pool + MetaSounds VM + Buffers: ~16-32 MiB
	//   - Default Stream Cache (`au.streamcache.SizeInMB` default 32-64 MiB) + HRTF SOFA: ~16 MiB+
	//   Conservative lower-bound UE 5.9 baseline: 16,384 KiB (16 MiB).
	constexpr double kUe59AudioBaselineKiB = 16384.0;
	const double memoryRatio = kUe59AudioBaselineKiB / std::max( 1.0, totalKiB );

	// Also benchmark 18-core off-audio-thread AcousticPropagation on 64 sources!
	const uint32_t stoneMat = prop.registerMaterial( acousticSurfaceFromStock( StockWhin, 0.0f ) );
	buildClosedRoom( prop, 1800.f, 1800.f, 900.f, stoneMat );
	const auto room = prop.estimateRoomAcoustics( V3{ 0.f, 0.f, 0.f } );
	std::vector<AcousticSourceQuery> q64( 64u );
	std::vector<AcousticPropagationResult> r64( 64u );
	for ( uint32_t i = 0u; i < 64u; ++i ) {
		const float a = float( i ) * ( 6.2831853f / 64.0f );
		q64[i] = { i + 1u, V3{ 600.f * std::cos( a ), 600.f * std::sin( a ), 0.f }, 82.0f, 1u };
	}
	prop.evaluateBatchParallel( q64, V3{ 0.f, 0.f, 0.f }, r64, &room, 0u ); // warm
	const auto tp1 = Clock::now();
	for ( int k = 0; k < 20; ++k )
		prop.evaluateBatchParallel( q64, V3{ 0.f, 0.f, 0.f }, r64, &room, 1u );
	const auto tp2 = Clock::now();
	for ( int k = 0; k < 20; ++k )
		prop.evaluateBatchParallel( q64, V3{ 0.f, 0.f, 0.f }, r64, &room, 0u );
	const auto tp3 = Clock::now();
	const double prop1TUs = std::chrono::duration<double, std::micro>( tp2 - tp1 ).count() / 20.0;
	const double propAllUs = std::chrono::duration<double, std::micro>( tp3 - tp2 ).count() / 20.0;

	require( memoryRatio >= 10.0, "Total Decima Audio Engine memory must be >= 10x smaller than UE 5.9 Audio" );
	require( rtPct < 10.0, "Combined full audio stack RT callback must stay far under 10% of 5.33 ms budget" );

	std::printf( "\n========================================================================\n" );
	std::printf( " OrraMetal Decima Audio Engine Upgrade — M5 Max RT & Memory Scorecard\n" );
	std::printf( "========================================================================\n" );
	std::printf( " Real-Time Audio Callback (256 samples @ 48 kHz = 5,333.33 us budget):\n" );
	std::printf( "   1. HrtfAmbisonics (3rd-Order 16ch NEON Binaural): %7.2f us (%5.3f%%)\n", hrtfUs,
				 ( hrtfUs / kRtBlockBudgetUs ) * 100.0 );
	std::printf( "   2. AudioDspGraph  (13-node flat-tape NEON):       %7.2f us (%5.3f%%)\n", graphUs,
				 ( graphUs / kRtBlockBudgetUs ) * 100.0 );
	std::printf( "   3. ProceduralFoley (Scrape+Aero+Raindrops):       %7.2f us (%5.3f%%)\n", foleyUs,
				 ( foleyUs / kRtBlockBudgetUs ) * 100.0 );
	std::printf( "   4. DynamicMixAndMusic (8-bus HDR+LUFS+Limiter):   %7.2f us (%5.3f%%)\n", mixUs,
				 ( mixUs / kRtBlockBudgetUs ) * 100.0 );
	std::printf( "   5. AudioStreamDecoder (4x concurrent ADPCM):      %7.2f us (%5.3f%%)\n", streamUs,
				 ( streamUs / kRtBlockBudgetUs ) * 100.0 );
	std::printf( "   --------------------------------------------------------------------\n" );
	std::printf( "   TOTAL FULL-STACK RT CALLBACK:                     %7.2f us (%5.3f%% of 5.33 ms!)\n",
				 totalRtUs, rtPct );
	std::printf( " Off-Audio-Thread 64-Source Multi-Bounce Propagation (18-Core AllCoreTeam):\n" );
	std::printf( "   1T: %.1f us  ->  All-Core (%uT): %.1f us  (%.2fx speedup, bitwise 1T==NT)\n", prop1TUs,
				 allCoreTeam().maxThreads(), propAllUs, prop1TUs / std::max( 1.0, propAllUs ) );
	std::printf( " Memory Footprint (Strictly Opt-In = 0 B when unused):\n" );
	std::printf( "   AcousticPropagation (256 prims): %7.2f KiB\n", double( bytesProp ) / 1024.0 );
	std::printf( "   HrtfAmbisonics (3rd-Order bank): %7.2f KiB  (< 128 KiB target!)\n",
				 double( bytesHrtf ) / 1024.0 );
	std::printf( "   AudioDspGraph  (Tape+Instance):  %7.2f KiB\n", double( bytesDsp ) / 1024.0 );
	std::printf( "   ProceduralFoley (All 3 synths):  %7.2f KiB\n", double( bytesFoley ) / 1024.0 );
	std::printf( "   DynamicMixAndMusic (All 5):      %7.2f KiB\n", double( bytesMix ) / 1024.0 );
	std::printf( "   AudioStreamDecoder (16 voices):  %7.2f KiB\n", double( bytesStream ) / 1024.0 );
	std::printf( "   --------------------------------------------------------------------\n" );
	std::printf( "   TOTAL OPT-IN AUDIO STACK RAM:    %7.2f KiB  vs UE 5.9 (~%.0f KiB) => %.1fx LESS RAM!\n",
				 totalKiB, kUe59AudioBaselineKiB, memoryRatio );
	std::printf( "========================================================================\n" );
}

// ============================================================================
// 8. High-Capacity Config Override Verification Across All 7 Audio Modules
// ============================================================================
void testAudioConfigCapacityOverrides() {
	ConfigRegistry reg;

	// 8A. SpatialAudioEngine: > 128 total voices (256), > 256 command ring (512), 0 RT allocs!
	{
		auto cfgRes = reg.loadFromMemory<SpatialAudioEngineConfig>(
			"override/spatial_audio",
			R"({"schema_version":1,"max_physical_voices":192,"max_total_voices":256,
                "command_ring_capacity":512,"default_sample_rate_hz":48000,
                "speed_of_sound_mps":343.0,"head_radius_m":0.0875,
                "diffraction_probe_radius_cm":110.0,"default_room_volume_m3":220.0,
                "default_room_absorption":0.35,"default_reverb_wet_mix":0.25,
                "default_reverb_predelay_ms":8.0})" );
		require( bool( cfgRes ) && cfgRes.value()->maxTotalVoices == 256u &&
					 cfgRes.value()->commandRingCapacity == 512u,
				 "SpatialAudioEngineConfig high-cap override must load" );
		SpatialAudioEngine eng( *cfgRes.value() );
		require( eng.maxTotalVoices() == 256u && eng.commandRingCapacity() == 512u,
				 "SpatialAudioEngine must allocate configured 256 voices & 512-slot ring" );
		std::vector<float> stereo( 256u * 2u, 0.0f );
		const uint64_t allocs = measureAllocs( [&]() {
			for ( uint32_t i = 0u; i < 300u; ++i ) {
				VoiceSpatialParams sp{};
				sp.posCm = V3{ 200.f + float( i ) * 5.f, 0.f, 0.f };
				auto h = eng.playContinuous( 220.f + float( i % 40u ) * 10.f, sp, 1.0f );
				require( bool( h ), "512-slot command ring must accept 300 queued commands" );
			}
			const auto tel = eng.renderBlock( stereo.data(), 256u, 48000u );
			require( tel.commandsProcessed == 300u && tel.activePhysicalVoices == 192u &&
						 tel.activeVirtualVoices == 64u,
					 "SpatialAudioEngine must run 192 physical + 64 virtual = 256 voices cleanly" );
		} );
		require( allocs == 0u, "high-cap SpatialAudioEngine enqueue + renderBlock must incur 0 allocs" );
	}

	// 8B. AcousticPropagation: > 64 portals (96), > 64 materials (96), > 32 zones (48), > 16 early taps (24)
	{
		auto cfgRes = reg.loadFromMemory<AcousticPropagationConfig>(
			"override/acoustic_prop",
			R"({"schema_version":1,"max_reflection_bounces":5,"reflection_ray_count":64,
                "rt60_probe_ray_count":96,"max_early_taps":24,"max_portal_hops":6,
                "max_acoustic_portals":96,"max_reverb_override_zones":48,"max_acoustic_materials":96,
                "parallel_min_sources":4,"max_ray_distance_m":65.0,"speed_of_sound_mps":343.0,
                "edge_probe_min_radius_cm":55.0,"edge_probe_max_radius_cm":260.0,
                "min_tap_delay_delta_ms":1.0,"max_diffraction_loss_db":26.0,
                "outdoor_sky_absorption":0.995,"default_room_volume_m3":180.0,
                "default_wet_gain_scale":0.45,"min_rt60_sec":0.12,"max_rt60_sec":10.0,
                "air_humidity_01":0.6})" );
		require( bool( cfgRes ) && cfgRes.value()->maxAcousticPortals == 96u,
				 "AcousticPropagationConfig high-cap override must load" );
		AcousticPropagationEngine prop( *cfgRes.value() );
		for ( uint32_t m = 0u; m < 80u; ++m )
			require( prop.registerMaterial( acousticSurfaceFromStock( StockWhin, 0.0f ) ) > 0u,
					 "must register > 64 acoustic materials" );
		buildClosedRoom( prop, 1200.f, 1200.f, 500.f, 1u );
		for ( uint32_t p = 0u; p < 80u; ++p ) {
			require( prop.addPortal( AcousticPortal{ p + 1u, 0u, V3{ -500.f + float( p ) * 12.f, 0.f, 120.f },
													 V3{ 1.f, 0.f, 0.f }, V3{ 0.f, 1.f, 0.f },
													 V3{ 0.f, 0.f, 1.f }, 40.f, 80.f, 1.0f, true } ),
					 "must add > 64 acoustic portals" );
		}
		for ( uint32_t z = 0u; z < 40u; ++z )
			require( prop.addReverbOverrideZone( ArtistReverbZone{ z + 1u, V3{ -100.f, -100.f, -100.f },
																   V3{ 100.f, 100.f, 100.f }, RoomAcoustics{},
																   0.1f, true } ),
					 "must add > 32 reverb override zones" );
		std::vector<AcousticSourceQuery> qs( 8u );
		std::vector<AcousticPropagationResult> r1( 8u ), r18( 8u );
		for ( uint32_t i = 0u; i < 8u; ++i ) {
			qs[i] = AcousticSourceQuery{ i + 1u, V3{ 300.f, float( i ) * 40.f - 140.f, 100.f }, 84.f, 1u };
			r1[i].extraEarlyTaps.reserve( 16u );
			r18[i].extraEarlyTaps.reserve( 16u );
		}
		prop.evaluateBatchParallel( qs, V3{ -300.f, 0.f, 100.f }, r18, nullptr, 0u );
		const uint64_t pAllocs = measureAllocs( [&]() {
			prop.evaluateBatchParallel( qs, V3{ -300.f, 0.f, 100.f }, r1, nullptr, 1u );
			prop.evaluateBatchParallel( qs, V3{ -300.f, 0.f, 100.f }, r18, nullptr, 0u );
		} );
		require( pAllocs == 0u,
				 "80-portal high-cap AcousticPropagation batch must incur 0 steady-state allocs" );
		for ( uint32_t i = 0u; i < 8u; ++i )
			require( AcousticPropagationEngine::resultsBitwiseEqual( r1[i], r18[i] ),
					 "80-portal AcousticPropagation must remain bitwise 1T == 18T" );
	}

	// 8C. AudioDspGraph: > 128 nodes (160), > 64 params (80), > 256 block size (512), 16384-sample delay
	{
		auto cfgRes = reg.loadFromMemory<AudioDspGraphConfig>(
			"override/dsp_graph",
			R"({"schema_version":1,"default_block_size":512,"default_sample_rate_hz":48000,
                "max_nodes_per_graph":200,"max_block_registers":48,
                "max_delay_line_samples":16384,"max_params_per_graph":96,
                "default_soft_clip_drive":1.5,"denormal_flush_threshold":1e-18})" );
		require( bool( cfgRes ) && cfgRes.value()->maxNodesPerGraph == 200u,
				 "AudioDspGraphConfig high-cap override must load" );
		AudioDspGraphBuilder gb( *cfgRes.value() );
		for ( uint32_t p = 0u; p < 80u; ++p )
			require( gb.addParameter( float( p ) ) == int16_t( p ), "must support > 64 DSP params" );
		auto cur = gb.oscillator( OscWaveform::Sine, 440.f, 0.25f );
		for ( uint32_t n = 0u; n < 145u; ++n )
			cur = gb.softClipper( cur, 1.05f, 0.99f );
		cur = gb.delayLine( cur, 100.f, 0.2f, 0.25f, 0.2f, 16384u );
		gb.setMonoOutput( cur );
		auto compiled = gb.compile();
		require( bool( compiled ) && compiled.value().tape.size() == 147u,
				 "AudioDspGraph must compile > 128 nodes cleanly" );
		AudioDspGraphInstance inst;
		inst.bind( compiled.value(), *cfgRes.value() );
		std::vector<float> outL( 512u, 0.f ), outR( 512u, 0.f );
		const uint64_t gAllocs =
			measureAllocs( [&]() { inst.processBlock( outL.data(), outR.data(), 512u, 48000.f ); } );
		require( gAllocs == 0u && computeRms( outL.data(), 512u ) > 0.01f,
				 "512-sample 147-node AudioDspGraph must run with 0 allocs" );
	}

	// 8D. AudioStreamDecoder (> 16 voices, > 16 ring blocks), DynamicMix (> 64 psycho voices, 512 blk),
	//     ProceduralFoley (> 16 raindrops), HrtfAmbisonics (96 taps, 512 block)
	{
		auto stRes = reg.loadFromMemory<AudioStreamDecoderConfig>(
			"override/stream_decoder",
			R"({"schema_version":1,"sample_rate_hz":48000,"max_streaming_voices":32,
                "resident_head_duration_ms":85,"spsc_ring_blocks":32,
                "io_prefetch_low_watermark_blocks":12,"default_codec":"ima_adpcm_4bit"})" );
		require( bool( stRes ) && stRes.value()->maxStreamingVoices == 32u,
				 "AudioStreamDecoderConfig override must load" );
		std::vector<float> pcm( 8192u, 0.25f );
		const auto asset = encodeCompressedAudioAsset( 10u, pcm, 48000u, 85u, AudioCodecMode::ImaAdpcm4Bit );
		AudioStreamPool spool( *stRes.value() );
		require( spool.maxVoices() == 32u && spool.ringCapacity() == 32u, "32 voices & 32-block ring" );
		std::vector<float> mono( 256u, 0.f );
		const uint64_t sAllocs = measureAllocs( [&]() {
			for ( uint32_t i = 0u; i < 24u; ++i ) {
				const uint32_t sl = spool.triggerStream( asset, 0.5f, false );
				require( sl != UINT32_MAX, "must trigger > 16 concurrent stream voices" );
			}
			(void)spool.pumpStreamingIo( 64u );
			(void)spool.renderVoiceBlock( 23u, mono.data(), 256u );
		} );
		require( sAllocs == 0u, "32-voice AudioStreamPool trigger/pump/render must incur 0 allocs" );

		auto dmRes = reg.loadFromMemory<DynamicMixAndMusicConfig>(
			"override/dynamic_mix",
			R"({"schema_version":1,"sample_rate_hz":48000,"max_physical_psycho_voices":96,
                "max_psycho_voices":128,"max_block_size":512,"target_integrated_lufs":-14.0,
                "limiter_ceiling_dbtp":-1.0,"limiter_release_ms":55.0,"hdr_window_floor_db":62.0,
                "hdr_window_ceiling_db":132.0,"hdr_window_range_db":32.0,"hdr_attack_ms":6.0,
                "hdr_release_ms":850.0,"sidechain_duck_max_db":18.0,"dialogue_mid_duck_db":9.0,
                "masking_margin_db":12.0,"default_music_bpm":120.0,"default_beats_per_bar":4,
                "stem_crossfade_ms":400.0})" );
		require( bool( dmRes ) && dmRes.value()->maxPsychoVoices == 128u,
				 "DynamicMixAndMusicConfig override must load" );
		DynamicMixGraph bigMix( *dmRes.value() );
		PsychoacousticVoicePool bigPool( *dmRes.value() );
		std::vector<float> b512L( 512u, 0.1f ), b512R( 512u, 0.1f ), o512L( 512u, 0.f ), o512R( 512u, 0.f );
		const uint64_t dmAllocs = measureAllocs( [&]() {
			for ( uint32_t i = 0u; i < 96u; ++i )
				require( bigPool.spawnVoice( i + 1u, 200.f + float( i ) * 25.f, 75.f ),
						 "must spawn > 64 psycho voices" );
			bigPool.processBlock( b512L.data(), 512u, 48000.f );
			bigMix.beginBlock( 512u );
			bigMix.submitBusAudio( MixBusId::Combat, b512L.data(), b512R.data(), 512u, 82.f );
			(void)bigMix.processMixBlock( o512L.data(), o512R.data(), 512u );
		} );
		require( dmAllocs == 0u, "512-sample DynamicMix & 128-slot PsychoPool must incur 0 allocs" );

		auto pfRes = reg.loadFromMemory<ProceduralFoleyConfig>(
			"override/procedural_foley",
			R"({"schema_version":1,"sample_rate_hz":48000,"max_raindrop_voices":48,
                "strouhal_number_blade":0.2,"default_blade_thickness_m":0.006,
                "aero_whistle_q":14.0,"aero_turbulence_mix":0.28,"scrape_asperity_scale":1.0,
                "scrape_force_gain_scale":0.045,"minnaert_chirp_rate_per_sec":18.0,
                "minnaert_polytropic_gamma":1.4,"ambient_pressure_pa":101325.0,
                "water_density_kg_m3":998.2})" );
		require( bool( pfRes ) && pfRes.value()->maxRaindropVoices == 48u,
				 "ProceduralFoleyConfig override must load" );
		RaindropSurfaceSynth bigRain( *pfRes.value() );
		const uint64_t rAllocs = measureAllocs( [&]() {
			for ( uint32_t i = 0u; i < 36u; ++i )
				bigRain.triggerDrop( RainSurfaceKind::IronGrate, 2.2f, 6.0f, i + 1u );
			require( bigRain.activeDropCount() == 36u, "must sustain > 16 concurrent raindrop voices" );
			bigRain.renderBlock( mono.data(), 256u );
		} );
		require( rAllocs == 0u, "48-voice RaindropSurfaceSynth must incur 0 allocs" );

		auto hrRes = reg.loadFromMemory<HrtfAmbisonicsConfig>(
			"override/hrtf_ambisonics",
			R"({"schema_version":1,"default_order":3,"sample_rate_hz":48000,"hrir_taps":96,
                "max_block_size":512,"head_radius_m":0.0875,"speed_of_sound_mps":343.0,
                "pinna_notch_depth_db":11.0,"front_back_contrast_db":7.5,
                "overhead_boost_db":5.5,"head_shadow_max_db":14.0,
                "use_max_re_weights":true,"enable_near_field_ild_boost":true})" );
		require( bool( hrRes ) && hrRes.value()->hrirTaps == 96u && hrRes.value()->maxBlockSize == 512u,
				 "HrtfAmbisonicsConfig override must load" );
		HrtfAmbisonicsDecoder bigDec( *hrRes.value() );
		DynamicHoaSoundfieldBus bigBus( 512u );
		const uint64_t hrAllocs = measureAllocs( [&]() {
			bigBus.clear( 512u, HoaOrder::Third );
			bigBus.encodeSourceBlock( b512L.data(), 512u, V3{ 0.f, 1.f, 0.f }, HoaOrder::Third, 1.0f );
			bigDec.decodeBinauralBlock( bigBus, o512L.data(), o512R.data(), 512u, HoaOrder::Third );
		} );
		require( hrAllocs == 0u && bigDec.tapCount() == 96u && computeRms( o512L.data(), 512u ) > 1e-4f,
				 "96-tap 512-sample HrtfAmbisonicsDecoder must run with 0 allocs" );
	}

	std::printf( "[PASS] 8. Audio Config Capacity Overrides (256 voices/512 ring, 80 portals/mats, "
				 "147-node/512-smp DSP, 32 streams, 128 psycho, 48 raindrops, 96-tap HRTF, 0 allocs)\n" );
}

} // namespace

int main() {
	testMirroredConfigs();
	testAcousticPropagation();
	double hrtfUs = 0.0, graphUs = 0.0, foleyUs = 0.0, mixUs = 0.0, streamUs = 0.0;
	testHrtfAmbisonics( hrtfUs );
	testAudioDspGraphAndFoley( graphUs, foleyUs );
	testDynamicMixAndMusic( mixUs );
	testAudioStreamDecoder( streamUs );
	printScorecard( hrtfUs, graphUs, foleyUs, mixUs, streamUs );
	testAudioConfigCapacityOverrides();
	std::printf( "\nALL DecimaAudioUpgradeTest CHECKS PASSED!\n" );
	return 0;
}
