// ============================================================================
// Live Apple Silicon Verification Suite for Cutting-Edge Pillar 5:
//   LiveLinkAndVirtualProduction
//     - OrraMetal/Engine/Cinematics/VirtualProduction/LiveLinkAndVirtualProduction.h
//     - OrraMetal/Engine/Cinematics/VirtualProduction/LiveLinkAndVirtualProduction.hpp
//     - OrraMetal/Engine/Config/Cinematics/VirtualProduction/live_link_and_virtual_production_config.json
//
// Suites:
//   Suite 0: Mirrored Config load, byte-identical mirror check, upward overrides,
//            7 typed negative controls, zero-cost disabled path & IOSurface/Metal descriptor
//   Suite 1: SMPTE 12M Timecode & Drop-Frame bijection (24, 29.97 DF, 59.94 DF, 60 fps),
//            exact :00/:01 skip at minute 01 & preservation at minute 10,
//            80-bit LTC / VITC integrity, and Genlock PLL phase lock
//   Suite 2: OSC 1.0 binary codec + #bundle + ARKit 52-Blendshape & Body Mocap
//            round-trip + Loopback UDP transport + FacialRigSystem bridge +
//            malformed packet rejection + strictly 0 steady-state heap allocations
//   Suite 3: Audio-to-FACS real-time driver (vowel low-formant jawOpen, sibilant
//            high-frequency mouth narrowing, spread vowel smile, prosodic brow/micro-blink,
//            smooth silence decay to neutral rest, 0 heap allocations)
//   Suite 4: OpenColorIO v2 (.ocio YAML-subset) + ASC CDL v1.2 + .cube 1D & 3D LUT
//            exact 6-tetrahedra interpolation (< 1e-6 identity & affine ramp/primaries)
//   Suite 5: Art-Net 4 (0x5000) & ANSI E1.31 sACN DMX512 bit-for-bit header & 512-ch
//            round-trip, multi-universe LightingTrackAndAutomation & StageCraft bridge,
//            strict invalid magic/length rejection, 0 heap allocations
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Cinematics/VirtualProduction/LiveLinkAndVirtualProduction.hpp"
#include "Engine/Core/Config.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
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
	if ( posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
		throw std::bad_alloc();
	}
	return p;
}

class ScopedZeroAllocProbe {
public:
	explicit ScopedZeroAllocProbe( const char* label ) noexcept : label_( label ) {
		gAllocCount.store( 0ull, std::memory_order_seq_cst );
		gTrackAllocs.store( true, std::memory_order_seq_cst );
	}
	~ScopedZeroAllocProbe() noexcept { gTrackAllocs.store( false, std::memory_order_seq_cst ); }

	void verifyZero() {
		gTrackAllocs.store( false, std::memory_order_seq_cst );
		const uint64_t count = gAllocCount.load( std::memory_order_seq_cst );
		if ( count != 0ull ) {
			throw std::runtime_error( std::string( "Non-zero steady-state heap allocations in " ) + label_ +
									  ": " + std::to_string( count ) );
		}
	}

private:
	const char* label_ = "";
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

using namespace engine::cinematics::vp;
using namespace engine::core;

void need( bool cond, std::string_view msg ) {
	if ( !cond ) {
		gTrackAllocs.store( false, std::memory_order_seq_cst );
		throw std::runtime_error( std::string( msg ) );
	}
}

bool nearD( double a, double b, double tol = 1e-5 ) noexcept {
	return std::isfinite( a ) && std::isfinite( b ) && std::fabs( a - b ) <= tol;
}

float maxAbsDiff3( simd_float3 a, simd_float3 b ) noexcept {
	return std::max( { std::fabs( a.x - b.x ), std::fabs( a.y - b.y ), std::fabs( a.z - b.z ) } );
}

std::string readRawBytes( const std::filesystem::path& path ) {
	std::ifstream ifs( path, std::ios::binary );
	need( bool( ifs ), "Unable to open file: " + path.string() );
	return std::string{ std::istreambuf_iterator<char>( ifs ), std::istreambuf_iterator<char>() };
}

std::filesystem::path locateOrraMetalRoot() {
	std::error_code ec;
	std::filesystem::path cur = std::filesystem::current_path( ec );
	for ( int depth = 0; depth < 6; ++depth ) {
		if ( std::filesystem::is_directory( cur / "OrraMetal" / "Engine" / "Config", ec ) ) {
			return cur / "OrraMetal";
		}
		if ( std::filesystem::is_directory( cur / "Engine" / "Config", ec ) ) {
			return cur;
		}
		if ( !cur.has_parent_path() || cur.parent_path() == cur ) {
			break;
		}
		cur = cur.parent_path();
	}
	return std::filesystem::path( "OrraMetal" );
}

// ============================================================================
// Suite 0: Mirrored Config, Upward Overrides, 7 Negative Controls,
//          Zero-Cost Disabled Path & Zero-Copy IOSurface/Metal Descriptor
// ============================================================================
LiveLinkAndVirtualProductionConfig testSuite0ConfigAndDisabledPath( const std::filesystem::path& orraRoot ) {
	const std::filesystem::path engineJsonPath =
		orraRoot / "Engine/Config/Cinematics/VirtualProduction/live_link_and_virtual_production_config.json";
	const std::string engineBytes = readRawBytes( engineJsonPath );
	need( !engineBytes.empty(), "Engine virtual production JSON config must exist and be non-empty" );

	ConfigRegistry reg( orraRoot );
	const auto engRes = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( reg );
	need( bool( engRes ),
		  "Failed loading engine config: " + ( engRes ? std::string{} : engRes.error().format() ) );
	const LiveLinkAndVirtualProductionConfig baseCfg = *engRes.value();

	need( baseCfg.enabled, "Default config must be enabled" );
	need( baseCfg.defaultTimecodeRate == SmpteFrameRate::Fps24, "Default timecode rate must be fps_24" );
	need( baseCfg.maxLiveLinkSubjects == 32u, "Default max_livelink_subjects mismatch" );
	need( baseCfg.maxBonesPerSubject == 128u, "Default max_bones_per_subject mismatch" );
	need( baseCfg.oscUdpBufferBytes == 65536u, "Default osc_udp_buffer_bytes mismatch" );
	need( baseCfg.dmxMaxUniverses == 16u, "Default dmx_max_universes mismatch" );
	need( baseCfg.ocioMax3dLutEdge == 65u, "Default ocio_max_3d_lut_edge mismatch" );
	need( nearD( baseCfg.genlockDriftClampMs, 2.5, 1e-6 ), "Default genlock_drift_clamp_ms mismatch" );

	// Upward overrides (zero hardcoded policy ceilings!).
	const std::string_view kModPath = "Cinematics/VirtualProduction/LiveLinkAndVirtualProduction";
	{
		ConfigRegistry upReg( orraRoot );
		upReg.setEngineOverrideJson(
			kModPath,
			R"({"default_timecode_rate":"fps_59_94_df","max_livelink_subjects":128,"max_bones_per_subject":512,"osc_udp_buffer_bytes":262144,"dmx_max_universes":64,"dmx_max_fixtures":1024,"ocio_max_3d_lut_edge":129,"genlock_drift_clamp_ms":5.0,"video_exchange_max_width":16384,"video_exchange_max_height":8640})" );
		const auto upRes = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( upReg );
		need( bool( upRes ),
			  "Upward override failed: " + ( upRes ? std::string{} : upRes.error().format() ) );
		const auto& u = *upRes.value();
		need( u.defaultTimecodeRate == SmpteFrameRate::Fps59_94_DF, "Upward rate override failed" );
		need( u.maxLiveLinkSubjects == 128u && u.maxBonesPerSubject == 512u, "Upward subject/bone cap failed" );
		need( u.oscUdpBufferBytes == 262144u && u.dmxMaxUniverses == 64u && u.dmxMaxFixtures == 1024u,
			  "Upward OSC/DMX cap failed" );
		need( u.ocioMax3dLutEdge == 129u && u.videoExchangeMaxWidth == 16384u, "Upward LUT/video cap failed" );
	}

	// 7 Strict Negative Controls:
	// NC1: Wrong schema_version
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson( kModPath, R"({"schema_version": 2})" );
		const auto r = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::SchemaVersionMismatch,
			  "NC1: Expected SchemaVersionMismatch for schema_version=2" );
	}
	// NC2: Unknown / rogue key rejected by finishStrict()
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson( kModPath, R"({"rogue_vp_knob": 42})" );
		const auto r = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::UnknownKey,
			  "NC2: Expected UnknownKey for rogue_vp_knob" );
	}
	// NC3: Invalid timecode rate string
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson( kModPath, R"({"default_timecode_rate": "fps_99_df"})" );
		const auto r = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC3: Expected RangeViolation for invalid default_timecode_rate" );
	}
	// NC4: Cross-field Genlock lock >= unlock threshold
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson(
			kModPath, R"({"genlock_lock_threshold_ms": 1.5, "genlock_unlock_threshold_ms": 1.0})" );
		const auto r = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC4: Expected RangeViolation when genlock_lock_threshold_ms >= genlock_unlock_threshold_ms" );
	}
	// NC5: Cross-field Audio-to-FACS F1 band inversion
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson(
			kModPath, R"({"audio_to_facs_f1_low_hz": 900.0, "audio_to_facs_f1_high_hz": 500.0})" );
		const auto r = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC5: Expected RangeViolation when F1 low >= F1 high" );
	}
	// NC6: ANSI E1.31 DMX priority out of spec (> 200)
	{
		ConfigRegistry badReg( orraRoot );
		badReg.setEngineOverrideJson( kModPath, R"({"dmx_default_priority": 250})" );
		const auto r = LiveLinkAndVirtualProductionConfig::loadDefaultConfig( badReg );
		need( !r && r.error().code == ConfigErrorCode::RangeViolation,
			  "NC6: Expected RangeViolation for dmx_default_priority > 200" );
	}
	// NC7: Non-finite JSON constant rejected strictly
	{
		const auto r = LiveLinkAndVirtualProductionConfig::fromJsonString( R"({"schema_version": NaN})" );
		need( !r && r.error().code == ConfigErrorCode::ParseError,
			  "NC7: Expected ParseError for non-finite NaN JSON" );
	}

	// Zero-cost disabled path proof (0 heap allocations!)
	{
		LiveLinkAndVirtualProductionConfig disabledCfg = baseCfg;
		disabledCfg.enabled = false;
		ScopedZeroAllocProbe z( "Suite0_DisabledZeroCostPath" );
		VirtualProductionHub hub{};
		hub.initialize( disabledCfg );
		need( !hub.isEnabled(), "Disabled hub must report !isEnabled()" );
		GenlockSample gs{};
		need( !hub.stepGenlock( 0.0416667, gs ), "Disabled hub must not advance genlock" );
		std::array<uint8_t, 16> dummyPkt{};
		need( !hub.ingestOscPacket( dummyPkt ), "Disabled hub must ignore OSC packets" );
		need( !hub.ingestDmxPacket( dummyPkt ), "Disabled hub must ignore DMX packets" );
		std::array<float, 64> dummyPcm{};
		need( !hub.ingestAudioBlock( 1u, dummyPcm, 48000.0f ), "Disabled hub must ignore audio" );
		const simd_float3 passthrough = hub.evaluateColor( simd_make_float3( 0.25f, 0.5f, 0.75f ) );
		need( maxAbsDiff3( passthrough, simd_make_float3( 0.25f, 0.5f, 0.75f ) ) < 1e-7f,
			  "Disabled hub evaluateColor must pass through unchanged" );
		z.verifyZero();
	}

	// Zero-Copy Video Frame Descriptor & Objective-C++ Metal Texture Descriptor bridge
	{
		LiveVideoFrameDescriptor desc{};
		desc.width = 3840u;
		desc.height = 2160u;
		desc.bytesPerRow = 3840u * 8u;
		desc.pixelFormat = LiveVideoPixelFormat::RGBA16Float;
		desc.transfer = LiveVideoTransferKind::Linear;
		desc.colorSpace = engine::color::kColorSpaceAcesCg_Ap1;
		desc.ioSurfaceId = 0x12345u;
		desc.syphonServerHash = hashVpId64( "OrraMetal-Stage-Main" );
		desc.frameSequenceId = 1001ull;
		desc.timecode = SmpteTimecode::fromFrameNumber( 2400LL, SmpteFrameRate::Fps24 );
		need( desc.isValidForConfig( baseCfg ), "Valid 4K RGBA16F descriptor must pass validation" );

		LiveVideoFrameDescriptor badStride = desc;
		badStride.bytesPerRow = 1024u;
		need( !badStride.isValidForConfig( baseCfg ), "Undersized stride must be rejected" );

		LiveVideoFrameDescriptor tooWide = desc;
		tooWide.width = baseCfg.videoExchangeMaxWidth + 1u;
		need( !tooWide.isValidForConfig( baseCfg ), "Oversized width must be rejected" );

		@autoreleasepool {
			MTLTextureDescriptor* mtlDesc = makeZeroCopyMetalTextureDescriptor( desc );
			need( mtlDesc != nil, "Metal texture descriptor bridge returned nil" );
			need( mtlDesc.pixelFormat == MTLPixelFormatRGBA16Float, "Metal pixelFormat mismatch" );
			need( mtlDesc.width == 3840u && mtlDesc.height == 2160u, "Metal texture dimensions mismatch" );
			need( mtlDesc.storageMode == MTLStorageModeShared, "Metal storage mode must be Shared" );
		}
	}

	std::printf( "[PASS] Suite 0: Mirrored Configs, Upward Overrides, 7 Negative Controls, Zero-Cost Disabled & "
				 "Zero-Copy Video Descriptor\n" );
	return baseCfg;
}

