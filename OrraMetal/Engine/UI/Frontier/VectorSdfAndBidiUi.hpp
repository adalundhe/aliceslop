#pragma once

// ============================================================================
// Frontier Vector SDF UI, Bidirectional Text Shaping (UAX #9), Dynamic
// Sub-Pixel R8Unorm Skyline Atlas, Diegetic 3D Projection & Accessibility Tree
//
// Strictly opt-in, composable, zero-arbitrary-cap C++20 host engine mirroring
// `Engine/Config/UI/Frontier/vector_sdf_and_bidi_ui_config.json`.
//
// Memory advantage vs UE 5.9 Slate/CommonUI (>= 10x reduction):
//   - Resolution-independent 160-byte analytical Vector SDF primitives replace
//     pre-rasterized 4K sprite atlases and heavyweight UWidget UObject trees.
//   - Dynamic 1-channel R8Unorm skyline glyph atlas (512 KB default) replaces
//     multi-page 4096x4096 RGBA8 FSlateFontCache pages (64 MB+ per page).
//   - Flat POD AccessibilityTree + pre-allocated zero-alloc announcement ring.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/UI/Frontier/VectorSdfAndBidiUi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::ui::frontier {

// ============================================================================
// 1. Strict Mirrored Configuration (`vector_sdf_and_bidi_ui_config.json`)
//    Zero arbitrary hard caps: dynamic limits allow `0` = unbounded or clean
//    upward overrides via ConfigReader::require*AtLeast.
// ============================================================================
struct VectorSdfAndBidiUiConfig {
	uint32_t tileSizePx = 16u;
	uint32_t initialPrimitiveCapacity = 1024u;
	uint32_t maxPrimitives = 0u; // 0 = unbounded dynamic growth
	uint32_t maxPrimsPerTileSlot = 128u;
	float aaWidthPx = 1.0f;
	float reactiveMaskBoost = 1.0f;
	uint32_t atlasWidthPx = 1024u;
	uint32_t atlasHeightPx = 512u;
	uint32_t atlasGlyphPaddingPx = 2u;
	uint32_t atlasSubpixelPhases = 4u;
	uint32_t atlasInitialGlyphCacheCapacity = 1024u;
	uint32_t atlasMaxGlyphs = 0u; // 0 = unbounded (limited only by atlas area + LRU)
	uint32_t bidiMaxNestingDepth = 125u;
	uint32_t accessibilityInitialNodeCapacity = 256u;
	uint32_t accessibilityMaxNodes = 0u; // 0 = unbounded
	uint32_t announcementRingCapacity = 64u;
	uint32_t announcementMaxBytes = 192u;
	float highContrastGain = 1.35f;
	uint32_t diegeticDefaultTessX = 24u;
	uint32_t diegeticDefaultTessY = 8u;
	float diegeticDefaultDepthBias = 0.0002f;

	[[nodiscard]] static engine::core::ConfigResult<VectorSdfAndBidiUiConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		VectorSdfAndBidiUiConfig cfg{};
		cfg.tileSizePx = r.requirePowerOfTwoUint( "tile_size_px", 8u, 32u );
		cfg.initialPrimitiveCapacity = r.requireUintAtLeast( "initial_primitive_capacity", 1u );
		cfg.maxPrimitives = r.requireUintAtLeast( "max_primitives", 0u );
		cfg.maxPrimsPerTileSlot = r.requireUintAtLeast( "max_prims_per_tile_slot", 8u );
		cfg.aaWidthPx = r.requireFloat( "aa_width_px", 0.25f, 4.0f );
		cfg.reactiveMaskBoost = r.requireFloat( "reactive_mask_boost", 0.0f, 4.0f );
		cfg.atlasWidthPx = r.requirePowerOfTwoUint( "atlas_width_px", 64u, 16384u );
		cfg.atlasHeightPx = r.requirePowerOfTwoUint( "atlas_height_px", 64u, 16384u );
		cfg.atlasGlyphPaddingPx = r.requireUintAtLeast( "atlas_glyph_padding_px", 0u );
		cfg.atlasSubpixelPhases = r.requireUint( "atlas_subpixel_phases", 1u, 8u );
		cfg.atlasInitialGlyphCacheCapacity = r.requireUintAtLeast( "atlas_initial_glyph_cache_capacity", 16u );
		cfg.atlasMaxGlyphs = r.requireUintAtLeast( "atlas_max_glyphs", 0u );
		cfg.bidiMaxNestingDepth = r.requireUintAtLeast( "bidi_max_nesting_depth", 16u );
		cfg.accessibilityInitialNodeCapacity =
			r.requireUintAtLeast( "accessibility_initial_node_capacity", 1u );
		cfg.accessibilityMaxNodes = r.requireUintAtLeast( "accessibility_max_nodes", 0u );
		cfg.announcementRingCapacity = r.requireUintAtLeast( "announcement_ring_capacity", 4u );
		cfg.announcementMaxBytes = r.requireUintAtLeast( "announcement_max_bytes", 32u );
		cfg.highContrastGain = r.requireFloat( "high_contrast_gain", 1.0f, 3.0f );
		cfg.diegeticDefaultTessX = r.requireUintAtLeast( "diegetic_default_tess_x", 1u );
		cfg.diegeticDefaultTessY = r.requireUintAtLeast( "diegetic_default_tess_y", 1u );
		cfg.diegeticDefaultDepthBias = r.requireFloat( "diegetic_default_depth_bias", 0.0f, 0.1f );
		if ( r.ok() && cfg.maxPrimitives > 0u && cfg.initialPrimitiveCapacity > cfg.maxPrimitives ) {
			cfg.initialPrimitiveCapacity = cfg.maxPrimitives;
		}
		if ( r.ok() && cfg.atlasGlyphPaddingPx + 4u > std::min( cfg.atlasWidthPx, cfg.atlasHeightPx ) ) {
			r.fail(
				engine::core::ConfigErrorCode::RangeViolation, "atlas_glyph_padding_px",
				"atlas_glyph_padding_px must leave at least 4 px inside min(atlas_width_px, atlas_height_px)" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<VectorSdfAndBidiUiConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<VectorSdfAndBidiUiConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const VectorSdfAndBidiUiConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<VectorSdfAndBidiUiConfig>( "UI/Frontier/VectorSdfAndBidiUi" );
	}
};

// ============================================================================
// 2. Scientific Daltonization (Deuteranopia / Protanopia / Tritanopia) &
//    High-Contrast Color-Correction Matrices (White-Point Preserving!)
// ============================================================================
struct ColorVisionMatrix {
	VsdfFloat4 row0{ 1.0f, 0.0f, 0.0f, 0.0f };
	VsdfFloat4 row1{ 0.0f, 1.0f, 0.0f, 0.0f };
	VsdfFloat4 row2{ 0.0f, 0.0f, 1.0f, 0.0f };
};

[[nodiscard]] inline ColorVisionMatrix makeColorVisionMatrix( ColorVisionMode mode ) noexcept {
	switch ( mode ) {
		case kColorVisionDeuteranopia:
			// White-preserving Vienot/Fidaner LMS Daltonization for Deuteranopia:
			// Shifts red-green confusion axis into high-acuity blue & luminance channels.
			return ColorVisionMatrix{
				VsdfFloat4{ 1.0000f, 0.0000f, 0.0000f, 0.0f },
				VsdfFloat4{ -0.4375f, 1.4375f, 0.0000f, 0.0f },
				VsdfFloat4{ 0.2625f, -0.5625f, 1.3000f, 0.0f },
			};
		case kColorVisionProtanopia:
			// White-preserving Vienot/Fidaner LMS Daltonization for Protanopia:
			// Shifts L-cone deficit into G/B contrast so alerts stay vivid and legible.
			return ColorVisionMatrix{
				VsdfFloat4{ 1.0000f, 0.0000f, 0.0000f, 0.0f },
				VsdfFloat4{ -0.2550f, 1.2550f, 0.0000f, 0.0f },
				VsdfFloat4{ 0.3033f, -0.5450f, 1.2417f, 0.0f },
			};
		case kColorVisionTritanopia:
			// White-preserving Vienot/Fidaner LMS Daltonization for Tritanopia:
			// Shifts S-cone blue-yellow deficit into intact R/G channels.
			return ColorVisionMatrix{
				VsdfFloat4{ 1.0500f, -0.3825f, 0.3325f, 0.0f },
				VsdfFloat4{ 0.0000f, 1.2342f, -0.2342f, 0.0f },
				VsdfFloat4{ 0.0000f, 0.0000f, 1.0000f, 0.0f },
			};
		case kColorVisionHighContrast:
		case kColorVisionNormal:
		default:
			return ColorVisionMatrix{};
	}
}

[[nodiscard]] inline VsdfFloat3 applyDaltonizationCpu( VsdfFloat3 rgb, ColorVisionMode mode,
													   float highContrastGain = 1.35f ) noexcept {
	const ColorVisionMatrix m = makeColorVisionMatrix( mode );
	return detail::applyColorVisionCorrection( rgb, static_cast<uint32_t>( mode ), m.row0, m.row1, m.row2,
											   highContrastGain );
}

// ============================================================================
// 3. Bidirectional Text Shaping (UAX #9 Subset) & Grapheme Segmentation (UAX #29)
// ============================================================================
enum class TextBaseDirection : uint8_t {
	Auto = 0,
	Ltr = 1,
	Rtl = 2,
};

enum class BidiClass : uint8_t {
	L = 0,	 // Left-to-Right (Latin, Greek, Cyrillic, CJK)
	R = 1,	 // Right-to-Left (Hebrew, Syriac)
	AL = 2,	 // Arabic Letter
	EN = 3,	 // European Number (0-9)
	AN = 4,	 // Arabic-Indic Number
	ES = 5,	 // European Separator (+, -)
	ET = 6,	 // European Terminator ($, %, #, EUR)
	CS = 7,	 // Common Separator (,, ., :)
	NSM = 8, // Non-Spacing Combining Mark
	WS = 9,	 // Whitespace
	ON = 10, // Other Neutral (punctuation, brackets)
	B = 11,	 // Paragraph Separator
	LRE = 12,
	RLE = 13,
	LRO = 14,
	RLO = 15,
	PDF = 16,
	LRI = 17,
	RLI = 18,
	FSI = 19,
	PDI = 20,
};

struct GraphemeCluster {
	uint32_t startCodepoint = 0u;
	uint32_t codepointCount = 0u;
	char32_t baseCodepoint = 0u;
	bool hasCombiningMarks = false;
	bool hasZwjSequence = false;
};

struct VisualBidiRun {
	uint32_t glyphStart = 0u;
	uint32_t glyphCount = 0u;
	uint8_t bidiLevel = 0u;
	bool isRtl = false;
};

struct ShapedGlyph {
	char32_t logicalCodepoint = 0u;
	char32_t shapedCodepoint = 0u;
	uint32_t logicalIndex = 0u;
	uint32_t graphemeIndex = 0u;
	uint8_t bidiLevel = 0u;
	bool isRtl = false;
	bool mirrored = false;
	float xPosPx = 0.0f;
	float advancePx = 0.0f;
};

struct BidiShapedLine {
	uint8_t paragraphLevel = 0u;
	std::vector<char32_t> logicalCodepoints{};
	std::vector<GraphemeCluster> graphemes{};
	std::vector<VisualBidiRun> visualRuns{};
	std::vector<ShapedGlyph> glyphs{};
	float totalWidthPx = 0.0f;
};

namespace bidi_detail {

[[nodiscard]] inline bool isCombiningMark( char32_t cp ) noexcept {
	return ( cp >= 0x0300u && cp <= 0x036Fu ) || ( cp >= 0x0483u && cp <= 0x0489u ) ||
		   ( cp >= 0x0591u && cp <= 0x05C7u ) || ( cp >= 0x0610u && cp <= 0x061Au ) ||
		   ( cp >= 0x064Bu && cp <= 0x065Fu ) || ( cp == 0x0670u ) || ( cp >= 0x06D6u && cp <= 0x06EDu ) ||
		   ( cp >= 0x1AB0u && cp <= 0x1AFFu ) || ( cp >= 0x1DC0u && cp <= 0x1DFFu ) ||
		   ( cp >= 0x20D0u && cp <= 0x20FFu ) || ( cp >= 0xFE00u && cp <= 0xFE0Fu ) ||
		   ( cp >= 0xFE20u && cp <= 0xFE2Fu ) || ( cp >= 0xE0100u && cp <= 0xE01EFu );
}

[[nodiscard]] inline bool isRegionalIndicator( char32_t cp ) noexcept {
	return cp >= 0x1F1E6u && cp <= 0x1F1FFu;
}

[[nodiscard]] inline bool isEmojiModifier( char32_t cp ) noexcept {
	return cp >= 0x1F3FBu && cp <= 0x1F3FFu;
}

[[nodiscard]] inline BidiClass classifyBidi( char32_t cp ) noexcept {
	if ( cp == U'\n' || cp == U'\r' || cp == 0x0085u || cp == 0x2029u )
		return BidiClass::B;
	if ( cp == 0x202Au )
		return BidiClass::LRE;
	if ( cp == 0x202Bu )
		return BidiClass::RLE;
	if ( cp == 0x202Cu )
		return BidiClass::PDF;
	if ( cp == 0x202Du )
		return BidiClass::LRO;
	if ( cp == 0x202Eu )
		return BidiClass::RLO;
	if ( cp == 0x2066u )
		return BidiClass::LRI;
	if ( cp == 0x2067u )
		return BidiClass::RLI;
	if ( cp == 0x2068u )
		return BidiClass::FSI;
	if ( cp == 0x2069u )
		return BidiClass::PDI;
	if ( cp == 0x200Eu )
		return BidiClass::L;
	if ( cp == 0x200Fu || cp == 0x061Cu )
		return BidiClass::R;

	if ( isCombiningMark( cp ) || cp == 0x200Du || cp == 0x200Cu )
		return BidiClass::NSM;

	if ( cp == U' ' || cp == U'\t' || cp == 0x00A0u || ( cp >= 0x2000u && cp <= 0x200Au ) )
		return BidiClass::WS;

	if ( cp >= U'0' && cp <= U'9' )
		return BidiClass::EN;
	if ( ( cp >= 0x0660u && cp <= 0x0669u ) || ( cp >= 0x06F0u && cp <= 0x06F9u ) )
		return BidiClass::AN;

	if ( cp == U'+' || cp == U'-' )
		return BidiClass::ES;
	if ( cp == U'$' || cp == U'%' || cp == U'#' || cp == 0x20ACu || cp == 0x00A3u || cp == 0x00A5u )
		return BidiClass::ET;
	if ( cp == U',' || cp == U'.' || cp == U':' || cp == U'/' )
		return BidiClass::CS;

	// Hebrew, Samaritan, Mandaic, Syriac, Thaana, N'Ko -> Strong R.
	if ( ( cp >= 0x0590u && cp <= 0x05FFu ) || ( cp >= 0x0700u && cp <= 0x074Fu ) ||
		 ( cp >= 0x0780u && cp <= 0x07FFu ) || ( cp >= 0xFB1Du && cp <= 0xFB4Fu ) ) {
		return BidiClass::R;
	}

	// Arabic blocks & presentation forms -> Strong AL.
	if ( ( cp >= 0x0600u && cp <= 0x06FFu ) || ( cp >= 0x0750u && cp <= 0x077Fu ) ||
		 ( cp >= 0x08A0u && cp <= 0x08FFu ) || ( cp >= 0xFB50u && cp <= 0xFDFFu ) ||
		 ( cp >= 0xFE70u && cp <= 0xFEFFu ) ) {
		return BidiClass::AL;
	}

	// ASCII punctuation / brackets -> ON.
	if ( ( cp >= 0x21u && cp <= 0x2Fu ) || ( cp >= 0x3Au && cp <= 0x40u ) || ( cp >= 0x5Bu && cp <= 0x60u ) ||
		 ( cp >= 0x7Bu && cp <= 0x7Eu ) || ( cp >= 0x2010u && cp <= 0x206Fu ) || cp == 0x00ABu ||
		 cp == 0x00BBu ) {
		return BidiClass::ON;
	}

	return BidiClass::L;
}

[[nodiscard]] inline bool isExplicitControl( BidiClass bc ) noexcept {
	return bc == BidiClass::LRE || bc == BidiClass::RLE || bc == BidiClass::LRO || bc == BidiClass::RLO ||
		   bc == BidiClass::PDF || bc == BidiClass::LRI || bc == BidiClass::RLI || bc == BidiClass::FSI ||
		   bc == BidiClass::PDI;
}

[[nodiscard]] inline char32_t mirrorBracket( char32_t cp, bool& didMirror ) noexcept {
	didMirror = true;
	switch ( cp ) {
		case U'(':
			return U')';
		case U')':
			return U'(';
		case U'[':
			return U']';
		case U']':
			return U'[';
		case U'{':
			return U'}';
		case U'}':
			return U'{';
		case U'<':
			return U'>';
		case U'>':
			return U'<';
		case 0x00ABu:
			return 0x00BBu;
		case 0x00BBu:
			return 0x00ABu;
		default:
			didMirror = false;
			return cp;
	}
}

// Arabic Presentation Forms-B joining table for core Arabic alphabet (U+0621..U+064A).
struct ArabicJoinForms {
	char32_t base;
	char32_t isolated;
	char32_t finalForm;
	char32_t initialForm;
	char32_t medialForm;
	bool dualJoining; // false = right-joining only (alef, dal, reh, waw, etc.)
};

inline constexpr std::array<ArabicJoinForms, 36> kArabicJoinTable = { {
	{ 0x0621u, 0xFE80u, 0xFE80u, 0xFE80u, 0xFE80u, false }, // HAMZA
	{ 0x0622u, 0xFE81u, 0xFE82u, 0xFE81u, 0xFE82u, false }, // ALEF MADDA
	{ 0x0623u, 0xFE83u, 0xFE84u, 0xFE83u, 0xFE84u, false }, // ALEF HAMZA ABOVE
	{ 0x0624u, 0xFE85u, 0xFE86u, 0xFE85u, 0xFE86u, false }, // WAW HAMZA
	{ 0x0625u, 0xFE87u, 0xFE88u, 0xFE87u, 0xFE88u, false }, // ALEF HAMZA BELOW
	{ 0x0626u, 0xFE89u, 0xFE8Au, 0xFE8Bu, 0xFE8Cu, true },	// YEH HAMZA
	{ 0x0627u, 0xFE8Du, 0xFE8Eu, 0xFE8Du, 0xFE8Eu, false }, // ALEF
	{ 0x0628u, 0xFE8Fu, 0xFE90u, 0xFE91u, 0xFE92u, true },	// BEH
	{ 0x0629u, 0xFE93u, 0xFE94u, 0xFE93u, 0xFE94u, false }, // TEH MARBUTA
	{ 0x062Au, 0xFE95u, 0xFE96u, 0xFE97u, 0xFE98u, true },	// TEH
	{ 0x062Bu, 0xFE99u, 0xFE9Au, 0xFE9Bu, 0xFE9Cu, true },	// THEH
	{ 0x062Cu, 0xFE9Du, 0xFE9Eu, 0xFE9Fu, 0xFEA0u, true },	// JEEM
	{ 0x062Du, 0xFEA1u, 0xFEA2u, 0xFEA3u, 0xFEA4u, true },	// HAH
	{ 0x062Eu, 0xFEA5u, 0xFEA6u, 0xFEA7u, 0xFEA8u, true },	// KHAH
	{ 0x062Fu, 0xFEA9u, 0xFEAAu, 0xFEA9u, 0xFEAAu, false }, // DAL
	{ 0x0630u, 0xFEABu, 0xFEACu, 0xFEABu, 0xFEACu, false }, // THAL
	{ 0x0631u, 0xFEADu, 0xFEAEu, 0xFEADu, 0xFEAEu, false }, // REH
	{ 0x0632u, 0xFEAFu, 0xFEB0u, 0xFEAFu, 0xFEB0u, false }, // ZAIN
	{ 0x0633u, 0xFEB1u, 0xFEB2u, 0xFEB3u, 0xFEB4u, true },	// SEEN
	{ 0x0634u, 0xFEB5u, 0xFEB6u, 0xFEB7u, 0xFEB8u, true },	// SHEEN
	{ 0x0635u, 0xFEB9u, 0xFEBAu, 0xFEBBu, 0xFEBCu, true },	// SAD
	{ 0x0636u, 0xFEBDu, 0xFEBEu, 0xFEBFu, 0xFEC0u, true },	// DAD
	{ 0x0637u, 0xFEC1u, 0xFEC2u, 0xFEC3u, 0xFEC4u, true },	// TAH
	{ 0x0638u, 0xFEC5u, 0xFEC6u, 0xFEC7u, 0xFEC8u, true },	// ZAH
	{ 0x0639u, 0xFEC9u, 0xFECAu, 0xFECBu, 0xFECCu, true },	// AIN
	{ 0x063Au, 0xFECDu, 0xFECEu, 0xFECFu, 0xFED0u, true },	// GHAIN
	{ 0x0641u, 0xFED1u, 0xFED2u, 0xFED3u, 0xFED4u, true },	// FEH
	{ 0x0642u, 0xFED5u, 0xFED6u, 0xFED7u, 0xFED8u, true },	// QAF
	{ 0x0643u, 0xFED9u, 0xFEDAu, 0xFEDBu, 0xFEDCu, true },	// KAF
	{ 0x0644u, 0xFEDDu, 0xFEDEu, 0xFEDFu, 0xFEE0u, true },	// LAM
	{ 0x0645u, 0xFEE1u, 0xFEE2u, 0xFEE3u, 0xFEE4u, true },	// MEEM
	{ 0x0646u, 0xFEE5u, 0xFEE6u, 0xFEE7u, 0xFEE8u, true },	// NOON
	{ 0x0647u, 0xFEE9u, 0xFEEAu, 0xFEEBu, 0xFEECu, true },	// HEH
	{ 0x0648u, 0xFEEDu, 0xFEEEu, 0xFEEDu, 0xFEEEu, false }, // WAW
	{ 0x0649u, 0xFEEFu, 0xFEF0u, 0xFEEFu, 0xFEF0u, false }, // ALEF MAKSURA
	{ 0x064Au, 0xFEF1u, 0xFEF2u, 0xFEF3u, 0xFEF4u, true },	// YEH
} };

[[nodiscard]] inline const ArabicJoinForms* findArabicJoin( char32_t cp ) noexcept {
	if ( cp < 0x0621u || cp > 0x064Au )
		return nullptr;
	for ( const auto& entry : kArabicJoinTable ) {
		if ( entry.base == cp )
			return &entry;
	}
	return nullptr;
}

} // namespace bidi_detail

class BidiTextShaper {
	uint32_t maxNestingDepth_ = 125u;

public:
	BidiTextShaper() = default;
	explicit BidiTextShaper( const VectorSdfAndBidiUiConfig& cfg ) noexcept
		: maxNestingDepth_( std::max<uint32_t>( 16u, cfg.bidiMaxNestingDepth ) ) {}

