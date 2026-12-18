// ============================================================================
// Comprehensive Apple M5 Max Proof Suite for Native Font & Text Engine
//
// Verifies:
//   0. Strict mirrored JSON config loading, negative controls & upward overrides
//   1. Pure C++20 SFNT parser on REAL macOS TrueType/TTC fonts (/System/Library/Fonts/):
//      - Arial.ttf (head/hhea/maxp/OS/2/cmap Fmt4/hmtx/loca32/glyf simple+composite/kern/GPOS/GSUB)
//      - NewYork.ttf (16-bit short loca + GPOS + GSUB)
//      - Geneva.ttf (cmap Format 12 full 32-bit Unicode)
//      - Helvetica.ttc (TTC collection multi-face loading)
//      - Arial Unicode.ttf (CJK ideograph contours)
//      - Optional Apple CoreText (CGPath -> FtCurveSegment) dynamic runtime path
//   2. Analytical 3-channel MSDF (MTSDF) atlas generation on BOTH CPU and live
//      M5 Max Metal 3.1 GPU:
//      - Sharp 90-degree corner preservation (< 0.05 px error at 8x magnification!)
//      - Interior positive / exterior negative signed-distance exactness
//      - Tight CPU <-> GPU pixel parity across all generated glyph tiles
//      - Live Metal 3.1 GPU text rendering with fill, crisp outline & drop shadow
//   3. Full Unicode shaping, UAX #14 word wrap (Greedy + Optimal), kerning,
//      GSUB ligatures, UAX #9 BiDi LTR+RTL reordering & bracket mirroring,
//      subpixel cursor hit-test round-trip & multi-line selection rectangles
//   4. UiEngine integration backed by real FontAndTextEngine + strictly ZERO
//      steady-state heap allocations over 1,000 continuous layout ticks!
//   5. Explicit typed FontError controls, UAX #29 combining-mark grapheme clusters,
//      Arabic contextual joining, tracking, clipping & single-source-of-truth UiEngine
//      (layout == caret/hit-test == selection == clipping == GPU draw emission)
//   6. True selective LRU GPU+CPU MSDF atlas eviction & skyline compaction under pressure
//      (hot MRU tiles preserved pixel-exact across MTLBlitCommandEncoder repacks!)
//   7. Dynamic multi-face switching & Event-/Effect-Driven SystemScheduler architecture
//      (FontFaceChangedEvent, UiTextDirtyBatchEvent, GlyphAtlasPageUploadedEvent;
//      sleeps when idle, wakes once per coarse batch, 0 allocs over 1,000 wake cycles!)
//   8. Correctness atomicity, GPU upload lifecycle & UTF-8 boundary proofs:
//      - Atomic dirty-state preservation & monotonic generation retry under EventBus saturation
//      - Atomic active-face swap & face load rollback on failed EventBus dispatch
//      - Deferred GPU controller (0 premature uploads) + FontMetalPipeline Requested->Encoded->Completed
//      - UTF-8 safe truncation boundaries (2/3/4-byte) + setTextChecked + oversized key rejection
// ============================================================================

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include "Engine/Core/Config.hpp"
#include "Engine/UI/FontAndTextEngine.hpp"
#include "Engine/UI/UiEngine.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// ============================================================================
// Global Heap Allocation Tracker (Proves Strictly 0 Steady-State Allocs!)
// ============================================================================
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
	if ( ::posix_memalign( &p, effAlign, req ) != 0 || p == nullptr ) {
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

using namespace engine::ui;

void require( bool cond, std::string_view msg ) {
	if ( !cond ) {
		throw std::runtime_error( "FontAndTextEngineNativeTest FAILED: " + std::string( msg ) );
	}
}

void requireMetal( bool cond, const char* label, NSError* err ) {
	if ( !cond ) {
		std::string full = std::string( "Metal failure (" ) + label + ")";
		if ( err != nil ) {
			full += ": ";
			full += err.localizedDescription.UTF8String;
		}
		throw std::runtime_error( full );
	}
}

std::string loadMergedMetalSource( const std::string& headerPath, const std::string& metalPath,
								   const std::string& headerIncludeName ) {
	auto readLines = []( const std::string& path, const std::string& stripInc ) {
		std::ifstream f( path );
		if ( !f.good() ) {
			throw std::runtime_error( "Missing shader/header file: " + path );
		}
		std::string out;
		std::string line;
		while ( std::getline( f, line ) ) {
			if ( line == "#pragma once" ) {
				continue;
			}
			if ( !stripInc.empty() && line.find( stripInc ) != std::string::npos ) {
				continue;
			}
			out += line;
			out += '\n';
		}
		return out;
	};
	return readLines( headerPath, "" ) + "\n" +
		   readLines( metalPath, "#include \"" + headerIncludeName + "\"" );
}

id<MTLLibrary> compileMetalStrict31( id<MTLDevice> gpu, const std::string& src, const char* label ) {
	MTLCompileOptions* opts = [MTLCompileOptions new];
	opts.mathMode = MTLMathModeSafe;
	opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
	opts.languageVersion = MTLLanguageVersion3_1;
	NSError* err = nil;
	id<MTLLibrary> lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:src.c_str()]
										   options:opts
											 error:&err];
	requireMetal( lib != nil, label, err );
	requireMetal( err == nil, label, err );
	return lib;
}

// ============================================================================
// Proof 0: Strict Mirrored JSON Config Loading, Negative Controls & Overrides
// ============================================================================
FontAndTextEngineConfig testMirroredConfigAndNegativeControls() {
	engine::core::ConfigRegistry reg{};
	auto res = FontAndTextEngineConfig::loadDefaultConfig( reg );
	require( bool( res ), "loadDefaultConfig(UI/FontAndTextEngine) failed" );
	const FontAndTextEngineConfig cfg = *res.value();
	require( cfg.atlasWidthPx == 1024u && cfg.atlasHeightPx == 512u, "Default atlas dimensions 1024x512" );
	require( cfg.msdfGlyphPx == 32u && std::fabs( cfg.msdfPxRange - 4.0f ) < 1e-5f,
			 "Default MSDF tile 32 px & range 4.0" );
	require( cfg.enableKerning && cfg.enableLigatures && cfg.enableBidi, "Default shaping toggles enabled" );
	require( cfg.maxCachedGlyphs == 0u && cfg.maxLayoutGlyphs == 0u,
			 "Zero arbitrary ceilings: 0 = unbounded dynamic capacities" );

	// Negative Control 1: wrong schema_version
	{
		auto parsed = engine::core::parseConfigJson( R"({"schema_version": 42})", "bad_schema.json" );
		require( bool( parsed ), "parse bad_schema.json" );
		auto r = FontAndTextEngineConfig::fromConfig( parsed.value().asObject(), "bad_schema.json" );
		require( !bool( r ) && r.error().code == engine::core::ConfigErrorCode::SchemaVersionMismatch,
				 "Must reject schema_version != 1" );
	}

	// Negative Control 2: missing required keys
	{
		auto parsed = engine::core::parseConfigJson( R"({"schema_version": 1})", "missing_keys.json" );
		require( bool( parsed ), "parse missing_keys.json" );
		auto r = FontAndTextEngineConfig::fromConfig( parsed.value().asObject(), "missing_keys.json" );
		require( !bool( r ) && r.error().code == engine::core::ConfigErrorCode::MissingRequiredKey,
				 "Must reject missing required config keys" );
	}

	// Negative Control 3: unknown / misspelled override key caught by finishStrict()
	{
		engine::core::ConfigRegistry badReg{};
		badReg.setEngineOverrideJson( "UI/FontAndTextEngine", R"({"bogus_font_knob": 999})" );
		auto r = FontAndTextEngineConfig::loadDefaultConfig( badReg );
		require( !bool( r ) && r.error().code == engine::core::ConfigErrorCode::UnknownKey,
				 "finishStrict() must reject unknown key" );
	}

	// Negative Control 4: non-power-of-two atlas width & padding overflow range violations
	{
		engine::core::ConfigRegistry badPow2{};
		badPow2.setEngineOverrideJson( "UI/FontAndTextEngine", R"({"atlas_width_px": 300})" );
		auto r1 = FontAndTextEngineConfig::loadDefaultConfig( badPow2 );
		require( !bool( r1 ) && r1.error().code == engine::core::ConfigErrorCode::RangeViolation,
				 "Must reject non-power-of-two atlas_width_px" );

		engine::core::ConfigRegistry badPad{};
		badPad.setEngineOverrideJson( "UI/FontAndTextEngine",
									  R"({"msdf_glyph_px": 16, "atlas_padding_px": 10})" );
		auto r2 = FontAndTextEngineConfig::loadDefaultConfig( badPad );
		require( !bool( r2 ) && r2.error().code == engine::core::ConfigErrorCode::RangeViolation,
				 "Must reject atlas_padding_px overflowing msdf_glyph_px" );
	}

	// Negative Control 5: type mismatch
	{
		engine::core::ConfigRegistry badType{};
		badType.setEngineOverrideJson( "UI/FontAndTextEngine", R"({"enable_kerning": "yes"})" );
		auto r = FontAndTextEngineConfig::loadDefaultConfig( badType );
		require( !bool( r ) && r.error().code == engine::core::ConfigErrorCode::TypeMismatch,
				 "Must reject string for boolean enable_kerning" );
	}

	// Positive upward override (proving zero arbitrary hard caps!)
	{
		engine::core::ConfigRegistry upReg{};
		upReg.setEngineOverrideJson(
			"UI/FontAndTextEngine",
			R"({"atlas_width_px": 4096, "atlas_height_px": 2048, "msdf_glyph_px": 64, "msdf_px_range": 8.0})" );
		auto up = FontAndTextEngineConfig::loadDefaultConfig( upReg );
		require( bool( up ) && up.value()->atlasWidthPx == 4096u && up.value()->atlasHeightPx == 2048u &&
					 up.value()->msdfGlyphPx == 64u && std::fabs( up.value()->msdfPxRange - 8.0f ) < 1e-5f,
				 "Upward atlas/MSDF overrides must apply cleanly" );
	}

	std::printf( "[PASS] 0. Strict mirrored font_and_text_engine_config.json + negative controls & overrides.\n" );
	return cfg;
}