// ============================================================================
// Suite 1: SMPTE 12M Timecode & Drop-Frame Bijection + LTC/VITC + Genlock PLL
// ============================================================================
void testSuite1SmpteAndGenlock( const LiveLinkAndVirtualProductionConfig& cfg ) {
	// 1A. Exhaustive bijection checks for 24 fps & 60 fps (NDF)
	for ( const SmpteFrameRate rate : { SmpteFrameRate::Fps23_976, SmpteFrameRate::Fps24, SmpteFrameRate::Fps25,
										SmpteFrameRate::Fps30, SmpteFrameRate::Fps50, SmpteFrameRate::Fps60 } ) {
		const int64_t perHour = smpteFramesPer24Hours( rate ) / 24LL;
		for ( int64_t f = 0LL; f < 5000LL; ++f ) {
			const SmpteTimecode tc = SmpteTimecode::fromFrameNumber( f, rate );
			need( tc.isValid(), "NDF timecode fromFrameNumber must be valid" );
			need( tc.toFrameNumber() == f, "NDF bijection failed" );
		}
		// Spot-check hour boundary & last frame before 24h wrap
		const int64_t lastFrame = smpteFramesPer24Hours( rate ) - 1LL;
		const SmpteTimecode tcLast = SmpteTimecode::fromFrameNumber( lastFrame, rate );
		need( tcLast.isValid() && tcLast.hours == 23u && tcLast.minutes == 59u && tcLast.seconds == 59u &&
				  tcLast.frames == ( smpteRateInfo( rate ).nominalFps - 1u ),
			  "NDF 23:59:59:last mismatch" );
		need( tcLast.toFrameNumber() == lastFrame, "NDF lastFrame round-trip mismatch" );
		need( SmpteTimecode::fromFrameNumber( perHour, rate ).hours == 1u, "NDF 1-hour rollover mismatch" );
	}

	// 1B. Exact 29.97 Drop-Frame proof (:00/:01 skipped at min 01..09, preserved at min 10!)
	{
		const SmpteTimecode f1799 = SmpteTimecode::fromFrameNumber( 1799LL, SmpteFrameRate::Fps29_97_DF );
		const SmpteTimecode f1800 = SmpteTimecode::fromFrameNumber( 1800LL, SmpteFrameRate::Fps29_97_DF );
		need( f1799.hours == 0u && f1799.minutes == 0u && f1799.seconds == 59u && f1799.frames == 29u,
			  "29.97 DF frame 1799 must be 00:00:59;29" );
		need( f1800.hours == 0u && f1800.minutes == 1u && f1800.seconds == 0u && f1800.frames == 2u,
			  "29.97 DF frame 1800 must skip :00/:01 -> 00:01:00;02" );

		// Explicitly confirm dropped frames 00:01:00;00 and 00:01:00;01 are rejected!
		for ( uint8_t dropped : { uint8_t( 0u ), uint8_t( 1u ) } ) {
			SmpteTimecode illegal{};
			illegal.frameRate = SmpteFrameRate::Fps29_97_DF;
			illegal.minutes = 1u;
			illegal.seconds = 0u;
			illegal.frames = dropped;
			need( !illegal.isValid() && illegal.toFrameNumber() == -1LL,
				  "29.97 DF must reject illegal dropped frame at minute 01" );
		}

		// Confirm minute 10 preserves ;00 and ;01!
		const SmpteTimecode f17981 = SmpteTimecode::fromFrameNumber( 17981LL, SmpteFrameRate::Fps29_97_DF );
		const SmpteTimecode f17982 = SmpteTimecode::fromFrameNumber( 17982LL, SmpteFrameRate::Fps29_97_DF );
		const SmpteTimecode f17983 = SmpteTimecode::fromFrameNumber( 17983LL, SmpteFrameRate::Fps29_97_DF );
		need( f17981.minutes == 9u && f17981.seconds == 59u && f17981.frames == 29u,
			  "29.97 DF frame 17981 must be 00:09:59;29" );
		need( f17982.minutes == 10u && f17982.seconds == 0u && f17982.frames == 0u,
			  "29.97 DF frame 17982 must preserve 00:10:00;00" );
		need( f17983.minutes == 10u && f17983.seconds == 0u && f17983.frames == 1u,
			  "29.97 DF frame 17983 must preserve 00:10:00;01" );

		std::array<char, 16> tcStr{};
		need( f1800.formatToBuffer( tcStr ) == 11u && std::string_view( tcStr.data() ) == "00:01:00;02",
			  "29.97 DF formatting must use semicolon separator" );

		// Exhaustive 20-minute bijection + 24-hour strided check
		for ( int64_t f = 0LL; f < 35964LL; ++f ) {
			const SmpteTimecode tc = SmpteTimecode::fromFrameNumber( f, SmpteFrameRate::Fps29_97_DF );
			need( tc.isValid() && tc.toFrameNumber() == f, "29.97 DF exhaustive 20-min bijection failed" );
		}
		const int64_t day29 = smpteFramesPer24Hours( SmpteFrameRate::Fps29_97_DF );
		need( day29 == 2589408LL, "29.97 DF 24h frame count must equal 2,589,408" );
		for ( int64_t f = 0LL; f < day29; f += 1799LL ) {
			const SmpteTimecode tc = SmpteTimecode::fromFrameNumber( f, SmpteFrameRate::Fps29_97_DF );
			need( tc.isValid() && tc.toFrameNumber() == f, "29.97 DF 24h strided bijection failed" );
		}
	}

	// 1C. Exact 59.94 Drop-Frame proof (ST 12-3: drops ;00..;03 at min 01..09, preserves ;00/;01 at min 10!)
	{
		const SmpteTimecode f3599 = SmpteTimecode::fromFrameNumber( 3599LL, SmpteFrameRate::Fps59_94_DF );
		const SmpteTimecode f3600 = SmpteTimecode::fromFrameNumber( 3600LL, SmpteFrameRate::Fps59_94_DF );
		need( f3599.minutes == 0u && f3599.seconds == 59u && f3599.frames == 59u,
			  "59.94 DF frame 3599 must be 00:00:59;59" );
		need( f3600.minutes == 1u && f3600.seconds == 0u && f3600.frames == 4u,
			  "59.94 DF frame 3600 must skip ;00..;03 -> 00:01:00;04" );

		for ( uint8_t dropped : { uint8_t( 0u ), uint8_t( 1u ), uint8_t( 2u ), uint8_t( 3u ) } ) {
			SmpteTimecode illegal{};
			illegal.frameRate = SmpteFrameRate::Fps59_94_DF;
			illegal.minutes = 1u;
			illegal.seconds = 0u;
			illegal.frames = dropped;
			need( !illegal.isValid() && illegal.toFrameNumber() == -1LL,
				  "59.94 DF must reject illegal dropped frame at minute 01" );
		}

		const SmpteTimecode f35963 = SmpteTimecode::fromFrameNumber( 35963LL, SmpteFrameRate::Fps59_94_DF );
		const SmpteTimecode f35964 = SmpteTimecode::fromFrameNumber( 35964LL, SmpteFrameRate::Fps59_94_DF );
		const SmpteTimecode f35965 = SmpteTimecode::fromFrameNumber( 35965LL, SmpteFrameRate::Fps59_94_DF );
		need( f35963.minutes == 9u && f35963.seconds == 59u && f35963.frames == 59u,
			  "59.94 DF frame 35963 must be 00:09:59;59" );
		need( f35964.minutes == 10u && f35964.seconds == 0u && f35964.frames == 0u,
			  "59.94 DF frame 35964 must preserve 00:10:00;00" );
		need( f35965.minutes == 10u && f35965.seconds == 0u && f35965.frames == 1u,
			  "59.94 DF frame 35965 must preserve 00:10:00;01" );

		for ( int64_t f = 0LL; f < 71928LL; ++f ) {
			const SmpteTimecode tc = SmpteTimecode::fromFrameNumber( f, SmpteFrameRate::Fps59_94_DF );
			need( tc.isValid() && tc.toFrameNumber() == f, "59.94 DF exhaustive 20-min bijection failed" );
		}
		const int64_t day59 = smpteFramesPer24Hours( SmpteFrameRate::Fps59_94_DF );
		need( day59 == 5178816LL, "59.94 DF 24h frame count must equal 5,178,816" );
	}

	// 1D. SMPTE 12M 80-bit LTC BCD & VITC CRC-8 round-trip
	for ( const SmpteFrameRate rate :
		  { SmpteFrameRate::Fps24, SmpteFrameRate::Fps29_97_DF, SmpteFrameRate::Fps59_94_DF,
			SmpteFrameRate::Fps60 } ) {
		const SmpteTimecode src = SmpteTimecode::fromFrameNumber( 123456LL, rate );
		std::array<uint8_t, 10> ltc{};
		need( src.packLtc80Bit( ltc ), "packLtc80Bit failed" );
		need( ltc[8] == 0xFCu && ltc[9] == 0xBFu, "LTC sync word must be exact 0xBFFC" );
		SmpteTimecode decoded{};
		need( SmpteTimecode::unpackLtc80Bit( ltc, rate, decoded ), "unpackLtc80Bit failed" );
		need( decoded.hours == src.hours && decoded.minutes == src.minutes && decoded.seconds == src.seconds &&
				  decoded.frames == src.frames && decoded.frameRate == src.frameRate,
			  "LTC 80-bit round-trip mismatch" );

		// Corrupt sync word must be rejected
		std::array<uint8_t, 10> badLtc = ltc;
		badLtc[9] ^= 0x01u;
		need( !SmpteTimecode::unpackLtc80Bit( badLtc, rate, decoded ),
			  "Corrupt LTC sync word must be rejected" );

		VitcTimecodePacket vitc{};
		need( VitcTimecodePacket::encode( src, 14u, 1u, vitc ) && vitc.verifyIntegrity(),
			  "VITC encode/integrity check failed" );
		need( VitcTimecodePacket::computeVitc90BitRemainder( vitc.payloadBytes, vitc.crc8 ) == 0u,
			  "VITC 90-bit remainder modulo (x^8 + 1) must equal 0x00" );
		vitc.payloadBytes[2] ^= 0xFFu;
		need( !vitc.verifyIntegrity(), "Corrupt VITC payload must fail CRC-8 check" );
	}
	// Midnight field 0 VITC 90-bit CRC-8 exact spec check (SMPTE ST 12-1 §10.2.6):
	// Sync bits yield non-zero CRC 0x40 so full 90-bit remainder / (x^8 + 1) == 0x00!
	{
		const SmpteTimecode midnight = SmpteTimecode::fromFrameNumber( 0LL, SmpteFrameRate::Fps24 );
		VitcTimecodePacket vitcZero{};
		need( VitcTimecodePacket::encode( midnight, 14u, 0u, vitcZero ), "Midnight VITC encode failed" );
		need( vitcZero.crc8 == 0x40u, "Midnight field 0 VITC 90-bit CRC-8 must equal 0x40 (not 0x00)" );
		need( VitcTimecodePacket::computeVitc90BitRemainder( vitcZero.payloadBytes, vitcZero.crc8 ) == 0u,
			  "Midnight field 0 VITC 90-bit remainder must equal 0x00" );
	}

	// 1E. Genlock Phase-Locked Loop (PLL) convergence proof (initial phase error + 40 ppm clock drift)
	{
		GenlockClock pll{};
		pll.configure( cfg, SmpteFrameRate::Fps59_94_DF, 3590LL );
		const double nominalPeriod = smpteRateInfo( SmpteFrameRate::Fps59_94_DF ).frameDurationSec();
		const double housePeriod = nominalPeriod * ( 1.0 + 40.0e-6 ); // +40 ppm external house generator
		pll.seedLocalClock( 0.0016 ); // Local clock starts +1.6 ms ahead of house sync

		GenlockSample last{};
		{
			ScopedZeroAllocProbe z( "Suite1_GenlockPllLoop" );
			for ( uint32_t i = 0u; i < 120u; ++i ) {
				const double houseTime = static_cast<double>( i ) * housePeriod;
				last = pll.stepWithHouseSync( houseTime );
			}
			z.verifyZero();
		}
		need( last.locked && pll.isLocked(), "Genlock PLL failed to acquire phase lock within 120 frames" );
		need( std::fabs( last.phaseErrorMs ) < 0.02,
			  "Genlock PLL steady-state phase error must converge < 0.02 ms" );
		need( last.timecode.toFrameNumber() == 3590LL + 119LL, "Genlock SMPTE timecode progression mismatch" );

		// Sudden 5 ms house-sync discontinuity must unlock via hysteresis
		const double glitchTime = 120.0 * housePeriod + 0.005;
		const GenlockSample glitched = pll.stepWithHouseSync( glitchTime );
		need( !glitched.locked && !pll.isLocked(), "Genlock PLL must unlock on 5 ms phase discontinuity" );

		// Non-finite timestamp (NaN / Inf) must be rejected BEFORE mutating GenlockClock PLL state!
		const double savedLocal = pll.localTimeSec();
		const double savedErr = pll.lastPhaseErrorMs();
		const uint64_t savedFrame = pll.frameIndex();
		const GenlockSample nanSample = pll.stepWithHouseSync( std::numeric_limits<double>::quiet_NaN() );
		need( std::isfinite( nanSample.localTimeSec ) && std::isfinite( nanSample.phaseErrorMs ) &&
				  nearD( pll.localTimeSec(), savedLocal, 1e-12 ) &&
				  nearD( pll.lastPhaseErrorMs(), savedErr, 1e-12 ) && pll.frameIndex() == savedFrame,
			  "GenlockClock must reject NaN timestamp without altering PLL state" );
		VirtualProductionHub genHub{};
		genHub.initialize( cfg );
		GenlockSample hubOut{};
		need( !genHub.stepGenlock( std::numeric_limits<double>::infinity(), hubOut ),
			  "VirtualProductionHub::stepGenlock must reject Inf timestamp" );
	}

	std::printf( "[PASS] Suite 1: SMPTE 12M DF/NDF Bijection (24/29.97DF/59.94DF/60), LTC/VITC & Genlock PLL\n" );
}