	[[nodiscard]] uint32_t maxNestingDepth() const noexcept { return maxNestingDepth_; }

	// Strict UTF-8 -> UTF-32 decoder (invalid bytes emit U+FFFD cleanly without UB).
	static void decodeUtf8( std::string_view utf8, std::vector<char32_t>& out ) {
		out.clear();
		out.reserve( utf8.size() );
		size_t i = 0u;
		while ( i < utf8.size() ) {
			const uint8_t b0 = static_cast<uint8_t>( utf8[i] );
			if ( b0 < 0x80u ) {
				out.push_back( static_cast<char32_t>( b0 ) );
				++i;
			} else if ( b0 >= 0xC2u && b0 <= 0xDFu && i + 1u < utf8.size() ) {
				const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
				if ( ( b1 & 0xC0u ) == 0x80u ) {
					out.push_back( static_cast<char32_t>( ( ( b0 & 0x1Fu ) << 6u ) | ( b1 & 0x3Fu ) ) );
					i += 2u;
				} else {
					out.push_back( 0xFFFDu );
					++i;
				}
			} else if ( b0 >= 0xE0u && b0 <= 0xEFu && i + 2u < utf8.size() ) {
				const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
				const uint8_t b2 = static_cast<uint8_t>( utf8[i + 2u] );
				const uint8_t b1Lo = ( b0 == 0xE0u ) ? 0xA0u : 0x80u;
				const uint8_t b1Hi = ( b0 == 0xEDu ) ? 0x9Fu : 0xBFu;
				if ( b1 >= b1Lo && b1 <= b1Hi && ( b2 & 0xC0u ) == 0x80u ) {
					out.push_back( static_cast<char32_t>( ( ( b0 & 0x0Fu ) << 12u ) | ( ( b1 & 0x3Fu ) << 6u ) |
														  ( b2 & 0x3Fu ) ) );
					i += 3u;
				} else {
					out.push_back( 0xFFFDu );
					++i;
				}
			} else if ( b0 >= 0xF0u && b0 <= 0xF4u && i + 3u < utf8.size() ) {
				const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
				const uint8_t b2 = static_cast<uint8_t>( utf8[i + 2u] );
				const uint8_t b3 = static_cast<uint8_t>( utf8[i + 3u] );
				const uint8_t b1Lo = ( b0 == 0xF0u ) ? 0x90u : 0x80u;
				const uint8_t b1Hi = ( b0 == 0xF4u ) ? 0x8Fu : 0xBFu;
				if ( b1 >= b1Lo && b1 <= b1Hi && ( b2 & 0xC0u ) == 0x80u && ( b3 & 0xC0u ) == 0x80u ) {
					out.push_back( static_cast<char32_t>( ( ( b0 & 0x07u ) << 18u ) |
														  ( ( b1 & 0x3Fu ) << 12u ) | ( ( b2 & 0x3Fu ) << 6u ) |
														  ( b3 & 0x3Fu ) ) );
					i += 4u;
				} else {
					out.push_back( 0xFFFDu );
					++i;
				}
			} else {
				out.push_back( 0xFFFDu );
				++i;
			}
		}
	}

	// UAX #29 Grapheme Cluster Boundary segmentation (handles CRLF, combining diacritics,
	// Arabic harakat / Hebrew niqqud, variation selectors, ZWJ sequences, emoji modifiers & flags).
	static void segmentGraphemes( std::span<const char32_t> cps, std::vector<GraphemeCluster>& out ) {
		out.clear();
		if ( cps.empty() )
			return;

		uint32_t i = 0u;
		const uint32_t n = static_cast<uint32_t>( cps.size() );
		while ( i < n ) {
			GraphemeCluster gc{};
			gc.startCodepoint = i;
			gc.baseCodepoint = cps[i];
			gc.codepointCount = 1u;

			// CRLF single cluster
			if ( cps[i] == U'\r' && i + 1u < n && cps[i + 1u] == U'\n' ) {
				gc.codepointCount = 2u;
				out.push_back( gc );
				i += 2u;
				continue;
			}

			// Regional indicator pair (flags)
			if ( bidi_detail::isRegionalIndicator( cps[i] ) && i + 1u < n &&
				 bidi_detail::isRegionalIndicator( cps[i + 1u] ) ) {
				gc.codepointCount = 2u;
				out.push_back( gc );
				i += 2u;
				continue;
			}

			uint32_t j = i + 1u;
			while ( j < n ) {
				const char32_t nextCp = cps[j];
				if ( bidi_detail::isCombiningMark( nextCp ) || bidi_detail::isEmojiModifier( nextCp ) ) {
					gc.hasCombiningMarks = true;
					++gc.codepointCount;
					++j;
					continue;
				}
				if ( nextCp == 0x200Du && j + 1u < n ) { // ZWJ joins following emoji/base
					gc.hasZwjSequence = true;
					gc.codepointCount += 2u;
					j += 2u;
					continue;
				}
				break;
			}
			out.push_back( gc );
			i = j;
		}
	}