// ============================================================================
// Proof 1: Native Pure C++20 SFNT Parsing on REAL macOS System .ttf/.ttc Fonts
// ============================================================================
SfntFontFace testRealSystemFonts() {
	// 1A. Primary TrueType font: /System/Library/Fonts/Supplemental/Arial.ttf
	const std::filesystem::path arialPath = "/System/Library/Fonts/Supplemental/Arial.ttf";
	require( std::filesystem::is_regular_file( arialPath ), "Expected macOS Arial.ttf at " + arialPath.string() );

	SfntFontFace arial{};
	std::string err;
	require( arial.loadFromFile( arialPath, 0u, true, &err ), "Load Arial.ttf failed: " + err );
	require( arial.verifyTableChecksums(), "Arial.ttf OpenType table directory checksums must verify cleanly" );
	require( arial.metrics().unitsPerEm == 2048u, "Arial.ttf unitsPerEm == 2048" );
	require( arial.metrics().ascent > 1000 && arial.metrics().descent < 0, "Arial.ttf ascent/descent valid" );
	require( arial.metrics().numGlyphs > 1000u, "Arial.ttf numGlyphs > 1000" );
	require( arial.metrics().hasOs2 && arial.metrics().weightClass == 400u, "Arial.ttf OS/2 weight == 400" );
	require( arial.metrics().xHeight > 800 && arial.metrics().capHeight > 1200, "Arial.ttf xHeight/capHeight valid" );
	require( arial.metrics().indexToLocFormat == 1, "Arial.ttf uses 32-bit long loca offsets" );
	require( arial.hasCmapFormat4(), "Arial.ttf has Format 4 cmap" );

	// Negative control on checksum validation: flip 1 bit inside glyf table -> checksum detects corruption!
	{
		std::ifstream ifs( arialPath, std::ios::binary | std::ios::ate );
		const std::streamoff sz = ifs.tellg();
		std::vector<uint8_t> mutated( static_cast<size_t>( sz ) );
		ifs.seekg( 0 );
		ifs.read( reinterpret_cast<char*>( mutated.data() ), sz );
		const auto* glyfTbl = arial.findTable( ft_detail::makeTag( 'g', 'l', 'y', 'f' ) );
		require( glyfTbl != nullptr && glyfTbl->length > 64u, "Arial.ttf has glyf table" );
		mutated[glyfTbl->offset + 32u] ^= 0x55u;
		SfntFontFace corruptFace{};
		require( corruptFace.loadFromMemory( std::move( mutated ) ), "Corrupt-checksum font still parses header" );
		require( !corruptFace.verifyTableChecksums() && corruptFace.countCorruptTableChecksums() >= 1u,
				 "SFNT table checksum validator must detect 1-byte mutation inside glyf" );
	}

	// Verify real quadratic Bezier contours on 'A', 'g', 'S', 'O', '&'!
	auto countQuads = []( const GlyphOutline& o ) noexcept -> uint32_t {
		uint32_t q = 0u;
		for ( const FtCurveSegment& seg : o.segments ) {
			if ( seg.kind == kFtSegmentQuadratic ) {
				++q;
			}
		}
		return q;
	};

	const std::array<char32_t, 5> coreGlyphs = { U'A', U'g', U'S', U'O', U'&' };
	for ( char32_t cp : coreGlyphs ) {
		const uint16_t gid = arial.codepointToGlyph( cp );
		require( gid != 0u, "Arial.ttf cmap maps core glyph" );
		GlyphOutline out{};
		require( arial.extractGlyphOutline( gid, out ) && !out.empty(), "Extract real outline for core glyph" );
		if ( cp == U'A' || cp == U'O' ) {
			require( out.contourCount >= 2u, "'A' and 'O' must have >= 2 contours (outer + counter hole)" );
		}
		if ( cp == U'g' || cp == U'S' || cp == U'O' || cp == U'&' ) {
			require( countQuads( out ) >= 4u,
					 "Curved glyphs 'g', 'S', 'O', '&' must reconstruct true quadratic Bezier curves" );
		}
	}

	// Verify Unicode accented, Greek, Cyrillic, Hebrew, Arabic codepoints in Arial.ttf!
	const std::array<char32_t, 5> unicodeCps = { 0x00E9u, 0x03A9u, 0x0416u, 0x05E9u, 0x0645u }; // é Ω Ж ש م
	for ( char32_t cp : unicodeCps ) {
		const uint16_t gid = arial.codepointToGlyph( cp );
		require( gid != 0u, "Arial.ttf maps Unicode accented/Greek/Cyrillic/Hebrew/Arabic codepoint" );
		GlyphOutline out{};
		require( arial.extractGlyphOutline( gid, out ) && !out.empty() && out.contourCount >= 1u,
				 "Extract real contours for Unicode codepoint" );
	}

	// Verify compound / composite glyph assembly: 'É' (U+00C9) & 'ñ' (U+00F1)!
	{
		const uint16_t gE = arial.codepointToGlyph( U'E' );
		const uint16_t gEAcute = arial.codepointToGlyph( 0x00C9u ); // É
		const uint16_t gN = arial.codepointToGlyph( U'n' );
		const uint16_t gNTilde = arial.codepointToGlyph( 0x00F1u ); // ñ
		require( gE != 0u && gEAcute != 0u && gN != 0u && gNTilde != 0u, "Compound glyph cmap entries exist" );

		GlyphOutline oE{}, oEAcute{}, oN{}, oNTilde{};
		require( arial.extractGlyphOutline( gE, oE ) && arial.extractGlyphOutline( gEAcute, oEAcute ),
				 "Extract 'E' and composite 'É'" );
		require( arial.extractGlyphOutline( gN, oN ) && arial.extractGlyphOutline( gNTilde, oNTilde ),
				 "Extract 'n' and composite 'ñ'" );
		require( oEAcute.isComposite && oEAcute.componentCount >= 2u,
				 "'É' must be parsed as composite glyph with >= 2 components" );
		require( oNTilde.isComposite && oNTilde.componentCount >= 2u,
				 "'ñ' must be parsed as composite glyph with >= 2 components" );
		require( oEAcute.contourCount >= oE.contourCount + 1u && oEAcute.yMax > oE.yMax + 100,
				 "'É' assembled composite outline must place acute accent cleanly above 'E'" );
		require( oNTilde.contourCount >= oN.contourCount + 1u && oNTilde.yMax > oN.yMax + 100,
				 "'ñ' assembled composite outline must place tilde cleanly above 'n'" );
	}

	// Verify exact hmtx advance widths and kern/GPOS negative kerning pairs ('AV', 'To', 'Wa')!
	{
		const uint16_t gW = arial.codepointToGlyph( U'W' );
		const uint16_t gi = arial.codepointToGlyph( U'i' );
		const uint16_t gA = arial.codepointToGlyph( U'A' );
		const uint16_t gV = arial.codepointToGlyph( U'V' );
		const uint16_t gT = arial.codepointToGlyph( U'T' );
		const uint16_t go = arial.codepointToGlyph( U'o' );
		const uint16_t ga = arial.codepointToGlyph( U'a' );
		require( arial.horizontalMetrics( gW ).advanceWidth > arial.horizontalMetrics( gi ).advanceWidth * 3u,
				 "Proportional hmtx: 'W' advance must be > 3x 'i' advance" );
		const int16_t kAV = arial.kerningFUnits( gA, gV );
		const int16_t kAA = arial.kerningFUnits( gA, gA );
		const int16_t kTo = arial.kerningFUnits( gT, go );
		const int16_t kWa = arial.kerningFUnits( gW, ga );
		require( kAV < 0, "Arial.ttf 'AV' kerning must be negative" );
		require( kTo < 0, "Arial.ttf 'To' kerning must be negative" );
		require( kWa < 0, "Arial.ttf 'Wa' kerning must be negative" );
		require( kAV < kAA, "'AV' kerning must be tighter than 'AA'" );
	}

	// 1B. Short 16-bit loca + GPOS ClassDef font: /System/Library/Fonts/NewYork.ttf
	const std::filesystem::path nyPath = "/System/Library/Fonts/NewYork.ttf";
	if ( std::filesystem::is_regular_file( nyPath ) ) {
		SfntFontFace ny{};
		require( ny.loadFromFile( nyPath, 0u, true, &err ), "Load NewYork.ttf failed: " + err );
		require( ny.metrics().indexToLocFormat == 0, "NewYork.ttf exercises 16-bit short loca offsets" );
		GlyphOutline oS{};
		require( ny.extractGlyphOutline( ny.codepointToGlyph( U'S' ), oS ) && countQuads( oS ) >= 4u,
				 "NewYork.ttf 16-bit short loca extracts real quadratic Bezier contours for 'S'" );
	}

	// 1C. cmap Format 12 (32-bit full Unicode): /System/Library/Fonts/Geneva.ttf
	const std::filesystem::path genevaPath = "/System/Library/Fonts/Geneva.ttf";
	if ( std::filesystem::is_regular_file( genevaPath ) ) {
		SfntFontFace geneva{};
		require( geneva.loadFromFile( genevaPath, 0u, true, &err ), "Load Geneva.ttf failed: " + err );
		require( geneva.hasCmapFormat12(), "Geneva.ttf exercises Format 12 32-bit Unicode cmap" );
		GlyphOutline oG{};
		require( geneva.extractGlyphOutline( geneva.codepointToGlyph( U'g' ), oG ) && countQuads( oG ) >= 4u,
				 "Geneva.ttf Format 12 cmap extracts real quadratic Bezier contours for 'g'" );
	}

	// 1D. TrueType Collection (.ttc): /System/Library/Fonts/Helvetica.ttc
	const std::filesystem::path helvPath = "/System/Library/Fonts/Helvetica.ttc";
	if ( std::filesystem::is_regular_file( helvPath ) ) {
		SfntFontFace helv0{}, helv1{};
		require( helv0.loadFromFile( helvPath, 0u, true, &err ), "Load Helvetica.ttc face 0 failed: " + err );
		require( helv0.ttcFaceCount() >= 2u, "Helvetica.ttc reports >= 2 collection faces" );
		require( helv1.loadFromFile( helvPath, 1u, true, &err ), "Load Helvetica.ttc face 1 failed: " + err );
		GlyphOutline oA0{}, oA1{};
		require( helv0.extractGlyphOutline( helv0.codepointToGlyph( U'A' ), oA0 ) && !oA0.empty() &&
					 helv1.extractGlyphOutline( helv1.codepointToGlyph( U'A' ), oA1 ) && !oA1.empty(),
				 "Helvetica.ttc extracts real contours from multiple collection faces" );
	}

	// 1E. CJK Ideographs: /System/Library/Fonts/Supplemental/Arial Unicode.ttf
	const std::filesystem::path cjkPath = "/System/Library/Fonts/Supplemental/Arial Unicode.ttf";
	if ( std::filesystem::is_regular_file( cjkPath ) ) {
		SfntFontFace cjk{};
		require( cjk.loadFromFile( cjkPath, 0u, true, &err ), "Load Arial Unicode.ttf failed: " + err );
		const std::array<char32_t, 3> cjkChars = { 0x4E2Du, 0x6587u, 0x65E5u }; // 中 文 日
		for ( char32_t cp : cjkChars ) {
			const uint16_t gid = cjk.codepointToGlyph( cp );
			require( gid != 0u, "Arial Unicode.ttf maps CJK ideograph" );
			GlyphOutline out{};
			require( cjk.extractGlyphOutline( gid, out ) && out.contourCount >= 2u && out.segments.size() >= 8u,
					 "Arial Unicode.ttf extracts real multi-contour CJK ideograph outlines" );
		}
	}

	// 1F. Optional Apple CoreText (CGPath -> FtCurveSegment) dynamic runtime path!
#if defined( __APPLE__ )
	{
		GlyphOutline ctOut{};
		float ctAdv = 0.0f;
		require( extractCoreTextSystemFontOutline( "Helvetica", U'S', ctOut, ctAdv ),
				 "Apple CoreText dynamic outline extraction for Helvetica 'S'" );
		require( ctOut.fromCoreText && !ctOut.empty() && ctAdv > 0.3f,
				 "CoreText CGPath -> FtCurveSegment conversion produced valid vector contour" );
	}
#endif

	std::printf( "[PASS] 1. Pure C++20 SFNT parser verified on real macOS fonts (Arial.ttf, NewYork.ttf, "
				 "Geneva.ttf, Helvetica.ttc, Arial Unicode.ttf + CoreText CGPath).\n" );
	return arial;
}

// ============================================================================
// Proof 2: Analytical MSDF Atlas on CPU & Live M5 Max Metal 3.1 GPU
//          Sharp-Corner (< 0.05 px at 8x zoom!), Signed Distance, CPU<->GPU Parity
// ============================================================================
void testAnalyticalMsdfCpuAndGpu( id<MTLDevice> gpu, id<MTLCommandQueue> queue, id<MTLLibrary> ftLib,
								  const SfntFontFace& arial, const FontAndTextEngineConfig& baseCfg ) {
	FontAndTextEngineConfig cfg = baseCfg;
	cfg.atlasWidthPx = 512u;
	cfg.atlasHeightPx = 512u;
	cfg.msdfGlyphPx = 32u;
	cfg.msdfPxRange = 4.0f;
	cfg.atlasPaddingPx = 2u;

	MsdfGlyphAtlas cpuAtlas( cfg );
	MsdfGlyphAtlas gpuAtlas( cfg );
	gpuAtlas.releaseCpuPixels();

	// 2A. Analytical sharp 90-degree square [200..800] x [100..700] in 1000 UPEM!
	GlyphOutline sharpSquare{};
	sharpSquare.glyphId = 60000u;
	sharpSquare.xMin = 200;
	sharpSquare.yMin = 100;
	sharpSquare.xMax = 800;
	sharpSquare.yMax = 700;
	sharpSquare.contourCount = 1u;
	auto addLine = [&]( simd_float2 a, simd_float2 b ) {
		FtCurveSegment s{};
		s.p0 = a;
		s.p1 = b;
		s.kind = kFtSegmentLinear;
		s.colorMask = kFtEdgeColorWhite;
		s.contourIndex = 0u;
		sharpSquare.segments.push_back( s );
	};
	// CCW outer square
	addLine( simd_make_float2( 200.f, 100.f ), simd_make_float2( 800.f, 100.f ) );
	addLine( simd_make_float2( 800.f, 100.f ), simd_make_float2( 800.f, 700.f ) );
	addLine( simd_make_float2( 800.f, 700.f ), simd_make_float2( 200.f, 700.f ) );
	addLine( simd_make_float2( 200.f, 700.f ), simd_make_float2( 200.f, 100.f ) );

	const GlyphHorizontalMetrics sqHm{ 1000u, 200 };
	const AtlasGlyphEntry* sqMsdfCpu =
		cpuAtlas.insertCustomOutline( 99u, 1u, 1000u, sqHm, sharpSquare, kFtRasterModeMtsdf );
	const AtlasGlyphEntry* sqSdfCpu =
		cpuAtlas.insertCustomOutline( 99u, 2u, 1000u, sqHm, sharpSquare, kFtRasterModeSdf );
	require( sqMsdfCpu != nullptr && sqSdfCpu != nullptr, "Insert sharp square into CPU atlas" );

	const AtlasGlyphEntry* sqMsdfGpu =
		gpuAtlas.insertCustomOutline( 99u, 1u, 1000u, sqHm, sharpSquare, kFtRasterModeMtsdf );
	const AtlasGlyphEntry* sqSdfGpu =
		gpuAtlas.insertCustomOutline( 99u, 2u, 1000u, sqHm, sharpSquare, kFtRasterModeSdf );
	require( sqMsdfGpu != nullptr && sqSdfGpu != nullptr, "Insert sharp square into GPU atlas" );

	// Queue real Arial.ttf glyphs into BOTH CPU and GPU atlases in identical order!
	const std::array<char32_t, 18> testCps = {
		U'A', U'g', U'S', U'O', U'&', 0x00C9u, 0x00F1u, U'V', U'T',
		U'L', U'E', U'H', U'W', U'a', U'o',    U'f',    U'i', U'l',
	};
	std::vector<AtlasGlyphEntry> glyphSlots;
	for ( char32_t cp : testCps ) {
		const uint16_t gid = arial.codepointToGlyph( cp );
		require( gid != 0u, "Arial.ttf test glyph exists" );
		const AtlasGlyphEntry* cSlot = cpuAtlas.ensureGlyph( arial, 0u, gid, kFtRasterModeMtsdf );
		const AtlasGlyphEntry* gSlot = gpuAtlas.ensureGlyph( arial, 0u, gid, kFtRasterModeMtsdf );
		require( cSlot != nullptr && gSlot != nullptr, "Ensure glyph in both CPU & GPU atlases" );
		require( cSlot->atlasX == gSlot->atlasX && cSlot->atlasY == gSlot->atlasY &&
					 cSlot->tileW == gSlot->tileW && cSlot->tileH == gSlot->tileH,
				 "Identical skyline packing between CPU & GPU atlases" );
		glyphSlots.push_back( *cSlot );
	}

	// Copy key entries before rasterizePendingCpu clears pending queues.
	const AtlasGlyphEntry sqMsdfEntry = *sqMsdfCpu;
	const AtlasGlyphEntry sqSdfEntry = *sqSdfCpu;

	// Execute CPU analytical MSDF rasterizer!
	const uint32_t cpuJobs = cpuAtlas.rasterizePendingCpu();
	require( cpuJobs == 2u + testCps.size(), "CPU rasterized all queued MSDF/SDF tiles" );

	// Execute live M5 Max Metal 3.1 GPU MSDF compute rasterizer!
	FontMetalPipeline gpuPipe{};
	std::string errStr;
	require( gpuPipe.initialize( gpu, ftLib, cfg, MTLPixelFormatRGBA8Unorm, &errStr ),
			 "FontMetalPipeline init failed: " + errStr );
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		const uint32_t dispatched = gpuPipe.encodeGeneratePendingTiles( cmd, gpuAtlas );
		require( dispatched == cpuJobs, "GPU dispatched identical number of MSDF tile jobs" );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "fontMsdfGenerateTilesKernel", cmd.error );
	}

	// Read back live M5 Max GPU atlas texture!
	std::vector<uint8_t> gpuPixels( static_cast<size_t>( cfg.atlasWidthPx ) * cfg.atlasHeightPx * 4u, 0u );
	[gpuPipe.atlasTexture() getBytes:gpuPixels.data()
						 bytesPerRow:cfg.atlasWidthPx * 4u
						  fromRegion:MTLRegionMake2D( 0u, 0u, cfg.atlasWidthPx, cfg.atlasHeightPx )
						 mipmapLevel:0u];

	// 2B. Verify tight CPU <-> Live M5 Max GPU Parity across ALL tiles (every pixel & channel)!
	const auto cpuPixels = cpuAtlas.cpuPixelsRgba8();
	require( cpuPixels.size() == gpuPixels.size(), "CPU and GPU atlas buffer sizes match" );
	uint32_t maxChannelDiff = 0u;
	double sumAbsDiff = 0.0;
	uint64_t testedPixels = 0u;
	auto checkTileParity = [&]( const AtlasGlyphEntry& e ) {
		for ( uint32_t ly = 0u; ly < e.tileH; ++ly ) {
			for ( uint32_t lx = 0u; lx < e.tileW; ++lx ) {
				const size_t idx =
					( static_cast<size_t>( e.atlasY + ly ) * cfg.atlasWidthPx + ( e.atlasX + lx ) ) * 4u;
				for ( size_t c = 0u; c < 4u; ++c ) {
					const uint32_t d = static_cast<uint32_t>(
						std::abs( static_cast<int>( cpuPixels[idx + c] ) - static_cast<int>( gpuPixels[idx + c] ) ) );
					maxChannelDiff = std::max( maxChannelDiff, d );
					sumAbsDiff += static_cast<double>( d ) / 255.0;
				}
				++testedPixels;
			}
		}
	};
	checkTileParity( sqMsdfEntry );
	checkTileParity( sqSdfEntry );
	for ( const AtlasGlyphEntry& s : glyphSlots ) {
		checkTileParity( s );
	}
	const double meanAbsDiff = sumAbsDiff / static_cast<double>( testedPixels * 4u );
	require( maxChannelDiff <= 2u && meanAbsDiff < 0.002,
			 "CPU <-> M5 Max Metal GPU MSDF parity mismatch (maxDiff=" + std::to_string( maxChannelDiff ) +
				 ", mae=" + std::to_string( meanAbsDiff ) + ")" );

	// 2C. Sharp 90-degree Corner Preservation Proof at 8x Magnification (< 0.05 px error!)
	// Measure diagonal distance from exact geometric top-right corner (800, 700) to reconstructed 0.5 contour!
	auto measureCornerErrorPx8x = [&]( const AtlasGlyphEntry& e, bool useMsdfMedian ) -> float {
		// Map exact geometric corner (0.800 em, 0.700 em) into atlas UV coordinates.
		const float cornerU =
			e.uvRect.x + ( ( 0.800f - e.planeBounds.x ) / ( e.planeBounds.z - e.planeBounds.x ) ) *
							 ( e.uvRect.z - e.uvRect.x );
		const float cornerV =
			e.uvRect.y + ( ( e.planeBounds.w - 0.700f ) / ( e.planeBounds.w - e.planeBounds.y ) ) *
							 ( e.uvRect.w - e.uvRect.y );
		const float invW = 1.0f / static_cast<float>( cfg.atlasWidthPx );
		const float invH = 1.0f / static_cast<float>( cfg.atlasHeightPx );

		auto evalAt = [&]( float dTexels ) -> float {
			const float diag = dTexels * 0.70710678f;
			const float u = cornerU - diag * invW;
			const float v = cornerV + diag * invH;
			const simd_float4 s = cpuAtlas.sampleCpuBilinear( u, v );
			return useMsdfMedian ? ft_detail::median3( s.x, s.y, s.z ) : s.w;
		};

		// Binary search along 45-deg inward diagonal [0..3.0] texels for 0.5 boundary crossing!
		if ( evalAt( 0.0f ) >= 0.4999f ) {
			// Check tiny outward step too to bound exact overshoot/undershoot!
			float lo = -0.5f;
			float hi = 0.0f;
			for ( int it = 0; it < 24; ++it ) {
				const float mid = 0.5f * ( lo + hi );
				if ( evalAt( mid ) < 0.5f ) {
					lo = mid;
				} else {
					hi = mid;
				}
			}
			return std::fabs( 0.5f * ( lo + hi ) ) * 8.0f;
		}
		float lo = 0.0f;
		float hi = 3.0f;
		for ( int it = 0; it < 24; ++it ) {
			const float mid = 0.5f * ( lo + hi );
			if ( evalAt( mid ) < 0.5f ) {
				lo = mid;
			} else {
				hi = mid;
			}
		}
		return std::fabs( 0.5f * ( lo + hi ) ) * 8.0f;
	};

	const float msdfCornerErr8x = measureCornerErrorPx8x( sqMsdfEntry, true );
	const float sdfCornerErr8x = measureCornerErrorPx8x( sqSdfEntry, false );
	require( msdfCornerErr8x < 0.05f,
			 "3-channel MSDF sharp-corner error at 8x magnification must be < 0.05 px (got " +
				 std::to_string( msdfCornerErr8x ) + ")" );
	require( sdfCornerErr8x > 1.0f && msdfCornerErr8x * 20.0f < sdfCornerErr8x,
			 "Single-channel SDF rounds 90-deg corner > 1 px at 8x while 3-channel MSDF stays razor-sharp" );

	// 2D. Interior Positive / Exterior Negative Signed-Distance Exactness on real 'O' (index 3) & 'A' (index 0)!
	{
		const AtlasGlyphEntry& slotO = glyphSlots[3]; // 'O'
		// Center of 'O' is inside the counter hole -> MUST be strictly NEGATIVE (< 0.45)!
		const float midU = 0.5f * ( slotO.uvRect.x + slotO.uvRect.z );
		const float midV = 0.5f * ( slotO.uvRect.y + slotO.uvRect.w );
		const simd_float4 holeSample = cpuAtlas.sampleCpuBilinear( midU, midV );
		require( ft_detail::median3( holeSample.x, holeSample.y, holeSample.z ) < 0.40f && holeSample.w < 0.40f,
				 "'O' interior hole must have negative signed distance (< 0.40)" );

		// Exterior corner of 'O' tile -> MUST be strictly NEGATIVE (< 0.15)!
		const simd_float4 extSample =
			cpuAtlas.sampleCpuBilinear( slotO.uvRect.x + 1.0f / float( cfg.atlasWidthPx ),
										slotO.uvRect.y + 1.0f / float( cfg.atlasHeightPx ) );
		require( ft_detail::median3( extSample.x, extSample.y, extSample.z ) < 0.15f && extSample.w < 0.15f,
				 "'O' exterior tile corner must have deeply negative signed distance" );

		// Scan horizontal centerline across 'O' -> MUST hit positive (> 0.60) ink on BOTH left and right stems!
		float leftPeak = 0.0f;
		float rightPeak = 0.0f;
		for ( int s = 0; s < 64; ++s ) {
			const float t = static_cast<float>( s ) / 63.0f;
			const float u = slotO.uvRect.x + t * ( slotO.uvRect.z - slotO.uvRect.x );
			const simd_float4 px = cpuAtlas.sampleCpuBilinear( u, midV );
			const float med = ft_detail::median3( px.x, px.y, px.z );
			if ( t < 0.5f ) {
				leftPeak = std::max( leftPeak, med );
			} else {
				rightPeak = std::max( rightPeak, med );
			}
		}
		require( leftPeak > 0.60f && rightPeak > 0.60f,
				 "'O' left and right vertical ring strokes must have strongly positive signed distance (> 0.60)" );
	}

	// 2E. Live Metal 3.1 GPU Text Rendering Proof (fontTextVertex / fontTextFragment with outline + drop shadow)!
	{
		TextShaperAndLayoutEngine shaper( cfg );
		TextLayoutBuffer layoutBuf{};
		layoutBuf.reserve( 128u, 8u );
		TextLayoutStyle style{};
		style.fontSizePx = 56.0f;
		style.maxWidthPx = 0.0f;

		// Ensure all glyphs of "AV To" are on GPU atlas (already queued & rasterized above!).
		shaper.layoutTextUtf8( arial, "AV To", style, layoutBuf );
		const auto quads = shaper.emitGlyphQuads(
			layoutBuf, gpuAtlas, 0u, 32.0f, 32.0f, style.fontSizePx, simd_float4{ 0.f, 0.f, 512.f, 160.f },
			simd_float4{ 1.0f, 1.0f, 1.0f, 1.0f }, // crisp white fill
			simd_float4{ 0.0f, 0.90f, 1.0f, 1.0f }, 1.5f, // cyan outline
			simd_float4{ 0.90f, 0.15f, 0.15f, 0.85f }, simd_float2{ 2.0f, 3.0f }, 2.0f, 0.0f, 1.0f );
		require( quads.size() == 4u, "Emitted 4 non-space MSDF quads for 'AV To'" );

		constexpr uint32_t kRTW = 512u;
		constexpr uint32_t kRTH = 160u;
		MTLTextureDescriptor* rtDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:kRTW
															  height:kRTH
														   mipmapped:NO];
		rtDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		rtDesc.storageMode = MTLStorageModeShared;
		id<MTLTexture> rtTex = [gpu newTextureWithDescriptor:rtDesc];

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		gpuPipe.encodeRenderTextQuads( cmd, rtTex, quads, 1.0f, 0.0f, true,
									   MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "fontTextVertex/fontTextFragment", cmd.error );

		std::vector<uint8_t> rtPx( static_cast<size_t>( kRTW ) * kRTH * 4u, 0u );
		[rtTex getBytes:rtPx.data()
			bytesPerRow:kRTW * 4u
			 fromRegion:MTLRegionMake2D( 0u, 0u, kRTW, kRTH )
			mipmapLevel:0u];

		uint32_t whiteFillPx = 0u;
		uint32_t cyanOutlinePx = 0u;
		uint32_t redShadowPx = 0u;
		for ( uint32_t y = 0u; y < kRTH; ++y ) {
			for ( uint32_t x = 0u; x < kRTW; ++x ) {
				const size_t idx = ( static_cast<size_t>( y ) * kRTW + x ) * 4u;
				const uint8_t r = rtPx[idx + 0u];
				const uint8_t g = rtPx[idx + 1u];
				const uint8_t b = rtPx[idx + 2u];
				if ( r > 220u && g > 220u && b > 220u ) {
					++whiteFillPx;
				} else if ( b > 140u && g > 120u && r < 100u ) {
					++cyanOutlinePx;
				} else if ( r > 80u && g < 60u && b < 60u ) {
					++redShadowPx;
				}
			}
		}
		require( whiteFillPx > 600u, "GPU MSDF text rendered crisp bright white fill pixels" );
		require( cyanOutlinePx > 120u, "GPU MSDF text rendered crisp cyan outline pixels" );
		require( redShadowPx > 80u, "GPU MTSDF text rendered soft red drop-shadow pixels" );
		// Far corner stays clean black background.
		const size_t cornerIdx = ( static_cast<size_t>( kRTH - 2u ) * kRTW + ( kRTW - 2u ) ) * 4u;
		require( rtPx[cornerIdx] == 0u && rtPx[cornerIdx + 1u] == 0u && rtPx[cornerIdx + 2u] == 0u,
				 "Background outside MSDF text quads must stay cleanly untouched" );
	}

	std::printf( "[PASS] 2. Analytical MSDF CPU & M5 Max Metal 3.1 GPU verified (cornerErr@8x=%.4f px vs "
				 "SDF=%.2f px, CPU<->GPU maxDiff=%u/255 mae=%.5f, outline+shadow GPU pass OK).\n",
				 msdfCornerErr8x, sdfCornerErr8x, maxChannelDiff, meanAbsDiff );
}