// ============================================================================
// Suite 2: OSC 1.0 Binary Codec + LiveLink ARKit 52 & Body Mocap Round-Trip +
//          Loopback UDP + FacialRigSystem Bridge + Malformed Rejection (0 Allocs)
// ============================================================================
void testSuite2OscAndLiveLink( const LiveLinkAndVirtualProductionConfig& cfg ) {
	// 2A. Generic OSC 1.0 message (i, f, s, b, T, F) with exact 4-byte padding verification
	{
		const std::array<uint8_t, 5> rawBlob{ { 0xDEu, 0xADu, 0xBEu, 0xEFu, 0x42u } };
		const std::array<OscArgView, 6> args{ {
			OscArgView::makeInt( -123456789 ),
			OscArgView::makeFloat( 3.25f ),
			OscArgView::makeString( "abcd" ), // len 4 -> padded to 8 bytes!
			OscArgView::makeBlob( rawBlob ),  // len 5 -> 4-byte len + 8 padded bytes!
			OscArgView{ OscArgType::True, 0, 0.0f, {}, {} },
			OscArgView{ OscArgType::False, 0, 0.0f, {}, {} },
		} };
		std::array<uint8_t, 256> wire{};
		size_t written = 0u;
		std::array<OscArgView, 16> scratch{};
		OscMessageView decoded{};

		{
			ScopedZeroAllocProbe z( "Suite2_OscGenericCodec" );
			const OscCodecStatus encSt = OscPacketCodec::encodeMessage( "/vp/test", args, wire, written );
			need( encSt == OscCodecStatus::Ok && ( written % 4u ) == 0u, "OSC generic encode failed" );
			const OscCodecStatus decSt =
				OscPacketCodec::decodeMessage( std::span<const uint8_t>( wire.data(), written ), scratch,
											   decoded, true );
			need( decSt == OscCodecStatus::Ok, "OSC generic decode failed" );
			z.verifyZero();
		}
		need( decoded.address == "/vp/test" && decoded.args.size() == 6u, "OSC generic header mismatch" );
		need( decoded.args[0].intVal == -123456789, "OSC int32 BE mismatch" );
		need( nearD( decoded.args[1].floatVal, 3.25, 1e-6 ), "OSC float32 BE mismatch" );
		need( decoded.args[2].strVal == "abcd", "OSC 4-byte-boundary string mismatch" );
		need( decoded.args[3].blobVal.size() == 5u &&
				  std::memcmp( decoded.args[3].blobVal.data(), rawBlob.data(), 5u ) == 0,
			  "OSC blob payload mismatch" );
		need( decoded.args[4].type == OscArgType::True && decoded.args[5].type == OscArgType::False,
			  "OSC bool tags mismatch" );
	}

	// 2B. ARKit 52 blendshape vocabulary check
	need( kArKitBlendShapeNames.front() == "eyeBlinkLeft", "First ARKit channel must be eyeBlinkLeft" );
	need( kArKitBlendShapeNames.back() == "tongueOut", "Last ARKit channel must be tongueOut" );
	need( findArKitBlendShapeByName( "jawOpen" ) == ArKitBlendShape::JawOpen, "jawOpen lookup failed" );
	need( !findArKitBlendShapeByName( "nonExistentShape" ).has_value(), "Unknown ARKit shape must fail" );

	// 2C. Full #bundle carrying ARKit 52 Facial Frame + 64-Bone LiveLink Body Pose
	VirtualProductionHub hub{};
	hub.initialize( cfg );

	ArKit52FacialFrame srcFace{};
	srcFace.subjectId = 77u;
	srcFace.timestampSec = 1042.375;
	srcFace.timecode = SmpteTimecode::fromFrameNumber( 1805LL, SmpteFrameRate::Fps29_97_DF, 12u );
	srcFace.headPositionCm = simd_make_float3( 12.5f, -4.25f, 168.0f );
	srcFace.headOrientationQuat = simd_make_float4( 0.0f, 0.25881904f, 0.0f, 0.96592583f );
	for ( uint32_t i = 0u; i < kArKitBlendShapeCount; ++i ) {
		srcFace.weights[i] = static_cast<float>( i + 1u ) / static_cast<float>( kArKitBlendShapeCount + 1u );
	}
	srcFace.valid = true;

	LiveLinkBodyFrame srcBody{};
	srcBody.reserveCapacity( cfg.maxBonesPerSubject );
	srcBody.subjectId = 77u;
	srcBody.timestampSec = 1042.375;
	srcBody.timecode = srcFace.timecode;
	srcBody.activeBoneCount = 64u;
	for ( uint32_t b = 0u; b < srcBody.activeBoneCount; ++b ) {
		LiveLinkBoneTransform bt{};
		bt.boneHash = hashVpId32( "bone_" ) ^ ( b * 2654435761u );
		bt.parentIndex = ( b == 0u ) ? -1 : static_cast<int32_t>( b - 1u );
		bt.positionCm = simd_make_float3( static_cast<float>( b ) * 2.5f, -static_cast<float>( b ) * 0.5f,
										  10.0f + static_cast<float>( b ) * 1.25f );
		bt.rotationQuat = simd_make_float4( 0.0f, 0.0f, 0.38268343f, 0.92387953f );
		bt.scale = simd_make_float3( 1.0f, 1.0f, 1.0f );
		srcBody.bones[b] = bt;
	}
	srcBody.valid = true;

	std::vector<uint8_t> faceWire( 1024u, 0u );
	std::vector<uint8_t> bodyWire( 8192u, 0u );
	std::vector<uint8_t> bundleWire( 16384u, 0u );
	size_t faceLen = 0u;
	size_t bodyLen = 0u;
	size_t bundleLen = 0u;

	// Stress 500 encode + bundle + decode + hub-ingest iterations with STRICTLY ZERO allocations!
	{
		ScopedZeroAllocProbe z( "Suite2_500xLiveLinkBundleRoundTrip" );
		for ( uint32_t iter = 0u; iter < 500u; ++iter ) {
			need( hub.emitArKit52Packet( srcFace, faceWire, faceLen ) == OscCodecStatus::Ok,
				  "ARKit 52 OSC encode failed" );
			need( hub.emitBodyPosePacket( srcBody, bodyWire, bodyLen ) == OscCodecStatus::Ok,
				  "Body pose OSC encode failed" );
			need( OscPacketCodec::beginBundle( 0x0000000100000000ull + iter, bundleWire, bundleLen ) ==
					  OscCodecStatus::Ok,
				  "OSC beginBundle failed" );
			need( OscPacketCodec::appendBundleElement( std::span<const uint8_t>( faceWire.data(), faceLen ),
													   bundleWire, bundleLen ) == OscCodecStatus::Ok,
				  "OSC appendBundleElement face failed" );
			need( OscPacketCodec::appendBundleElement( std::span<const uint8_t>( bodyWire.data(), bodyLen ),
													   bundleWire, bundleLen ) == OscCodecStatus::Ok,
				  "OSC appendBundleElement body failed" );
			OscCodecStatus st = OscCodecStatus::Ok;
			need( hub.ingestOscPacket( std::span<const uint8_t>( bundleWire.data(), bundleLen ), &st ) &&
					  st == OscCodecStatus::Ok,
				  "Hub ingestOscPacket bundle failed" );
		}
		z.verifyZero();
	}

	const ArKit52FacialFrame* rxFace = hub.findFacialSubject( 77u );
	const LiveLinkBodyFrame* rxBody = hub.findBodySubject( 77u );
	need( rxFace != nullptr && rxBody != nullptr, "Decoded subjects missing in hub" );
	need( nearD( rxFace->timestampSec, srcFace.timestampSec, 1e-12 ), "Face timestamp precision mismatch" );
	need( rxFace->timecode == srcFace.timecode, "Face SMPTE timecode round-trip mismatch" );
	need( maxAbsDiff3( rxFace->headPositionCm, srcFace.headPositionCm ) < 1e-6f, "Head position mismatch" );
	need( std::fabs( rxFace->headOrientationQuat.y - srcFace.headOrientationQuat.y ) < 1e-6f &&
			  std::fabs( rxFace->headOrientationQuat.w - srcFace.headOrientationQuat.w ) < 1e-6f,
		  "Head orientation quat mismatch" );
	for ( uint32_t i = 0u; i < kArKitBlendShapeCount; ++i ) {
		need( std::fabs( rxFace->weights[i] - srcFace.weights[i] ) < 1e-6f, "ARKit 52 weight mismatch" );
	}
	need( rxBody->activeBoneCount == 64u, "Decoded bone count mismatch" );
	for ( uint32_t b = 0u; b < 64u; ++b ) {
		need( rxBody->bones[b].boneHash == srcBody.bones[b].boneHash &&
				  rxBody->bones[b].parentIndex == srcBody.bones[b].parentIndex &&
				  maxAbsDiff3( rxBody->bones[b].positionCm, srcBody.bones[b].positionCm ) < 1e-6f,
			  "Body bone transform round-trip mismatch" );
	}

	// Verify seamless FacialRigSystem bridge (0 heap allocations)
	{
		engine::rigging::frontier::FacialControlInput rigIn( 48u );
		ScopedZeroAllocProbe z( "Suite2_FacialRigBridge" );
		applyArKit52ToFacialControlInput( *rxFace, rigIn );
		z.verifyZero();
		need( std::fabs( rigIn.auLeft[static_cast<size_t>( engine::rigging::frontier::FacsActionUnit::AU26_JawDrop )] -
						 rxFace->weight( ArKitBlendShape::JawOpen ) ) < 1e-6f,
			  "FacialRigSystem jawOpen bridge mismatch" );
	}

	// 2D. Native Loopback UDP Socket Round-Trip (127.0.0.1 ephemeral port, zero steady-state allocs)
	{
		LoopbackUdpSocket rxSock{};
		LoopbackUdpSocket txSock{};
		need( rxSock.openLoopback( 0u, cfg.oscUdpBufferBytes ) && rxSock.boundPort() != 0u,
			  "Failed opening loopback UDP receive socket" );
		need( txSock.openLoopback( 0u, cfg.oscUdpBufferBytes ), "Failed opening loopback UDP send socket" );

		ArKit52FacialFrame udpFace = srcFace;
		udpFace.subjectId = 88u;
		udpFace.setWeight( ArKitBlendShape::JawOpen, 0.875f );
		size_t udpLen = 0u;
		need( hub.emitArKit52Packet( udpFace, faceWire, udpLen ) == OscCodecStatus::Ok,
			  "UDP ARKit encode failed" );

		ScopedZeroAllocProbe z( "Suite2_LoopbackUdpRoundTrip" );
		need( txSock.sendToLoopback( rxSock.boundPort(), std::span<const uint8_t>( faceWire.data(), udpLen ) ),
			  "Loopback UDP send failed" );
		bool received = false;
		OscCodecStatus udpSt = OscCodecStatus::Ok;
		for ( int tries = 0; tries < 64 && !received; ++tries ) {
			received = hub.pollOscUdpSocket( rxSock, &udpSt );
		}
		z.verifyZero();
		need( received && udpSt == OscCodecStatus::Ok, "Loopback UDP packet not received" );
		const ArKit52FacialFrame* got = hub.findFacialSubject( 88u );
		need( got != nullptr && nearD( got->weight( ArKitBlendShape::JawOpen ), 0.875, 1e-6 ),
			  "Loopback UDP ARKit payload mismatch" );
	}

	// 2E. Strict Malformed OSC Packet Rejection (9 distinct corruption cases)
	{
		std::array<OscArgView, 16> scratch{};
		OscMessageView msg{};
		// 1. Unaligned packet length (not multiple of 4)
		const std::array<uint8_t, 7> unaligned{ { '/', 'a', 0u, 0u, ',', 0u, 0u } };
		need( OscPacketCodec::decodeMessage( unaligned, scratch, msg ) == OscCodecStatus::InvalidAlignment,
			  "Unaligned OSC packet must be rejected" );
		// 2. Missing leading '/'
		const std::array<uint8_t, 8> badAddr{ { 'n', 'o', 0u, 0u, ',', 0u, 0u, 0u } };
		need( OscPacketCodec::decodeMessage( badAddr, scratch, msg ) == OscCodecStatus::InvalidAddress,
			  "OSC address without '/' must be rejected" );
		// 3. Missing leading ',' in type tag
		const std::array<uint8_t, 8> badTag{ { '/', 'a', 0u, 0u, 'i', 0u, 0u, 0u } };
		need( OscPacketCodec::decodeMessage( badTag, scratch, msg ) == OscCodecStatus::InvalidTypeTag,
			  "OSC type tag without ',' must be rejected" );
		// 4. Unsupported type tag ',z'
		const std::array<uint8_t, 8> unsupTag{ { '/', 'a', 0u, 0u, ',', 'z', 0u, 0u } };
		need( OscPacketCodec::decodeMessage( unsupTag, scratch, msg ) == OscCodecStatus::UnsupportedTypeTag,
			  "Unsupported OSC type tag must be rejected" );
		// 5. Truncated payload (declares ',i' with no 4-byte int)
		const std::array<uint8_t, 8> truncPkt{ { '/', 'a', 0u, 0u, ',', 'i', 0u, 0u } };
		need( OscPacketCodec::decodeMessage( truncPkt, scratch, msg ) == OscCodecStatus::TruncatedPayload,
			  "Truncated OSC int payload must be rejected" );
		// 6. Non-zero padding byte after NUL terminator
		const std::array<uint8_t, 8> nonZeroPad{ { '/', 'a', 0u, 0x7Fu, ',', 0u, 0u, 0u } };
		need( OscPacketCodec::decodeMessage( nonZeroPad, scratch, msg ) == OscCodecStatus::NonZeroPadding,
			  "Non-zero OSC padding must be rejected" );
		// 7. Trailing garbage bytes
		const std::array<uint8_t, 12> trailing{ { '/', 'a', 0u, 0u, ',', 0u, 0u, 0u, 1u, 2u, 3u, 4u } };
		need( OscPacketCodec::decodeMessage( trailing, scratch, msg ) == OscCodecStatus::TrailingGarbage,
			  "Trailing garbage in OSC message must be rejected" );
		// 8. Non-finite NaN float in strict mode
		const std::array<uint8_t, 12> nanFloat{ { '/', 'f', 0u, 0u, ',', 'f', 0u, 0u, 0x7Fu, 0xC0u, 0u, 0u } };
		need( OscPacketCodec::decodeMessage( nanFloat, scratch, msg, true ) == OscCodecStatus::NonFiniteFloat,
			  "NaN float in strict OSC decode must be rejected" );
		// 9. Corrupt #bundle header
		const std::array<uint8_t, 16> badBundle{
			{ '#', 'b', 'u', 'n', 'd', 'l', 'X', 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u }
		};
		OscCodecStatus bSt = OscCodecStatus::Ok;
		need( !hub.ingestOscPacket( badBundle, &bSt ) && bSt == OscCodecStatus::InvalidBundleHeader,
			  "Corrupt #bundle header must be rejected" );

		// 10. Body-pose invalid parentIndex and late-bone NaN rejected BEFORE mutating outFrame.bones!
		LiveLinkBodyFrame guardedBody{};
		guardedBody.reserveCapacity( 4u );
		guardedBody.subjectId = 99u;
		guardedBody.activeBoneCount = 2u;
		guardedBody.bones[0].boneHash = 0x11111111u;
		guardedBody.bones[0].parentIndex = -1;
		guardedBody.bones[0].positionCm = simd_make_float3( 1.0f, 2.0f, 3.0f );
		guardedBody.bones[1].boneHash = 0x22222222u;
		guardedBody.bones[1].parentIndex = 0;
		guardedBody.bones[1].positionCm = simd_make_float3( 4.0f, 5.0f, 6.0f );
		guardedBody.valid = true;

		LiveLinkBodyFrame badParentBody = guardedBody;
		badParentBody.bones[0].boneHash = 0xAAAAAAAAu;
		badParentBody.bones[1].parentIndex = 99; // Out of range (>= boneCount)
		std::vector<uint8_t> badParentWire( 512u, 0u );
		size_t badParentLen = 0u;
		need( OscPacketCodec::encodeBodyPoseMessage( badParentBody, badParentWire, badParentLen ) ==
				  OscCodecStatus::Ok,
			  "Encoding test bad-parent body pose failed" );
		OscMessageView badParentMsg{};
		need( OscPacketCodec::decodeMessage(
				  std::span<const uint8_t>( badParentWire.data(), badParentLen ), scratch, badParentMsg, true ) ==
				  OscCodecStatus::Ok,
			  "OSC envelope decode for bad-parent test failed" );
		need( OscPacketCodec::decodeBodyPoseMessage( badParentMsg, guardedBody, 4u ) ==
				  OscCodecStatus::InvalidTypeTag,
			  "Body-pose decoder must reject parentIndex >= boneCount" );
		need( guardedBody.bones[0].boneHash == 0x11111111u && guardedBody.bones[1].parentIndex == 0,
			  "Rejected bad-parent body pose must NOT mutate outFrame.bones" );

		LiveLinkBodyFrame badNanBody = guardedBody;
		badNanBody.bones[0].boneHash = 0xBBBBBBBBu;
		badNanBody.bones[1].positionCm.z = std::numeric_limits<float>::quiet_NaN();
		size_t badNanLen = 0u;
		need( OscPacketCodec::encodeBodyPoseMessage( badNanBody, badParentWire, badNanLen ) ==
				  OscCodecStatus::NonFiniteFloat,
			  "Body-pose encoder must reject non-finite bone floats before serialization" );

		// Encode a valid frame first, then corrupt bones[1].positionCm.z directly in the serialized wire blob
		// to verify decodeBodyPoseMessage() atomically rejects wire NaN without partially mutating bones[0]!
		LiveLinkBodyFrame wireNanSrc = guardedBody;
		wireNanSrc.bones[0].boneHash = 0xBBBBBBBBu;
		need( OscPacketCodec::encodeBodyPoseMessage( wireNanSrc, badParentWire, badNanLen ) == OscCodecStatus::Ok,
			  "Encoding valid baseline body pose for wire-NaN corruption test failed" );
		OscMessageView validWireMsg{};
		need( OscPacketCodec::decodeMessage(
				  std::span<const uint8_t>( badParentWire.data(), badNanLen ), scratch, validWireMsg, true ) ==
				  OscCodecStatus::Ok &&
				  validWireMsg.args.size() == 6u && validWireMsg.args[5].type == OscArgType::Blob &&
				  validWireMsg.args[5].blobVal.size() == 2u * OscPacketCodec::kPackedBoneWireBytes,
			  "OSC envelope decode for valid baseline wire-NaN test failed" );
		const size_t bonesBlobOffset =
			static_cast<size_t>( validWireMsg.args[5].blobVal.data() - badParentWire.data() );
		// Packed bone wire layout: boneHash(4) + parentIndex(4) + pos.x(4) + pos.y(4) + pos.z(4) => pos.z at +16.
		const size_t bone1PosZOffset = bonesBlobOffset + OscPacketCodec::kPackedBoneWireBytes + 16u;
		need( bone1PosZOffset + 4u <= badNanLen, "Wire-NaN patch offset out of bounds" );
		badParentWire[bone1PosZOffset + 0u] = 0x7Fu;
		badParentWire[bone1PosZOffset + 1u] = 0xC0u;
		badParentWire[bone1PosZOffset + 2u] = 0x00u;
		badParentWire[bone1PosZOffset + 3u] = 0x00u;

		OscMessageView badNanMsg{};
		need( OscPacketCodec::decodeMessage(
				  std::span<const uint8_t>( badParentWire.data(), badNanLen ), scratch, badNanMsg, true ) ==
				  OscCodecStatus::Ok,
			  "OSC envelope decode for late-NaN test failed" );
		need( OscPacketCodec::decodeBodyPoseMessage( badNanMsg, guardedBody, 4u ) ==
				  OscCodecStatus::NonFiniteFloat,
			  "Body-pose decoder must reject non-finite bone float" );
		need( guardedBody.bones[0].boneHash == 0x11111111u,
			  "Rejected late-NaN body pose must NOT partially mutate earlier outFrame.bones[0]" );

		// 11. OSC 1.0 #bundle temporal scheduling: future timetag T+1s stays unobserved at T,
		//     immediate timetag 1 executes right away, and T+1s commits once clock reaches T+1s!
		VirtualProductionHub schedHub{};
		schedHub.initialize( cfg );
		constexpr uint64_t kTimeT = 0xEA000000'00000000ull;
		constexpr uint64_t kOneSecNtp = 1ull << 32u;
		schedHub.setOscClockTimetag( kTimeT );

		ArKit52FacialFrame futFace = srcFace;
		futFace.subjectId = 901u;
		futFace.setWeight( ArKitBlendShape::JawOpen, 0.91f );
		size_t futFaceLen = 0u;
		need( schedHub.emitArKit52Packet( futFace, faceWire, futFaceLen ) == OscCodecStatus::Ok,
			  "encode future facial packet failed" );

		size_t futBundleLen = 0u;
		need( OscPacketCodec::beginBundle( kTimeT + kOneSecNtp, bundleWire, futBundleLen ) == OscCodecStatus::Ok,
			  "beginBundle T+1s failed" );
		need( OscPacketCodec::appendBundleElement( std::span<const uint8_t>( faceWire.data(), futFaceLen ),
												   bundleWire, futBundleLen ) == OscCodecStatus::Ok,
			  "appendBundleElement T+1s failed" );

		ArKit52FacialFrame immFace = srcFace;
		immFace.subjectId = 902u;
		immFace.setWeight( ArKitBlendShape::JawOpen, 0.44f );
		size_t immFaceLen = 0u;
		need( schedHub.emitArKit52Packet( immFace, faceWire, immFaceLen ) == OscCodecStatus::Ok,
			  "encode immediate facial packet failed" );
		std::vector<uint8_t> immBundleWire( 4096u, 0u );
		size_t immBundleLen = 0u;
		need( OscPacketCodec::beginBundle( 1ull, immBundleWire, immBundleLen ) == OscCodecStatus::Ok,
			  "beginBundle immediate=1 failed" );
		need( OscPacketCodec::appendBundleElement( std::span<const uint8_t>( faceWire.data(), immFaceLen ),
												   immBundleWire, immBundleLen ) == OscCodecStatus::Ok,
			  "appendBundleElement immediate failed" );

		{
			ScopedZeroAllocProbe z( "Suite2_OscFutureTimetagZeroAlloc" );
			OscCodecStatus fSt = OscCodecStatus::Ok;
			need( schedHub.ingestOscPacket( std::span<const uint8_t>( bundleWire.data(), futBundleLen ), &fSt ) &&
					  fSt == OscCodecStatus::Ok,
				  "Future T+1s OSC bundle should queue cleanly" );
			need( schedHub.findFacialSubject( 901u ) == nullptr && schedHub.pendingScheduledOscCount() == 1u,
				  "Future T+1s OSC bundle MUST remain unobserved at time T" );

			need( schedHub.ingestOscPacket( std::span<const uint8_t>( immBundleWire.data(), immBundleLen ), &fSt ) &&
					  fSt == OscCodecStatus::Ok,
				  "Immediate timetag=1 OSC bundle should deliver right away" );
			need( schedHub.findFacialSubject( 902u ) != nullptr &&
					  nearD( schedHub.findFacialSubject( 902u )->weight( ArKitBlendShape::JawOpen ), 0.44, 1e-5 ),
				  "Immediate timetag=1 bundle must be observed immediately at T" );
			need( schedHub.findFacialSubject( 901u ) == nullptr,
				  "Future T+1s bundle must still remain unobserved after immediate bundle" );

			need( schedHub.advanceOscClock( kTimeT + kOneSecNtp ) == 1u,
				  "Advancing OSC clock to T+1s must flush queued bundle" );
			need( schedHub.pendingScheduledOscCount() == 0u && schedHub.findFacialSubject( 901u ) != nullptr &&
					  nearD( schedHub.findFacialSubject( 901u )->weight( ArKitBlendShape::JawOpen ), 0.91, 1e-5 ),
				  "Queued T+1s bundle must become observable once clock reaches T+1s" );
			z.verifyZero();
		}
	}

	std::printf( "[PASS] Suite 2: OSC 1.0 Codec + #bundle + ARKit 52 & Body Mocap + Loopback UDP + 9 Malformed "
				 "Rejects (0 Allocs)\n" );
}