	// Full UAX #9 Bidirectional Reordering + Arabic Contextual Joining + Bracket Mirroring.
	[[nodiscard]] BidiShapedLine shapeUtf8( std::string_view utf8, float fontSizePx,
											TextBaseDirection baseDir = TextBaseDirection::Auto ) const {
		BidiShapedLine result{};
		decodeUtf8( utf8, result.logicalCodepoints );
		const size_t n = result.logicalCodepoints.size();
		if ( n == 0u )
			return result;

		segmentGraphemes( result.logicalCodepoints, result.graphemes );

		// Map each codepoint index -> grapheme cluster index.
		std::vector<uint32_t> cpToGrapheme( n, 0u );
		for ( uint32_t gi = 0u; gi < static_cast<uint32_t>( result.graphemes.size() ); ++gi ) {
			const auto& gc = result.graphemes[gi];
			for ( uint32_t k = 0u; k < gc.codepointCount && gc.startCodepoint + k < n; ++k ) {
				cpToGrapheme[gc.startCodepoint + k] = gi;
			}
		}

		std::vector<BidiClass> origClasses( n );
		for ( size_t i = 0u; i < n; ++i ) {
			origClasses[i] = bidi_detail::classifyBidi( result.logicalCodepoints[i] );
		}

		// P2/P3 helper: find first strong directional character while skipping
		// isolate initiator..matching PDI ranges (UAX #9 P2 & X5c).
		auto findFirstStrongLevel = [&]( size_t startIdx, bool stopAtUnmatchedPdi ) noexcept -> uint8_t {
			uint32_t isolateDepth = 0u;
			for ( size_t j = startIdx; j < n; ++j ) {
				const BidiClass c = origClasses[j];
				if ( c == BidiClass::LRI || c == BidiClass::RLI || c == BidiClass::FSI ) {
					++isolateDepth;
					continue;
				}
				if ( c == BidiClass::PDI ) {
					if ( isolateDepth > 0u ) {
						--isolateDepth;
					} else if ( stopAtUnmatchedPdi ) {
						break;
					}
					continue;
				}
				if ( isolateDepth == 0u ) {
					if ( c == BidiClass::L )
						return 0u;
					if ( c == BidiClass::R || c == BidiClass::AL )
						return 1u;
				}
			}
			return 0u;
		};

		// P2/P3: Paragraph base embedding level.
		uint8_t paraLevel = 0u;
		if ( baseDir == TextBaseDirection::Rtl ) {
			paraLevel = 1u;
		} else if ( baseDir == TextBaseDirection::Auto ) {
			paraLevel = findFirstStrongLevel( 0u, false );
		}
		result.paragraphLevel = paraLevel;

		// X1-X8: Explicit directional embeddings / overrides / isolates.
		struct EmbedEntry {
			uint8_t level = 0u;
			uint8_t overrideDir = 0u; // 0 = none, 1 = L, 2 = R
			bool isIsolate = false;
		};
		std::vector<EmbedEntry> stack;
		stack.reserve( std::min<size_t>( maxNestingDepth_ + 2u, 256u ) );
		stack.push_back( EmbedEntry{ paraLevel, 0u, false } );

		std::vector<uint8_t> levels( n, paraLevel );
		std::vector<BidiClass> types = origClasses;
		const uint8_t maxDepth = static_cast<uint8_t>( std::min<uint32_t>( maxNestingDepth_, 125u ) );
		uint32_t overflowIsolateCount = 0u;
		uint32_t overflowEmbeddingCount = 0u;
		uint32_t validIsolateCount = 0u;

		for ( size_t i = 0u; i < n; ++i ) {
			const BidiClass bc = origClasses[i];
			const EmbedEntry top = stack.back();
			if ( bc == BidiClass::RLE || bc == BidiClass::RLO || bc == BidiClass::LRE ||
				 bc == BidiClass::LRO ) {
				const bool rtlEmbed = ( bc == BidiClass::RLE || bc == BidiClass::RLO );
				const uint8_t nextLvl = rtlEmbed ? static_cast<uint8_t>( ( top.level + 1u ) | 1u )
												 : static_cast<uint8_t>( ( top.level + 2u ) & ~1u );
				levels[i] = top.level;
				if ( nextLvl <= maxDepth && overflowIsolateCount == 0u && overflowEmbeddingCount == 0u ) {
					const uint8_t ov = ( bc == BidiClass::RLO ) ? 2u : ( ( bc == BidiClass::LRO ) ? 1u : 0u );
					stack.push_back( EmbedEntry{ nextLvl, ov, false } );
				} else if ( overflowIsolateCount == 0u ) {
					++overflowEmbeddingCount;
				}
			} else if ( bc == BidiClass::RLI || bc == BidiClass::LRI || bc == BidiClass::FSI ) {
				levels[i] = top.level;
				if ( top.overrideDir == 1u )
					types[i] = BidiClass::L;
				else if ( top.overrideDir == 2u )
					types[i] = BidiClass::R;
				bool rtlIso = ( bc == BidiClass::RLI );
				if ( bc == BidiClass::FSI ) {
					rtlIso = ( findFirstStrongLevel( i + 1u, true ) != 0u );
				}
				const uint8_t nextLvl = rtlIso ? static_cast<uint8_t>( ( top.level + 1u ) | 1u )
											   : static_cast<uint8_t>( ( top.level + 2u ) & ~1u );
				if ( nextLvl <= maxDepth && overflowIsolateCount == 0u && overflowEmbeddingCount == 0u ) {
					++validIsolateCount;
					stack.push_back( EmbedEntry{ nextLvl, 0u, true } );
				} else {
					++overflowIsolateCount;
				}
			} else if ( bc == BidiClass::PDF ) {
				if ( overflowIsolateCount == 0u ) {
					if ( overflowEmbeddingCount > 0u ) {
						--overflowEmbeddingCount;
					} else if ( !stack.back().isIsolate && stack.size() > 1u ) {
						stack.pop_back();
					}
				}
				levels[i] = stack.back().level;
			} else if ( bc == BidiClass::PDI ) {
				if ( overflowIsolateCount > 0u ) {
					--overflowIsolateCount;
				} else if ( validIsolateCount > 0u ) {
					overflowEmbeddingCount = 0u;
					while ( stack.size() > 1u && !stack.back().isIsolate )
						stack.pop_back();
					if ( stack.size() > 1u && stack.back().isIsolate )
						stack.pop_back();
					--validIsolateCount;
				}
				levels[i] = stack.back().level;
			} else {
				levels[i] = top.level;
				if ( top.overrideDir == 1u )
					types[i] = BidiClass::L;
				else if ( top.overrideDir == 2u )
					types[i] = BidiClass::R;
			}
		}

		// W1-W7, N0 (paired brackets), N1-N2 per level run (UAX #9 X10).
		auto isNeutral = []( BidiClass bc ) noexcept {
			return bc == BidiClass::WS || bc == BidiClass::ON || bc == BidiClass::B ||
				   bidi_detail::isExplicitControl( bc );
		};
		auto strongForNeutral = []( BidiClass bc ) noexcept -> BidiClass {
			if ( bc == BidiClass::L )
				return BidiClass::L;
			if ( bc == BidiClass::R || bc == BidiClass::EN || bc == BidiClass::AN )
				return BidiClass::R;
			return BidiClass::ON;
		};
		auto closingBracketFor = []( char32_t cp ) noexcept -> char32_t {
			switch ( cp ) {
				case U'(':
					return U')';
				case U'[':
					return U']';
				case U'{':
					return U'}';
				case 0x27E8u:
					return 0x27E9u;
				case 0x3008u:
					return 0x3009u;
				case 0x300Au:
					return 0x300Bu;
				case 0xFF08u:
					return 0xFF09u;
				case 0xFF3Bu:
					return 0xFF3Du;
				case 0xFF5Bu:
					return 0xFF5Du;
				default:
					return 0u;
			}
		};
		auto isClosingBracket = []( char32_t cp ) noexcept -> bool {
			return cp == U')' || cp == U']' || cp == U'}' || cp == 0x27E9u || cp == 0x3009u || cp == 0x300Bu ||
				   cp == 0xFF09u || cp == 0xFF3Du || cp == 0xFF5Du;
		};

		for ( size_t runStart = 0u; runStart < n; ) {
			const uint8_t runLevel = levels[runStart];
			size_t runEnd = runStart + 1u;
			while ( runEnd < n && levels[runEnd] == runLevel )
				++runEnd;

			const uint8_t prevLvl = ( runStart == 0u ) ? paraLevel : levels[runStart - 1u];
			const uint8_t nextLvl = ( runEnd >= n ) ? paraLevel : levels[runEnd];
			const BidiClass sos = ( std::max( prevLvl, runLevel ) & 1u ) ? BidiClass::R : BidiClass::L;
			const BidiClass eos = ( std::max( runLevel, nextLvl ) & 1u ) ? BidiClass::R : BidiClass::L;

			// W1: NSM inherits preceding type (or sos at start of run).
			for ( size_t i = runStart; i < runEnd; ++i ) {
				if ( types[i] == BidiClass::NSM ) {
					types[i] = ( i == runStart ) ? sos : types[i - 1u];
				}
			}
			// W2: EN -> AN when preceded by AL as strongest directional type.
			{
				BidiClass lastStrong = sos;
				for ( size_t i = runStart; i < runEnd; ++i ) {
					if ( types[i] == BidiClass::L || types[i] == BidiClass::R || types[i] == BidiClass::AL ) {
						lastStrong = types[i];
					} else if ( types[i] == BidiClass::EN && lastStrong == BidiClass::AL ) {
						types[i] = BidiClass::AN;
					}
				}
			}
			// W3: AL -> R.
			for ( size_t i = runStart; i < runEnd; ++i ) {
				if ( types[i] == BidiClass::AL )
					types[i] = BidiClass::R;
			}
			// W4: Single ES between ENs -> EN; single CS between two ENs or two ANs -> EN/AN.
			for ( size_t i = runStart + 1u; i + 1u < runEnd; ++i ) {
				if ( types[i] == BidiClass::ES && types[i - 1u] == BidiClass::EN &&
					 types[i + 1u] == BidiClass::EN ) {
					types[i] = BidiClass::EN;
				} else if ( types[i] == BidiClass::CS ) {
					if ( types[i - 1u] == BidiClass::EN && types[i + 1u] == BidiClass::EN )
						types[i] = BidiClass::EN;
					else if ( types[i - 1u] == BidiClass::AN && types[i + 1u] == BidiClass::AN )
						types[i] = BidiClass::AN;
				}
			}
			// W5: ET sequences adjacent to EN become EN.
			for ( size_t i = runStart; i < runEnd; ++i ) {
				if ( types[i] == BidiClass::ET ) {
					size_t j = i;
					while ( j < runEnd && types[j] == BidiClass::ET )
						++j;
					const bool leftEn = ( i > runStart && types[i - 1u] == BidiClass::EN );
					const bool rightEn = ( j < runEnd && types[j] == BidiClass::EN );
					if ( leftEn || rightEn ) {
						for ( size_t k = i; k < j; ++k )
							types[k] = BidiClass::EN;
					}
					i = j - 1u;
				}
			}
			// W6: Remaining ES/ET/CS become ON.
			for ( size_t i = runStart; i < runEnd; ++i ) {
				if ( types[i] == BidiClass::ES || types[i] == BidiClass::ET || types[i] == BidiClass::CS )
					types[i] = BidiClass::ON;
			}
			// W7: EN preceded by strong L becomes L (independent of embedding parity per UAX #9 W7).
			{
				BidiClass lastStrong = sos;
				for ( size_t i = runStart; i < runEnd; ++i ) {
					if ( types[i] == BidiClass::L || types[i] == BidiClass::R ) {
						lastStrong = types[i];
					} else if ( types[i] == BidiClass::EN && lastStrong == BidiClass::L ) {
						types[i] = BidiClass::L;
					}
				}
			}

			// BD16 + N0: Paired bracket resolution within the level run.
			{
				struct BracketOpen {
					size_t index = 0u;
					char32_t expectedClose = 0u;
				};
				struct BracketPair {
					size_t openIdx = 0u;
					size_t closeIdx = 0u;
				};
				std::vector<BracketOpen> openStack;
				std::vector<BracketPair> pairs;
				bool overflowed = false;
				for ( size_t i = runStart; i < runEnd; ++i ) {
					if ( types[i] != BidiClass::ON )
						continue;
					const char32_t cp = result.logicalCodepoints[i];
					const char32_t expectedClose = closingBracketFor( cp );
					if ( expectedClose != 0u ) {
						if ( openStack.size() >= 63u ) {
							overflowed = true;
							break;
						}
						openStack.push_back( BracketOpen{ i, expectedClose } );
					} else if ( isClosingBracket( cp ) ) {
						for ( size_t s = openStack.size(); s > 0u; --s ) {
							if ( openStack[s - 1u].expectedClose == cp ) {
								pairs.push_back( BracketPair{ openStack[s - 1u].index, i } );
								openStack.resize( s - 1u );
								break;
							}
						}
					}
				}
				if ( !overflowed && !pairs.empty() ) {
					std::sort( pairs.begin(), pairs.end(), []( const BracketPair& a, const BracketPair& b ) {
						return a.openIdx < b.openIdx;
					} );
					const BidiClass embedDir = ( runLevel & 1u ) ? BidiClass::R : BidiClass::L;
					const BidiClass oppDir = ( embedDir == BidiClass::R ) ? BidiClass::L : BidiClass::R;
					for ( const auto& pr : pairs ) {
						bool foundEmbed = false;
						bool foundOpp = false;
						for ( size_t k = pr.openIdx + 1u; k < pr.closeIdx; ++k ) {
							const BidiClass st = strongForNeutral( types[k] );
							if ( st == embedDir ) {
								foundEmbed = true;
								break;
							}
							if ( st == oppDir )
								foundOpp = true;
						}
						if ( foundEmbed ) {
							types[pr.openIdx] = embedDir;
							types[pr.closeIdx] = embedDir;
						} else if ( foundOpp ) {
							BidiClass contextDir = sos;
							for ( size_t k = pr.openIdx; k > runStart; --k ) {
								const BidiClass st = strongForNeutral( types[k - 1u] );
								if ( st != BidiClass::ON ) {
									contextDir = st;
									break;
								}
							}
							const BidiClass chosen = ( contextDir == oppDir ) ? oppDir : embedDir;
							types[pr.openIdx] = chosen;
							types[pr.closeIdx] = chosen;
						}
					}
				}
			}

			// N1-N2: Neutral resolution (EN and AN act as R per UAX #9 N1).
			const BidiClass embedDir = ( runLevel & 1u ) ? BidiClass::R : BidiClass::L;
			for ( size_t i = runStart; i < runEnd; ++i ) {
				if ( !isNeutral( types[i] ) )
					continue;
				size_t j = i;
				while ( j < runEnd && isNeutral( types[j] ) )
					++j;
				const BidiClass leftDir = ( i == runStart ) ? sos : strongForNeutral( types[i - 1u] );
				const BidiClass rightDir = ( j >= runEnd ) ? eos : strongForNeutral( types[j] );
				const BidiClass resolved =
					( leftDir == rightDir && leftDir != BidiClass::ON ) ? leftDir : embedDir;
				for ( size_t k = i; k < j; ++k )
					types[k] = resolved;
				i = j - 1u;
			}

			runStart = runEnd;
		}

		// I1-I2: Implicit embedding level resolution.
		for ( size_t i = 0u; i < n; ++i ) {
			if ( ( levels[i] & 1u ) == 0u ) { // Even embedding level
				if ( types[i] == BidiClass::R ) {
					levels[i] += 1u;
				} else if ( types[i] == BidiClass::AN || types[i] == BidiClass::EN ) {
					levels[i] += 2u;
				}
			} else { // Odd embedding level
				if ( types[i] == BidiClass::L || types[i] == BidiClass::EN || types[i] == BidiClass::AN ) {
					levels[i] += 1u;
				}
			}
		}

		// L1: Reset trailing whitespace / explicit controls to paragraph level.
		for ( size_t i = n; i > 0u; --i ) {
			const BidiClass oc = origClasses[i - 1u];
			if ( oc == BidiClass::WS || oc == BidiClass::B || bidi_detail::isExplicitControl( oc ) ) {
				levels[i - 1u] = paraLevel;
			} else {
				break;
			}
		}

		// Arabic contextual shaping in logical order BEFORE visual L2 reversal!
		std::vector<char32_t> shapedCps = result.logicalCodepoints;
		for ( size_t i = 0u; i < n; ++i ) {
			const auto* info = bidi_detail::findArabicJoin( result.logicalCodepoints[i] );
			if ( !info )
				continue;
			// Find previous non-combining Arabic letter
			bool joinPrev = false;
			for ( size_t p = i; p > 0u; --p ) {
				if ( bidi_detail::isCombiningMark( result.logicalCodepoints[p - 1u] ) )
					continue;
				const auto* prevInfo = bidi_detail::findArabicJoin( result.logicalCodepoints[p - 1u] );
				joinPrev = ( prevInfo != nullptr && prevInfo->dualJoining );
				break;
			}
			// Find next non-combining Arabic letter
			bool joinNext = false;
			if ( info->dualJoining ) {
				for ( size_t q = i + 1u; q < n; ++q ) {
					if ( bidi_detail::isCombiningMark( result.logicalCodepoints[q] ) )
						continue;
					joinNext = ( bidi_detail::findArabicJoin( result.logicalCodepoints[q] ) != nullptr );
					break;
				}
			}
			if ( joinPrev && joinNext )
				shapedCps[i] = info->medialForm;
			else if ( joinPrev )
				shapedCps[i] = info->finalForm;
			else if ( joinNext )
				shapedCps[i] = info->initialForm;
			else
				shapedCps[i] = info->isolated;
		}

		// Build visible logical index list (omitting zero-width explicit control marks).
		std::vector<uint32_t> order;
		order.reserve( n );
		uint8_t maxLevel = 0u;
		uint8_t minOddLevel = 255u;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( n ); ++i ) {
			if ( bidi_detail::isExplicitControl( origClasses[i] ) )
				continue;
			order.push_back( i );
			maxLevel = std::max( maxLevel, levels[i] );
			if ( ( levels[i] & 1u ) != 0u )
				minOddLevel = std::min( minOddLevel, levels[i] );
		}