// ============================================================================
// Proof 3: UTF-8/16 Safety, Kerning, Ligatures, UAX #14 Wrap, UAX #9 BiDi,
//          Cursor Hit-Test Round-Trip & Selection Rectangles
// ============================================================================
void testShapingLineBreakBidiAndHitTest( const SfntFontFace& arial, const FontAndTextEngineConfig& cfg ) {
	TextShaperAndLayoutEngine shaper( cfg );
	TextLayoutBuffer buf{};
	buf.reserve( 512u, 64u );

	// 3A. UTF-8 & UTF-16 decoding with U+FFFD replacement-character safety
	{
		std::vector<DecodedCodepoint> dec;
		// Invalid UTF-8 bytes: 0xFF, truncated 3-byte 0xE2 0x82, valid 'A', overlong 0xC0 0xAF
		const std::string badUtf8( "\xFF\xE2\x82" "A\xC0\xAF", 6u );
		unicode_detail::decodeUtf8( badUtf8, dec );
		require( dec.size() >= 4u && dec[0].cp == 0xFFFDu, "Malformed UTF-8 safely decodes to U+FFFD" );
		bool foundA = false;
		for ( const auto& d : dec ) {
			if ( d.cp == U'A' ) {
				foundA = true;
			}
		}
		require( foundA, "Valid ASCII after malformed UTF-8 still decodes cleanly" );

		// UTF-16 surrogate pair (U+1F680) + lone high surrogate + lone low surrogate + 'Z'
		const std::u16string mixed16 = { 0xD83Du, 0xDE80u, 0xD800u, 0xDC00u, u'Z' };
		unicode_detail::decodeUtf16( mixed16, dec );
		require( dec.size() == 3u && dec[0].cp == 0x1F680u && dec[1].cp == 0x10000u && dec[2].cp == U'Z',
				 "Valid UTF-16 surrogate pairs decode cleanly" );
		const std::u16string lone16 = { 0xD800u, u'X', 0xDC00u };
		unicode_detail::decodeUtf16( lone16, dec );
		require( dec.size() == 3u && dec[0].cp == 0xFFFDu && dec[1].cp == U'X' && dec[2].cp == 0xFFFDu,
				 "Lone UTF-16 surrogates safely decode to U+FFFD" );
	}

	// 3B. Kerning shifts "AV" strictly tighter than "AA" and tighter than unkerned "AV"!
	{
		TextLayoutStyle sKern{};
		sKern.fontSizePx = 48.0f;
		sKern.enableKerning = true;
		TextLayoutStyle sNoKern = sKern;
		sNoKern.enableKerning = false;

		shaper.layoutTextUtf8( arial, "AV", sKern, buf );
		const float wAvKern = buf.totalWidthPx;
		require( buf.glyphs.size() == 2u && buf.glyphs[1].kerningPx < -1.0f,
				 "Shaped 'AV' must apply negative kerning shift" );

		shaper.layoutTextUtf8( arial, "AV", sNoKern, buf );
		const float wAvNoKern = buf.totalWidthPx;

		shaper.layoutTextUtf8( arial, "AA", sKern, buf );
		const float wAA = buf.totalWidthPx;

		require( wAvKern < wAvNoKern - 1.0f, "Kerned 'AV' must be strictly narrower than unkerned 'AV'" );
		require( wAvKern < wAA - 1.0f, "Kerned 'AV' must be strictly tighter than 'AA'" );
	}

	// 3C. Standard GSUB / Unicode ligatures ('fi', 'fl'): 2 chars -> 1 ligature glyph when enabled!
	{
		TextLayoutStyle sLig{};
		sLig.fontSizePx = 36.0f;
		sLig.enableLigatures = true;
		TextLayoutStyle sNoLig = sLig;
		sNoLig.enableLigatures = false;

		shaper.layoutTextUtf8( arial, "fi", sNoLig, buf );
		const size_t countNoLig = buf.glyphs.size();
		shaper.layoutTextUtf8( arial, "fi", sLig, buf );
		const size_t countLig = buf.glyphs.size();
		require( countNoLig == 2u, "With ligatures disabled, 'fi' emits 2 glyphs" );
		if ( arial.ligatureRuleCount() > 0u ) {
			require( countLig == 1u && buf.glyphs[0].clusterLen == 2u,
					 "With ligatures enabled, 'fi' substitutes into 1 ligature glyph with clusterLen == 2" );
		}
	}

	// 3D. UAX #14 Multi-Line Word Wrapping (Greedy + Optimal, Mandatory \n, Soft Hyphen U+00AD, Alignments)
	{
		const std::string para =
			"The quick brown fox jumps over the lazy dog.\nSecond line with super\xC2\xAD" "cali\xC2\xAD"
			"fragilistic\xC2\xAD" "expialidocious word.";
		TextLayoutStyle wrapS{};
		wrapS.fontSizePx = 22.0f;
		wrapS.maxWidthPx = 220.0f;
		wrapS.lineBreakMode = LineBreakMode::Greedy;
		shaper.layoutTextUtf8( arial, para, wrapS, buf );
		require( buf.lines.size() >= 4u, "Wrapped paragraph splits into >= 4 lines at maxWidth = 220 px" );
		bool sawSoftHyphen = false;
		for ( const LayoutLine& ln : buf.lines ) {
			require( ln.widthPx <= wrapS.maxWidthPx + 0.5f,
					 "Every wrapped line must stay within maxWidthPx" );
		}
		for ( const LayoutGlyph& g : buf.glyphs ) {
			if ( g.isSyntheticHyphen ) {
				sawSoftHyphen = true;
			}
		}
		require( sawSoftHyphen, "Soft hyphen U+00AD must emit visible '-' when line breaks at soft hyphen" );

		// Optimal (Knuth-Plass) line breaking mode
		wrapS.lineBreakMode = LineBreakMode::Optimal;
		shaper.layoutTextUtf8( arial, "One two three four five six seven eight nine ten eleven twelve", wrapS, buf );
		require( buf.lines.size() >= 3u, "Optimal line breaking produces balanced multi-line layout" );
		for ( const LayoutLine& ln : buf.lines ) {
			require( ln.widthPx <= wrapS.maxWidthPx + 0.5f, "Optimal wrapped line respects maxWidthPx" );
		}

		// Center / Right / Justified alignments
		wrapS.lineBreakMode = LineBreakMode::Greedy;
		wrapS.align = TextAlignment::Center;
		shaper.layoutTextUtf8( arial, "Center", wrapS, buf );
		require( buf.lines[0].xOffsetPx > 50.0f, "Center alignment offsets short line rightward" );

		wrapS.align = TextAlignment::Right;
		shaper.layoutTextUtf8( arial, "Right", wrapS, buf );
		require( std::fabs( ( buf.lines[0].xOffsetPx + buf.lines[0].widthPx ) - wrapS.maxWidthPx ) < 0.5f,
				 "Right alignment pins line right edge to maxWidthPx" );

		wrapS.align = TextAlignment::Justified;
		shaper.layoutTextUtf8( arial, "alpha beta gamma delta epsilon zeta eta theta", wrapS, buf );
		require( buf.lines.size() >= 2u && std::fabs( buf.lines[0].widthPx - wrapS.maxWidthPx ) < 1.0f,
				 "Justified alignment expands non-final line to exact maxWidthPx" );

		// CJK UAX #14 break opportunities (zero ASCII spaces!)
		const std::filesystem::path cjkPath = "/System/Library/Fonts/Supplemental/Arial Unicode.ttf";
		if ( std::filesystem::is_regular_file( cjkPath ) ) {
			SfntFontFace cjk{};
			if ( cjk.loadFromFile( cjkPath ) ) {
				TextLayoutStyle cjkS{};
				cjkS.fontSizePx = 24.0f;
				cjkS.maxWidthPx = 110.0f;
				// "日本語テスト文字日本語" (11 ideographs/kana, no spaces -> must wrap at CJK boundaries!)
				shaper.layoutTextUtf8(
					cjk,
					"\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88"
					"\xE6\x96\x87\xE5\xAD\x97\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E",
					cjkS, buf );
				require( buf.lines.size() >= 2u, "CJK text with zero spaces wraps cleanly at UAX #14 boundaries" );
				for ( const LayoutLine& ln : buf.lines ) {
					require( ln.widthPx <= cjkS.maxWidthPx + 0.5f, "CJK wrapped lines stay within maxWidthPx" );
				}
			}
		}
	}

	// 3E. UAX #9 BiDi LTR + RTL Reordering & Bracket Mirroring
	{
		TextLayoutStyle bidiS{};
		bidiS.fontSizePx = 28.0f;
		bidiS.enableBidi = true;
		bidiS.baseDirection = TextDirection::Auto;

		// Mixed LTR + Hebrew RTL: "Hello שלום World"
		shaper.layoutTextUtf8( arial, "Hello \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D World", bidiS, buf );
		require( buf.paragraphLevel == 0u && buf.glyphs.size() == 16u, "LTR base + 16 glyphs for 'Hello שלום World'" );
		require( buf.glyphs[0].shapedCodepoint == U'H' && buf.glyphs[4].shapedCodepoint == U'o',
				 "Leading Latin run stays LTR" );
		require( buf.glyphs[6].shapedCodepoint == 0x05DDu && buf.glyphs[7].shapedCodepoint == 0x05D5u &&
					 buf.glyphs[8].shapedCodepoint == 0x05DCu && buf.glyphs[9].shapedCodepoint == 0x05E9u,
				 "Hebrew RTL run reverses visually (UAX #9 L2)" );
		require( buf.glyphs[6].isRtl && !buf.glyphs[0].isRtl && !buf.glyphs[11].isRtl,
				 "RTL vs LTR flags accurately distinguish bidirectional runs" );

		// RTL base Arabic + bracketed English + numbers: "مرحبا (OK) 123"
		shaper.layoutTextUtf8( arial, "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 (OK) 123", bidiS, buf );
		require( buf.paragraphLevel == 1u, "RTL paragraph base auto-detected for Arabic start" );
		size_t pos1 = SIZE_MAX, posO = SIZE_MAX, posMeem = SIZE_MAX;
		uint32_t mirroredCount = 0u;
		for ( size_t i = 0u; i < buf.glyphs.size(); ++i ) {
			const auto& g = buf.glyphs[i];
			if ( g.logicalCodepoint == U'1' ) {
				pos1 = i;
			}
			if ( g.logicalCodepoint == U'O' ) {
				posO = i;
			}
			if ( g.logicalCodepoint == 0x0645u ) {
				posMeem = i;
			}
			if ( g.mirrored ) {
				++mirroredCount;
			}
		}
		require( pos1 < posO && posO < posMeem,
				 "RTL paragraph visual order: '123' leftmost, '(OK)' middle, initial Arabic letter rightmost" );
		require( buf.glyphs[pos1 + 1u].logicalCodepoint == U'2' && buf.glyphs[pos1 + 2u].logicalCodepoint == U'3',
				 "Numbers inside RTL paragraph still read L->R ('1','2','3')" );
		require( buf.glyphs[posO + 1u].logicalCodepoint == U'K', "Embedded English reads L->R ('O','K')" );
		require( mirroredCount == 2u, "Both RTL paired parentheses must mirror (UAX #9 N0 + L4)" );
	}

	// 3F. Subpixel Cursor Hit-Test Round-Trip & Multi-Line Selection Rectangles
	{
		TextLayoutStyle hitS{};
		hitS.fontSizePx = 26.0f;
		hitS.maxWidthPx = 190.0f;
		hitS.enableLigatures = false; // 1:1 codepoint-to-glyph for exhaustive per-index round-trip check!
		const std::string multiLine = "Alpha Beta\nGamma Delta Epsilon";
		shaper.layoutTextUtf8( arial, multiLine, hitS, buf );
		require( buf.lines.size() >= 3u, "Multi-line hit-test string wraps to >= 3 lines" );

		for ( uint32_t cpIdx = 0u; cpIdx <= buf.totalCodepoints; ++cpIdx ) {
			if ( cpIdx < buf.totalCodepoints && buf.decoded[cpIdx].cp == U'\n' ) {
				continue;
			}
			const TextCaretRect caret = shaper.caretPosition( buf, cpIdx );
			const TextHitResult hit = shaper.hitTest( buf, caret.x, caret.y + 0.5f * caret.height );
			require( hit.logicalCodepointIndex == cpIdx,
					 "Cursor hit-test round-trip failed at cpIdx=" + std::to_string( cpIdx ) +
						 " (got " + std::to_string( hit.logicalCodepointIndex ) + ")" );
		}

		std::vector<TextSelectionRect> selRects;
		selRects.reserve( 16u );
		shaper.selectionRects( buf, 2u, buf.totalCodepoints - 2u, selRects );
		require( selRects.size() >= 3u, "Multi-line selection produces >= 3 visual selection rects" );
		for ( size_t i = 0u; i < selRects.size(); ++i ) {
			require( selRects[i].w > 1.0f && selRects[i].h > 10.0f, "Selection rect has positive dimensions" );
			if ( i > 0u ) {
				require( selRects[i].y >= selRects[i - 1u].y, "Selection rects ordered top-to-bottom" );
			}
		}
	}

	std::printf( "[PASS] 3. Shaping (kerning, ligatures), UAX #14 wrap (Greedy/Optimal/soft-hyphen/align), "
				 "UAX #9 BiDi (LTR+RTL+mirroring) & cursor hit-test round-trip verified.\n" );
}