// ============================================================================
// Suite 3: Audio-to-FACS Real-Time Driver (Vowel / Sibilant / Spread / Silence)
// ============================================================================
void testSuite3AudioToFacs( const LiveLinkAndVirtualProductionConfig& cfg ) {
	VirtualProductionHub hub{};
	hub.initialize( cfg );

	constexpr float kSampleRate = 48000.0f;
	constexpr size_t kBlockSize = 512u; // 10.67 ms per audio frame
	std::vector<float> pcm( kBlockSize, 0.0f );

	auto fillTwoTone = [&]( float hzA, float ampA, float hzB, float ampB, uint64_t sampleOffset ) noexcept {
		for ( size_t i = 0u; i < kBlockSize; ++i ) {
			const double t = static_cast<double>( sampleOffset + i ) / static_cast<double>( kSampleRate );
			pcm[i] = ampA * static_cast<float>( std::sin( 2.0 * 3.14159265358979323846 * hzA * t ) ) +
					 ampB * static_cast<float>( std::sin( 2.0 * 3.14159265358979323846 * hzB * t ) );
		}
	};

	uint64_t sampleCursor = 0ull;
	AudioToFacsFeatures vowelFeat{};
	AudioToFacsFeatures sibFeat{};
	AudioToFacsFeatures spreadFeat{};
	AudioToFacsFeatures silenceFeat{};
	float peakBrowOnset = 0.0f;
	float peakMicroBlink = 0.0f;
	float maxJawJump = 0.0f;
	float prevJaw = 0.0f;
	bool silenceMonotonicDecay = true;

	{
		ScopedZeroAllocProbe z( "Suite3_AudioToFacsHotLoop" );

		// Phase 1: Open Vowel /a/ (low-formant F1 = 550 Hz + 720 Hz + vocal pitch 185 Hz)
		for ( uint32_t f = 0u; f < 30u; ++f ) {
			fillTwoTone( 550.0f, 0.30f, 720.0f, 0.22f, sampleCursor );
			for ( size_t i = 0u; i < kBlockSize; ++i ) {
				const double t = static_cast<double>( sampleCursor + i ) / static_cast<double>( kSampleRate );
				pcm[i] += 0.14f * static_cast<float>( std::sin( 2.0 * 3.14159265358979323846 * 185.0 * t ) );
			}
			sampleCursor += kBlockSize;
			need( hub.ingestAudioBlock( 10u, pcm, kSampleRate, &vowelFeat ), "Audio ingest vowel failed" );
			peakBrowOnset = std::max( peakBrowOnset, vowelFeat.browInnerUp );
			peakMicroBlink = std::max( peakMicroBlink, vowelFeat.microBlink );
			if ( f > 0u ) {
				maxJawJump = std::max( maxJawJump, std::fabs( vowelFeat.jawOpen - prevJaw ) );
			}
			prevJaw = vowelFeat.jawOpen;
		}

		// Phase 2: Sibilant High-Frequency Burst (/s/ at 5200 Hz + 6100 Hz)
		for ( uint32_t f = 0u; f < 40u; ++f ) {
			fillTwoTone( 5200.0f, 0.28f, 6100.0f, 0.22f, sampleCursor );
			sampleCursor += kBlockSize;
			need( hub.ingestAudioBlock( 10u, pcm, kSampleRate, &sibFeat ), "Audio ingest sibilant failed" );
		}

		// Phase 3: Spread High-F2 Vowel (/i/ at 2150 Hz + 2350 Hz)
		for ( uint32_t f = 0u; f < 35u; ++f ) {
			fillTwoTone( 2150.0f, 0.28f, 2350.0f, 0.20f, sampleCursor );
			sampleCursor += kBlockSize;
			need( hub.ingestAudioBlock( 10u, pcm, kSampleRate, &spreadFeat ), "Audio ingest spread failed" );
		}

		// Phase 4: Silence Decay back to neutral rest (65 frames ~= 693 ms)
		std::fill( pcm.begin(), pcm.end(), 0.0f );
		float lastSum = 10.0f;
		for ( uint32_t f = 0u; f < 65u; ++f ) {
			need( hub.ingestAudioBlock( 10u, pcm, kSampleRate, &silenceFeat ), "Audio ingest silence failed" );
			const float curSum = silenceFeat.jawOpen + silenceFeat.mouthFunnel + silenceFeat.mouthPucker +
								 silenceFeat.mouthSmile + silenceFeat.browInnerUp + silenceFeat.microBlink;
			if ( f > 0u && curSum > lastSum + 1e-6f ) {
				silenceMonotonicDecay = false;
			}
			lastSum = curSum;
		}

		z.verifyZero();
	}

	need( vowelFeat.jawOpen > 0.65f, "Low-formant vowel tone must strongly open jawOpen (> 0.65)" );
	need( vowelFeat.jawOpen > vowelFeat.mouthPucker + 0.25f, "Vowel jawOpen must dominate mouthPucker" );
	need( peakBrowOnset > 0.08f, "Speech onset must drive expressive browInnerUp" );
	need( peakMicroBlink > 0.02f, "Speech onset burst must drive subtle micro-blink" );
	need( maxJawJump < 0.45f, "Audio-to-FACS smoothing must avoid single-frame jitter spikes" );

	need( sibFeat.jawOpen < 0.20f, "Sibilant high-frequency burst must narrow/close jawOpen (< 0.20)" );
	need( sibFeat.mouthPucker > 0.45f && sibFeat.mouthFunnel > 0.35f,
		  "Sibilant burst must engage mouthPucker & mouthFunnel to narrow lips" );
	need( sibFeat.mouthPucker > sibFeat.jawOpen + 0.25f, "Sibilant mouthPucker must dominate jawOpen" );

	need( spreadFeat.mouthSmile > 0.30f, "High-F2 spread vowel must drive mouthSmile (> 0.30)" );

	need( silenceMonotonicDecay, "Silence decay must be monotonically smooth toward neutral rest" );
	need( silenceFeat.jawOpen < 0.01f && silenceFeat.mouthFunnel < 0.01f && silenceFeat.mouthPucker < 0.01f &&
			  silenceFeat.mouthSmile < 0.01f && silenceFeat.browInnerUp < 0.015f &&
			  silenceFeat.microBlink < 0.01f,
		  "Silence must decay all FACS channels smoothly to neutral rest" );

	const ArKit52FacialFrame* subject = hub.findFacialSubject( 10u );
	need( subject != nullptr && subject->weight( ArKitBlendShape::JawOpen ) < 0.01f,
		  "Hub subject facial frame must reflect neutral rest after silence" );

	// Regression: Per-subject AudioToFacsDriver isolation (loud Performer A must NOT leak into silent Performer B!).
	{
		VirtualProductionHub isoHub{};
		isoHub.initialize( cfg );
		std::vector<float> loud20ms( 960u, 0.0f );
		std::vector<float> silent20ms( 960u, 0.0f );
		for ( size_t i = 0u; i < loud20ms.size(); ++i ) {
			const double t = static_cast<double>( i ) / static_cast<double>( kSampleRate );
			loud20ms[i] = 0.50f * static_cast<float>( std::sin( 2.0 * 3.14159265358979323846 * 550.0 * t ) );
		}
		AudioToFacsFeatures featA{};
		AudioToFacsFeatures featB{};
		ScopedZeroAllocProbe z( "Suite3_PerSubjectAudioIsolation" );
		need( isoHub.ingestAudioBlock( 101u, loud20ms, kSampleRate, &featA ), "Performer A ingest failed" );
		need( isoHub.ingestAudioBlock( 202u, silent20ms, kSampleRate, &featB ), "Performer B ingest failed" );
		z.verifyZero();
		need( featA.voiceActivity01 > 0.30f, "Loud Performer A must have active voiceActivity01" );
		need( featB.voiceActivity01 == 0.0f && featB.jawOpen == 0.0f,
			  "Fresh silent Performer B must have 0.0 voiceActivity01 (zero bleed from Performer A)" );
	}

	std::printf( "[PASS] Suite 3: Audio-to-FACS (Vowel jaw=%.3f, Sibilant pucker=%.3f/jaw=%.3f, Smile=%.3f, "
				 "Silence=%.5f, 0 Allocs)\n",
				 vowelFeat.jawOpen, sibFeat.mouthPucker, sibFeat.jawOpen, spreadFeat.mouthSmile,
				 silenceFeat.jawOpen );
}