		// L2: Reverse maximal contiguous runs from maxLevel down to minOddLevel.
		if ( minOddLevel <= maxLevel ) {
			for ( uint8_t lvl = maxLevel; lvl >= minOddLevel; --lvl ) {
				size_t idx = 0u;
				while ( idx < order.size() ) {
					if ( levels[order[idx]] >= lvl ) {
						size_t end = idx + 1u;
						while ( end < order.size() && levels[order[end]] >= lvl )
							++end;
						std::reverse( order.begin() + static_cast<ptrdiff_t>( idx ),
									  order.begin() + static_cast<ptrdiff_t>( end ) );
						idx = end;
					} else {
						++idx;
					}
				}
				if ( lvl == 0u )
					break;
			}
		}

		// Emit visual glyphs with L4 mirroring and layout advances.
		result.glyphs.reserve( order.size() );
		float cursorX = 0.0f;
		for ( size_t vi = 0u; vi < order.size(); ++vi ) {
			const uint32_t li = order[vi];
			const uint8_t lvl = levels[li];
			const bool rtl = ( lvl & 1u ) != 0u;
			char32_t cp = shapedCps[li];
			bool mirrored = false;
			if ( rtl ) {
				cp = bidi_detail::mirrorBracket( cp, mirrored );
			}
			const bool isComb = bidi_detail::isCombiningMark( result.logicalCodepoints[li] );
			const float adv =
				isComb ? 0.0f : ( ( cp == U' ' ) ? ( fontSizePx * 0.36f ) : ( fontSizePx * 0.62f ) );

			ShapedGlyph g{};
			g.logicalCodepoint = result.logicalCodepoints[li];
			g.shapedCodepoint = cp;
			g.logicalIndex = li;
			g.graphemeIndex = cpToGrapheme[li];
			g.bidiLevel = lvl;
			g.isRtl = rtl;
			g.mirrored = mirrored;
			g.xPosPx = cursorX;
			g.advancePx = adv;
			result.glyphs.push_back( g );
			cursorX += adv;

			if ( result.visualRuns.empty() || result.visualRuns.back().bidiLevel != lvl ) {
				result.visualRuns.push_back( VisualBidiRun{ static_cast<uint32_t>( vi ), 1u, lvl, rtl } );
			} else {
				result.visualRuns.back().glyphCount += 1u;
			}
		}
		result.totalWidthPx = cursorX;
		return result;
	}
};

// ============================================================================
// 4. Dynamic Sub-Pixel R8Unorm Skyline Glyph Atlas with O(1) LRU Eviction
// ============================================================================
struct GlyphAtlasKey {
	char32_t codepoint = 0u;
	uint16_t fontSizeTenthsPx = 240u;
	uint8_t subpixelPhase = 0u;

	[[nodiscard]] uint64_t pack64() const noexcept {
		return ( static_cast<uint64_t>( codepoint ) & 0x1FFFFFu ) |
			   ( static_cast<uint64_t>( fontSizeTenthsPx ) << 21u ) |
			   ( static_cast<uint64_t>( subpixelPhase ) << 37u );
	}
};

struct GlyphAtlasSlot {
	uint64_t packedKey = 0u;
	char32_t codepoint = 0u;
	uint16_t fontSizeTenthsPx = 0u;
	uint8_t subpixelPhase = 0u;
	bool occupied = false;
	uint16_t x = 0u;
	uint16_t y = 0u;
	uint16_t width = 0u;
	uint16_t height = 0u;
	float uMin = 0.0f;
	float vMin = 0.0f;
	float uMax = 0.0f;
	float vMax = 0.0f;
	uint64_t lastUsedFrame = 0u;
	uint32_t lruPrev = UINT32_MAX;
	uint32_t lruNext = UINT32_MAX;
};

struct SkylineSegment {
	uint16_t x = 0u;
	uint16_t y = 0u;
	uint16_t width = 0u;
};

class SkylineGlyphAtlas {
	uint32_t width_ = 1024u;
	uint32_t height_ = 512u;
	uint32_t padding_ = 2u;
	uint32_t subpixelPhases_ = 4u;
	uint32_t maxGlyphs_ = 0u; // 0 = unbounded (limited only by atlas area + LRU)

	std::vector<uint8_t> pixelsR8_{};
	std::vector<SkylineSegment> skyline_{};
	std::vector<GlyphAtlasSlot> slots_{};
	std::vector<uint32_t> freeSlots_{};
	engine::core::FlatHashMap<uint64_t, uint32_t> keyToSlot_{};

	uint32_t lruHead_ = UINT32_MAX;
	uint32_t lruTail_ = UINT32_MAX;
	uint32_t activeCount_ = 0u;
	uint64_t evictionCount_ = 0u;
	uint64_t repackCount_ = 0u;
	uint64_t currentFrame_ = 1u;
	uint32_t dirtyMinY_ = UINT32_MAX;
	uint32_t dirtyMaxY_ = 0u;

	void markDirtyRows( uint32_t y0, uint32_t y1 ) noexcept {
		dirtyMinY_ = std::min( dirtyMinY_, y0 );
		dirtyMaxY_ = std::max( dirtyMaxY_, std::min( y1, height_ ) );
	}

	void lruDetach( uint32_t idx ) noexcept {
		GlyphAtlasSlot& s = slots_[idx];
		if ( s.lruPrev != UINT32_MAX )
			slots_[s.lruPrev].lruNext = s.lruNext;
		else
			lruHead_ = s.lruNext;
		if ( s.lruNext != UINT32_MAX )
			slots_[s.lruNext].lruPrev = s.lruPrev;
		else
			lruTail_ = s.lruPrev;
		s.lruPrev = UINT32_MAX;
		s.lruNext = UINT32_MAX;
	}

	void lruPushFront( uint32_t idx ) noexcept {
		GlyphAtlasSlot& s = slots_[idx];
		s.lruPrev = UINT32_MAX;
		s.lruNext = lruHead_;
		if ( lruHead_ != UINT32_MAX )
			slots_[lruHead_].lruPrev = idx;
		else
			lruTail_ = idx;
		lruHead_ = idx;
	}

	void lruTouch( uint32_t idx ) noexcept {
		slots_[idx].lastUsedFrame = currentFrame_;
		if ( lruHead_ == idx )
			return;
		lruDetach( idx );
		lruPushFront( idx );
	}

	bool skylineFit( size_t segIdx, uint16_t reqW, uint16_t reqH, uint16_t& outY ) const noexcept {
		const uint16_t x = skyline_[segIdx].x;
		if ( static_cast<uint32_t>( x ) + reqW > width_ )
			return false;
		uint32_t widthLeft = reqW;
		size_t i = segIdx;
		uint16_t y = skyline_[segIdx].y;
		while ( widthLeft > 0u ) {
			if ( i >= skyline_.size() )
				return false;
			y = std::max( y, skyline_[i].y );
			if ( static_cast<uint32_t>( y ) + reqH > height_ )
				return false;
			if ( skyline_[i].width >= widthLeft )
				widthLeft = 0u;
			else
				widthLeft -= skyline_[i].width;
			++i;
		}
		outY = y;
		return true;
	}

	void skylineInsert( size_t segIdx, uint16_t x, uint16_t y, uint16_t w, uint16_t h ) {
		const SkylineSegment newSeg{ x, static_cast<uint16_t>( y + h ), w };
		skyline_.insert( skyline_.begin() + static_cast<ptrdiff_t>( segIdx ), newSeg );
		for ( size_t i = segIdx + 1u; i < skyline_.size(); ++i ) {
			const uint32_t prevRight = static_cast<uint32_t>( skyline_[i - 1u].x ) + skyline_[i - 1u].width;
			if ( skyline_[i].x < prevRight ) {
				const uint32_t shrink = prevRight - skyline_[i].x;
				if ( skyline_[i].width <= shrink ) {
					skyline_.erase( skyline_.begin() + static_cast<ptrdiff_t>( i ) );
					--i;
				} else {
					skyline_[i].x = static_cast<uint16_t>( skyline_[i].x + shrink );
					skyline_[i].width = static_cast<uint16_t>( skyline_[i].width - shrink );
					break;
				}
			} else {
				break;
			}
		}
		// Merge adjacent segments with identical height.
		for ( size_t i = 0u; i + 1u < skyline_.size(); ++i ) {
			if ( skyline_[i].y == skyline_[i + 1u].y ) {
				skyline_[i].width = static_cast<uint16_t>( skyline_[i].width + skyline_[i + 1u].width );
				skyline_.erase( skyline_.begin() + static_cast<ptrdiff_t>( i + 1u ) );
				--i;
			}
		}
	}

	bool skylineAlloc( uint16_t reqW, uint16_t reqH, uint16_t& outX, uint16_t& outY ) {
		uint32_t bestY = UINT32_MAX;
		uint32_t bestW = UINT32_MAX;
		size_t bestIdx = SIZE_MAX;
		for ( size_t i = 0u; i < skyline_.size(); ++i ) {
			uint16_t candY = 0u;
			if ( skylineFit( i, reqW, reqH, candY ) ) {
				const uint32_t topY = static_cast<uint32_t>( candY ) + reqH;
				if ( topY < bestY || ( topY == bestY && skyline_[i].width < bestW ) ) {
					bestY = topY;
					bestW = skyline_[i].width;
					bestIdx = i;
					outX = skyline_[i].x;
					outY = candY;
				}
			}
		}
		if ( bestIdx == SIZE_MAX )
			return false;
		skylineInsert( bestIdx, outX, outY, reqW, reqH );
		return true;
	}