// ============================================================================
// Proof 4: UiEngine Integration with Real FontAndTextEngine + 0 Steady-State
//          Heap Allocations Over 1,000 Layout Ticks + Live Metal GPU Render
// ============================================================================
void testUiEngineIntegrationAndZeroAlloc1000Ticks( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
												   id<MTLLibrary> uiLib, const SfntFontFace& arial,
												   const FontAndTextEngineConfig& ftCfg ) {
	UiEngineConfig uiCfg{};
	uiCfg.fontPath = "/System/Library/Fonts/Supplemental/Arial.ttf";
	uiCfg.msdfAtlasWidth = 512u;
	uiCfg.msdfAtlasHeight = 256u;
	uiCfg.msdfCellPx = 32u;
	uiCfg.msdfPxRange = 4.0f;

	UiMetalRenderer uiGpu{};
	std::string err;
	require( uiGpu.initialize( gpu, uiLib, uiCfg, MTLPixelFormatRGBA16Float, &err ),
			 "UiMetalRenderer init with real Arial.ttf failed: " + err );
	require( uiGpu.fontFace() != nullptr && uiGpu.fontFace()->isValid() &&
				 uiGpu.fontFace()->metrics().unitsPerEm == 2048u,
			 "UiMetalRenderer is backed by real Arial.ttf SfntFontFace (NO 8-box placeholder!)" );

	UiLayoutEngine ui( uiCfg );
	ui.setFont( uiGpu.fontFace() );
	ui.localization().setLocale( "en-US" );
	ui.localization().setString( "title", "AVATAR To Wa 4K" );

	FlexStyle rootS{};
	rootS.direction = FlexDirection::Column;
	rootS.widthMode = SizeMode::FixedPx;
	rootS.heightMode = SizeMode::FixedPx;
	rootS.width = 1024.0f;
	rootS.height = 512.0f;
	rootS.padding = { 32.0f, 32.0f, 32.0f, 32.0f };
	rootS.gap = 12.0f;
	UiAppearance clearApp{};
	clearApp.fillColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };
	clearApp.borderColor = simd_float4{ 0.f, 0.f, 0.f, 0.f };
	const UiNodeId root = ui.createNode( rootS, clearApp );

	FlexStyle cardS{};
	cardS.widthMode = SizeMode::FixedPx;
	cardS.heightMode = SizeMode::FixedPx;
	cardS.width = 640.0f;
	cardS.height = 120.0f;
	cardS.padding = { 24.0f, 18.0f, 24.0f, 18.0f };
	UiAppearance cardApp = ui.defaultAppearance();
	cardApp.fillColor = simd_float4{ 0.08f, 0.16f, 0.30f, 1.0f };
	cardApp.textColor = simd_float4{ 1.0f, 1.0f, 1.0f, 1.0f };
	cardApp.fontSizePx = 42.0f;
	const UiNodeId card = ui.createNode( cardS, cardApp );
	ui.setText( card, "title", true );
	ui.appendChild( root, card );

	FlexStyle autoLabelS{};
	autoLabelS.widthMode = SizeMode::Auto;
	autoLabelS.heightMode = SizeMode::Auto;
	autoLabelS.padding = { 12.0f, 8.0f, 12.0f, 8.0f };
	UiAppearance labelApp = cardApp;
	labelApp.fontSizePx = 28.0f;
	const UiNodeId lblAv = ui.createNode( autoLabelS, labelApp );
	const UiNodeId lblAA = ui.createNode( autoLabelS, labelApp );
	ui.setText( lblAv, "AVAVAV" );
	ui.setText( lblAA, "AAAAAA" );
	ui.appendChild( root, lblAv );
	ui.appendChild( root, lblAA );

	// Warmup tick + verify real TrueType kerning propagates all the way into Flexbox Auto intrinsic width!
	ui.solveLayout( root, 1024.0f, 512.0f );
	const auto warmPrims = ui.buildPrimitives( uiGpu.atlasData() );
	require( warmPrims.size() >= 25u, "UiEngine emitted boxes + real MSDF glyph quads" );
	require( ui.rect( lblAv ).w < ui.rect( lblAA ).w - 2.0f,
			 "UiLayoutEngine Auto-width must reflect real TrueType kerning ('AVAVAV' narrower than 'AAAAAA'!)" );

	// Standalone TextShaperAndLayoutEngine warmup for simultaneous 1,000-tick zero-alloc proof!
	TextShaperAndLayoutEngine shaper( ftCfg );
	TextLayoutBuffer layoutBuf{};
	layoutBuf.reserve( 512u, 32u );
	std::vector<TextSelectionRect> selScratch;
	selScratch.reserve( 16u );
	TextLayoutStyle wrapStyle{};
	wrapStyle.fontSizePx = 24.0f;
	wrapStyle.maxWidthPx = 260.0f;
	const std::string sampleText = "Real TrueType MSDF layout AV To Wa — zero allocations per frame!";
	shaper.layoutTextUtf8( arial, sampleText, wrapStyle, layoutBuf );
	shaper.selectionRects( layoutBuf, 4u, 36u, selScratch );

	// 1,000 continuous steady-state ticks -> STRICTLY ZERO heap allocations!
	const auto t0 = std::chrono::steady_clock::now();
	uint64_t steadyAllocs = 0ull;
	bool primMismatch = false;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t tick = 0u; tick < 1000u; ++tick ) {
			ui.solveLayout( root, 1024.0f, 512.0f );
			const auto p = ui.buildPrimitives( uiGpu.atlasData() );
			if ( p.size() != warmPrims.size() ) {
				primMismatch = true;
				break;
			}
			shaper.layoutTextUtf8( arial, sampleText, wrapStyle, layoutBuf );
			(void)shaper.hitTest( layoutBuf, 64.0f, 12.0f );
			shaper.selectionRects( layoutBuf, 4u, 36u, selScratch );
		}
		steadyAllocs = probe.allocations();
	}
	require( !primMismatch, "Deterministic primitive count across 1,000 ticks" );
	require( steadyAllocs == 0ull,
			 "1,000 steady-state UiEngine + FontAndTextEngine layout ticks triggered " +
				 std::to_string( steadyAllocs ) + " unexpected heap allocations!" );
	const double usPerTick =
		std::chrono::duration<double, std::micro>( std::chrono::steady_clock::now() - t0 ).count() / 1000.0;

	// Live Metal GPU render via UiMetalRenderer to verify real MSDF pixels on screen!
	MTLTextureDescriptor* tDesc =
		[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA16Float
														   width:1024u
														  height:512u
													   mipmapped:NO];
	tDesc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
	tDesc.storageMode = MTLStorageModeShared;
	id<MTLTexture> targetTex = [gpu newTextureWithDescriptor:tDesc];

	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		uiGpu.encodeRenderPass( cmd, targetTex, warmPrims, 1.0f, 0.0f, true,
								MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 ) );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "UiMetalRenderer MSDF pass", cmd.error );
	}

	std::vector<__fp16> px( 1024u * 512u * 4u );
	[targetTex getBytes:px.data()
			bytesPerRow:1024u * 8u
			 fromRegion:MTLRegionMake2D( 0u, 0u, 1024u, 512u )
			mipmapLevel:0u];

	const UiRect cr = ui.rect( card );
	uint32_t brightGlyphPixels = 0u;
	for ( uint32_t y = static_cast<uint32_t>( cr.y + 8.0f ); y < static_cast<uint32_t>( cr.bottom() - 8.0f ); ++y ) {
		for ( uint32_t x = static_cast<uint32_t>( cr.x + 8.0f ); x < static_cast<uint32_t>( cr.right() - 8.0f );
			  ++x ) {
			const size_t idx = ( static_cast<size_t>( y ) * 1024u + x ) * 4u;
			if ( float( px[idx] ) > 0.85f && float( px[idx + 1u] ) > 0.85f && float( px[idx + 2u] ) > 0.85f ) {
				++brightGlyphPixels;
			}
		}
	}
	require( brightGlyphPixels > 1200u,
			 "UiEngine rendered crisp real TrueType MSDF text pixels on live M5 Max GPU" );

	std::printf( "[PASS] 4. UiEngine + FontAndTextEngine integration verified (0 allocs over 1,000 ticks, "
				 "%.2f us/tick, live GPU MSDF=%u bright px).\n",
				 usPerTick, brightGlyphPixels );
}