// ============================================================================
// Suite 4: OpenColorIO v2 (.ocio) + ASC CDL v1.2 + .cube 1D/3D Tetrahedral LUT
// ============================================================================
void testSuite4OcioAndCubeLuts( const LiveLinkAndVirtualProductionConfig& cfg ) {
	VirtualProductionHub hub{};
	hub.initialize( cfg );

	// 4A. Parse realistic OCIO v2 YAML-subset config (roles, displays, views, colorspaces)
	const std::string ocioYaml = R"(
ocio_profile_version: 2.1
description: "OrraMetal Cinema Virtual Production ACES Config"

roles:
  scene_linear: ACEScg
  rendering: ACEScg
  default: Raw
  color_picking: sRGB

displays:
  Apple XDR:
    - !<View> {name: ACES 2.0 HDR, colorspace: Display P3}
    - !<View>
      name: Raw Passthrough
      colorspace: Raw
  Rec.709 Monitor:
    - !<View> {name: Broadcast Video, colorspace: Linear Rec.709}

colorspaces:
  - !<ColorSpace>
    name: ACEScg
    family: ACES
    bitdepth: 32f
    isdata: false
    encoding: scene-linear
  - !<ColorSpace>
    name: Display P3
    family: Display
    bitdepth: 16f
    isdata: false
    encoding: display-linear
  - !<ColorSpace>
    name: Linear Rec.709
    family: Utility
    bitdepth: 32f
    isdata: false
    encoding: scene-linear
  - !<ColorSpace>
    name: Raw
    family: Utility
    bitdepth: 32f
    isdata: true
    encoding: data
)";
	std::string ocioErr;
	need( hub.ocio().parseOcioConfig( ocioYaml, cfg, &ocioErr ), "OCIO v2 parse failed: " + ocioErr );
	const OcioConfigDocument& doc = hub.ocio().document();
	need( doc.majorVersion == 2u && doc.minorVersion == 1u, "OCIO profile version mismatch" );
	need( doc.findRole( "scene_linear" ) == "ACEScg", "OCIO role scene_linear mismatch" );
	need( doc.displays.size() == 2u, "OCIO display count mismatch" );
	const OcioDisplayView* xdrView = doc.findDisplayView( "Apple XDR", "ACES 2.0 HDR" );
	const OcioDisplayView* rawView = doc.findDisplayView( "Apple XDR", "Raw Passthrough" );
	need( xdrView != nullptr && xdrView->colorspace == "Display P3", "OCIO inline view mismatch" );
	need( rawView != nullptr && rawView->colorspace == "Raw", "OCIO block view mismatch" );
	const OcioColorSpaceEntry* acescg = doc.findColorSpace( "ACEScg" );
	const OcioColorSpaceEntry* rawCs = doc.findColorSpace( "Raw" );
	need( acescg != nullptr && acescg->hasEngineSpaceMapping &&
			  acescg->mappedEngineSpace == engine::color::kColorSpaceAcesCg_Ap1,
		  "OCIO ACEScg -> ColorSpaceId mapping failed" );
	need( rawCs != nullptr && rawCs->isData, "OCIO Raw isdata flag mismatch" );

	// Cap enforcement negative control
	{
		LiveLinkAndVirtualProductionConfig tinyCap = cfg;
		tinyCap.ocioMaxColorspaces = 2u;
		OcioColorPipeline tmp{};
		need( !tmp.parseOcioConfig( ocioYaml, tinyCap, &ocioErr ),
			  "OCIO parser must enforce configured ocio_max_colorspaces" );
	}

	// 4B. Exact ASC CDL v1.2 analytical proof
	{
		AscCdlGrade cdl{};
		cdl.slope = simd_make_float3( 1.15f, 0.98f, 0.90f );
		cdl.offset = simd_make_float3( 0.02f, -0.01f, 0.015f );
		cdl.power = simd_make_float3( 1.10f, 1.00f, 0.92f );
		cdl.saturation = 1.25f;

		const simd_float3 in{ 0.42f, 0.27f, 0.65f };
		const simd_float3 got = cdl.apply( in );

		// Independent FP64 ground truth
		const double rx = std::pow( std::max( 0.42 * 1.15 + 0.02, 0.0 ), 1.10 );
		const double ry = std::pow( std::max( 0.27 * 0.98 - 0.01, 0.0 ), 1.00 );
		const double rz = std::pow( std::max( 0.65 * 0.90 + 0.015, 0.0 ), 0.92 );
		const double luma = 0.2126 * rx + 0.7152 * ry + 0.0722 * rz;
		const simd_float3 expected = simd_make_float3(
			static_cast<float>( luma + 1.25 * ( rx - luma ) ),
			static_cast<float>( luma + 1.25 * ( ry - luma ) ),
			static_cast<float>( luma + 1.25 * ( rz - luma ) ) );
		need( maxAbsDiff3( got, expected ) < 1e-6f, "ASC CDL v1.2 analytical mismatch (> 1e-6)" );
	}

	// 4C. Identity 33^3 .cube 3D LUT Tetrahedral Round-Trip (< 1e-6 everywhere!)
	{
		const std::string idCube = OcioColorPipeline::generateCubeLut3DText(
			33u, "Identity 33", []( simd_float3 c ) noexcept { return c; } );
		need( hub.ocio().parseCubeLut3D( idCube, cfg, &ocioErr ), "Identity 3D .cube parse failed: " + ocioErr );

		// Linear ramp + saturated primaries + 1000 deterministic interior points (0 allocs in eval!)
		const std::array<simd_float3, 9> criticalColors{ {
			{ 0.0f, 0.0f, 0.0f },
			{ 1.0f, 1.0f, 1.0f },
			{ 0.18f, 0.18f, 0.18f },
			{ 1.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f },
			{ 0.0f, 0.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f },
			{ 0.0f, 1.0f, 1.0f },
			{ 1.0f, 0.0f, 1.0f },
		} };

		float maxIdErr = 0.0f;
		{
			ScopedZeroAllocProbe z( "Suite4_IdentityLut3DTetrahedral" );
			for ( const simd_float3 c : criticalColors ) {
				maxIdErr = std::max( maxIdErr, maxAbsDiff3( hub.evaluateColor( c ), c ) );
			}
			uint32_t rng = 0x12345678u;
			auto next01 = [&]() noexcept -> float {
				rng ^= rng << 13u;
				rng ^= rng >> 17u;
				rng ^= rng << 5u;
				return static_cast<float>( rng & 0x00FFFFFFu ) * ( 1.0f / 16777216.0f );
			};
			for ( uint32_t i = 0u; i < 1000u; ++i ) {
				const simd_float3 c = simd_make_float3( next01(), next01(), next01() );
				maxIdErr = std::max( maxIdErr, maxAbsDiff3( hub.evaluateColor( c ), c ) );
			}
			z.verifyZero();
		}
		need( maxIdErr < 1e-6f, "Identity 3D LUT tetrahedral round-trip error must be < 1e-6" );
	}

	// 4D. Exact Analytical Cross-Channel Affine 17^3 .cube LUT across ALL 6 Tetrahedra + Primaries
	{
		auto affineFn = []( simd_float3 c ) noexcept -> simd_float3 {
			return simd_make_float3( 0.05f + 0.72f * c.x + 0.14f * c.y + 0.06f * c.z,
									 0.02f + 0.08f * c.x + 0.81f * c.y + 0.05f * c.z,
									 0.04f + 0.03f * c.x + 0.11f * c.y + 0.79f * c.z );
		};
		const std::string affineCube =
			OcioColorPipeline::generateCubeLut3DText( 17u, "Analytical Affine 17", affineFn );
		need( hub.ocio().parseCubeLut3D( affineCube, cfg, &ocioErr ),
			  "Affine 3D .cube parse failed: " + ocioErr );

		// Explicitly cover all 6 simplex orderings of (fx, fy, fz), linear ramp, & saturated primaries!
		const std::array<simd_float3, 14> probes{ {
			{ 0.77f, 0.43f, 0.19f }, // fx >= fy >= fz
			{ 0.77f, 0.19f, 0.43f }, // fx >= fz > fy
			{ 0.43f, 0.19f, 0.77f }, // fz > fx >= fy
			{ 0.19f, 0.43f, 0.77f }, // fz > fy > fx
			{ 0.19f, 0.77f, 0.43f }, // fy >= fz > fx
			{ 0.43f, 0.77f, 0.19f }, // fy > fx >= fz
			{ 0.00f, 0.00f, 0.00f },
			{ 0.37f, 0.37f, 0.37f },
			{ 0.91f, 0.91f, 0.91f },
			{ 1.00f, 0.00f, 0.00f },
			{ 0.00f, 1.00f, 0.00f },
			{ 0.00f, 0.00f, 1.00f },
			{ 1.00f, 0.50f, 0.00f },
			{ 0.15f, 0.95f, 0.85f },
		} };

		float maxAffineErr = 0.0f;
		for ( const simd_float3 p : probes ) {
			const simd_float3 got = hub.ocio().lut3D().sampleTetrahedral( p );
			const simd_float3 expected = affineFn( p );
			maxAffineErr = std::max( maxAffineErr, maxAbsDiff3( got, expected ) );
		}
		need( maxAffineErr < 1e-6f, "Tetrahedral 3D LUT analytical affine error must be < 1e-6" );
	}

	// 4E. 1D .cube LUT + Saturated Chroma Neutral-Spine Preservation + Negative LUT Rejection
	{
		const std::string lut1dText = OcioColorPipeline::generateCubeLut1DText(
			1025u, "Linear Ramp 1D", []( simd_float3 c ) noexcept {
				return simd_make_float3( c.x * 0.5f + 0.1f, c.y * 0.5f + 0.1f, c.z * 0.5f + 0.1f );
			} );
		OcioColorPipeline p1d{};
		need( p1d.parseCubeLut1D( lut1dText, cfg, &ocioErr ), "1D .cube parse failed: " + ocioErr );
		const simd_float3 s1d = p1d.lut1D().sample( simd_make_float3( 0.25f, 0.5f, 0.75f ) );
		need( maxAbsDiff3( s1d, simd_make_float3( 0.225f, 0.35f, 0.475f ) ) < 1e-6f,
			  "1D .cube LUT analytical linear ramp mismatch" );

		// Negative control: 3D LUT exceeding configured ocio_max_3d_lut_edge rejected
		LiveLinkAndVirtualProductionConfig smallEdge = cfg;
		smallEdge.ocioMax3dLutEdge = 17u;
		const std::string bigCube =
			OcioColorPipeline::generateCubeLut3DText( 33u, "TooBig", []( simd_float3 c ) noexcept { return c; } );
		need( !p1d.parseCubeLut3D( bigCube, smallEdge, &ocioErr ),
			  "3D .cube exceeding ocio_max_3d_lut_edge must be rejected" );
	}

	std::printf( "[PASS] Suite 4: OpenColorIO v2 (.ocio) + ASC CDL v1.2 + .cube 1D & 3D Tetrahedral LUT (< 1e-6)\n" );
}