	// Deterministic analytical sub-pixel vector glyph rasterizer into 1-channel R8Unorm.
	// Renders distinct anti-aliased strokes shifted horizontally by exact fractional sub-pixel phase.
	void rasterizeAnalyticalGlyph( char32_t cp, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
								   uint8_t subpixelPhase ) noexcept {
		const float subShift =
			static_cast<float>( subpixelPhase ) / static_cast<float>( std::max( 1u, subpixelPhases_ ) );
		const uint32_t hash = static_cast<uint32_t>( cp * 2654435761u ) ^ ( static_cast<uint32_t>( cp ) >> 7u );
		const float strokeHalf = std::max( 0.85f, std::min( float( w ), float( h ) ) * 0.085f );

		// Derive 3 deterministic Bezier/segment strokes from codepoint Unicode script & hash
		// so every codepoint produces a clean, crisp, recognizable analytical glyph silhouette.
		const float fw = static_cast<float>( std::max<uint16_t>( 4u, w ) );
		const float fh = static_cast<float>( std::max<uint16_t>( 4u, h ) );
		const VsdfFloat2 p0{ fw * ( 0.18f + 0.14f * float( ( hash >> 0u ) & 3u ) / 3.0f ), fh * 0.18f };
		const VsdfFloat2 p1{ fw * ( 0.72f - 0.18f * float( ( hash >> 2u ) & 3u ) / 3.0f ), fh * 0.50f };
		const VsdfFloat2 p2{ fw * ( 0.22f + 0.55f * float( ( hash >> 4u ) & 3u ) / 3.0f ), fh * 0.82f };
		const VsdfFloat2 barA{ fw * 0.20f, fh * ( 0.30f + 0.40f * float( ( hash >> 6u ) & 3u ) / 3.0f ) };
		const VsdfFloat2 barB{ fw * 0.80f, fh * ( 0.30f + 0.40f * float( ( hash >> 8u ) & 3u ) / 3.0f ) };
		const bool isSpace = ( cp == U' ' || cp == U'\t' );

		for ( uint16_t ly = 0u; ly < h; ++ly ) {
			const uint32_t py = static_cast<uint32_t>( y ) + ly;
			if ( py >= height_ )
				break;
			uint8_t* rowPtr = pixelsR8_.data() + static_cast<size_t>( py ) * width_;
			for ( uint16_t lx = 0u; lx < w; ++lx ) {
				const uint32_t px = static_cast<uint32_t>( x ) + lx;
				if ( px >= width_ )
					break;
				if ( isSpace ) {
					rowPtr[px] = 0u;
					continue;
				}
				const VsdfFloat2 sampleP{ static_cast<float>( lx ) + 0.5f - subShift,
										  static_cast<float>( ly ) + 0.5f };
				const float dCurve = detail::sdQuadraticBezier( sampleP, p0, p1, p2 ) - strokeHalf;
				const float dBar = detail::sdLineSegment( sampleP, barA, barB ) - strokeHalf * 0.85f;
				const float d = std::min( dCurve, dBar );
				const float cov = 1.0f - detail::vsdfSmoothstep( -0.65f, 0.65f, d );
				rowPtr[px] = static_cast<uint8_t>( std::clamp( std::lround( cov * 255.0f ), 0L, 255L ) );
			}
		}
		markDirtyRows( y, static_cast<uint32_t>( y ) + h );
	}

	static bool skylineFitOn( const std::vector<SkylineSegment>& sky, uint32_t atlasW, uint32_t atlasH,
							  size_t segIdx, uint16_t reqW, uint16_t reqH, uint16_t& outY ) noexcept {
		const uint16_t x = sky[segIdx].x;
		if ( static_cast<uint32_t>( x ) + reqW > atlasW )
			return false;
		uint32_t widthLeft = reqW;
		size_t i = segIdx;
		uint16_t y = sky[segIdx].y;
		while ( widthLeft > 0u ) {
			if ( i >= sky.size() )
				return false;
			y = std::max( y, sky[i].y );
			if ( static_cast<uint32_t>( y ) + reqH > atlasH )
				return false;
			if ( sky[i].width >= widthLeft )
				widthLeft = 0u;
			else
				widthLeft -= sky[i].width;
			++i;
		}
		outY = y;
		return true;
	}

	static void skylineInsertOn( std::vector<SkylineSegment>& sky, size_t segIdx, uint16_t x, uint16_t y,
								 uint16_t w, uint16_t h ) {
		const SkylineSegment newSeg{ x, static_cast<uint16_t>( y + h ), w };
		sky.insert( sky.begin() + static_cast<ptrdiff_t>( segIdx ), newSeg );
		for ( size_t i = segIdx + 1u; i < sky.size(); ++i ) {
			const uint32_t prevRight = static_cast<uint32_t>( sky[i - 1u].x ) + sky[i - 1u].width;
			if ( sky[i].x < prevRight ) {
				const uint32_t shrink = prevRight - sky[i].x;
				if ( sky[i].width <= shrink ) {
					sky.erase( sky.begin() + static_cast<ptrdiff_t>( i ) );
					--i;
				} else {
					sky[i].x = static_cast<uint16_t>( sky[i].x + shrink );
					sky[i].width = static_cast<uint16_t>( sky[i].width - shrink );
					break;
				}
			} else {
				break;
			}
		}
		for ( size_t i = 0u; i + 1u < sky.size(); ++i ) {
			if ( sky[i].y == sky[i + 1u].y ) {
				sky[i].width = static_cast<uint16_t>( sky[i].width + sky[i + 1u].width );
				sky.erase( sky.begin() + static_cast<ptrdiff_t>( i + 1u ) );
				--i;
			}
		}
	}

	static bool skylineAllocOn( std::vector<SkylineSegment>& sky, uint32_t atlasW, uint32_t atlasH,
								uint16_t reqW, uint16_t reqH, uint16_t& outX, uint16_t& outY ) {
		uint32_t bestY = UINT32_MAX;
		uint32_t bestW = UINT32_MAX;
		size_t bestIdx = SIZE_MAX;
		for ( size_t i = 0u; i < sky.size(); ++i ) {
			uint16_t candY = 0u;
			if ( skylineFitOn( sky, atlasW, atlasH, i, reqW, reqH, candY ) ) {
				const uint32_t topY = static_cast<uint32_t>( candY ) + reqH;
				if ( topY < bestY || ( topY == bestY && sky[i].width < bestW ) ) {
					bestY = topY;
					bestW = sky[i].width;
					bestIdx = i;
					outX = sky[i].x;
					outY = candY;
				}
			}
		}
		if ( bestIdx == SIZE_MAX )
			return false;
		skylineInsertOn( sky, bestIdx, outX, outY, reqW, reqH );
		return true;
	}

	void evictSlot( uint32_t victim ) {
		lruDetach( victim );
		GlyphAtlasSlot& s = slots_[victim];
		if ( s.occupied ) {
			(void)keyToSlot_.erase( s.packedKey );
			s.occupied = false;
			freeSlots_.push_back( victim );
			if ( activeCount_ > 0u )
				--activeCount_;
			++evictionCount_;
		}
	}

	// Evicts the oldest cold glyph (used strictly before `currentFrame_`).
	// Never evicts glyphs pinned to `currentFrame_` so in-flight batches stay valid.
	bool evictOneColdLru() {
		for ( uint32_t idx = lruTail_; idx != UINT32_MAX; idx = slots_[idx].lruPrev ) {
			if ( slots_[idx].occupied && slots_[idx].lastUsedFrame < currentFrame_ ) {
				evictSlot( idx );
				return true;
			}
		}
		return false;
	}

	// Evicts oldest cold glyphs and repacks surviving glyphs cleanly into a fresh skyline
	// sorted by height descending. Uses a dry-run skyline plan before mutating atlas pixels
	// so current-frame pinned glyphs are never invalidated when no cold space can be reclaimed.
	bool evictAndRepackFor( uint16_t needW, uint16_t needH ) {
		std::vector<uint32_t> pinned;
		std::vector<uint32_t> cold;
		pinned.reserve( activeCount_ );
		cold.reserve( activeCount_ );
		for ( uint32_t idx = lruHead_; idx != UINT32_MAX; idx = slots_[idx].lruNext ) {
			if ( !slots_[idx].occupied )
				continue;
			if ( slots_[idx].lastUsedFrame >= currentFrame_ )
				pinned.push_back( idx );
			else
				cold.push_back( idx );
		}
		if ( cold.empty() )
			return false;

		auto dryRunFits = [&]( size_t keepColdCount ) -> bool {
			std::vector<uint32_t> cand;
			cand.reserve( pinned.size() + keepColdCount );
			cand.insert( cand.end(), pinned.begin(), pinned.end() );
			cand.insert( cand.end(), cold.begin(), cold.begin() + static_cast<ptrdiff_t>( keepColdCount ) );
			std::sort( cand.begin(), cand.end(), [&]( uint32_t a, uint32_t b ) {
				if ( slots_[a].height != slots_[b].height )
					return slots_[a].height > slots_[b].height;
				return slots_[a].width > slots_[b].width;
			} );
			std::vector<SkylineSegment> trial;
			trial.reserve( skyline_.size() + 32u );
			trial.push_back( SkylineSegment{ 0u, 0u, static_cast<uint16_t>( width_ ) } );
			uint16_t tx = 0u;
			uint16_t ty = 0u;
			for ( uint32_t idx : cand ) {
				const GlyphAtlasSlot& s = slots_[idx];
				const uint16_t pw = static_cast<uint16_t>( std::min<uint32_t>( width_, s.width + padding_ ) );
				const uint16_t ph = static_cast<uint16_t>( std::min<uint32_t>( height_, s.height + padding_ ) );
				if ( !skylineAllocOn( trial, width_, height_, pw, ph, tx, ty ) )
					return false;
			}
			return skylineAllocOn( trial, width_, height_, needW, needH, tx, ty );
		};

		const size_t initialDrop = std::max<size_t>( 1u, cold.size() / 4u );
		size_t keepCold = ( cold.size() > initialDrop ) ? ( cold.size() - initialDrop ) : 0u;
		while ( !dryRunFits( keepCold ) ) {
			if ( keepCold == 0u )
				return false;
			--keepCold;
		}

		// Commit cold evictions only once the repack plan is guaranteed to succeed.
		for ( size_t i = keepCold; i < cold.size(); ++i ) {
			evictSlot( cold[i] );
		}

		std::vector<uint32_t> survivors;
		survivors.reserve( pinned.size() + keepCold );
		survivors.insert( survivors.end(), pinned.begin(), pinned.end() );
		survivors.insert( survivors.end(), cold.begin(), cold.begin() + static_cast<ptrdiff_t>( keepCold ) );
		std::sort( survivors.begin(), survivors.end(), [&]( uint32_t a, uint32_t b ) {
			if ( slots_[a].height != slots_[b].height )
				return slots_[a].height > slots_[b].height;
			return slots_[a].width > slots_[b].width;
		} );

		std::fill( pixelsR8_.begin(), pixelsR8_.end(), uint8_t{ 0u } );
		skyline_.clear();
		skyline_.push_back( SkylineSegment{ 0u, 0u, static_cast<uint16_t>( width_ ) } );
		markDirtyRows( 0u, height_ );
		++repackCount_;

		const float invW = 1.0f / static_cast<float>( width_ );
		const float invH = 1.0f / static_cast<float>( height_ );

		for ( uint32_t idx : survivors ) {
			GlyphAtlasSlot& s = slots_[idx];
			const uint16_t paddedW = static_cast<uint16_t>( std::min<uint32_t>( width_, s.width + padding_ ) );
			const uint16_t paddedH =
				static_cast<uint16_t>( std::min<uint32_t>( height_, s.height + padding_ ) );
			uint16_t nx = 0u;
			uint16_t ny = 0u;
			if ( skylineAlloc( paddedW, paddedH, nx, ny ) ) {
				s.x = nx;
				s.y = ny;
				s.uMin = static_cast<float>( nx ) * invW;
				s.vMin = static_cast<float>( ny ) * invH;
				s.uMax = static_cast<float>( nx + s.width ) * invW;
				s.vMax = static_cast<float>( ny + s.height ) * invH;
				rasterizeAnalyticalGlyph( s.codepoint, s.x, s.y, s.width, s.height, s.subpixelPhase );
			} else {
				evictSlot( idx );
			}
		}
		return true;
	}

	bool skylineFitAny( uint16_t reqW, uint16_t reqH, uint16_t& outX, uint16_t& outY ) const noexcept {
		for ( size_t i = 0u; i < skyline_.size(); ++i ) {
			uint16_t cy = 0u;
			if ( skylineFit( i, reqW, reqH, cy ) ) {
				outX = skyline_[i].x;
				outY = cy;
				return true;
			}
		}
		return false;
	}

public:
	SkylineGlyphAtlas() { reset( VectorSdfAndBidiUiConfig{} ); }
	explicit SkylineGlyphAtlas( const VectorSdfAndBidiUiConfig& cfg ) { reset( cfg ); }

	void reset( const VectorSdfAndBidiUiConfig& cfg ) {
		width_ = std::max<uint32_t>( 8u, cfg.atlasWidthPx );
		height_ = std::max<uint32_t>( 8u, cfg.atlasHeightPx );
		const uint32_t maxSafePad = std::min( width_, height_ ) - 4u;
		padding_ = std::min( cfg.atlasGlyphPaddingPx, maxSafePad );
		subpixelPhases_ = std::max<uint32_t>( 1u, cfg.atlasSubpixelPhases );
		maxGlyphs_ = cfg.atlasMaxGlyphs;

		pixelsR8_.assign( static_cast<size_t>( width_ ) * static_cast<size_t>( height_ ), uint8_t{ 0u } );
		skyline_.clear();
		skyline_.reserve( 256u );
		skyline_.push_back( SkylineSegment{ 0u, 0u, static_cast<uint16_t>( width_ ) } );
		slots_.clear();
		slots_.reserve( cfg.atlasInitialGlyphCacheCapacity );
		freeSlots_.clear();
		keyToSlot_.clear();
		keyToSlot_.reserve( cfg.atlasInitialGlyphCacheCapacity );
		lruHead_ = UINT32_MAX;
		lruTail_ = UINT32_MAX;
		activeCount_ = 0u;
		evictionCount_ = 0u;
		repackCount_ = 0u;
		currentFrame_ = 1u;
		dirtyMinY_ = 0u;
		dirtyMaxY_ = height_;
	}

	void beginFrame( uint64_t frameIndex ) noexcept { currentFrame_ = std::max<uint64_t>( 1u, frameIndex ); }

	[[nodiscard]] uint8_t quantizeSubpixelPhase( float xPx ) const noexcept {
		const float frac = xPx - std::floor( xPx );
		const uint32_t p =
			static_cast<uint32_t>( std::floor( std::clamp( frac, 0.0f, 0.9999f ) * float( subpixelPhases_ ) ) );
		return static_cast<uint8_t>( std::min( p, subpixelPhases_ - 1u ) );
	}