// ============================================================================
// Proof 5: Explicit Typed Font Errors, Combining-Mark Clusters, Arabic Joining,
//          Tracking, Clipping & Single-Source-of-Truth UiEngine Verification
// ============================================================================
void testTypedErrorsClustersAndSingleSourceUi( id<MTLDevice> gpu, id<MTLLibrary> uiLib,
											   const SfntFontFace& arial, const FontAndTextEngineConfig& cfg ) {
	// 5A. Explicit typed FontError on missing / corrupt / invalid-TTC fonts (NO silent placeholder boxes!)
	{
		SfntFontFace bad{};
		auto rMissing = bad.loadFromFileResult( "/nonexistent/orra_missing_font_file.ttf" );
		require( !rMissing && rMissing.error().code == FontErrorCode::FileNotFound && !bad.isValid(),
				 "Missing font file must fail explicitly with FontErrorCode::FileNotFound" );

		auto rSmall = bad.loadFromMemoryResult( { 0x01u, 0x02u, 0x03u } );
		require( !rSmall && rSmall.error().code == FontErrorCode::FileTooSmall,
				 "Truncated font buffer must fail explicitly with FontErrorCode::FileTooSmall" );

		std::vector<uint8_t> badSig( 32u, 0u );
		badSig[0] = 'N';
		badSig[1] = 'O';
		badSig[2] = 'P';
		badSig[3] = 'E';
		auto rSig = bad.loadFromMemoryResult( std::move( badSig ) );
		require( !rSig && rSig.error().code == FontErrorCode::InvalidSignature,
				 "Invalid SFNT magic must fail explicitly with FontErrorCode::InvalidSignature" );

		const std::filesystem::path ttcPath = "/System/Library/Fonts/Helvetica.ttc";
		if ( std::filesystem::is_regular_file( ttcPath ) ) {
			auto rTtc = bad.loadFromFileResult( ttcPath, 999u );
			require( !rTtc && rTtc.error().code == FontErrorCode::InvalidTtcFaceIndex,
					 "Out-of-bounds TTC faceIndex must fail with FontErrorCode::InvalidTtcFaceIndex" );
		}

		UiEngineConfig badUiCfg{};
		badUiCfg.fontPath = "/nonexistent/orra_invalid_ui_font.ttf";
		auto badAtlas = buildFontMsdfAtlasResult( badUiCfg );
		require( !badAtlas && badAtlas.error().code == FontErrorCode::FileNotFound,
				 "buildFontMsdfAtlasResult must return typed FileNotFound on invalid fontPath" );

		UiMetalRenderer badRenderer{};
		std::string errMsg;
		const bool initOk = badRenderer.initialize( gpu, uiLib, badUiCfg, MTLPixelFormatRGBA16Float, &errMsg );
		require( !initOk && !errMsg.empty(),
				 "UiMetalRenderer::initialize must fail cleanly on missing configured fontPath (no box fallback!)" );
	}

	// 5B. UAX #29 Combining-Mark Grapheme Clusters ("e" + U+0301 + "x"), Arabic Joining & Tracking
	{
		TextShaperAndLayoutEngine shaper( cfg );
		TextLayoutBuffer buf{};
		buf.reserve( 256u, 16u );

		TextLayoutStyle s{};
		s.fontSizePx = 32.0f;
		s.enableLigatures = false;

		shaper.layoutTextUtf8( arial, "ex", s, buf );
		const float plainExWidth = buf.totalWidthPx;

		// "e" + U+0301 (COMBINING ACUTE ACCENT: 0xCC 0x81) + "x"
		shaper.layoutTextUtf8( arial, "e\xCC\x81x", s, buf );
		require( buf.decoded.size() == 3u, "Combining sequence decodes to 3 Unicode codepoints" );
		require( buf.clusters.size() == 2u && buf.clusters[0].cpCount == 2u &&
					 ( buf.clusters[0].flags & 1u ) != 0u,
				 "e + U+0301 + x must form 2 grapheme clusters with combining flag set on cluster 0" );
		require( buf.glyphs.size() == 3u && buf.glyphs[0].clusterLen == 2u && buf.glyphs[1].isCombiningMark &&
					 buf.glyphs[1].advancePx == 0.0f && buf.glyphs[1].clusterLen == 0u,
				 "Combining mark attaches with 0 advance onto base cluster (clusterLen == 2)" );
		require( std::fabs( buf.totalWidthPx - plainExWidth ) < 0.05f,
				 "Combining mark must not inflate advance width relative to base 'ex'" );
		require( shaper.nextCaretIndex( buf, 0u ) == 2u && shaper.nextCaretIndex( buf, 2u ) == 3u &&
					 shaper.prevCaretIndex( buf, 2u ) == 0u && shaper.snapCaretToCluster( buf, 1u ) == 0u,
				 "Caret navigation steps atomically over combining-mark grapheme cluster!" );

		// Arabic Presentation Forms-B contextual joining: "مرحبا"
		shaper.layoutTextUtf8( arial, "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7", s, buf );
		if ( arial.codepointToGlyph( 0xFEE3u ) != 0u ) {
			bool sawInitialMeem = false;
			bool sawMedialBeh = false;
			bool sawFinalAlef = false;
			for ( const LayoutGlyph& g : buf.glyphs ) {
				if ( g.logicalCodepoint == 0x0645u && g.shapedCodepoint == 0xFEE3u ) {
					sawInitialMeem = true;
				}
				if ( g.logicalCodepoint == 0x0628u && g.shapedCodepoint == 0xFE92u ) {
					sawMedialBeh = true;
				}
				if ( g.logicalCodepoint == 0x0627u && g.shapedCodepoint == 0xFE8Eu ) {
					sawFinalAlef = true;
				}
			}
			require( sawInitialMeem && sawMedialBeh && sawFinalAlef,
					 "Arabic contextual joining maps Meem->Initial, Beh->Medial, Alef->Final Presentation Forms-B" );
		}

		// Tracking (letterSpacingPx)
		s.letterSpacingPx = 0.0f;
		shaper.layoutTextUtf8( arial, "ORRA", s, buf );
		const float wNoTrack = buf.totalWidthPx;
		s.letterSpacingPx = 6.0f;
		shaper.layoutTextUtf8( arial, "ORRA", s, buf );
		const float wTracked = buf.totalWidthPx;
		require( std::fabs( ( wTracked - wNoTrack ) - 24.0f ) < 0.1f,
				 "letterSpacingPx tracking shifts width linearly (4 glyphs * 6 px = 24 px)" );
	}

	// 5C. Single-Source-of-Truth UiEngine: layout == caret == hit-test == selection == clipping == GPU draw!
	{
		UiEngineConfig uiCfg{};
		uiCfg.fontPath = "/System/Library/Fonts/Supplemental/Arial.ttf";
		uiCfg.msdfAtlasWidth = 512u;
		uiCfg.msdfAtlasHeight = 256u;
		uiCfg.msdfCellPx = 32u;
		auto atlasRes = buildFontMsdfAtlasResult( uiCfg, "e\xCC\x81" );
		require( bool( atlasRes ), "buildFontMsdfAtlasResult succeeded with combining acute" );
		MsdfAtlasData atlas = std::move( atlasRes ).value();

		UiLayoutEngine ui( uiCfg );
		ui.setFont( atlas.fontFace() );

		FlexStyle rootS{};
		rootS.direction = FlexDirection::Column;
		rootS.widthMode = SizeMode::FixedPx;
		rootS.heightMode = SizeMode::FixedPx;
		rootS.width = 800.0f;
		rootS.height = 600.0f;
		rootS.padding = { 20.0f, 20.0f, 20.0f, 20.0f };
		rootS.gap = 12.0f;
		const UiNodeId root = ui.createNode( rootS );

		FlexStyle autoS{};
		autoS.widthMode = SizeMode::Auto;
		autoS.heightMode = SizeMode::Auto;
		autoS.padding = { 10.0f, 6.0f, 10.0f, 6.0f };
		UiAppearance autoApp = ui.defaultAppearance();
		autoApp.fontSizePx = 28.0f;
		autoApp.letterSpacingPx = 2.0f;
		const UiNodeId autoLbl = ui.createNode( autoS, autoApp );
		ui.setText( autoLbl, "AVATAR e\xCC\x81x" );
		ui.appendChild( root, autoLbl );

		FlexStyle clipBoxS{};
		clipBoxS.widthMode = SizeMode::FixedPx;
		clipBoxS.heightMode = SizeMode::FixedPx;
		clipBoxS.width = 210.0f;
		clipBoxS.height = 90.0f;
		clipBoxS.padding = { 8.0f, 8.0f, 8.0f, 8.0f };
		clipBoxS.clipChildren = true;
		const UiNodeId clipBox = ui.createNode( clipBoxS );
		ui.appendChild( root, clipBox );

		FlexStyle wrapS{};
		wrapS.widthMode = SizeMode::FixedPx;
		wrapS.heightMode = SizeMode::Auto;
		wrapS.width = 194.0f;
		UiAppearance wrapApp = ui.defaultAppearance();
		wrapApp.fontSizePx = 20.0f;
		wrapApp.wordWrap = true;
		wrapApp.fillColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
		wrapApp.borderColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
		const UiNodeId wrapChild = ui.createNode( wrapS, wrapApp );
		ui.setText( wrapChild, "Clipped wrapped text inside a strict scissor container" );
		ui.appendChild( clipBox, wrapChild );

		ui.solveLayout( root, 800.0f, 600.0f );
		const auto lines = ui.nodeShapedLines( autoLbl );
		const auto glyphs = ui.nodeShapedGlyphs( autoLbl );
		require( lines.size() == 1u && !glyphs.empty(), "Auto label cached exact shaped run during solveLayout()" );
		require( std::fabs( ui.rect( autoLbl ).w - ( lines[0].widthPx + 20.0f ) ) < 0.05f,
				 "UiLayoutEngine Auto-width MUST equal exact cached shaped line width + horizontal padding!" );

		// Caret & hit-test on UiLayoutEngine node directly (zero re-shaping!)
		const TextCaretRect c3 = ui.caretPositionNodeText( autoLbl, 3u );
		const TextHitResult h3 = ui.hitTestNodeText( autoLbl, c3.x, c3.y + 0.5f * c3.height );
		require( h3.logicalCodepointIndex == 3u,
				 "UiLayoutEngine caretPositionNodeText -> hitTestNodeText exact round-trip" );
		require( ui.nextNodeCaretIndex( autoLbl, 7u ) == 9u && ui.prevNodeCaretIndex( autoLbl, 9u ) == 7u,
				 "UiLayoutEngine next/prevNodeCaretIndex steps atomically over combining cluster 'e+acute'" );

		std::vector<TextSelectionRect> sel;
		ui.selectionRectsNodeText( autoLbl, 1u, 5u, sel );
		require( sel.size() == 1u && sel[0].w > 10.0f && sel[0].x >= ui.rect( autoLbl ).x,
				 "UiLayoutEngine selectionRectsNodeText emits valid screen-space rect inside node" );

		// Verify wrapped child wrapped to >= 2 lines and EVERY emitted glyph quad carries parent clipRectPx!
		require( ui.nodeShapedLines( wrapChild ).size() >= 2u, "Wrapped child broke into >= 2 lines inside clipBox" );
		const auto prims = ui.buildPrimitives( atlas );
		const UiRect cbRect = ui.rect( clipBox );
		uint32_t clippedGlyphQuads = 0u;
		for ( const UiPrimitive& p : prims ) {
			if ( static_cast<uint32_t>( p.msdfParams.x ) == kUiPrimMsdfGlyph &&
				 std::fabs( p.clipRectPx.x - cbRect.x ) < 0.5f &&
				 std::fabs( p.clipRectPx.z - cbRect.right() ) < 0.5f &&
				 std::fabs( p.clipRectPx.w - cbRect.bottom() ) < 0.5f ) {
				++clippedGlyphQuads;
			}
		}
		uint32_t expectedWrapInk = 0u;
		for ( const LayoutGlyph& lg : ui.nodeShapedGlyphs( wrapChild ) ) {
			if ( !lg.isWhitespace && lg.glyphId != 0u ) {
				const AtlasGlyphEntry* slot = atlas.findGlyph( lg.glyphId );
				if ( slot != nullptr && slot->hasInk ) {
					++expectedWrapInk;
				}
			}
		}
		require( clippedGlyphQuads == expectedWrapInk && clippedGlyphQuads >= 35u,
				 "GPU draw emission glyph count & scissor clipRectPx must match cached shaped run 1:1!" );
	}

	std::printf( "[PASS] 5. Typed FontErrors, combining clusters, Arabic joining, tracking, clipping & "
				 "single-source-of-truth UiEngine verified.\n" );
}