// ============================================================================
// Suite 5: Art-Net 4 (0x5000) & ANSI E1.31 sACN DMX512 Round-Trip +
//          Multi-Universe Fixture Mapping + Invalid Magic/Length Rejection
// ============================================================================
void testSuite5DmxArtNetAndSacn( const LiveLinkAndVirtualProductionConfig& cfg ) {
	VirtualProductionHub hub{};
	hub.initialize( cfg );

	// 5A. Art-Net 4 OpDmx (0x5000) Bit-for-Bit Spec Header & 512-Channel Round-Trip
	DmxUniverseFrame artSrc{};
	artSrc.protocol = DmxProtocolKind::ArtNet4;
	artSrc.universe = 0x0123u;
	artSrc.slotCount = 512u;
	artSrc.sequence = 42u;
	artSrc.physicalPort = 2u;
	for ( uint32_t i = 0u; i < kDmx512SlotCount; ++i ) {
		artSrc.slots[i] = static_cast<uint8_t>( ( i * 37u + 13u ) & 0xFFu );
	}
	std::array<uint8_t, 640> artWire{};
	size_t artLen = 0u;
	DmxUniverseFrame artDec{};
	{
		ScopedZeroAllocProbe z( "Suite5_ArtNet4Codec" );
		need( DmxStageProtocol::encodeArtNet4( artSrc, artWire, artLen ) == DmxPacketStatus::Ok,
			  "Art-Net 4 encode failed" );
		need( DmxStageProtocol::decodeArtNet4( std::span<const uint8_t>( artWire.data(), artLen ), artDec ) ==
				  DmxPacketStatus::Ok,
			  "Art-Net 4 decode failed" );
		z.verifyZero();
	}
	need( artLen == 530u, "Full 512-ch Art-Net 4 packet must be exactly 530 bytes" );
	need( std::memcmp( artWire.data(), "Art-Net\0", 8u ) == 0, "Art-Net 4 magic header mismatch" );
	need( artWire[8] == 0x00u && artWire[9] == 0x50u, "Art-Net 4 OpCode must be LE 0x5000" );
	need( artWire[10] == 0x00u && artWire[11] == 0x0Eu, "Art-Net 4 ProtVer must be BE 14 (0x000E)" );
	need( artWire[12] == 42u && artWire[13] == 2u, "Art-Net 4 sequence/physical mismatch" );
	need( artWire[14] == 0x23u && artWire[15] == 0x01u, "Art-Net 4 SubUni/Net LE universe mismatch" );
	need( artWire[16] == 0x02u && artWire[17] == 0x00u, "Art-Net 4 Length must be BE 512 (0x0200)" );
	need( artDec.universe == artSrc.universe && artDec.sequence == artSrc.sequence &&
			  artDec.physicalPort == artSrc.physicalPort && artDec.slotCount == 512u &&
			  std::memcmp( artDec.slots.data(), artSrc.slots.data(), 512u ) == 0,
		  "Art-Net 4 512-channel round-trip mismatch" );

	// 5B. ANSI E1.31 sACN Bit-for-Bit Spec Header & 512-Channel Round-Trip
	DmxUniverseFrame sacnSrc{};
	sacnSrc.protocol = DmxProtocolKind::SacnE131;
	sacnSrc.universe = 7u;
	sacnSrc.slotCount = 512u;
	sacnSrc.priority = 120u;
	sacnSrc.sequence = 99u;
	sacnSrc.syncAddress = 0x0005u;
	sacnSrc.options = 0x00u;
	sacnSrc.startCode = 0x00u;
	for ( uint32_t i = 0u; i < 16u; ++i ) {
		sacnSrc.cid[i] = static_cast<uint8_t>( 0xA0u + i );
	}
	sacnSrc.setSourceName( "OrraMetal-Stage-Console" );
	for ( uint32_t i = 0u; i < kDmx512SlotCount; ++i ) {
		sacnSrc.slots[i] = static_cast<uint8_t>( ( 255u - ( i * 19u ) ) & 0xFFu );
	}

	std::array<uint8_t, 640> sacnWire{};
	size_t sacnLen = 0u;
	DmxUniverseFrame sacnDec{};
	{
		ScopedZeroAllocProbe z( "Suite5_SacnE131Codec" );
		need( DmxStageProtocol::encodeSacnE131( sacnSrc, sacnWire, sacnLen ) == DmxPacketStatus::Ok,
			  "sACN E1.31 encode failed" );
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( sacnWire.data(), sacnLen ),
												sacnDec ) == DmxPacketStatus::Ok,
			  "sACN E1.31 decode failed" );
		z.verifyZero();
	}
	need( sacnLen == 638u, "Full 512-ch ANSI E1.31 sACN packet must be exactly 638 bytes" );
	need( sacnWire[0] == 0x00u && sacnWire[1] == 0x10u, "sACN Preamble must be 0x0010" );
	need( sacnWire[2] == 0x00u && sacnWire[3] == 0x00u, "sACN Post-amble must be 0x0000" );
	need( std::memcmp( sacnWire.data() + 4u, kSacnAcnPacketIdentifier.data(), 12u ) == 0,
		  "sACN ACN PID must equal ASC-E1.17\\0\\0\\0" );
	need( sacnWire[16] == 0x72u && sacnWire[17] == 0x6Eu, "sACN Root Flags&Length must be 0x726E" );
	need( sacnWire[18] == 0x00u && sacnWire[19] == 0x00u && sacnWire[20] == 0x00u && sacnWire[21] == 0x04u,
		  "sACN Root Vector must be 0x00000004" );
	need( sacnWire[38] == 0x72u && sacnWire[39] == 0x58u, "sACN Framing Flags&Length must be 0x7258" );
	need( sacnWire[40] == 0x00u && sacnWire[41] == 0x00u && sacnWire[42] == 0x00u && sacnWire[43] == 0x02u,
		  "sACN Framing Vector must be 0x00000002" );
	need( sacnWire[108] == 120u && sacnWire[111] == 99u, "sACN priority/sequence mismatch" );
	need( sacnWire[113] == 0x00u && sacnWire[114] == 0x07u, "sACN Universe 7 BE mismatch" );
	need( sacnWire[115] == 0x72u && sacnWire[116] == 0x0Bu, "sACN DMP Flags&Length must be 0x720B" );
	need( sacnWire[117] == 0x02u && sacnWire[118] == 0xA1u, "sACN DMP vector/addrType mismatch" );
	need( sacnWire[123] == 0x02u && sacnWire[124] == 0x01u, "sACN DMP Property Count must be 513 (0x0201)" );
	need( sacnWire[125] == 0x00u, "sACN DMX START code must be 0x00" );
	need( sacnDec.universe == 7u && sacnDec.priority == 120u && sacnDec.sequence == 99u &&
			  sacnDec.syncAddress == 5u && sacnDec.sourceNameView() == "OrraMetal-Stage-Console" &&
			  std::memcmp( sacnDec.cid.data(), sacnSrc.cid.data(), 16u ) == 0 &&
			  std::memcmp( sacnDec.slots.data(), sacnSrc.slots.data(), 512u ) == 0,
		  "sACN 512-channel round-trip mismatch" );

	// 5C. Multi-Universe Fixture Patching + Bidirectional LightingTrackAndAutomation & StageCraft Bridge
	DmxFixturePatch patchKey{};
	patchKey.rigId = 101u;
	patchKey.universe = 1u;
	patchKey.startChannel1Based = 1u;
	patchKey.personality = DmxFixturePersonality::DimmerCctRgb5Ch;
	patchKey.minCctKelvin = 2000.0f;
	patchKey.maxCctKelvin = 10000.0f;

	DmxFixturePatch patchSpot{};
	patchSpot.rigId = 202u;
	patchSpot.universe = 2u;
	patchSpot.startChannel1Based = 17u;
	patchSpot.personality = DmxFixturePersonality::CinemaMovingHead8Ch;
	patchSpot.minCctKelvin = 2800.0f;
	patchSpot.maxCctKelvin = 6800.0f;
	patchSpot.minSpotConeDeg = 10.0f;
	patchSpot.maxSpotConeDeg = 70.0f;
	patchSpot.maxStrobeHz = 20.0f;

	need( hub.registerDmxFixture( patchKey ) && hub.registerDmxFixture( patchSpot ),
		  "Failed registering multi-universe DMX fixtures" );

	// Prepare Universe 1 (Art-Net 4) and Universe 2 (sACN E1.31)
	DmxUniverseFrame u1{};
	u1.universe = 1u;
	u1.slotCount = 512u;
	u1.setChannel1Based( 1u, 204u ); // dimmer = 0.8
	u1.setChannel1Based( 2u, 115u ); // CCT ~= 5607.8 K
	u1.setChannel1Based( 3u, 255u ); // R = 1.0
	u1.setChannel1Based( 4u, 128u ); // G ~= 0.502
	u1.setChannel1Based( 5u, 64u );  // B ~= 0.251

	DmxUniverseFrame u2{};
	u2.universe = 2u;
	u2.slotCount = 512u;
	u2.priority = 100u;
	u2.setSourceName( "MovingHead-Desk" );
	u2.setChannel1Based( 17u, 0x80u ); // 16-bit dimmer = 0x8000 ~= 0.500008
	u2.setChannel1Based( 18u, 0x00u );
	u2.setChannel1Based( 19u, 128u );  // CCT ~= 4807.8 K
	u2.setChannel1Based( 20u, 255u );  // R
	u2.setChannel1Based( 21u, 255u );  // G
	u2.setChannel1Based( 22u, 255u );  // B
	u2.setChannel1Based( 23u, 128u );  // cone ~= 40.12 deg
	u2.setChannel1Based( 24u, 128u );  // strobe ~= 10.04 Hz

	std::array<uint8_t, 640> u1Wire{};
	std::array<uint8_t, 640> u2Wire{};
	size_t u1Len = 0u;
	size_t u2Len = 0u;
	need( DmxStageProtocol::encodeArtNet4( u1, u1Wire, u1Len ) == DmxPacketStatus::Ok, "U1 encode failed" );
	need( DmxStageProtocol::encodeSacnE131( u2, u2Wire, u2Len ) == DmxPacketStatus::Ok, "U2 encode failed" );

	std::array<engine::render::lighting::tracks::AutomatedLightRigState, 2> rigs{};
	rigs[0].rigId = 101u;
	rigs[1].rigId = 202u;

	{
		ScopedZeroAllocProbe z( "Suite5_MultiUniverseBridgeZeroAlloc" );
		DmxPacketStatus st1 = DmxPacketStatus::Ok;
		DmxPacketStatus st2 = DmxPacketStatus::Ok;
		need( hub.ingestDmxPacket( std::span<const uint8_t>( u1Wire.data(), u1Len ), &st1 ) &&
				  st1 == DmxPacketStatus::Ok,
			  "Hub Art-Net U1 ingest failed" );
		need( hub.ingestDmxPacket( std::span<const uint8_t>( u2Wire.data(), u2Len ), &st2 ) &&
				  st2 == DmxPacketStatus::Ok,
			  "Hub sACN U2 ingest failed" );
		need( hub.syncDmxToRigStates( rigs ) == 2u, "Multi-universe syncDmxToRigStates count mismatch" );
		z.verifyZero();
	}

	need( nearD( rigs[0].dimmerCommand01, 0.8, 0.005 ), "U1 fixture dimmer mismatch" );
	need( nearD( rigs[0].colorTemperatureK, 5607.84, 2.0 ), "U1 fixture CCT mismatch" );
	need( nearD( rigs[0].gelTintRgb.y, 128.0 / 255.0, 0.005 ), "U1 fixture RGB G mismatch" );

	need( nearD( rigs[1].dimmerCommand01, 32768.0 / 65535.0, 1e-4 ), "U2 16-bit dimmer mismatch" );
	need( nearD( rigs[1].spotOuterConeDeg, 10.0 + 60.0 * ( 128.0 / 255.0 ), 0.1 ), "U2 spot cone mismatch" );
	need( nearD( rigs[1].strobeRateHz, 20.0 * ( 128.0 / 255.0 ), 0.1 ), "U2 strobe Hz mismatch" );

	// StageCraft LedGafferCard & DmxRigCueTarget bridge check
	{
		const DmxUniverseFrame* liveU1 = hub.findUniverse( 1u );
		need( liveU1 != nullptr, "Live U1 universe missing" );
		const auto cueTgt = DmxStageProtocol::toDmxRigCueTarget( patchKey, *liveU1 );
		need( cueTgt.rigId == 101u && nearD( cueTgt.targetDimmer01, 0.8, 0.005 ), "DmxRigCueTarget mismatch" );

		engine::render::lighting::cinema_frontier::LedGafferCard card{};
		DmxStageProtocol::applyPatchToGafferCard( patchKey, *liveU1, card, 1000.0f );
		need( nearD( card.colorBrightness.w, 800.0, 5.0 ), "StageCraft LedGafferCard nits bridge mismatch" );
	}

	// Outbound rig states -> DMX -> wire round-trip
	{
		rigs[0].dimmerCommand01 = 0.40f;
		rigs[0].colorTemperatureK = 3200.0f;
		rigs[0].gelTintRgb = simd_make_float3( 0.9f, 0.8f, 0.7f );
		std::array<uint8_t, 640> outWire{};
		size_t outLen = 0u;
		need( hub.syncRigStatesToDmx( rigs ) == 2u, "Outbound syncRigStatesToDmx failed" );
		need( hub.emitUniversePacket( 1u, DmxProtocolKind::ArtNet4, outWire, outLen ) == DmxPacketStatus::Ok,
			  "Outbound Art-Net emit failed" );
		DmxUniverseFrame rt{};
		need( DmxStageProtocol::decodeArtNet4( std::span<const uint8_t>( outWire.data(), outLen ), rt ) ==
				  DmxPacketStatus::Ok,
			  "Outbound Art-Net decode failed" );
		need( rt.channel1Based( 1u ) == 102u, "Outbound dimmer channel mismatch (0.4 * 255 = 102)" );
	}

	// 5D. Strict Invalid Magic / Length / Header Rejection (Art-Net 4 & sACN)
	{
		DmxUniverseFrame bad{};
		// Art-Net bad magic
		auto badArtMagic = artWire;
		badArtMagic[4] = 'X';
		need( DmxStageProtocol::decodeArtNet4( std::span<const uint8_t>( badArtMagic.data(), artLen ), bad ) ==
				  DmxPacketStatus::InvalidMagic,
			  "Art-Net bad magic must be rejected" );
		// Art-Net bad opcode
		auto badArtOp = artWire;
		badArtOp[9] = 0x20u;
		need( DmxStageProtocol::decodeArtNet4( std::span<const uint8_t>( badArtOp.data(), artLen ), bad ) ==
				  DmxPacketStatus::InvalidOpCodeOrVector,
			  "Art-Net wrong opcode must be rejected" );
		// Art-Net odd slot length (511)
		auto badArtLen = artWire;
		badArtLen[16] = 0x01u;
		badArtLen[17] = 0xFFu;
		need( DmxStageProtocol::decodeArtNet4( std::span<const uint8_t>( badArtLen.data(), artLen ), bad ) ==
				  DmxPacketStatus::InvalidLength,
			  "Art-Net odd slot length must be rejected" );
		// Art-Net truncated packet
		need( DmxStageProtocol::decodeArtNet4( std::span<const uint8_t>( artWire.data(), 500u ), bad ) ==
				  DmxPacketStatus::TruncatedPacket,
			  "Art-Net truncated packet must be rejected" );

		// sACN bad ACN PID magic
		auto badSacnPid = sacnWire;
		badSacnPid[6] = 'Z';
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( badSacnPid.data(), sacnLen ), bad ) ==
				  DmxPacketStatus::InvalidMagic,
			  "sACN bad ACN PID must be rejected" );
		// sACN bad priority (> 200)
		auto badSacnPrio = sacnWire;
		badSacnPrio[108] = 201u;
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( badSacnPrio.data(), sacnLen ), bad ) ==
				  DmxPacketStatus::InvalidPriority,
			  "sACN priority > 200 must be rejected" );
		// sACN bad universe (0)
		auto badSacnUniv = sacnWire;
		badSacnUniv[113] = 0u;
		badSacnUniv[114] = 0u;
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( badSacnUniv.data(), sacnLen ), bad ) ==
				  DmxPacketStatus::InvalidUniverse,
			  "sACN universe 0 must be rejected" );
		// sACN truncated packet
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( sacnWire.data(), 400u ), bad ) ==
				  DmxPacketStatus::TruncatedPacket,
			  "sACN truncated packet must be rejected" );
		// Unknown random bytes rejected by decodeAny
		const std::array<uint8_t, 32> junk{};
		need( DmxStageProtocol::decodeAny( junk, bad ) == DmxPacketStatus::InvalidMagic,
			  "Unknown DMX packet must fail decodeAny with InvalidMagic" );
	}

	// 5E. ANSI E1.31 Regression: 0xDD START-Code Isolation, Preview_Data (0x80),
	//     Stream_Terminated (0x40), Out-of-Sequence Discard, Priority & Start-Code-Only Packets!
	{
		VirtualProductionHub e131Hub{};
		e131Hub.initialize( cfg );

		DmxFixturePatch patchU10{};
		patchU10.rigId = 501u;
		patchU10.universe = 10u;
		patchU10.startChannel1Based = 1u;
		patchU10.personality = DmxFixturePersonality::DimmerOnly1Ch;
		DmxFixturePatch patchU11{};
		patchU11.rigId = 502u;
		patchU11.universe = 11u;
		patchU11.startChannel1Based = 1u;
		patchU11.personality = DmxFixturePersonality::DimmerOnly1Ch;
		need( e131Hub.registerDmxFixture( patchU10 ) && e131Hub.registerDmxFixture( patchU11 ),
			  "Failed registering E1.31 isolation test fixtures" );

		std::array<engine::render::lighting::tracks::AutomatedLightRigState, 2> testRigs{};
		testRigs[0].rigId = 501u;
		testRigs[0].dimmerCommand01 = 0.25f;
		testRigs[1].rigId = 502u;
		testRigs[1].dimmerCommand01 = 0.25f;

		std::array<uint8_t, 640> wire{};
		size_t wireLen = 0u;

		// 1. Valid NULL START code (0x00) frame from Source A (prio=120, seq=10, dimmer=204 -> 0.80)
		DmxUniverseFrame srcA{};
		srcA.protocol = DmxProtocolKind::SacnE131;
		srcA.universe = 10u;
		srcA.slotCount = 4u;
		srcA.priority = 120u;
		srcA.sequence = 10u;
		srcA.options = 0x00u;
		srcA.startCode = kDmxStartCodeNull;
		srcA.cid[0] = 0xAAu;
		srcA.setChannel1Based( 1u, 204u );
		need( DmxStageProtocol::encodeSacnE131( srcA, wire, wireLen ) == DmxPacketStatus::Ok, "encode srcA failed" );
		DmxPacketStatus ingSt = DmxPacketStatus::Ok;
		need( e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ) &&
				  ingSt == DmxPacketStatus::Ok,
			  "ingest srcA 0x00 level packet failed" );
		need( e131Hub.syncDmxToRigStates( testRigs ) == 1u, "sync srcA should update only U10 fixture" );
		need( nearD( testRigs[0].dimmerCommand01, 204.0 / 255.0, 0.005 ), "U10 dimmer should be 0.80" );

		// 2. 0xDD Per-Address Priority packet on U10 AND fresh U11 MUST NOT touch fixture dimmer levels!
		DmxUniverseFrame papU10 = srcA;
		papU10.sequence = 11u;
		papU10.startCode = kSacnStartCodePerAddressPriority; // 0xDD
		papU10.setChannel1Based( 1u, 15u );
		need( DmxStageProtocol::encodeSacnE131( papU10, wire, wireLen ) == DmxPacketStatus::Ok, "encode 0xDD failed" );
		DmxUniverseFrame papDec{};
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( wire.data(), wireLen ), papDec ) ==
					  DmxPacketStatus::Ok &&
				  papDec.startCode == kSacnStartCodePerAddressPriority,
			  "decodeSacnE131 must preserve 0xDD start code cleanly" );
		need( !e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ) &&
				  ingSt == DmxPacketStatus::InvalidStartCode,
			  "ingestDmxPacket must ignore 0xDD per-address priority for dimmer levels" );

		DmxUniverseFrame papU11 = papU10;
		papU11.universe = 11u;
		need( DmxStageProtocol::encodeSacnE131( papU11, wire, wireLen ) == DmxPacketStatus::Ok,
			  "encode 0xDD U11 failed" );
		need( !e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ),
			  "0xDD on fresh U11 must not establish dimmer levels" );
		need( e131Hub.findUniverse( 11u ) == nullptr, "U11 with only 0xDD must have no live level frame" );
		need( e131Hub.syncDmxToRigStates( testRigs ) == 1u, "0xDD must not drive U11 fixture" );
		need( nearD( testRigs[0].dimmerCommand01, 204.0 / 255.0, 0.005 ),
			  "0xDD packet must NOT overwrite U10 live dimmer (204/255)" );
		need( nearD( testRigs[1].dimmerCommand01, 0.25, 1e-6 ),
			  "0xDD packet must NOT modify U11 fixture dimmer" );

		// Direct applyPatchToRigState also refuses non-0x00 frames!
		DmxStageProtocol::applyPatchToRigState( patchU10, papDec, testRigs[0] );
		need( nearD( testRigs[0].dimmerCommand01, 204.0 / 255.0, 0.005 ),
			  "applyPatchToRigState must ignore non-0x00 startCode frames" );

		// 3. Preview_Data (0x80) packet ignored for live dimmer output!
		DmxUniverseFrame previewPkt = srcA;
		previewPkt.sequence = 12u;
		previewPkt.options = kSacnOptionPreviewData;
		previewPkt.setChannel1Based( 1u, 10u );
		need( DmxStageProtocol::encodeSacnE131( previewPkt, wire, wireLen ) == DmxPacketStatus::Ok,
			  "encode Preview_Data failed" );
		need( !e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ) &&
				  ingSt == DmxPacketStatus::Ok,
			  "Preview_Data packet must not drive live universe" );
		(void)e131Hub.syncDmxToRigStates( testRigs );
		need( nearD( testRigs[0].dimmerCommand01, 204.0 / 255.0, 0.005 ),
			  "Preview_Data must not alter live U10 dimmer" );

		// 4. Out-of-sequence E1.31 discard (last seq=10 -> seq=9 & duplicate seq=10 discarded; seq=11 accepted!)
		DmxUniverseFrame staleSeq = srcA;
		staleSeq.sequence = 9u;
		staleSeq.setChannel1Based( 1u, 5u );
		need( DmxStageProtocol::encodeSacnE131( staleSeq, wire, wireLen ) == DmxPacketStatus::Ok,
			  "encode stale seq failed" );
		need( !e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ),
			  "out-of-sequence packet (seq=9 after seq=10) must be discarded" );
		staleSeq.sequence = 10u; // duplicate
		need( DmxStageProtocol::encodeSacnE131( staleSeq, wire, wireLen ) == DmxPacketStatus::Ok,
			  "encode dup seq failed" );
		need( !e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ),
			  "duplicate sequence packet (seq=10) must be discarded" );

		// 5. Lower-priority Source B (prio=100) rejected while Source A (prio=120) is active;
		//    after Source A sends Stream_Terminated (0x40), Source B takes over cleanly (never 0)!
		DmxUniverseFrame srcB = srcA;
		srcB.cid[0] = 0xBBu;
		srcB.priority = 100u;
		srcB.sequence = 1u;
		srcB.setChannel1Based( 1u, 128u );
		need( DmxStageProtocol::encodeSacnE131( srcB, wire, wireLen ) == DmxPacketStatus::Ok,
			  "encode srcB failed" );
		need( !e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ),
			  "lower-priority Source B must not override higher-priority Source A" );
		(void)e131Hub.syncDmxToRigStates( testRigs );
		need( nearD( testRigs[0].dimmerCommand01, 204.0 / 255.0, 0.005 ),
			  "Active prio=120 Source A (204/255) must remain authoritative over prio=100 Source B" );

		DmxUniverseFrame termA = srcA;
		termA.sequence = 13u;
		termA.options = kSacnOptionStreamTerminated;
		termA.setChannel1Based( 1u, 0u );
		need( DmxStageProtocol::encodeSacnE131( termA, wire, wireLen ) == DmxPacketStatus::Ok,
			  "encode Stream_Terminated failed" );
		need( !e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ),
			  "Stream_Terminated packet must not overwrite dimmer levels with terminated slots" );
		(void)e131Hub.syncDmxToRigStates( testRigs );
		need( nearD( testRigs[0].dimmerCommand01, 128.0 / 255.0, 0.005 ),
			  "After Source A terminates, standby Source B (128/255) must seamlessly take over (never 0)" );

		// Next in-sequence Source B packet (seq=2, dimmer=160) updates cleanly!
		srcB.sequence = 2u;
		srcB.setChannel1Based( 1u, 160u );
		need( DmxStageProtocol::encodeSacnE131( srcB, wire, wireLen ) == DmxPacketStatus::Ok,
			  "encode srcB seq=2 failed" );
		need( e131Hub.ingestDmxPacket( std::span<const uint8_t>( wire.data(), wireLen ), &ingSt ),
			  "Source B seq=2 must be accepted cleanly after Source A terminated" );
		(void)e131Hub.syncDmxToRigStates( testRigs );
		need( nearD( testRigs[0].dimmerCommand01, 160.0 / 255.0, 0.005 ),
			  "Source B dimmer (160/255) must now drive U10 fixture" );

		// 6. Auto-incrementing per-universe TX sequence numbers on successive emitUniversePacket calls!
		std::array<uint8_t, 640> txWire1{}, txWire2{};
		size_t txLen1 = 0u, txLen2 = 0u;
		need( e131Hub.emitUniversePacket( 10u, DmxProtocolKind::SacnE131, txWire1, txLen1 ) == DmxPacketStatus::Ok &&
				  e131Hub.emitUniversePacket( 10u, DmxProtocolKind::SacnE131, txWire2, txLen2 ) ==
					  DmxPacketStatus::Ok,
			  "Successive local sACN emissions failed" );
		DmxUniverseFrame txDec1{}, txDec2{};
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( txWire1.data(), txLen1 ), txDec1 ) ==
					  DmxPacketStatus::Ok &&
				  DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( txWire2.data(), txLen2 ), txDec2 ) ==
					  DmxPacketStatus::Ok,
			  "Decode of successive emitted sACN packets failed" );
		need( txDec1.sequence == 1u && txDec2.sequence == 2u,
			  "Successive emitted sACN packets must auto-increment sequence numbers [1, 2]" );

		// 7. Start-code-only ANSI E1.31 packet (propValueCount == 1, slotCount == 0, 126 bytes) accepted!
		DmxUniverseFrame scOnly{};
		scOnly.protocol = DmxProtocolKind::SacnE131;
		scOnly.universe = 12u;
		scOnly.slotCount = 0u;
		scOnly.priority = 100u;
		scOnly.sequence = 1u;
		scOnly.startCode = kDmxStartCodeNull;
		need( DmxStageProtocol::encodeSacnE131( scOnly, wire, wireLen ) == DmxPacketStatus::Ok,
			  "Start-code-only E1.31 packet must encode cleanly" );
		need( wireLen == kSacnDmxHeaderBytes && wire[123] == 0x00u && wire[124] == 0x01u,
			  "Start-code-only E1.31 wire length must be 126 B with propValueCount == 1" );
		DmxUniverseFrame scOnlyDec{};
		need( DmxStageProtocol::decodeSacnE131( std::span<const uint8_t>( wire.data(), wireLen ), scOnlyDec ) ==
					  DmxPacketStatus::Ok &&
				  scOnlyDec.slotCount == 0u && scOnlyDec.startCode == kDmxStartCodeNull,
			  "Start-code-only E1.31 packet (propValueCount == 1) must decode cleanly" );
	}

	std::printf( "[PASS] Suite 5: Art-Net 4 (0x5000, 530 B) & ANSI E1.31 sACN (638 B) + Multi-Universe Bridge + "
				 "9 Invalid Rejects (0 Allocs)\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			const std::filesystem::path orraRoot = locateOrraMetalRoot();
			const LiveLinkAndVirtualProductionConfig cfg = testSuite0ConfigAndDisabledPath( orraRoot );
			testSuite1SmpteAndGenlock( cfg );
			testSuite2OscAndLiveLink( cfg );
			testSuite3AudioToFacs( cfg );
			testSuite4OcioAndCubeLuts( cfg );
			testSuite5DmxArtNetAndSacn( cfg );
			std::printf( "\n=== ALL LiveLinkAndVirtualProductionTest SUITES PASSED (6/6)! ===\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			gTrackAllocs.store( false, std::memory_order_seq_cst );
			std::fprintf( stderr, "[LiveLinkAndVirtualProductionTest FAIL] %s\n", ex.what() );
			return 1;
		}
	}
}