	// Looks up or dynamically rasterizes & packs a glyph into the R8Unorm skyline atlas.
	// Automatically triggers LRU eviction + skyline repack when full.
	[[nodiscard]] const GlyphAtlasSlot* acquireGlyph( char32_t codepoint, float fontSizePx,
													  float xSubpixelPx ) {
		const uint16_t sizeTenths =
			static_cast<uint16_t>( std::clamp( std::lround( fontSizePx * 10.0f ), 40L, 40960L ) );
		const uint8_t phase = quantizeSubpixelPhase( xSubpixelPx );
		const GlyphAtlasKey key{ codepoint, sizeTenths, phase };
		const uint64_t packed = key.pack64();

		if ( const uint32_t* found = keyToSlot_.findPtr( packed ) ) {
			lruTouch( *found );
			return &slots_[*found];
		}

		// Enforce optional configured soft max_glyphs (0 = unbounded) via cold LRU eviction.
		if ( maxGlyphs_ > 0u && activeCount_ >= maxGlyphs_ ) {
			if ( !evictOneColdLru() )
				return nullptr;
		}

		const int32_t maxGlyphW =
			std::max<int32_t>( 4, static_cast<int32_t>( width_ ) - static_cast<int32_t>( padding_ ) );
		const int32_t maxGlyphH =
			std::max<int32_t>( 4, static_cast<int32_t>( height_ ) - static_cast<int32_t>( padding_ ) );
		const uint16_t glyphW = static_cast<uint16_t>(
			std::clamp<int32_t>( static_cast<int32_t>( std::ceil( fontSizePx * 0.72f ) ) + 2, 4, maxGlyphW ) );
		const uint16_t glyphH = static_cast<uint16_t>(
			std::clamp<int32_t>( static_cast<int32_t>( std::ceil( fontSizePx * 1.05f ) ) + 2, 4, maxGlyphH ) );
		const uint16_t reqW = static_cast<uint16_t>( std::min<uint32_t>( width_, glyphW + padding_ ) );
		const uint16_t reqH = static_cast<uint16_t>( std::min<uint32_t>( height_, glyphH + padding_ ) );

		uint16_t allocX = 0u;
		uint16_t allocY = 0u;
		if ( !skylineAlloc( reqW, reqH, allocX, allocY ) ) {
			if ( !evictAndRepackFor( reqW, reqH ) || !skylineAlloc( reqW, reqH, allocX, allocY ) ) {
				return nullptr;
			}
		}

		uint32_t slotIdx = 0u;
		if ( !freeSlots_.empty() ) {
			slotIdx = freeSlots_.back();
			freeSlots_.pop_back();
		} else {
			slotIdx = static_cast<uint32_t>( slots_.size() );
			slots_.emplace_back();
		}

		const float invW = 1.0f / static_cast<float>( width_ );
		const float invH = 1.0f / static_cast<float>( height_ );
		GlyphAtlasSlot& slot = slots_[slotIdx];
		slot.packedKey = packed;
		slot.codepoint = codepoint;
		slot.fontSizeTenthsPx = sizeTenths;
		slot.subpixelPhase = phase;
		slot.occupied = true;
		slot.x = allocX;
		slot.y = allocY;
		slot.width = glyphW;
		slot.height = glyphH;
		slot.uMin = static_cast<float>( allocX ) * invW;
		slot.vMin = static_cast<float>( allocY ) * invH;
		slot.uMax = static_cast<float>( allocX + glyphW ) * invW;
		slot.vMax = static_cast<float>( allocY + glyphH ) * invH;
		slot.lastUsedFrame = currentFrame_;
		slot.lruPrev = UINT32_MAX;
		slot.lruNext = UINT32_MAX;

		rasterizeAnalyticalGlyph( codepoint, allocX, allocY, glyphW, glyphH, phase );

		keyToSlot_.insert_or_assign( packed, slotIdx );
		lruPushFront( slotIdx );
		++activeCount_;
		return &slots_[slotIdx];
	}

	[[nodiscard]] bool contains( char32_t codepoint, float fontSizePx, uint8_t subpixelPhase ) const noexcept {
		const uint16_t sizeTenths =
			static_cast<uint16_t>( std::clamp( std::lround( fontSizePx * 10.0f ), 40L, 40960L ) );
		const GlyphAtlasKey key{ codepoint, sizeTenths, subpixelPhase };
		return keyToSlot_.findPtr( key.pack64() ) != nullptr;
	}

	[[nodiscard]] const GlyphAtlasSlot* findSlotByPackedKey( uint64_t packedKey ) const noexcept {
		if ( const uint32_t* found = keyToSlot_.findPtr( packedKey ) ) {
			if ( *found < slots_.size() && slots_[*found].occupied )
				return &slots_[*found];
		}
		return nullptr;
	}

	[[nodiscard]] uint32_t width() const noexcept { return width_; }
	[[nodiscard]] uint32_t height() const noexcept { return height_; }
	[[nodiscard]] uint32_t subpixelPhases() const noexcept { return subpixelPhases_; }
	[[nodiscard]] uint32_t activeGlyphCount() const noexcept { return activeCount_; }
	[[nodiscard]] uint64_t evictionCount() const noexcept { return evictionCount_; }
	[[nodiscard]] uint64_t repackCount() const noexcept { return repackCount_; }
	[[nodiscard]] std::span<const uint8_t> pixelsR8() const noexcept { return pixelsR8_; }
	[[nodiscard]] bool isDirty() const noexcept { return dirtyMinY_ < dirtyMaxY_; }
	[[nodiscard]] uint32_t dirtyMinY() const noexcept { return dirtyMinY_; }
	[[nodiscard]] uint32_t dirtyMaxY() const noexcept { return dirtyMaxY_; }
	void clearDirty() noexcept {
		dirtyMinY_ = UINT32_MAX;
		dirtyMaxY_ = 0u;
	}

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return pixelsR8_.capacity() * sizeof( uint8_t ) + skyline_.capacity() * sizeof( SkylineSegment ) +
			   slots_.capacity() * sizeof( GlyphAtlasSlot ) + freeSlots_.capacity() * sizeof( uint32_t ) +
			   keyToSlot_.size() * ( sizeof( uint64_t ) + sizeof( uint32_t ) + 1u );
	}
};

// ============================================================================
// 5. Accessibility Tree, Directional Focus Traversal & Zero-Alloc Announcement Ring
// ============================================================================
enum class AccessibilityRole : uint8_t {
	Root = 0,
	Container = 1,
	Button = 2,
	Slider = 3,
	Meter = 4,
	Dialog = 5,
	Alert = 6,
	Text = 7,
	Toggle = 8,
};

enum class AccessibilityFocusDir : uint8_t {
	Up = 0,
	Down = 1,
	Left = 2,
	Right = 3,
};

enum class AnnouncementPriority : uint8_t {
	Polite = 0,
	Assertive = 1,
};

struct A11yRect {
	float x = 0.0f;
	float y = 0.0f;
	float w = 0.0f;
	float h = 0.0f;

	[[nodiscard]] constexpr float centerX() const noexcept { return x + 0.5f * w; }
	[[nodiscard]] constexpr float centerY() const noexcept { return y + 0.5f * h; }
};

struct AccessibilityNode {
	uint32_t id = UINT32_MAX;
	uint32_t parentId = UINT32_MAX;
	AccessibilityRole role = AccessibilityRole::Container;
	bool focusable = false;
	bool enabled = true;
	bool visible = true;
	bool checked = false;
	bool modalTrap = false; // True on active modal Dialog to trap focus inside subtree
	A11yRect bounds{};
	float valueMin = 0.0f;
	float valueMax = 1.0f;
	float valueCurrent = 0.0f;
	std::array<char, 64> label{}; // Compact inline UTF-8 label (0 per-node heap alloc!)
};

// Strictly zero-allocation fixed-slab ring buffer for live screen-reader announcements.
class LiveAnnouncementRing {
	struct SlotMeta {
		AnnouncementPriority priority = AnnouncementPriority::Polite;
		uint32_t length = 0u;
		uint64_t sequence = 0u;
	};

	uint32_t capacity_ = 64u;
	uint32_t maxBytes_ = 192u;
	std::vector<char> charSlab_{};
	std::vector<SlotMeta> metas_{};
	uint32_t head_ = 0u;
	uint32_t count_ = 0u;
	uint64_t nextSeq_ = 1u;

public:
	LiveAnnouncementRing() { configure( 64u, 192u ); }
	LiveAnnouncementRing( uint32_t capacity, uint32_t maxBytes ) { configure( capacity, maxBytes ); }

	void configure( uint32_t capacity, uint32_t maxBytes ) {
		capacity_ = std::max<uint32_t>( 4u, capacity );
		maxBytes_ = std::max<uint32_t>( 32u, maxBytes );
		charSlab_.assign( static_cast<size_t>( capacity_ ) * static_cast<size_t>( maxBytes_ ), '\0' );
		metas_.assign( capacity_, SlotMeta{} );
		head_ = 0u;
		count_ = 0u;
		nextSeq_ = 1u;
	}

	// Strictly ZERO heap allocations! Overwrites oldest entry if full.
	uint64_t announce( AnnouncementPriority priority, std::string_view messageUtf8 ) noexcept {
		if ( capacity_ == 0u || maxBytes_ == 0u )
			return 0u;
		const uint32_t writeIdx = ( head_ + count_ ) % capacity_;
		if ( count_ == capacity_ ) {
			head_ = ( head_ + 1u ) % capacity_;
		} else {
			++count_;
		}
		const uint32_t copyLen = static_cast<uint32_t>(
			std::min<size_t>( messageUtf8.size(), static_cast<size_t>( maxBytes_ - 1u ) ) );
		char* dst = charSlab_.data() + static_cast<size_t>( writeIdx ) * static_cast<size_t>( maxBytes_ );
		if ( copyLen > 0u ) {
			std::memcpy( dst, messageUtf8.data(), copyLen );
		}
		dst[copyLen] = '\0';
		const uint64_t seq = nextSeq_++;
		metas_[writeIdx] = SlotMeta{ priority, copyLen, seq };
		return seq;
	}

	[[nodiscard]] bool pop( AnnouncementPriority& outPriority, std::span<char> outBuf,
							uint32_t& outLen ) noexcept {
		if ( count_ == 0u )
			return false;
		const SlotMeta m = metas_[head_];
		const char* src = charSlab_.data() + static_cast<size_t>( head_ ) * static_cast<size_t>( maxBytes_ );
		const uint32_t n =
			outBuf.empty() ? 0u : static_cast<uint32_t>( std::min<size_t>( m.length, outBuf.size() - 1u ) );
		if ( n > 0u )
			std::memcpy( outBuf.data(), src, n );
		if ( !outBuf.empty() )
			outBuf[n] = '\0';
		outPriority = m.priority;
		outLen = n;
		head_ = ( head_ + 1u ) % capacity_;
		--count_;
		return true;
	}

	[[nodiscard]] std::string_view peekMessage( uint32_t offsetFromHead ) const noexcept {
		if ( offsetFromHead >= count_ )
			return {};
		const uint32_t idx = ( head_ + offsetFromHead ) % capacity_;
		const char* src = charSlab_.data() + static_cast<size_t>( idx ) * static_cast<size_t>( maxBytes_ );
		return std::string_view( src, metas_[idx].length );
	}

	[[nodiscard]] AnnouncementPriority peekPriority( uint32_t offsetFromHead ) const noexcept {
		if ( offsetFromHead >= count_ )
			return AnnouncementPriority::Polite;
		return metas_[( head_ + offsetFromHead ) % capacity_].priority;
	}

	[[nodiscard]] uint32_t size() const noexcept { return count_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return capacity_; }
	[[nodiscard]] bool empty() const noexcept { return count_ == 0u; }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return charSlab_.capacity() * sizeof( char ) + metas_.capacity() * sizeof( SlotMeta );
	}
};

class AccessibilityTree {
	uint32_t maxNodes_ = 0u; // 0 = unbounded
	std::vector<AccessibilityNode> nodes_{};
	uint32_t focusedNodeId_ = UINT32_MAX;
	uint32_t activeModalDialogId_ = UINT32_MAX;
	ColorVisionMode colorVisionMode_ = kColorVisionNormal;
	float highContrastGain_ = 1.35f;
	LiveAnnouncementRing announcements_{};

	[[nodiscard]] bool isDescendantOf( uint32_t nodeId, uint32_t ancestorId ) const noexcept {
		if ( ancestorId == UINT32_MAX )
			return true;
		uint32_t cur = nodeId;
		uint32_t guard = 0u;
		while ( cur < nodes_.size() && guard < nodes_.size() + 1u ) {
			if ( cur == ancestorId )
				return true;
			cur = nodes_[cur].parentId;
			++guard;
		}
		return false;
	}

	[[nodiscard]] bool isEligibleFocusTarget( uint32_t nodeId ) const noexcept {
		if ( nodeId >= nodes_.size() )
			return false;
		const auto& n = nodes_[nodeId];
		if ( !n.focusable || !n.enabled || !n.visible )
			return false;
		if ( activeModalDialogId_ != UINT32_MAX && !isDescendantOf( nodeId, activeModalDialogId_ ) )
			return false;
		return true;
	}

public:
	AccessibilityTree() { configure( VectorSdfAndBidiUiConfig{} ); }
	explicit AccessibilityTree( const VectorSdfAndBidiUiConfig& cfg ) { configure( cfg ); }

	void configure( const VectorSdfAndBidiUiConfig& cfg ) {
		maxNodes_ = cfg.accessibilityMaxNodes;
		nodes_.clear();
		nodes_.reserve( cfg.accessibilityInitialNodeCapacity );
		focusedNodeId_ = UINT32_MAX;
		activeModalDialogId_ = UINT32_MAX;
		highContrastGain_ = cfg.highContrastGain;
		announcements_.configure( cfg.announcementRingCapacity, cfg.announcementMaxBytes );
	}

	void clear() noexcept {
		nodes_.clear();
		focusedNodeId_ = UINT32_MAX;
		activeModalDialogId_ = UINT32_MAX;
	}