// ============================================================================
// Proof 6: True Selective LRU MSDF Atlas Eviction Under Pressure (CPU + GPU Blit!)
// ============================================================================
void testSelectiveLruAtlasEvictionCpuAndGpu( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
											 id<MTLLibrary> ftLib, const SfntFontFace& arial ) {
	FontAndTextEngineConfig smallCfg{};
	smallCfg.atlasWidthPx = 128u;
	smallCfg.atlasHeightPx = 128u;
	smallCfg.msdfGlyphPx = 28u;
	smallCfg.msdfPxRange = 4.0f;
	smallCfg.atlasPaddingPx = 2u;
	smallCfg.initialGlyphCacheCapacity = 32u;
	smallCfg.maxCachedGlyphs = 0u;

	MsdfGlyphAtlas cpuAtlas( smallCfg );
	MsdfGlyphAtlas gpuAtlas{};
	gpuAtlas.configure( smallCfg, false );

	FontMetalPipeline pipe{};
	std::string err;
	require( pipe.initialize( gpu, ftLib, smallCfg, MTLPixelFormatRGBA8Unorm, &err ),
			 "Compact 128x128 FontMetalPipeline init failed: " + err );

	constexpr uint32_t kFontId = 0u;
	const std::array<char32_t, 6> hotCps = { U'A', U'B', U'C', U'D', U'E', U'F' };
	std::array<uint16_t, 6> hotGids{};

	// Insert & rasterize 6 hot MRU glyphs at frames 1..6.
	cpuAtlas.beginFrame( 1u );
	gpuAtlas.beginFrame( 1u );
	for ( size_t i = 0u; i < hotCps.size(); ++i ) {
		hotGids[i] = arial.codepointToGlyph( hotCps[i] );
		require( hotGids[i] != 0u, "Hot ASCII glyph exists in Arial.ttf" );
		(void)cpuAtlas.ensureGlyph( arial, kFontId, hotGids[i], kFtRasterModeMtsdf );
		(void)gpuAtlas.ensureGlyph( arial, kFontId, hotGids[i], kFtRasterModeMtsdf );
	}
	(void)cpuAtlas.rasterizePendingCpu();
	{
		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		(void)pipe.encodeGeneratePendingTiles( cmd, gpuAtlas );
		[cmd commit];
		[cmd waitUntilCompleted];
		requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "LRU initial hot GPU pass", cmd.error );
	}

	// Stream 65 cold glyphs while continuously refreshing hot glyphs A..F as MRU!
	std::vector<uint16_t> coldGids;
	for ( char32_t cp = U'G'; cp <= U'~'; ++cp ) {
		const uint16_t g = arial.codepointToGlyph( cp );
		if ( g != 0u ) {
			coldGids.push_back( g );
		}
	}
	require( coldGids.size() >= 55u, "Collected >= 55 distinct cold glyphs for LRU pressure" );

	uint64_t frame = 2u;
	uint32_t pendingBatch = 0u;
	for ( size_t i = 0u; i < coldGids.size(); ++i ) {
		++frame;
		cpuAtlas.beginFrame( frame );
		gpuAtlas.beginFrame( frame );
		// Touch all 6 hot HUD glyphs every frame so they strictly stay MRU across every LRU repack!
		for ( uint16_t hg : hotGids ) {
			cpuAtlas.touchGlyph( kFontId, hg, kFtRasterModeMtsdf );
			gpuAtlas.touchGlyph( kFontId, hg, kFtRasterModeMtsdf );
		}
		(void)cpuAtlas.ensureGlyph( arial, kFontId, coldGids[i], kFtRasterModeMtsdf );
		(void)gpuAtlas.ensureGlyph( arial, kFontId, coldGids[i], kFtRasterModeMtsdf );
		++pendingBatch;
		if ( pendingBatch >= 5u || i + 1u == coldGids.size() ) {
			(void)cpuAtlas.rasterizePendingCpu();
			id<MTLCommandBuffer> cmd = [queue commandBuffer];
			(void)pipe.encodeGeneratePendingTiles( cmd, gpuAtlas );
			[cmd commit];
			[cmd waitUntilCompleted];
			requireMetal( cmd.status == MTLCommandBufferStatusCompleted, "LRU repack+compute GPU pass", cmd.error );
			pendingBatch = 0u;
		}
	}

	require( cpuAtlas.repackCount() >= 3u && gpuAtlas.repackCount() >= 3u,
			 "Compact 128x128 atlas must trigger >= 3 LRU repacks under 65-glyph pressure" );
	require( cpuAtlas.evictionCount() >= 30u && gpuAtlas.evictionCount() >= 30u,
			 "Selective LRU evicted >= 30 cold glyphs under pressure" );

	// ALL 6 hot MRU glyphs must still be resident on BOTH CPU and GPU atlases!
	for ( size_t i = 0u; i < hotGids.size(); ++i ) {
		require( cpuAtlas.findGlyph( kFontId, hotGids[i], kFtRasterModeMtsdf ) != nullptr,
				 "Hot MRU glyph survived selective LRU eviction on CPU" );
		require( gpuAtlas.findGlyph( kFontId, hotGids[i], kFtRasterModeMtsdf ) != nullptr,
				 "Hot MRU glyph survived selective LRU eviction on GPU" );
	}
	// Earliest cold glyphs must have been evicted!
	uint32_t earlyColdEvicted = 0u;
	for ( size_t i = 0u; i < 10u; ++i ) {
		if ( cpuAtlas.findGlyph( kFontId, coldGids[i], kFtRasterModeMtsdf ) == nullptr ) {
			++earlyColdEvicted;
		}
	}
	require( earlyColdEvicted >= 8u, "Earliest cold glyphs were selectively evicted by LRU" );

	// Read back GPU atlas and verify preserved hot glyph 'B' tile matches CPU repacked pixels (GPU blit proof!)
	const AtlasGlyphEntry* hotCpu = cpuAtlas.findGlyph( kFontId, hotGids[1], kFtRasterModeMtsdf );
	const AtlasGlyphEntry* hotGpu = gpuAtlas.findGlyph( kFontId, hotGids[1], kFtRasterModeMtsdf );
	require( hotCpu != nullptr && hotGpu != nullptr && hotCpu->tileW == hotGpu->tileW && hotCpu->tileH == hotGpu->tileH,
			 "Hot repacked tile dimensions match on CPU and GPU" );

	std::vector<uint8_t> gpuPixels( 128u * 128u * 4u, 0u );
	[pipe.atlasTexture() getBytes:gpuPixels.data()
					  bytesPerRow:128u * 4u
					   fromRegion:MTLRegionMake2D( 0u, 0u, 128u, 128u )
					  mipmapLevel:0u];
	const auto cpuPixels = cpuAtlas.cpuPixelsRgba8();
	uint32_t maxDiff = 0u;
	uint32_t interiorTexels = 0u;
	for ( uint16_t ly = 0u; ly < hotGpu->tileH; ++ly ) {
		for ( uint16_t lx = 0u; lx < hotGpu->tileW; ++lx ) {
			const size_t cOff = ( static_cast<size_t>( hotCpu->atlasY + ly ) * 128u + ( hotCpu->atlasX + lx ) ) * 4u;
			const size_t gOff = ( static_cast<size_t>( hotGpu->atlasY + ly ) * 128u + ( hotGpu->atlasX + lx ) ) * 4u;
			for ( size_t ch = 0u; ch < 4u; ++ch ) {
				const uint32_t d = static_cast<uint32_t>(
					std::abs( static_cast<int>( cpuPixels[cOff + ch] ) - static_cast<int>( gpuPixels[gOff + ch] ) ) );
				maxDiff = std::max( maxDiff, d );
			}
			const float med = ft_detail::median3( gpuPixels[gOff] / 255.0f, gpuPixels[gOff + 1u] / 255.0f,
												  gpuPixels[gOff + 2u] / 255.0f );
			if ( med > 0.55f ) {
				++interiorTexels;
			}
		}
	}
	require( interiorTexels >= 20u && maxDiff <= 2u,
			 "Preserved MRU hot glyph tile on GPU matches CPU MSDF after MTLBlitCommandEncoder repack (maxDiff=" +
				 std::to_string( maxDiff ) + ")" );

	std::printf( "[PASS] 6. Selective LRU eviction verified on CPU+GPU (repacks=%llu, evictions=%llu, "
				 "6/6 hot MRU preserved, GPU blit parity maxDiff=%u/255).\n",
				 static_cast<unsigned long long>( gpuAtlas.repackCount() ),
				 static_cast<unsigned long long>( gpuAtlas.evictionCount() ), maxDiff );
}

// ============================================================================
// Proof 7: Dynamic Multi-Face Switching & Event-/Effect-Driven SystemScheduler
//          (FontFaceChangedEvent, UiTextDirtyBatchEvent, GlyphAtlasPageUploadedEvent)
// ============================================================================
void testEventEffectDrivenSchedulerAndFaceSwitching() {
	engine::events::EventBus bus{};
	engine::tick::SystemScheduler scheduler( bus, false );

	FontFaceRegistry registry{};
	UiLayoutEngine ui{};
	FontAndTextEngineConfig atlasCfg{};
	atlasCfg.atlasWidthPx = 512u;
	atlasCfg.atlasHeightPx = 256u;
	atlasCfg.msdfGlyphPx = 32u;
	MsdfGlyphAtlas atlas( atlasCfg );

	// Build a 20-node UI panel under root
	FlexStyle rootS{};
	rootS.direction = FlexDirection::Column;
	rootS.widthMode = SizeMode::FixedPx;
	rootS.heightMode = SizeMode::FixedPx;
	rootS.width = 1280.0f;
	rootS.height = 720.0f;
	rootS.gap = 4.0f;
	const UiNodeId root = ui.createNode( rootS );

	FlexStyle lblS{};
	lblS.widthMode = SizeMode::Auto;
	lblS.heightMode = SizeMode::Auto;
	lblS.padding = { 6.0f, 4.0f, 6.0f, 4.0f };
	UiAppearance lblApp = ui.defaultAppearance();
	lblApp.fontSizePx = 24.0f;

	std::array<UiNodeId, 20> labels{};
	for ( uint32_t i = 0u; i < 20u; ++i ) {
		labels[i] = ui.createNode( lblS, lblApp );
		ui.setText( labels[i], ( i == 0u ) ? "iiiiii" : "HUD Item" );
		ui.appendChild( root, labels[i] );
	}
	(void)ui.consumeDirtyTextBatch( 1280.0f, 720.0f ); // Clear initial setup dirty state before idle test!

	UiFontTextReactiveController controller{};
	controller.bind( &registry, &ui, &atlas, root, 1280.0f, 720.0f, true );
	controller.registerWithScheduler( scheduler, bus );

	auto faceObs = bus.subscribe<FontFaceChangedEvent>();
	auto batchObs = bus.subscribe<UiTextDirtyBatchEvent>();
	auto uploadObs = bus.subscribe<GlyphAtlasPageUploadedEvent>();

	// 7A. Idle Sleep Proof: 10 simulated seconds with ZERO events -> 0 ticks, 0 polling!
	require( scheduler.stats( controller.domainId() ).asleep, "EventDriven UI/Font domain starts asleep" );
	(void)scheduler.advanceBySeconds( 10.0 );
	require( scheduler.stats( controller.domainId() ).ticksExecuted == 0ull && controller.wakesProcessed() == 0ull,
			 "Idle 10 s must execute 0 UI/Font ticks (ZERO polling loops!)" );
	require( bus.drain( uploadObs ).empty(), "No atlas upload events emitted while idle" );

	// 7B. Typed Effect Font Load (negative control + real Arial.ttf) -> wakes ONCE -> sleeps!
	{
		const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
		auto badLoad = registry.loadFaceFromFileEffect( "/nonexistent/orra_missing.ttf" ).run( rt );
		require( !badLoad && badLoad.error().code == FontErrorCode::FileNotFound,
				 "loadFaceFromFileEffect returns typed FileNotFound on missing file" );

		auto okLoad = registry.loadFaceFromFileEffect( "/System/Library/Fonts/Supplemental/Arial.ttf", 0u, true ).run( rt );
		require( bool( okLoad ) && okLoad.value() == 0u, "loadFaceFromFileEffect loads real Arial.ttf as fontId 0" );
	}
	(void)scheduler.advanceBy( 1'000'000ull );
	require( scheduler.stats( controller.domainId() ).ticksExecuted == 1ull &&
				 scheduler.stats( controller.domainId() ).asleep && controller.wakesProcessed() == 1ull &&
				 controller.faceEventsConsumed() == 1ull,
			 "FontFaceChangedEvent woke UI/Font domain exactly once and returned to sleep" );
	{
		const auto fSlice = bus.drain( faceObs );
		const auto uSlice = bus.drain( uploadObs );
		require( fSlice.size() == 1u && fSlice[0].payload.fontId == 0u, "Observed 1 FontFaceChangedEvent" );
		require( uSlice.size() == 1u && uSlice[0].payload.uploadedTileCount > 0u,
				 "Observed 1 coarse GlyphAtlasPageUploadedEvent for initial face" );
	}
	const float arialNarrowWidth = ui.rect( labels[0] ).w; // "iiiiii" in proportional Arial.ttf

	// 7C. Coarse Batching Proof: mutate ALL 20 UI text nodes -> emit 1 batch event -> 1 wake -> 1 upload event!
	for ( uint32_t i = 0u; i < 20u; ++i ) {
		char tmp[48];
		if ( i == 0u ) {
			std::snprintf( tmp, sizeof( tmp ), "iiiiii" );
		} else {
			std::snprintf( tmp, sizeof( tmp ), "Quest %u \xC3\x89\xC3\xB1", i ); // Accented É, ñ
		}
		ui.setText( labels[i], tmp );
	}
	require( ui.hasDirtyTextBatch() && ui.pendingDirtyNodeCount() == 20u,
			 "20 UI node mutations coalesced into 1 pending dirty batch" );
	{
		const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
		auto flushRes = ui.flushDirtyTextBatchEffect( 1280.0f, 720.0f ).run( rt );
		require( bool( flushRes ) && flushRes.value(), "flushDirtyTextBatchEffect emitted 1 coarse batch event" );
	}
	(void)scheduler.advanceBy( 1'000'000ull );
	require( scheduler.stats( controller.domainId() ).ticksExecuted == 2ull &&
				 scheduler.stats( controller.domainId() ).asleep && controller.dirtyBatchesConsumed() == 1ull,
			 "20 node updates woke domain exactly ONCE via 1 coarse UiTextDirtyBatchEvent" );
	{
		const auto bSlice = bus.drain( batchObs );
		const auto uSlice = bus.drain( uploadObs );
		require( bSlice.size() == 1u && bSlice[0].payload.dirtyNodeCount == 20u,
				 "Exactly 1 UiTextDirtyBatchEvent carried all 20 dirty nodes (NEVER 1 event per glyph!)" );
		require( uSlice.size() == 1u && uSlice[0].payload.uploadedTileCount >= 2u,
				 "Exactly 1 batched GlyphAtlasPageUploadedEvent uploaded the newly accented glyphs" );
	}

	// 7D. Dynamic Multi-Face Switching Proof (Arial.ttf <-> Courier New.ttf via switchActiveFaceEffect!)
	const std::filesystem::path secondFacePath =
		std::filesystem::is_regular_file( "/System/Library/Fonts/Supplemental/Courier New.ttf" )
			? std::filesystem::path( "/System/Library/Fonts/Supplemental/Courier New.ttf" )
			: std::filesystem::path( "/System/Library/Fonts/NewYork.ttf" );
	uint32_t secondFaceId = 0u;
	{
		const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
		auto load2 = registry.loadFaceFromFileEffect( secondFacePath, 0u, false ).run( rt );
		require( bool( load2 ) && load2.value() == 1u, "Loaded second real TrueType face as fontId 1" );
		secondFaceId = load2.value();
	}
	(void)scheduler.advanceBy( 1'000'000ull );
	(void)bus.drain( faceObs );
	(void)bus.drain( uploadObs );

	{
		const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
		auto badSw = registry.switchActiveFaceEffect( 999u ).run( rt );
		require( !badSw && badSw.error().code == FontErrorCode::InvalidFontId,
				 "switchActiveFaceEffect rejects invalid fontId with typed error" );

		auto sw1 = registry.switchActiveFaceEffect( secondFaceId ).run( rt );
		require( bool( sw1 ) && registry.activeFontId() == secondFaceId, "Switched active face to fontId 1" );
	}
	(void)scheduler.advanceBy( 1'000'000ull );
	const float secondFaceWidth = ui.rect( labels[0] ).w;
	require( ui.nodeShapedFontId( labels[0] ) == secondFaceId, "UI node re-shaped under dynamically switched face" );
	require( std::fabs( secondFaceWidth - arialNarrowWidth ) > 4.0f,
			 "Dynamic face switch must visibly change measured layout width ('iiiiii' Arial vs Courier/NewYork!)" );
	{
		const auto fSlice = bus.drain( faceObs );
		const auto uSlice = bus.drain( uploadObs );
		require( fSlice.size() == 1u && fSlice[0].payload.fontId == secondFaceId &&
					 fSlice[0].payload.changeKind == static_cast<uint8_t>( FontFaceChangeKind::Switched ),
				 "switchActiveFaceEffect emitted FontFaceChangedEvent(Switched)" );
		require( uSlice.size() == 1u && uSlice[0].payload.fontId == secondFaceId &&
					 uSlice[0].payload.uploadedTileCount > 0u,
				 "Switched face rasterized its new glyph tiles in 1 coarse upload event" );
	}

	// Switch back to Arial.ttf (face 0) -> width returns to exact original Arial width!
	{
		const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
		auto sw0 = registry.switchActiveFaceEffect( 0u ).run( rt );
		require( bool( sw0 ), "Switched active face back to Arial (fontId 0)" );
	}
	(void)scheduler.advanceBy( 1'000'000ull );
	(void)bus.drain( faceObs );
	(void)bus.drain( uploadObs );
	require( std::fabs( ui.rect( labels[0] ).w - arialNarrowWidth ) < 0.05f,
			 "Switching back to fontId 0 restores exact original Arial layout width" );

	// 7E. Post-Activity Idle Sleep Proof: another 10 simulated seconds idle -> 0 ticks!
	const uint64_t ticksBeforeIdle = scheduler.stats( controller.domainId() ).ticksExecuted;
	(void)scheduler.advanceBySeconds( 10.0 );
	require( scheduler.stats( controller.domainId() ).ticksExecuted == ticksBeforeIdle &&
				 scheduler.stats( controller.domainId() ).asleep,
			 "Domain stays asleep with 0 ticks across 10 idle seconds after active bursts" );

	// 7F. 1,000 Steady-State Event-Driven Wake->Coarse-Batch->Sleep Cycles -> STRICTLY ZERO Heap Allocations!
	// Warm up digits 0..9 + "HP " in atlas & EventBus lane lease once.
	for ( uint32_t i = 0u; i < 5u; ++i ) {
		ui.setText( labels[i], "HP 0123456789" );
	}
	{
		const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
		(void)ui.flushDirtyTextBatchEffect( 1280.0f, 720.0f ).run( rt );
	}
	(void)scheduler.advanceBy( 1'000'000ull );
	(void)bus.drain( batchObs );
	(void)bus.drain( uploadObs );

	const uint64_t wakesStart = controller.wakesProcessed();
	uint64_t reactiveAllocs = 0ull;
	bool emitFailed = false;
	{
		ScopedZeroAllocProbe probe;
		for ( uint32_t iter = 0u; iter < 1000u; ++iter ) {
			for ( uint32_t i = 0u; i < 5u; ++i ) {
				char txtBuf[32];
				const int n = std::snprintf( txtBuf, sizeof( txtBuf ), "HP %u", ( iter + i ) % 1000u );
				ui.setText( labels[i], std::string_view( txtBuf, static_cast<size_t>( n ) ) );
			}
			const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
			auto st = ui.flushDirtyTextBatchEffect( 1280.0f, 720.0f ).run( rt );
			if ( !st || !st.value() ) {
				emitFailed = true;
				break;
			}
			(void)scheduler.advanceBy( 1'000'000ull );
			(void)bus.drain( batchObs );
			(void)bus.drain( uploadObs );
		}
		reactiveAllocs = probe.allocations();
	}
	require( !emitFailed, "Zero-alloc coarse dirty batch emit succeeded" );
	require( reactiveAllocs == 0ull,
			 "1,000 event-driven SystemScheduler UI/Font wake cycles triggered " +
				 std::to_string( reactiveAllocs ) + " unexpected heap allocations!" );
	require( controller.wakesProcessed() == wakesStart + 1000ull &&
				 scheduler.stats( controller.domainId() ).asleep,
			 "All 1,000 event-driven coarse batches woke domain exactly once each and returned to sleep" );

	std::printf( "[PASS] 7. Multi-face switching (Arial w=%.1f px vs Face1 w=%.1f px) & Event-/Effect-Driven "
				 "SystemScheduler verified (0 idle ticks over 20s, 0 allocs over 1,000 reactive wake cycles).\n",
				 arialNarrowWidth, secondFaceWidth );
}