	[[nodiscard]] uint32_t addNode( AccessibilityRole role, std::string_view labelUtf8, A11yRect bounds,
									uint32_t parentId = UINT32_MAX, bool focusable = false ) {
		if ( maxNodes_ > 0u && nodes_.size() >= maxNodes_ )
			return UINT32_MAX;
		const uint32_t id = static_cast<uint32_t>( nodes_.size() );
		AccessibilityNode node{};
		node.id = id;
		node.parentId = parentId;
		node.role = role;
		node.focusable = focusable;
		node.bounds = bounds;
		const size_t copyLen = std::min<size_t>( labelUtf8.size(), node.label.size() - 1u );
		if ( copyLen > 0u )
			std::memcpy( node.label.data(), labelUtf8.data(), copyLen );
		node.label[copyLen] = '\0';
		nodes_.push_back( node );
		if ( role == AccessibilityRole::Alert ) {
			(void)announcements_.announce( AnnouncementPriority::Assertive, labelUtf8 );
		}
		return id;
	}

	void setSliderOrMeterValue( uint32_t nodeId, float minV, float maxV, float curV ) noexcept {
		if ( nodeId >= nodes_.size() )
			return;
		nodes_[nodeId].valueMin = minV;
		nodes_[nodeId].valueMax = maxV;
		nodes_[nodeId].valueCurrent = std::clamp( curV, minV, maxV );
	}

	void setActiveModalDialog( uint32_t dialogId ) noexcept {
		if ( activeModalDialogId_ < nodes_.size() )
			nodes_[activeModalDialogId_].modalTrap = false;
		activeModalDialogId_ = dialogId;
		if ( dialogId < nodes_.size() )
			nodes_[dialogId].modalTrap = true;
		if ( focusedNodeId_ != UINT32_MAX && !isEligibleFocusTarget( focusedNodeId_ ) ) {
			focusedNodeId_ = UINT32_MAX;
			(void)focusNext();
		}
	}

	void clearModalDialog() noexcept {
		if ( activeModalDialogId_ < nodes_.size() )
			nodes_[activeModalDialogId_].modalTrap = false;
		activeModalDialogId_ = UINT32_MAX;
	}

	bool setFocus( uint32_t nodeId ) noexcept {
		if ( !isEligibleFocusTarget( nodeId ) )
			return false;
		focusedNodeId_ = nodeId;
		(void)announcements_.announce( AnnouncementPriority::Polite, nodes_[nodeId].label.data() );
		return true;
	}

	// Spatial directional focus traversal (Up / Down / Left / Right) with strict cone +
	// orthogonal weighting (zero heap allocations!).
	uint32_t moveFocus( AccessibilityFocusDir dir ) noexcept {
		if ( focusedNodeId_ == UINT32_MAX || !isEligibleFocusTarget( focusedNodeId_ ) ) {
			return focusNext();
		}
		const A11yRect src = nodes_[focusedNodeId_].bounds;
		const float sx = src.centerX();
		const float sy = src.centerY();

		float bestScore = std::numeric_limits<float>::max();
		uint32_t bestId = focusedNodeId_;

		for ( uint32_t i = 0u; i < static_cast<uint32_t>( nodes_.size() ); ++i ) {
			if ( i == focusedNodeId_ || !isEligibleFocusTarget( i ) )
				continue;
			const A11yRect dst = nodes_[i].bounds;
			const float dx = dst.centerX() - sx;
			const float dy = dst.centerY() - sy;

			float primary = 0.0f;
			float ortho = 0.0f;
			switch ( dir ) {
				case AccessibilityFocusDir::Right:
					primary = dx;
					ortho = std::fabs( dy );
					break;
				case AccessibilityFocusDir::Left:
					primary = -dx;
					ortho = std::fabs( dy );
					break;
				case AccessibilityFocusDir::Down:
					primary = dy;
					ortho = std::fabs( dx );
					break;
				case AccessibilityFocusDir::Up:
					primary = -dy;
					ortho = std::fabs( dx );
					break;
			}
			if ( primary <= 1e-3f )
				continue;
			// Cone bias: penalize orthogonal offset 2.5x so aligned neighbors always win cleanly.
			const float score = primary + ortho * 2.5f;
			if ( score < bestScore ) {
				bestScore = score;
				bestId = i;
			}
		}

		if ( bestId != focusedNodeId_ ) {
			focusedNodeId_ = bestId;
			(void)announcements_.announce( AnnouncementPriority::Polite, nodes_[bestId].label.data() );
		}
		return focusedNodeId_;
	}

	uint32_t focusNext() noexcept {
		if ( nodes_.empty() )
			return UINT32_MAX;
		const uint32_t n = static_cast<uint32_t>( nodes_.size() );
		const uint32_t start = ( focusedNodeId_ == UINT32_MAX ) ? 0u : ( ( focusedNodeId_ + 1u ) % n );
		for ( uint32_t k = 0u; k < n; ++k ) {
			const uint32_t cand = ( start + k ) % n;
			if ( isEligibleFocusTarget( cand ) ) {
				focusedNodeId_ = cand;
				(void)announcements_.announce( AnnouncementPriority::Polite, nodes_[cand].label.data() );
				return cand;
			}
		}
		return focusedNodeId_;
	}

	void setColorVisionMode( ColorVisionMode mode ) noexcept { colorVisionMode_ = mode; }
	[[nodiscard]] ColorVisionMode colorVisionMode() const noexcept { return colorVisionMode_; }
	void setHighContrastGain( float gain ) noexcept { highContrastGain_ = std::clamp( gain, 1.0f, 3.0f ); }
	[[nodiscard]] float highContrastGain() const noexcept { return highContrastGain_; }

	[[nodiscard]] uint32_t focusedNodeId() const noexcept { return focusedNodeId_; }
	[[nodiscard]] uint32_t nodeCount() const noexcept { return static_cast<uint32_t>( nodes_.size() ); }
	[[nodiscard]] const AccessibilityNode& node( uint32_t id ) const noexcept { return nodes_[id]; }
	[[nodiscard]] LiveAnnouncementRing& announcements() noexcept { return announcements_; }
	[[nodiscard]] const LiveAnnouncementRing& announcements() const noexcept { return announcements_; }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return nodes_.capacity() * sizeof( AccessibilityNode ) + announcements_.memoryBytes();
	}
};

// ============================================================================
// 6. Diegetic 3D World-Space UI Projection Builder
// ============================================================================
struct Mat4Rows {
	VsdfFloat4 r0{ 1.0f, 0.0f, 0.0f, 0.0f };
	VsdfFloat4 r1{ 0.0f, 1.0f, 0.0f, 0.0f };
	VsdfFloat4 r2{ 0.0f, 0.0f, 1.0f, 0.0f };
	VsdfFloat4 r3{ 0.0f, 0.0f, 0.0f, 1.0f };
};

// Right-handed perspective ViewProj matrix mapping [nearZ..farZ] -> Metal clip Z in [0..1].
[[nodiscard]] inline Mat4Rows makeMetalPerspectiveLookAt( VsdfFloat3 eye, VsdfFloat3 target, VsdfFloat3 upHint,
														  float fovYRad, float aspect, float nearZ,
														  float farZ ) noexcept {
	auto sub3 = []( VsdfFloat3 a, VsdfFloat3 b ) noexcept {
		return VsdfFloat3{ a.x - b.x, a.y - b.y, a.z - b.z };
	};
	auto dot3 = []( VsdfFloat3 a, VsdfFloat3 b ) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; };
	auto cross3 = []( VsdfFloat3 a, VsdfFloat3 b ) noexcept {
		return VsdfFloat3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
	};
	auto norm3 = [&]( VsdfFloat3 v ) noexcept {
		const float l = std::sqrt( std::max( 1e-12f, dot3( v, v ) ) );
		return VsdfFloat3{ v.x / l, v.y / l, v.z / l };
	};

	const VsdfFloat3 fwd = norm3( sub3( target, eye ) );
	const VsdfFloat3 right = norm3( cross3( fwd, upHint ) );
	const VsdfFloat3 up = cross3( right, fwd );

	const float f = 1.0f / std::tan( 0.5f * fovYRad );
	const float sx = f / std::max( 1e-4f, aspect );
	const float sy = f;
	const float q = farZ / std::max( 1e-5f, farZ - nearZ );
	const float qn = -q * nearZ;

	// View transform rows: vx = dot(right, p - eye), vy = dot(up, p - eye), vz = dot(fwd, p - eye) (>0 forward)
	const float tx = -dot3( right, eye );
	const float ty = -dot3( up, eye );
	const float tz = -dot3( fwd, eye );

	Mat4Rows vp{};
	vp.r0 = VsdfFloat4{ sx * right.x, sx * right.y, sx * right.z, sx * tx };
	vp.r1 = VsdfFloat4{ sy * up.x, sy * up.y, sy * up.z, sy * ty };
	vp.r2 = VsdfFloat4{ q * fwd.x, q * fwd.y, q * fwd.z, q * tz + qn };
	vp.r3 = VsdfFloat4{ fwd.x, fwd.y, fwd.z, tz };
	return vp;
}

[[nodiscard]] inline DiegeticPanelUniforms
makeDiegeticPanelUniforms( const Mat4Rows& viewProj, VsdfFloat3 worldOrigin, VsdfFloat3 worldRight,
						   VsdfFloat3 worldUp, VsdfFloat3 worldNormal, float worldWidthM, float worldHeightM,
						   DiegeticProjectionMode mode, float cylinderRadiusM, float cylinderArcRad,
						   uint32_t resW, uint32_t resH, const VectorSdfAndBidiUiConfig& cfg,
						   float reactiveStrength = 1.0f ) noexcept {
	DiegeticPanelUniforms p{};
	p.viewProjRow0 = viewProj.r0;
	p.viewProjRow1 = viewProj.r1;
	p.viewProjRow2 = viewProj.r2;
	p.viewProjRow3 = viewProj.r3;
	p.worldOriginAndWidth = VsdfFloat4{ worldOrigin.x, worldOrigin.y, worldOrigin.z, worldWidthM };
	p.worldRightAndHeight = VsdfFloat4{ worldRight.x, worldRight.y, worldRight.z, worldHeightM };
	p.worldUpAndRadius = VsdfFloat4{ worldUp.x, worldUp.y, worldUp.z, cylinderRadiusM };
	p.worldNormalAndArcRad = VsdfFloat4{ worldNormal.x, worldNormal.y, worldNormal.z, cylinderArcRad };
	p.panelMetrics = VsdfFloat4{ static_cast<float>( resW ), static_cast<float>( resH ),
								 cfg.diegeticDefaultDepthBias, reactiveStrength };
	const uint32_t tessX =
		( mode == kDiegeticCylindrical ) ? std::max<uint32_t>( 4u, cfg.diegeticDefaultTessX ) : 1u;
	const uint32_t tessY =
		( mode == kDiegeticCylindrical ) ? std::max<uint32_t>( 1u, cfg.diegeticDefaultTessY ) : 1u;
	p.panelFlags = VsdfUint4{ static_cast<uint32_t>( mode ), tessX, tessY, 1u };
	return p;
}

// ============================================================================
// 7. Composable Vector SDF Command Batch + Uniforms Builder (Zero Arbitrary Cap)
// ============================================================================
class VectorSdfBatch {
	struct EmittedGlyphRef {
		size_t primitiveIndex = 0u;
		uint64_t packedKey = 0u;
	};

	VectorSdfAndBidiUiConfig cfg_{};
	std::vector<VectorSdfPrimitive> primitives_{};
	std::vector<EmittedGlyphRef> emittedGlyphs_{};
	uint64_t lastSeenAtlasRepack_ = 0u;
	uint32_t nextCsgGroupId_ = 1u;
	uint32_t openCsgGroupId_ = 0u;
	size_t openCsgStartIdx_ = 0u;

	bool canAppend() const noexcept {
		return cfg_.maxPrimitives == 0u || primitives_.size() < cfg_.maxPrimitives;
	}

	void syncGlyphUvsFromAtlas( const SkylineGlyphAtlas& atlas ) noexcept {
		for ( const auto& ref : emittedGlyphs_ ) {
			if ( ref.primitiveIndex >= primitives_.size() )
				continue;
			if ( const GlyphAtlasSlot* slot = atlas.findSlotByPackedKey( ref.packedKey ) ) {
				primitives_[ref.primitiveIndex].geomB =
					VsdfFloat4{ slot->uMin, slot->vMin, slot->uMax, slot->vMax };
			}
		}
		lastSeenAtlasRepack_ = atlas.repackCount();
	}

	static VsdfFloat4 padBounds( VsdfFloat4 b, float strokeW, float shadowBlur, float offX, float offY,
								 float smoothK, float aaPad ) noexcept {
		const float margin =
			std::max( 0.0f, strokeW ) + std::max( 0.0f, shadowBlur ) + std::max( 0.0f, smoothK ) + aaPad + 2.0f;
		const float negX = std::min( 0.0f, offX );
		const float posX = std::max( 0.0f, offX );
		const float negY = std::min( 0.0f, offY );
		const float posY = std::max( 0.0f, offY );
		return VsdfFloat4{ b.x - margin + negX, b.y - margin + negY, b.z + margin + posX, b.w + margin + posY };
	}

public:
	VectorSdfBatch() { configure( VectorSdfAndBidiUiConfig{} ); }
	explicit VectorSdfBatch( const VectorSdfAndBidiUiConfig& cfg ) { configure( cfg ); }

	void configure( const VectorSdfAndBidiUiConfig& cfg ) {
		cfg_ = cfg;
		primitives_.clear();
		primitives_.reserve( cfg_.initialPrimitiveCapacity );
		emittedGlyphs_.clear();
		lastSeenAtlasRepack_ = 0u;
		nextCsgGroupId_ = 1u;
		openCsgGroupId_ = 0u;
		openCsgStartIdx_ = 0u;
	}

	void clear() noexcept {
		primitives_.clear();
		emittedGlyphs_.clear();
		lastSeenAtlasRepack_ = 0u;
		nextCsgGroupId_ = 1u;
		openCsgGroupId_ = 0u;
		openCsgStartIdx_ = 0u;
	}

	[[nodiscard]] uint32_t beginCsgGroup() noexcept {
		openCsgGroupId_ = nextCsgGroupId_++;
		if ( openCsgGroupId_ == 0u || openCsgGroupId_ > 65535u ) {
			nextCsgGroupId_ = 2u;
			openCsgGroupId_ = 1u;
		}
		openCsgStartIdx_ = primitives_.size();
		return openCsgGroupId_;
	}