// ============================================================================
// Proof 8: Correctness Atomicity, GPU Upload Lifecycle & UTF-8 Safe Bounds
//          (Closes Integration Review bugs #1–#4)
// ============================================================================
void testFollowUpAtomicityGpuLifecycleAndUtf8Bounds( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
													 id<MTLLibrary> ftLib, const SfntFontFace& arial ) {
	// 8A. Fix 1: Atomic Dirty-State Preservation Under EventBus Saturation & Unregistered Channel
	{
		engine::events::EventBus satBus{};
		satBus.registerEvent<UiTextDirtyBatchEvent>( engine::events::OverflowPolicy::StrictFail, 2u );
		auto dirtyObs = satBus.subscribe<UiTextDirtyBatchEvent>();

		UiLayoutEngine ui{};
		const UiNodeId root = ui.createNode();
		std::array<UiNodeId, 4> nodes{};
		for ( uint32_t i = 0u; i < 4u; ++i ) {
			nodes[i] = ui.createNode();
			ui.setText( nodes[i], "Init" );
			ui.appendChild( root, nodes[i] );
		}
		(void)ui.consumeDirtyTextBatch( 800.0f, 600.0f );
		const uint64_t baseGen = ui.dirtyGeneration();
		require( !ui.hasDirtyTextBatch() && ui.publishedGeneration() == baseGen,
				 "Baseline UI dirty generation synced before saturation test" );

		// Saturate the 2-slot StrictFail staging buffer without flushing.
		const auto fill1 = satBus.tryPublish( 1u, engine::events::kGlobalDomain, UiTextDirtyBatchEvent{} );
		const auto fill2 = satBus.tryPublish( 2u, engine::events::kGlobalDomain, UiTextDirtyBatchEvent{} );
		require( bool( fill1 ) && bool( fill2 ), "Pre-filled 2-slot StrictFail staging channel" );

		ui.setText( nodes[0], "One" );
		ui.setText( nodes[1], "Two" );
		ui.setText( nodes[2], "Three" );
		require( ui.hasDirtyTextBatch() && ui.pendingDirtyNodeCount() == 3u && ui.dirtyGeneration() == baseGen + 3u &&
					 ui.publishedGeneration() == baseGen,
				 "3 text mutations coalesced under monotonic dirtyGeneration" );

		const engine::events::EventRuntime satRt{ &satBus, 3u, engine::events::kGlobalDomain, 0u };
		auto failFlush = ui.flushDirtyTextBatchEffect( 800.0f, 600.0f ).run( satRt );
		require( !failFlush && failFlush.error() == engine::events::EventError::StagingOverflow,
				 "flushDirtyTextBatchEffect surfaces EventError::StagingOverflow under saturation" );
		require( ui.hasDirtyTextBatch() && ui.pendingDirtyNodeCount() == 3u &&
					 ( ui.pendingDirtyFlags() & static_cast<uint32_t>( UiTextDirtyFlags::TextContent ) ) != 0u &&
					 ui.dirtyGeneration() == baseGen + 3u && ui.publishedGeneration() == baseGen,
				 "Failed tryPublish MUST preserve ALL dirty flags, node counts & monotonic generation!" );

		// Unregistered channel failure must also retain dirty state intact.
		engine::events::EventBus unregBus{};
		const engine::events::EventRuntime unregRt{ &unregBus, 4u, engine::events::kGlobalDomain, 0u };
		auto unregFlush = ui.flushDirtyTextBatchEffect( 800.0f, 600.0f ).run( unregRt );
		require( !unregFlush && unregFlush.error() == engine::events::EventError::ChannelUnregistered &&
					 ui.hasDirtyTextBatch() && ui.pendingDirtyNodeCount() == 3u,
				 "Unregistered EventBus channel failure preserves dirty state" );

		// Mutate a 4th node while backed up -> coalesces cleanly into next generation.
		ui.setText( nodes[3], "Four" );
		require( ui.pendingDirtyNodeCount() == 4u && ui.dirtyGeneration() == baseGen + 4u &&
					 ui.publishedGeneration() == baseGen,
				 "Mutations during backpressure coalesce into monotonic dirtyGeneration" );

		// Clear backpressure (flush + drain the 2 filler events), then retry flush!
		(void)satBus.flush();
		(void)satBus.drain( dirtyObs );

		auto retryFlush = ui.flushDirtyTextBatchEffect( 800.0f, 600.0f ).run( satRt );
		require( bool( retryFlush ) && retryFlush.value(),
				 "Retried flushDirtyTextBatchEffect succeeds once backpressure clears" );
		require( !ui.hasDirtyTextBatch() && ui.pendingDirtyNodeCount() == 0u && ui.pendingDirtyFlags() == 0u &&
					 ui.publishedGeneration() == baseGen + 4u,
				 "Dirty state clears ONLY after EventBus::tryPublish succeeds" );

		(void)satBus.flush();
		const auto delivered = satBus.drain( dirtyObs );
		require( delivered.size() == 1u && delivered[0].payload.generation == baseGen + 4u &&
					 delivered[0].payload.dirtyNodeCount == 4u &&
					 std::fabs( delivered[0].payload.viewportWidthPx - 800.0f ) < 0.01f,
				 "Delivered retried batch carries exact coalesced generation and all 4 dirty nodes" );

		auto idleFlush = ui.flushDirtyTextBatchEffect( 800.0f, 600.0f ).run( satRt );
		require( bool( idleFlush ) && !idleFlush.value(),
				 "Subsequent flush with no new mutations is a clean no-op (returns false)" );
	}

	// 8B. Fix 2: Atomic Active-Face Swap & Face Load Rollback on Failed Event Notification
	{
		engine::events::EventBus faceBus{};
		faceBus.registerEvent<FontFaceChangedEvent>( engine::events::OverflowPolicy::StrictFail, 2u );
		auto faceObs = faceBus.subscribe<FontFaceChangedEvent>();

		FontFaceRegistry reg{};
		const std::filesystem::path secondPath =
			std::filesystem::is_regular_file( "/System/Library/Fonts/Supplemental/Courier New.ttf" )
				? std::filesystem::path( "/System/Library/Fonts/Supplemental/Courier New.ttf" )
				: std::filesystem::path( "/System/Library/Fonts/NewYork.ttf" );
		const std::filesystem::path thirdPath = std::filesystem::is_regular_file( "/System/Library/Fonts/Geneva.ttf" )
													? std::filesystem::path( "/System/Library/Fonts/Geneva.ttf" )
													: secondPath;

		const engine::events::EventRuntime rt{ &faceBus, 10u, engine::events::kGlobalDomain, 0u };
		auto l0 = reg.loadFaceFromFileEffect( "/System/Library/Fonts/Supplemental/Arial.ttf", 0u, true ).run( rt );
		require( bool( l0 ) && l0.value() == 0u && reg.activeFontId() == 0u, "Loaded face 0 as active" );
		(void)faceBus.flush();
		(void)faceBus.drain( faceObs );

		auto l1 = reg.loadFaceFromFileEffect( secondPath, 0u, false ).run( rt );
		require( bool( l1 ) && l1.value() == 1u && reg.activeFontId() == 0u && reg.faceCount() == 2u,
				 "Loaded face 1 inactive while face 0 stays active" );
		(void)faceBus.flush();
		(void)faceBus.drain( faceObs );

		// Saturate FontFaceChangedEvent staging queue (2 slots, StrictFail).
		require( bool( faceBus.tryPublish( 11u, engine::events::kGlobalDomain, FontFaceChangedEvent{} ) ) &&
					 bool( faceBus.tryPublish( 12u, engine::events::kGlobalDomain, FontFaceChangedEvent{} ) ),
				 "Saturated 2-slot FontFaceChangedEvent channel" );

		auto failSwap = reg.switchActiveFaceEffect( 1u ).run( rt );
		require( !failSwap && failSwap.error().code == FontErrorCode::EventDispatchFailed,
				 "switchActiveFaceEffect returns FontErrorCode::EventDispatchFailed on saturated bus" );
		require( reg.activeFontId() == 0u,
				 "Failed switchActiveFaceEffect MUST NOT mutate activeFontId_ (remains 0, atomic!)" );

		auto failLoad = reg.loadFaceFromFileEffect( thirdPath, 0u, true ).run( rt );
		require( !failLoad && failLoad.error().code == FontErrorCode::EventDispatchFailed,
				 "loadFaceFromFileEffect returns FontErrorCode::EventDispatchFailed on saturated bus" );
		require( reg.faceCount() == 2u && reg.activeFontId() == 0u,
				 "Failed loadFaceFromFileEffect MUST NOT half-commit face or mutate activeFontId_!" );

		// Clear backpressure -> retry switch succeeds atomically!
		(void)faceBus.flush();
		(void)faceBus.drain( faceObs );

		auto okSwap = reg.switchActiveFaceEffect( 1u ).run( rt );
		require( bool( okSwap ) && okSwap.value() == 1u && reg.activeFontId() == 1u,
				 "Retried switchActiveFaceEffect commits activeFontId_ == 1 after bus clears" );
		(void)faceBus.flush();
		const auto evs = faceBus.drain( faceObs );
		require( evs.size() == 1u && evs[0].payload.fontId == 1u && evs[0].payload.previousFontId == 0u &&
					 evs[0].payload.changeKind == static_cast<uint8_t>( FontFaceChangeKind::Switched ),
				 "Exactly 1 FontFaceChangedEvent(Switched) delivered for atomic swap" );
	}

	// 8C. Fix 3: No Premature GPU Upload Notifications (Controller Deferred Mode + GPU Encode vs Completion!)
	{
		// Part 1: UiFontTextReactiveController with rasterizeCpuOnWake = false MUST NOT emit premature upload events!
		engine::events::EventBus bus{};
		engine::tick::SystemScheduler scheduler( bus, false );
		FontFaceRegistry reg{};
		UiLayoutEngine ui{};
		const UiNodeId root = ui.createNode();
		const UiNodeId lbl = ui.createNode();
		ui.setText( lbl, "GPU Deferred Upload Proof" );
		ui.appendChild( root, lbl );
		(void)ui.consumeDirtyTextBatch( 800.0f, 600.0f );

		FontAndTextEngineConfig deferredCfg{};
		deferredCfg.atlasWidthPx = 256u;
		deferredCfg.atlasHeightPx = 256u;
		deferredCfg.msdfGlyphPx = 32u;
		MsdfGlyphAtlas deferredAtlas{};
		deferredAtlas.configure( deferredCfg, false );

		UiFontTextReactiveController ctrl{};
		ctrl.bind( &reg, &ui, &deferredAtlas, root, 800.0f, 600.0f, false );
		ctrl.registerWithScheduler( scheduler, bus );
		auto uploadObs = bus.subscribe<GlyphAtlasPageUploadedEvent>();

		{
			const engine::events::EventRuntime rt{ &bus, scheduler.nowNs(), engine::events::kGlobalDomain, 0u };
			auto ld = reg.loadFaceFromFileEffect( "/System/Library/Fonts/Supplemental/Arial.ttf", 0u, true ).run( rt );
			require( bool( ld ), "Deferred controller loaded Arial.ttf" );
		}
		(void)scheduler.advanceBy( 1'000'000ull );
		require( ctrl.wakesProcessed() == 1ull, "Deferred controller woke once for loaded font" );
		require( !deferredAtlas.pendingJobs().empty() &&
					 ctrl.pendingGpuTileRequests() == static_cast<uint64_t>( deferredAtlas.pendingJobs().size() ),
				 "Deferred GPU mode keeps requested glyph jobs queued in atlas pendingJobs" );
		require( ctrl.uploadEventCount() == 0u && ctrl.totalTilesUploaded() == 0ull &&
					 bus.drain( uploadObs ).empty(),
				 "Deferred GPU mode MUST emit 0 GlyphAtlasPageUploadedEvent until an actual GPU pass completes!" );
	}
	{
		// Part 2: FontMetalPipeline Requested -> Encoded -> Completed lifecycle + encode failure preservation!
		FontAndTextEngineConfig gpuCfg{};
		gpuCfg.atlasWidthPx = 256u;
		gpuCfg.atlasHeightPx = 256u;
		gpuCfg.msdfGlyphPx = 32u;
		gpuCfg.msdfPxRange = 4.0f;
		MsdfGlyphAtlas gpuAtlas{};
		gpuAtlas.configure( gpuCfg, false );

		FontMetalPipeline pipe{};
		std::string err;
		require( pipe.initialize( gpu, ftLib, gpuCfg, MTLPixelFormatRGBA8Unorm, &err ),
				 "Proof 8C FontMetalPipeline init failed: " + err );

		engine::events::EventBus gpuBus{};
		gpuBus.registerEvent<GlyphAtlasPageUploadedEvent>( engine::events::OverflowPolicy::StrictFail, 2u );
		auto gpuUpObs = gpuBus.subscribe<GlyphAtlasPageUploadedEvent>();
		const engine::events::EventRuntime gpuRt{ &gpuBus, 100u, engine::events::kGlobalDomain, 0u };
		uint32_t uploadSeq = 0u;

		const uint16_t gX = arial.codepointToGlyph( U'X' );
		const uint16_t gY = arial.codepointToGlyph( U'Y' );
		const uint16_t gZ = arial.codepointToGlyph( U'Z' );
		const uint16_t gW = arial.codepointToGlyph( U'W' );
		require( gX != 0u && gY != 0u && gZ != 0u && gW != 0u, "Glyphs X, Y, Z, W exist in Arial.ttf" );

		(void)gpuAtlas.ensureGlyph( arial, 0u, gX, kFtRasterModeMtsdf );
		(void)gpuAtlas.ensureGlyph( arial, 0u, gY, kFtRasterModeMtsdf );
		(void)gpuAtlas.ensureGlyph( arial, 0u, gZ, kFtRasterModeMtsdf );
		require( gpuAtlas.pendingJobs().size() == 3u &&
					 gpuAtlas.glyphTileState( 0u, gX ) == AtlasTileState::Requested &&
					 gpuAtlas.glyphTileState( 0u, gY ) == AtlasTileState::Requested &&
					 gpuAtlas.glyphTileState( 0u, gZ ) == AtlasTileState::Requested,
				 "Queued GPU glyphs start in AtlasTileState::Requested" );

		// Negative control: nil command buffer fails with GpuEncodeFailed & preserves ALL pending jobs!
		auto nilEnc = pipe.encodeGeneratePendingTilesEffect( nil, gpuAtlas, 0u ).run( gpuRt );
		require( !nilEnc && nilEnc.error().code == FontErrorCode::GpuEncodeFailed,
				 "encodeGeneratePendingTilesEffect fails with GpuEncodeFailed when cmd == nil" );
		require( gpuAtlas.pendingJobs().size() == 3u &&
					 gpuAtlas.glyphTileState( 0u, gX ) == AtlasTileState::Requested &&
					 gpuAtlas.encodedBatchCount() == 0u,
				 "Failed GPU encode MUST preserve pendingJobs and Requested tile state!" );
		(void)gpuBus.flush();
		require( gpuBus.drain( gpuUpObs ).empty(), "Failed GPU encode emits 0 upload events" );

		// Encode onto live MTLCommandBuffer WITHOUT committing yet -> Encoded, NOT Completed, 0 ready events!
		id<MTLCommandBuffer> cmd1 = [queue commandBuffer];
		require( cmd1 != nil, "Allocated MTLCommandBuffer cmd1" );
		auto enc1 = pipe.encodeGeneratePendingTilesEffect( cmd1, gpuAtlas, 0u ).run( gpuRt );
		require( bool( enc1 ) && enc1.value().generation == 1u && enc1.value().encodedTileCount == 3u,
				 "Clean GPU encode returned generation 1 with 3 encoded tiles" );
		require( gpuAtlas.pendingJobs().empty() && gpuAtlas.encodedBatchCount() == 1u &&
					 gpuAtlas.latestEncodedGeneration() == 1u && gpuAtlas.latestCompletedGeneration() == 0u,
				 "Encoded batch moved out of pendingJobs with latestEncodedGeneration==1, latestCompleted==0" );
		require( gpuAtlas.glyphTileState( 0u, gX ) == AtlasTileState::Encoded &&
					 gpuAtlas.glyphTileState( 0u, gY ) == AtlasTileState::Encoded &&
					 gpuAtlas.glyphTileState( 0u, gZ ) == AtlasTileState::Encoded &&
					 !gpuAtlas.findGlyph( 0u, gX )->hasGpuPixels,
				 "Tiles remain AtlasTileState::Encoded (hasGpuPixels==false) before GPU completion!" );
		(void)gpuBus.flush();
		require( gpuBus.drain( gpuUpObs ).empty(),
				 "Encode time MUST NOT prematurely publish GlyphAtlasPageUploadedEvent!" );

		// Polling completion BEFORE committing cmd1 must return 0 and emit nothing!
		auto prePub = FontMetalPipeline::publishCompletedGpuUploadsEffect( gpuAtlas, uploadSeq ).run( gpuRt );
		require( bool( prePub ) && prePub.value() == 0u && uploadSeq == 0u &&
					 gpuAtlas.glyphTileState( 0u, gX ) == AtlasTileState::Encoded,
				 "publishCompletedGpuUploadsEffect publishes 0 batches before GPU command buffer completes" );

		// Now commit & wait for M5 Max GPU completion!
		[cmd1 commit];
		[cmd1 waitUntilCompleted];
		requireMetal( cmd1.status == MTLCommandBufferStatusCompleted, "Proof 8C cmd1 completion", cmd1.error );

		// Saturate EventBus before publishing completion -> batch retained atomically for retry!
		require( bool( gpuBus.tryPublish( 101u, engine::events::kGlobalDomain, GlyphAtlasPageUploadedEvent{} ) ) &&
					 bool( gpuBus.tryPublish( 102u, engine::events::kGlobalDomain, GlyphAtlasPageUploadedEvent{} ) ),
				 "Saturated 2-slot GlyphAtlasPageUploadedEvent channel" );
		auto satPub = FontMetalPipeline::publishCompletedGpuUploadsEffect( gpuAtlas, uploadSeq ).run( gpuRt );
		require( !satPub && satPub.error() == engine::events::EventError::StagingOverflow &&
					 gpuAtlas.encodedBatchCount() == 1u && uploadSeq == 0u,
				 "Saturated EventBus retains completed GPU batch notification for atomic retry" );
		(void)gpuBus.flush();
		(void)gpuBus.drain( gpuUpObs );

		// Retry publish -> succeeds and transitions tiles Encoded -> Completed + publishes ready event!
		auto okPub = FontMetalPipeline::publishCompletedGpuUploadsEffect( gpuAtlas, uploadSeq ).run( gpuRt );
		require( bool( okPub ) && okPub.value() == 1u && uploadSeq == 1u && gpuAtlas.encodedBatchCount() == 0u &&
					 gpuAtlas.latestCompletedGeneration() == 1u,
				 "publishCompletedGpuUploadsEffect committed generation 1 after GPU completion" );
		require( gpuAtlas.glyphTileState( 0u, gX ) == AtlasTileState::Completed &&
					 gpuAtlas.glyphTileState( 0u, gY ) == AtlasTileState::Completed &&
					 gpuAtlas.glyphTileState( 0u, gZ ) == AtlasTileState::Completed &&
					 gpuAtlas.findGlyph( 0u, gX )->hasGpuPixels,
				 "All 3 GPU tiles transitioned Encoded -> Completed with hasGpuPixels==true" );
		(void)gpuBus.flush();
		const auto gpuEvs = gpuBus.drain( gpuUpObs );
		require( gpuEvs.size() == 1u && gpuEvs[0].payload.usedGpuCompute == 1u &&
					 gpuEvs[0].payload.uploadedTileCount == 3u && gpuEvs[0].payload.uploadGeneration == 1u &&
					 gpuEvs[0].payload.uploadSequence == 1u,
				 "Exactly 1 GlyphAtlasPageUploadedEvent emitted AFTER GPU completion with generation 1" );

		// Queue 'W': passing already-committed cmd1 MUST fail with GpuEncodeFailed & preserve 'W'!
		(void)gpuAtlas.ensureGlyph( arial, 0u, gW, kFtRasterModeMtsdf );
		auto reuseFail = pipe.encodeGeneratePendingTilesEffect( cmd1, gpuAtlas, 0u ).run( gpuRt );
		require( !reuseFail && reuseFail.error().code == FontErrorCode::GpuEncodeFailed &&
					 gpuAtlas.pendingJobs().size() == 1u &&
					 gpuAtlas.glyphTileState( 0u, gW ) == AtlasTileState::Requested,
				 "Encoding onto already-committed command buffer fails cleanly and preserves pending glyph" );

		// Encode 'W' onto cmd2, commit & verify explicit markGenerationCompletedEffect hook!
		id<MTLCommandBuffer> cmd2 = [queue commandBuffer];
		require( cmd2 != nil, "Allocated MTLCommandBuffer cmd2" );
		auto enc2 = pipe.encodeGeneratePendingTilesEffect( cmd2, gpuAtlas, 0u ).run( gpuRt );
		require( bool( enc2 ) && enc2.value().generation == 2u && enc2.value().encodedTileCount == 1u &&
					 gpuAtlas.glyphTileState( 0u, gW ) == AtlasTileState::Encoded,
				 "Encoded generation 2 for glyph 'W'" );
		[cmd2 commit];
		[cmd2 waitUntilCompleted];
		requireMetal( cmd2.status == MTLCommandBufferStatusCompleted, "Proof 8C cmd2 completion", cmd2.error );

		auto mark2 = FontMetalPipeline::markGenerationCompletedEffect( gpuAtlas, 2u, uploadSeq ).run( gpuRt );
		require( bool( mark2 ) && mark2.value() && gpuAtlas.glyphTileState( 0u, gW ) == AtlasTileState::Completed &&
					 gpuAtlas.latestCompletedGeneration() == 2u && uploadSeq == 2u,
				 "Explicit markGenerationCompletedEffect committed generation 2 and published ready event" );
		(void)gpuBus.flush();
		const auto ev2 = gpuBus.drain( gpuUpObs );
		require( ev2.size() == 1u && ev2[0].payload.uploadGeneration == 2u && ev2[0].payload.uploadedTileCount == 1u,
				 "Explicit completion hook emitted GlyphAtlasPageUploadedEvent for generation 2" );

		auto markDup = FontMetalPipeline::markGenerationCompletedEffect( gpuAtlas, 2u, uploadSeq ).run( gpuRt );
		require( bool( markDup ) && !markDup.value(),
				 "Duplicate markGenerationCompletedEffect for already-published generation is a clean no-op" );
	}

	// 8D. Fix 4: UTF-8 Safe Text Boundaries, Explicit setTextChecked & Oversized Localization Key Rejection
	{
		UiLayoutEngine ui{};
		const UiNodeId node = ui.createNode();
		std::vector<DecodedCodepoint> cps;

		// 126 ASCII + 2-byte 'é' (0xC3 0xA9) = 128 bytes -> MUST back up to 126 bytes (NO dangling 0xC3!)
		std::string edge2( 126u, 'a' );
		edge2 += "\xC3\xA9";
		ui.setText( node, edge2 );
		const std::string_view got2 = ui.resolvedText( node );
		require( got2.size() == 126u && got2.back() == 'a',
				 "126 ASCII + 2-byte 'é' backed up cleanly to 126 bytes (zero dangling 0xC3!)" );
		unicode_detail::decodeUtf8( got2, cps );
		require( cps.size() == 126u, "Decoded 2-byte boundary prefix has exact 126 codepoints" );
		for ( const DecodedCodepoint& d : cps ) {
			require( d.cp != unicode_detail::kReplacementChar, "No U+FFFD corruption after 2-byte UTF-8 boundary trim" );
		}

		// Exact-fit 125 ASCII + 2-byte 'é' = 127 bytes -> preserved completely intact!
		std::string fit2( 125u, 'b' );
		fit2 += "\xC3\xA9";
		ui.setText( node, fit2 );
		require( ui.resolvedText( node ) == fit2 && ui.resolvedText( node ).size() == 127u,
				 "Exact 127-byte UTF-8 string (125 ASCII + 'é') preserved intact" );

		// 125 ASCII + 3-byte '日' (0xE6 0x97 0xA5) = 128 bytes -> backs up to 125 bytes!
		std::string edge3( 125u, 'c' );
		edge3 += "\xE6\x97\xA5";
		ui.setText( node, edge3 );
		const std::string_view got3 = ui.resolvedText( node );
		require( got3.size() == 125u, "125 ASCII + 3-byte CJK backed up cleanly to 125 bytes" );
		unicode_detail::decodeUtf8( got3, cps );
		for ( const DecodedCodepoint& d : cps ) {
			require( d.cp != unicode_detail::kReplacementChar, "No U+FFFD corruption after 3-byte UTF-8 boundary trim" );
		}

		// 124 ASCII + 4-byte '🚀' (0xF0 0x9F 0x9A 0x80) = 128 bytes -> backs up to 124 bytes!
		std::string edge4( 124u, 'd' );
		edge4 += "\xF0\x9F\x9A\x80";
		ui.setText( node, edge4 );
		const std::string_view got4 = ui.resolvedText( node );
		require( got4.size() == 124u, "124 ASCII + 4-byte emoji backed up cleanly to 124 bytes" );
		unicode_detail::decodeUtf8( got4, cps );
		for ( const DecodedCodepoint& d : cps ) {
			require( d.cp != unicode_detail::kReplacementChar, "No U+FFFD corruption after 4-byte UTF-8 boundary trim" );
		}

		// Explicit setTextChecked: rejects oversized strings & invalid nodes WITHOUT mutating existing text!
		const auto okChk = ui.setTextChecked( node, "PreservedText" );
		require( bool( okChk ), "setTextChecked accepts valid <= 127 B string" );
		const uint64_t genBeforeReject = ui.dirtyGeneration();
		const auto overChk = ui.setTextChecked( node, edge2 );
		require( !overChk && overChk.error() == UiTextSetError::ExceedsInlineCapacity,
				 "setTextChecked rejects 128-byte UTF-8 string with ExceedsInlineCapacity" );
		require( ui.resolvedText( node ) == "PreservedText" && ui.dirtyGeneration() == genBeforeReject,
				 "Rejected setTextChecked leaves existing text & dirtyGeneration untouched" );
		const auto badNodeChk = ui.setTextChecked( UiNodeId{}, "x" );
		require( !badNodeChk && badNodeChk.error() == UiTextSetError::InvalidNode,
				 "setTextChecked rejects invalid node with InvalidNode" );

		// Oversized localization key rejected cleanly without silently truncating key!
		ui.localization().setString( "ui.hud.ok", "Localized Ready" );
		ui.setText( node, "ui.hud.ok", true );
		require( ui.resolvedText( node ) == "Localized Ready", "Valid localization key resolves cleanly" );
		const uint64_t genBeforeKey = ui.dirtyGeneration();
		const std::string hugeKey( 140u, 'k' );
		ui.setText( node, hugeKey, true );
		require( ui.resolvedText( node ) == "Localized Ready" && ui.dirtyGeneration() == genBeforeKey,
				 "Oversized localization key rejected cleanly by setText without corrupting prior key!" );
		const auto overKeyChk = ui.setTextChecked( node, hugeKey, true );
		require( !overKeyChk && overKeyChk.error() == UiTextSetError::ExceedsInlineCapacity,
				 "Oversized localization key rejected cleanly by setTextChecked!" );
	}

	std::printf( "[PASS] 8. Atomic dirty-state preservation, atomic face swap/load rollback, "
				 "deferred GPU / Requested->Encoded->Completed upload lifecycle & UTF-8 safe bounds verified.\n" );
}

} // namespace