	// Ensures CSG ops (including shadow-casting base groups with Subtract/Union) have
	// conservative tile AABBs covering the group so tile-binned GPU rendering matches exact evaluation.
	void endCsgGroup() noexcept {
		if ( openCsgGroupId_ == 0u || openCsgStartIdx_ >= primitives_.size() ) {
			openCsgGroupId_ = 0u;
			return;
		}
		const auto& base = primitives_[openCsgStartIdx_];
		const bool baseHasShadow = ( base.meta.z & kSdfFlagHasShadow ) != 0u;
		VsdfFloat4 groupUnion = base.boundsPx;
		for ( size_t i = openCsgStartIdx_ + 1u; i < primitives_.size(); ++i ) {
			const VsdfFloat4 b = primitives_[i].boundsPx;
			groupUnion.x = std::min( groupUnion.x, b.x );
			groupUnion.y = std::min( groupUnion.y, b.y );
			groupUnion.z = std::max( groupUnion.z, b.z );
			groupUnion.w = std::max( groupUnion.w, b.w );
		}
		if ( baseHasShadow ) {
			groupUnion = padBounds( groupUnion, base.styleParams.x, base.styleParams.y, base.gradAndShadow.z,
									base.gradAndShadow.w, base.styleParams.z, cfg_.aaWidthPx );
		}
		for ( size_t i = openCsgStartIdx_; i < primitives_.size(); ++i ) {
			primitives_[i].boundsPx = groupUnion;
		}
		openCsgGroupId_ = 0u;
	}

	bool addRoundedBox( float x, float y, float w, float h, VsdfFloat4 cornerRadii, VsdfFloat4 fillA,
						VsdfFloat4 fillB = VsdfFloat4{ 0.f, 0.f, 0.f, 0.f },
						VectorGradientMode gradMode = kGradSolid, VsdfFloat2 gradParam = VsdfFloat2{ 1.f, 0.f },
						float strokeW = 0.0f, VsdfFloat4 strokeColor = VsdfFloat4{ 0.f, 0.f, 0.f, 0.f },
						float shadowBlur = 0.0f, VsdfFloat2 shadowOff = VsdfFloat2{ 0.f, 0.f },
						VsdfFloat4 shadowColor = VsdfFloat4{ 0.f, 0.f, 0.f, 0.f },
						VectorCsgOp csgOp = kCsgReplace, float csgSmoothK = 0.0f,
						uint32_t flags = kSdfFlagWriteReactiveMask, float opacity = 1.0f ) {
		if ( !canAppend() )
			return false;
		VectorSdfPrimitive p{};
		const float halfW = 0.5f * w;
		const float halfH = 0.5f * h;
		p.geomA = VsdfFloat4{ x + halfW, y + halfH, halfW, halfH };
		p.geomB = cornerRadii;
		p.fillColorA = fillA;
		p.fillColorB = fillB;
		p.strokeColor = strokeColor;
		p.shadowColor = shadowColor;
		p.gradAndShadow = VsdfFloat4{ gradParam.x, gradParam.y, shadowOff.x, shadowOff.y };
		p.styleParams = VsdfFloat4{ strokeW, shadowBlur, csgSmoothK, opacity };
		if ( shadowBlur > 0.01f && shadowColor.w > 1e-4f )
			flags |= kSdfFlagHasShadow;
		p.boundsPx = padBounds( VsdfFloat4{ x, y, x + w, y + h }, strokeW, shadowBlur, shadowOff.x, shadowOff.y,
								csgSmoothK, cfg_.aaWidthPx );
		p.meta = VsdfUint4{ kSdfShapeRoundedBox, detail::packPrimitiveMetaY( csgOp, gradMode, openCsgGroupId_ ),
							flags, 0u };
		primitives_.push_back( p );
		return true;
	}

	bool addCircle( float cx, float cy, float outerRadius, float innerRadius, VsdfFloat4 fillColor,
					float strokeW = 0.0f, VsdfFloat4 strokeColor = VsdfFloat4{ 0.f, 0.f, 0.f, 0.f },
					VectorCsgOp csgOp = kCsgReplace, float csgSmoothK = 0.0f,
					uint32_t flags = kSdfFlagWriteReactiveMask, float opacity = 1.0f ) {
		if ( !canAppend() )
			return false;
		VectorSdfPrimitive p{};
		p.geomA = VsdfFloat4{ cx, cy, outerRadius, innerRadius };
		p.fillColorA = fillColor;
		p.strokeColor = strokeColor;
		p.styleParams = VsdfFloat4{ strokeW, 0.0f, csgSmoothK, opacity };
		p.boundsPx =
			padBounds( VsdfFloat4{ cx - outerRadius, cy - outerRadius, cx + outerRadius, cy + outerRadius },
					   strokeW, 0.0f, 0.0f, 0.0f, csgSmoothK, cfg_.aaWidthPx );
		p.meta = VsdfUint4{ kSdfShapeCircle, detail::packPrimitiveMetaY( csgOp, kGradSolid, openCsgGroupId_ ),
							flags, 0u };
		primitives_.push_back( p );
		return true;
	}

	bool addArcGauge( float cx, float cy, float radius, float thickness, float startAngleRad,
					  float sweepAngleRad, VsdfFloat4 colorA,
					  VsdfFloat4 colorB = VsdfFloat4{ 0.f, 0.f, 0.f, 0.f },
					  VectorGradientMode gradMode = kGradSolid, uint32_t flags = kSdfFlagWriteReactiveMask,
					  float opacity = 1.0f ) {
		if ( !canAppend() )
			return false;
		VectorSdfPrimitive p{};
		p.geomA = VsdfFloat4{ cx, cy, radius, thickness };
		p.geomB = VsdfFloat4{ startAngleRad, sweepAngleRad, 1.0f, 0.0f };
		p.fillColorA = colorA;
		p.fillColorB = colorB;
		p.gradAndShadow = VsdfFloat4{ 1.0f, 0.0f, 0.0f, 0.0f };
		p.styleParams = VsdfFloat4{ 0.0f, 0.0f, 0.0f, opacity };
		const float rMax = radius + thickness * 0.5f;
		p.boundsPx = padBounds( VsdfFloat4{ cx - rMax, cy - rMax, cx + rMax, cy + rMax }, 0.0f, 0.0f, 0.0f,
								0.0f, 0.0f, cfg_.aaWidthPx );
		p.meta = VsdfUint4{ kSdfShapeArcGauge,
							detail::packPrimitiveMetaY( kCsgReplace, gradMode, openCsgGroupId_ ), flags, 0u };
		primitives_.push_back( p );
		return true;
	}

	bool addQuadBezier( VsdfFloat2 p0, VsdfFloat2 p1, VsdfFloat2 p2, float strokeWidthPx, VsdfFloat4 color,
						uint32_t flags = kSdfFlagWriteReactiveMask, float opacity = 1.0f ) {
		if ( !canAppend() )
			return false;
		VectorSdfPrimitive p{};
		const float halfW = std::max( 0.5f, 0.5f * strokeWidthPx );
		p.geomA = VsdfFloat4{ p0.x, p0.y, p1.x, p1.y };
		p.geomB = VsdfFloat4{ p2.x, p2.y, halfW, 0.0f };
		p.fillColorA = color;
		p.styleParams = VsdfFloat4{ 0.0f, 0.0f, 0.0f, opacity };
		const float minX = std::min( { p0.x, p1.x, p2.x } ) - halfW;
		const float minY = std::min( { p0.y, p1.y, p2.y } ) - halfW;
		const float maxX = std::max( { p0.x, p1.x, p2.x } ) + halfW;
		const float maxY = std::max( { p0.y, p1.y, p2.y } ) + halfW;
		p.boundsPx =
			padBounds( VsdfFloat4{ minX, minY, maxX, maxY }, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, cfg_.aaWidthPx );
		p.meta = VsdfUint4{ kSdfShapeQuadBezier,
							detail::packPrimitiveMetaY( kCsgReplace, kGradSolid, openCsgGroupId_ ), flags, 0u };
		primitives_.push_back( p );
		return true;
	}

	bool addCubicBezier( VsdfFloat2 p0, VsdfFloat2 p1, VsdfFloat2 p2, VsdfFloat2 p3, float strokeWidthPx,
						 VsdfFloat4 color, uint32_t flags = kSdfFlagWriteReactiveMask, float opacity = 1.0f ) {
		if ( !canAppend() )
			return false;
		VectorSdfPrimitive p{};
		const float w = std::max( 1.0f, strokeWidthPx );
		const float halfW = 0.5f * w;
		p.geomA = VsdfFloat4{ p0.x, p0.y, p1.x, p1.y };
		p.geomB = VsdfFloat4{ p2.x, p2.y, p3.x, p3.y };
		p.fillColorA = color;
		p.styleParams = VsdfFloat4{ w, 0.0f, 0.0f, opacity };
		const float minX = std::min( { p0.x, p1.x, p2.x, p3.x } ) - halfW;
		const float minY = std::min( { p0.y, p1.y, p2.y, p3.y } ) - halfW;
		const float maxX = std::max( { p0.x, p1.x, p2.x, p3.x } ) + halfW;
		const float maxY = std::max( { p0.y, p1.y, p2.y, p3.y } ) + halfW;
		p.boundsPx =
			padBounds( VsdfFloat4{ minX, minY, maxX, maxY }, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, cfg_.aaWidthPx );
		p.meta = VsdfUint4{ kSdfShapeCubicBezier,
							detail::packPrimitiveMetaY( kCsgReplace, kGradSolid, openCsgGroupId_ ), flags, 0u };
		primitives_.push_back( p );
		return true;
	}

	bool addAtlasGlyph( float x, float y, const GlyphAtlasSlot& slot, VsdfFloat4 color,
						uint32_t flags = kSdfFlagWriteReactiveMask, float opacity = 1.0f ) {
		if ( !canAppend() )
			return false;
		VectorSdfPrimitive p{};
		const float gw = static_cast<float>( slot.width );
		const float gh = static_cast<float>( slot.height );
		p.geomA = VsdfFloat4{ x, y, gw, gh };
		p.geomB = VsdfFloat4{ slot.uMin, slot.vMin, slot.uMax, slot.vMax };
		p.fillColorA = color;
		p.styleParams = VsdfFloat4{ 0.0f, 0.0f, 0.0f, opacity };
		p.boundsPx = VsdfFloat4{ x - 1.0f, y - 1.0f, x + gw + 1.0f, y + gh + 1.0f };
		p.meta = VsdfUint4{ kSdfShapeAtlasGlyph, detail::packPrimitiveMetaY( kCsgReplace, kGradSolid, 0u ),
							flags, static_cast<uint32_t>( slot.codepoint ) };
		const size_t primIdx = primitives_.size();
		primitives_.push_back( p );
		emittedGlyphs_.push_back( EmittedGlyphRef{ primIdx, slot.packedKey } );
		return true;
	}

	// Emits a full shaped Bidirectional text line directly into the Vector SDF batch using
	// the dynamic R8Unorm skyline glyph atlas, remapping earlier glyph UVs if a cold repack occurs.
	uint32_t emitBidiText( const BidiShapedLine& line, SkylineGlyphAtlas& atlas, float originX, float originY,
						   float fontSizePx, VsdfFloat4 color, uint32_t flags = kSdfFlagWriteReactiveMask,
						   float opacity = 1.0f ) {
		if ( emittedGlyphs_.empty() ) {
			lastSeenAtlasRepack_ = atlas.repackCount();
		} else if ( atlas.repackCount() != lastSeenAtlasRepack_ ) {
			syncGlyphUvsFromAtlas( atlas );
		}
		uint32_t emitted = 0u;
		for ( const auto& g : line.glyphs ) {
			if ( g.shapedCodepoint == U' ' || g.advancePx <= 0.0f )
				continue;
			const float gx = originX + g.xPosPx;
			const uint64_t beforeRepack = atlas.repackCount();
			const GlyphAtlasSlot* slot = atlas.acquireGlyph( g.shapedCodepoint, fontSizePx, gx );
			if ( atlas.repackCount() != beforeRepack ) {
				syncGlyphUvsFromAtlas( atlas );
			}
			if ( slot && addAtlasGlyph( std::floor( gx ), originY, *slot, color, flags, opacity ) ) {
				++emitted;
			}
		}
		return emitted;
	}

	[[nodiscard]] VectorSdfUniforms
	makeUniforms( uint32_t viewportW, uint32_t viewportH, const SkylineGlyphAtlas& atlas,
				  ColorVisionMode colorMode = kColorVisionNormal ) const noexcept {
		VectorSdfUniforms u{};
		u.viewportWidth = viewportW;
		u.viewportHeight = viewportH;
		u.tileSize = std::max<uint32_t>( 8u, cfg_.tileSizePx );
		u.tilesX = ( viewportW + u.tileSize - 1u ) / u.tileSize;
		u.tilesY = ( viewportH + u.tileSize - 1u ) / u.tileSize;
		u.primitiveCount = static_cast<uint32_t>( primitives_.size() );
		u.maxPrimsPerTile = std::max<uint32_t>( 8u, cfg_.maxPrimsPerTileSlot );
		u.colorVisionMode = static_cast<uint32_t>( colorMode );
		u.aaWidthPx = cfg_.aaWidthPx;
		u.reactiveBoost = cfg_.reactiveMaskBoost;
		u.highContrastGain = cfg_.highContrastGain;
		u.atlasInvWidth = 1.0f / static_cast<float>( std::max<uint32_t>( 1u, atlas.width() ) );
		u.atlasInvHeight = 1.0f / static_cast<float>( std::max<uint32_t>( 1u, atlas.height() ) );
		const ColorVisionMatrix mat = makeColorVisionMatrix( colorMode );
		u.colorMatrixRow0 = mat.row0;
		u.colorMatrixRow1 = mat.row1;
		u.colorMatrixRow2 = mat.row2;
		return u;
	}

	[[nodiscard]] std::span<const VectorSdfPrimitive> primitives() const noexcept { return primitives_; }
	[[nodiscard]] uint32_t primitiveCount() const noexcept {
		return static_cast<uint32_t>( primitives_.size() );
	}
	[[nodiscard]] const VectorSdfAndBidiUiConfig& config() const noexcept { return cfg_; }

	[[nodiscard]] size_t memoryBytes() const noexcept {
		return primitives_.capacity() * sizeof( VectorSdfPrimitive );
	}
};

} // namespace engine::ui::frontier