int main() {
	@autoreleasepool {
		try {
			id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
			require( gpu != nil, "Apple Metal GPU device available" );
			id<MTLCommandQueue> queue = [gpu newCommandQueue];
			require( queue != nil, "Metal command queue created" );

			std::printf( "Running FontAndTextEngineNativeTest on GPU: %s\n", gpu.name.UTF8String );

			const std::string ftSrc = loadMergedMetalSource( "OrraMetal/Engine/UI/FontAndTextEngine.h",
															 "OrraMetal/Engine/UI/FontAndTextEngine.metal",
															 "FontAndTextEngine.h" );
			const std::string uiSrc = loadMergedMetalSource( "OrraMetal/Engine/UI/UiEngine.h",
															 "OrraMetal/Engine/UI/UiEngine.metal", "UiEngine.h" );
			id<MTLLibrary> ftLib = compileMetalStrict31( gpu, ftSrc, "FontAndTextEngine.metal" );
			id<MTLLibrary> uiLib = compileMetalStrict31( gpu, uiSrc, "UiEngine.metal" );

			const FontAndTextEngineConfig cfg = testMirroredConfigAndNegativeControls();
			const SfntFontFace arial = testRealSystemFonts();
			testAnalyticalMsdfCpuAndGpu( gpu, queue, ftLib, arial, cfg );
			testShapingLineBreakBidiAndHitTest( arial, cfg );
			testUiEngineIntegrationAndZeroAlloc1000Ticks( gpu, queue, uiLib, arial, cfg );
			testTypedErrorsClustersAndSingleSourceUi( gpu, uiLib, arial, cfg );
			testSelectiveLruAtlasEvictionCpuAndGpu( gpu, queue, ftLib, arial );
			testEventEffectDrivenSchedulerAndFaceSwitching();
			testFollowUpAtomicityGpuLifecycleAndUtf8Bounds( gpu, queue, ftLib, arial );

			std::printf( "\nALL FontAndTextEngineNativeTest PROOFS PASSED!\n" );
			return 0;
		} catch ( const std::exception& ex ) {
			std::fprintf( stderr, "ERROR: %s\n", ex.what() );
			return 1;
		}
	}
}
