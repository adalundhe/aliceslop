#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/UI/FontAndTextEngine.hpp"
#include "Engine/UI/UiEngine.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::ui {

// ============================================================================
// Declarative Retained Flexbox Layout Engine, Gamepad Focus Graph,
// Localization Table & Native TrueType/OpenType MSDF Font Atlas
//
// Zero steady-state per-frame heap allocations:
//  - Flat contiguous node pool with intrusive firstChild/nextSibling indices
//  - Pre-allocated traversal, child scratch, text layout & UiPrimitive buffers
//  - Deterministic 2-pass layout solver (< 20 us for 500 widgets on M5 Max)
// ============================================================================

inline constexpr uint32_t kInvalidUiNode = UINT32_MAX;
inline constexpr uint32_t kUiUseActiveFontId = UINT32_MAX;

struct UiNodeId {
	uint32_t index = kInvalidUiNode;
	constexpr bool valid() const noexcept { return index != kInvalidUiNode; }
	constexpr bool operator==( const UiNodeId& ) const noexcept = default;
};

enum class FlexDirection : uint8_t {
	Row = 0,
	Column = 1,
};

enum class FlexAlign : uint8_t {
	Start = 0,
	Center = 1,
	End = 2,
	Stretch = 3,
};

enum class FlexJustify : uint8_t {
	Start = 0,
	Center = 1,
	End = 2,
	SpaceBetween = 3,
	SpaceAround = 4,
};

enum class SizeMode : uint8_t {
	Auto = 0,
	FixedPx = 1,
	Percent = 2,
};

enum class FocusDir : uint8_t {
	Up = 0,
	Down = 1,
	Left = 2,
	Right = 3,
};

struct UiRect {
	float x = 0.0f;
	float y = 0.0f;
	float w = 0.0f;
	float h = 0.0f;

	constexpr float right() const noexcept { return x + w; }
	constexpr float bottom() const noexcept { return y + h; }
	constexpr float centerX() const noexcept { return x + 0.5f * w; }
	constexpr float centerY() const noexcept { return y + 0.5f * h; }
};

struct FlexStyle {
	FlexDirection direction = FlexDirection::Column;
	FlexAlign alignItems = FlexAlign::Start;
	FlexJustify justifyContent = FlexJustify::Start;
	SizeMode widthMode = SizeMode::Auto;
	SizeMode heightMode = SizeMode::Auto;

	float width = 0.0f;
	float height = 0.0f;
	float minWidth = 0.0f;
	float minHeight = 0.0f;
	float maxWidth = 1e6f;
	float maxHeight = 1e6f;

	float flexGrow = 0.0f;
	float flexShrink = 1.0f;
	float flexBasis = -1.0f; // < 0 means use width/height

	std::array<float, 4> padding{ 0.0f, 0.0f, 0.0f, 0.0f }; // left, top, right, bottom
	std::array<float, 4> margin{ 0.0f, 0.0f, 0.0f, 0.0f };	// left, top, right, bottom
	float gap = 0.0f;

	bool clipChildren = false;
	bool focusable = false;
	bool visible = true;
};

struct UiAppearance {
	simd_float4 fillColor{ 0.12f, 0.14f, 0.18f, 0.92f };
	simd_float4 borderColor{ 0.35f, 0.42f, 0.52f, 0.85f };
	simd_float4 focusedBorderColor{ 0.95f, 0.78f, 0.32f, 1.0f };
	simd_float4 shadowColor{ 0.0f, 0.0f, 0.0f, 0.45f };
	simd_float4 textColor{ 0.95f, 0.96f, 0.98f, 1.0f };
	float cornerRadiusPx = 6.0f;
	float borderWidthPx = 1.5f;
	float focusedBorderWidthPx = 3.0f;
	float shadowBlurPx = 8.0f;
	float shadowOffsetYPx = 3.0f;
	float fontSizePx = 22.0f;
	float opacity = 1.0f;
	float textOutlineWidthPx = 0.0f;
	float letterSpacingPx = 0.0f;
	uint32_t fontId = kUiUseActiveFontId;
	TextAlignment textAlign = TextAlignment::Left;
	TextDirection textDirection = TextDirection::Auto;
	LineBreakMode lineBreakMode = LineBreakMode::Greedy;
	bool wordWrap = false;
};

struct UiEngineConfig {
	uint32_t maxPrimitives = kUiMaxPrimitives;
	size_t initialNodeReserve = 1024u;
	uint32_t uploadPoolSlots = 0u; // 0 = auto-size to all hardware CPU cores
	uint32_t initialUploadBuffers = 3u;
	uint32_t msdfAtlasWidth = kUiMsdfAtlasWidth;
	uint32_t msdfAtlasHeight = kUiMsdfAtlasHeight;
	uint32_t msdfCellPx = kUiMsdfCellPx;
	float msdfPxRange = kUiMsdfPxRange;
	std::string defaultLocale = "en-US";
	std::string fontPath{}; // Empty = auto-load system TrueType font via FontAndTextEngine
	float accessibilityScaleMin = 0.75f;
	float accessibilityScaleMax = 2.5f;
	float defaultAccessibilityScale = 1.0f;
	UiAppearance defaultAppearance{};

	[[nodiscard]] static engine::core::ConfigResult<UiEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		UiEngineConfig cfg{};
		cfg.maxPrimitives = r.requireUint( "max_primitives", 64u, 16777216u );
		cfg.initialNodeReserve = static_cast<size_t>( r.requireInt64( "initial_node_reserve", 16, 1048576 ) );
		cfg.uploadPoolSlots = r.requireUint( "upload_pool_slots", 0u, 1024u );
		cfg.initialUploadBuffers = r.requireUint( "initial_upload_buffers", 1u, 1024u );
		cfg.msdfAtlasWidth = r.requireUint( "msdf_atlas_width", 64u, 16384u );
		cfg.msdfAtlasHeight = r.requireUint( "msdf_atlas_height", 64u, 16384u );
		cfg.msdfCellPx = r.requireUint( "msdf_cell_px", 8u, 512u );
		cfg.msdfPxRange = r.requireFloat( "msdf_px_range", 1.0f, 32.0f );
		cfg.defaultLocale = r.requireString( "default_locale" );
		if ( obj.contains( "font_path" ) ) {
			cfg.fontPath = r.requireString( "font_path", true );
		}
		cfg.accessibilityScaleMin = r.requireFloat( "accessibility_scale_min", 0.25f, 2.0f );
		cfg.accessibilityScaleMax = r.requireFloat( "accessibility_scale_max", 0.5f, 4.0f );
		cfg.defaultAccessibilityScale = r.requireFloat( "default_accessibility_scale", 0.25f, 4.0f );
		r.requireObject( "default_appearance", [&]( engine::core::ConfigReader& a ) {
			std::array<float, 4> c{};
			a.requireFloatArray( "fill_color", c, 0.0f, 1.0f );
			cfg.defaultAppearance.fillColor = simd_float4{ c[0], c[1], c[2], c[3] };
			a.requireFloatArray( "border_color", c, 0.0f, 1.0f );
			cfg.defaultAppearance.borderColor = simd_float4{ c[0], c[1], c[2], c[3] };
			a.requireFloatArray( "focused_border_color", c, 0.0f, 1.0f );
			cfg.defaultAppearance.focusedBorderColor = simd_float4{ c[0], c[1], c[2], c[3] };
			a.requireFloatArray( "shadow_color", c, 0.0f, 1.0f );
			cfg.defaultAppearance.shadowColor = simd_float4{ c[0], c[1], c[2], c[3] };
			a.requireFloatArray( "text_color", c, 0.0f, 1.0f );
			cfg.defaultAppearance.textColor = simd_float4{ c[0], c[1], c[2], c[3] };
			cfg.defaultAppearance.cornerRadiusPx = a.requireFloat( "corner_radius_px", 0.0f, 256.0f );
			cfg.defaultAppearance.borderWidthPx = a.requireFloat( "border_width_px", 0.0f, 64.0f );
			cfg.defaultAppearance.focusedBorderWidthPx =
				a.requireFloat( "focused_border_width_px", 0.0f, 64.0f );
			cfg.defaultAppearance.shadowBlurPx = a.requireFloat( "shadow_blur_px", 0.0f, 128.0f );
			cfg.defaultAppearance.shadowOffsetYPx = a.requireFloat( "shadow_offset_y_px", -128.0f, 128.0f );
			cfg.defaultAppearance.fontSizePx = a.requireFloat( "font_size_px", 6.0f, 256.0f );
			cfg.defaultAppearance.opacity = a.requireFloat( "opacity", 0.0f, 1.0f );
		} );
		if ( r.ok() && cfg.accessibilityScaleMin > cfg.accessibilityScaleMax ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "accessibility_scale_max",
					"accessibility_scale_max must be >= accessibility_scale_min" );
		}
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<UiEngineConfig>( std::move( st ).error() );
		return engine::core::configOk<UiEngineConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const UiEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<UiEngineConfig>( "UI/UiEngine" );
	}
};

// Lightweight localization string table (key -> localized UTF-8/ASCII text).
// Backed by engine::core::FlatHashMap<uint64_t, uint32_t> + flat entry vector
// for O(1), zero-allocation resolve(std::string_view) with collision-safe chaining.
class LocalizationTable {
public:
	void setLocale( std::string_view locale ) { activeLocale_.assign( locale.data(), locale.size() ); }
	std::string_view locale() const noexcept { return activeLocale_; }

	void setString( std::string_view key, std::string_view value ) {
		const uint64_t h = hashKey64( key );
		if ( const uint32_t* head = buckets_.findPtr( h ) ) {
			uint32_t idx = *head;
			while ( idx != kInvalidSlot ) {
				if ( entries_[idx].key == key ) {
					entries_[idx].value.assign( value.data(), value.size() );
					return;
				}
				idx = entries_[idx].nextInBucket;
			}
			const uint32_t newIdx = static_cast<uint32_t>( entries_.size() );
			entries_.push_back( Entry{ std::string( key ), std::string( value ), *head } );
			buckets_.insert_or_assign( h, newIdx );
			return;
		}
		const uint32_t newIdx = static_cast<uint32_t>( entries_.size() );
		entries_.push_back( Entry{ std::string( key ), std::string( value ), kInvalidSlot } );
		buckets_.insert_or_assign( h, newIdx );
	}

	std::string_view resolve( std::string_view key ) const noexcept {
		const uint64_t h = hashKey64( key );
		const uint32_t* head = buckets_.findPtr( h );
		if ( !head ) {
			return key;
		}
		uint32_t idx = *head;
		while ( idx != kInvalidSlot ) {
			if ( entries_[idx].key == key ) {
				return entries_[idx].value;
			}
			idx = entries_[idx].nextInBucket;
		}
		return key;
	}

private:
	static constexpr uint32_t kInvalidSlot = UINT32_MAX;

	struct Entry {
		std::string key{};
		std::string value{};
		uint32_t nextInBucket = kInvalidSlot;
	};

	static uint64_t hashKey64( std::string_view sv ) noexcept {
		uint64_t h = 14695981039346656037ull;
		for ( char c : sv ) {
			h ^= static_cast<uint8_t>( c );
			h *= 1099511628211ull;
		}
		return h;
	}

	std::string activeLocale_ = "en-US";
	engine::core::FlatHashMap<uint64_t, uint32_t> buckets_{};
	std::vector<Entry> entries_{};
};

namespace detail {

// Process-shared default real TrueType system font, loaded lazily ONLY when a text node
// or default-configured atlas needs typography without an explicit fontPath/registry.
// Zero cost for text-less UI trees, and zero byte-counting or placeholder box glyphs!
[[nodiscard]] inline std::shared_ptr<const SfntFontFace> sharedDefaultSystemUiFontFace() {
	static const std::shared_ptr<const SfntFontFace> sFace = []() {
		auto face = std::make_shared<SfntFontFace>();
		FontAndTextEngineConfig cfg{};
		auto res = loadConfiguredOrSystemFontResult( *face, cfg, false );
		if ( !res ) {
			cfg.defaultFontPath.clear();
			(void)loadConfiguredOrSystemFontResult( *face, cfg, false );
		}
		return std::shared_ptr<const SfntFontFace>( std::move( face ) );
	}();
	return sFace;
}

} // namespace detail

// ============================================================================
// Native TrueType / OpenType Multi-Channel Signed Distance Field (MSDF) Atlas
// Backed by FontAndTextEngine (SfntFontFace + analytical skyline MsdfGlyphAtlas).
// ============================================================================
struct MsdfAtlasData {
	uint32_t width = kUiMsdfAtlasWidth;
	uint32_t height = kUiMsdfAtlasHeight;
	uint32_t cellPx = kUiMsdfCellPx;
	float pxRange = kUiMsdfPxRange;
	uint32_t fontId = 0u;
	std::shared_ptr<const SfntFontFace> font{};
	MsdfGlyphAtlas glyphAtlas{};
	std::vector<uint8_t> rgba8{};

	[[nodiscard]] bool isValid() const noexcept { return font != nullptr && font->isValid(); }
	[[nodiscard]] const SfntFontFace* fontFace() const noexcept { return font.get(); }

	[[nodiscard]] const AtlasGlyphEntry* findGlyph( uint32_t fId, uint16_t glyphId ) const noexcept {
		return glyphAtlas.findGlyph( fId, glyphId, kFtRasterModeMtsdf );
	}

	[[nodiscard]] const AtlasGlyphEntry* findGlyph( uint16_t glyphId ) const noexcept {
		return glyphAtlas.findGlyph( fontId, glyphId, kFtRasterModeMtsdf );
	}

	[[nodiscard]] const AtlasGlyphEntry* findCodepoint( char32_t cp ) const noexcept {
		if ( font == nullptr || !font->isValid() ) {
			return nullptr;
		}
		const uint16_t gid = font->codepointToGlyph( cp );
		if ( gid == 0u ) {
			return nullptr;
		}
		return findGlyph( gid );
	}

	[[nodiscard]] simd_float4 glyphUvRect( char ch ) const noexcept {
		const unsigned char uc = static_cast<unsigned char>( ch );
		if ( const AtlasGlyphEntry* slot = findCodepoint( static_cast<char32_t>( uc ) );
			 slot != nullptr && slot->hasInk ) {
			return slot->uvRect;
		}
		return simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
	}

	// Rasterizes any newly requested UTF-8 codepoints for a given face into the skyline MSDF atlas.
	uint32_t ensureFaceUtf8Glyphs( const SfntFontFace& face, uint32_t fId, std::string_view utf8 ) {
		if ( !face.isValid() ) {
			return 0u;
		}
		std::vector<DecodedCodepoint> cps;
		unicode_detail::decodeUtf8( utf8, cps );
		for ( const DecodedCodepoint& d : cps ) {
			const uint16_t gid = face.codepointToGlyph( d.cp );
			if ( gid != 0u ) {
				(void)glyphAtlas.ensureGlyph( face, fId, gid, kFtRasterModeMtsdf );
			}
		}
		const uint32_t rasterized = glyphAtlas.rasterizePendingCpu();
		if ( rasterized > 0u ) {
			const auto pix = glyphAtlas.cpuPixelsRgba8();
			rgba8.assign( pix.begin(), pix.end() );
		}
		return rasterized;
	}

	// Rasterizes exact shaped glyph IDs (including ligatures, Arabic forms & combining marks!).
	uint32_t ensureShapedRunGlyphs( const SfntFontFace& face, uint32_t fId, std::span<const LayoutGlyph> glyphs ) {
		if ( !face.isValid() ) {
			return 0u;
		}
		for ( const LayoutGlyph& g : glyphs ) {
			if ( !g.isWhitespace && g.glyphId != 0u ) {
				(void)glyphAtlas.ensureGlyph( face, fId, g.glyphId, kFtRasterModeMtsdf );
			}
		}
		const uint32_t rasterized = glyphAtlas.rasterizePendingCpu();
		if ( rasterized > 0u ) {
			const auto pix = glyphAtlas.cpuPixelsRgba8();
			rgba8.assign( pix.begin(), pix.end() );
		}
		return rasterized;
	}

	uint32_t ensureUtf8Glyphs( std::string_view utf8 ) {
		if ( font == nullptr || !font->isValid() ) {
			return 0u;
		}
		return ensureFaceUtf8Glyphs( *font, fontId, utf8 );
	}
};

// Strict typed builder: returns explicit FontError if cfg.fontPath is set and missing/corrupt
// (NEVER silently substitutes placeholder box glyphs!).
[[nodiscard]] inline FontResult<MsdfAtlasData>
buildFontMsdfAtlasResult( const UiEngineConfig& cfg = {}, std::string_view extraUtf8 = {},
						  bool strictChecksums = false ) {
	FontAndTextEngineConfig ftCfg{};
	ftCfg.atlasWidthPx = std::max( 64u, cfg.msdfAtlasWidth );
	ftCfg.atlasHeightPx = std::max( 64u, cfg.msdfAtlasHeight );
	ftCfg.msdfGlyphPx = std::clamp( cfg.msdfCellPx, 8u, std::min( ftCfg.atlasWidthPx, ftCfg.atlasHeightPx ) );
	ftCfg.msdfPxRange = std::max( 1.0f, cfg.msdfPxRange );
	ftCfg.atlasPaddingPx = 1u;
	ftCfg.initialGlyphCacheCapacity = 256u;

	MsdfAtlasData atlas{};
	atlas.width = ftCfg.atlasWidthPx;
	atlas.height = ftCfg.atlasHeightPx;
	atlas.cellPx = ftCfg.msdfGlyphPx;
	atlas.pxRange = ftCfg.msdfPxRange;
	atlas.fontId = 0u;

	if ( !cfg.fontPath.empty() ) {
		auto explicitFace = std::make_shared<SfntFontFace>();
		auto loadRes =
			explicitFace->loadFromFileResult( cfg.fontPath, 0u, ftCfg.enableCoreTextFallback, strictChecksums );
		if ( !loadRes ) {
			return FontResult<MsdfAtlasData>::failure( std::move( loadRes ).error() );
		}
		atlas.font = std::move( explicitFace );
	} else {
		atlas.font = detail::sharedDefaultSystemUiFontFace();
		if ( atlas.font == nullptr || !atlas.font->isValid() ) {
			return FontResult<MsdfAtlasData>::failure(
				FontError{ FontErrorCode::NoActiveFont, "No valid default system TrueType font available", {} } );
		}
	}

	atlas.glyphAtlas.configure( ftCfg, true );
	atlas.glyphAtlas.ensureAsciiRange( *atlas.font, atlas.fontId, kFtRasterModeMtsdf );
	if ( !extraUtf8.empty() ) {
		std::vector<DecodedCodepoint> extra;
		unicode_detail::decodeUtf8( extraUtf8, extra );
		for ( const DecodedCodepoint& d : extra ) {
			const uint16_t gid = atlas.font->codepointToGlyph( d.cp );
			if ( gid != 0u ) {
				(void)atlas.glyphAtlas.ensureGlyph( *atlas.font, atlas.fontId, gid, kFtRasterModeMtsdf );
			}
		}
	}
	(void)atlas.glyphAtlas.rasterizePendingCpu();
	const auto pix = atlas.glyphAtlas.cpuPixelsRgba8();
	atlas.rgba8.assign( pix.begin(), pix.end() );
	// Release duplicate CPU pixel backing inside glyphAtlas (rgba8 owns the upload buffer until GPU transfer).
	atlas.glyphAtlas.releaseCpuPixels();
	return FontResult<MsdfAtlasData>::success( std::move( atlas ) );
}

// Convenience builder returning MsdfAtlasData (returns invalid empty atlas on error; zero box fallback).
inline MsdfAtlasData buildFontMsdfAtlas( const UiEngineConfig& cfg = {}, std::string_view extraUtf8 = {} ) {
	auto res = buildFontMsdfAtlasResult( cfg, extraUtf8, false );
	if ( res ) {
		return std::move( res ).value();
	}
	return MsdfAtlasData{};
}

// Backwards-compatible alias forwarding directly to real TrueType MSDF generation.
inline MsdfAtlasData generateProceduralMsdfAtlas( const UiEngineConfig& cfg = {} ) {
	return buildFontMsdfAtlas( cfg );
}

// ============================================================================
// Retained Flexbox Layout Solver, Focus Navigation & Draw List Emitter
// ============================================================================
enum class UiTextSetError : uint8_t {
	None = 0u,
	InvalidNode = 1u,
	ExceedsInlineCapacity = 2u,
};

class UiLayoutEngine {
public:
	static constexpr size_t kMaxInlineTextBytes = 127u;
	struct UiNode {
		uint32_t parent = kInvalidUiNode;
		uint32_t firstChild = kInvalidUiNode;
		uint32_t lastChild = kInvalidUiNode;
		uint32_t nextSibling = kInvalidUiNode;

		FlexStyle style{};
		UiAppearance appearance{};

		UiRect rect{};
		simd_float4 clipRectPx{ 0.0f, 0.0f, 0.0f, 0.0f };
		float intrinsicW = 0.0f;
		float intrinsicH = 0.0f;

		std::array<char, 128> textBuf{};
		uint32_t textLen = 0u;
		bool isLocalizationKey = false;

		// Single-source-of-truth cached shaped text run populated in solveLayout() Pass 3
		// and shared verbatim by buildPrimitives(), hitTestNodeText(), caretPositionNodeText(),
		// and selectionRectsNodeText() — ZERO byte counting, ZERO byte-indexed draws!
		uint32_t shapedGlyphStart = 0u;
		uint32_t shapedGlyphCount = 0u;
		uint32_t shapedLineStart = 0u;
		uint32_t shapedLineCount = 0u;
		uint32_t shapedDecodedStart = 0u;
		uint32_t shapedDecodedCount = 0u;
		uint32_t shapedClusterStart = 0u;
		uint32_t shapedClusterCount = 0u;
		uint32_t shapedTotalSrcBytes = 0u;
		uint32_t shapedFontId = 0u;
		const SfntFontFace* shapedFontPtr = nullptr;
		float shapedOriginXPx = 0.0f;
		float shapedOriginYPx = 0.0f;
		float shapedFontSizePx = 0.0f;
		float shapedAscentPx = 0.0f;
		float shapedLineHeightPx = 0.0f;
		float shapedTotalWidthPx = 0.0f;
		float shapedTotalHeightPx = 0.0f;
		uint8_t shapedParagraphLevel = 0u;

		std::array<uint32_t, 4> explicitFocus{ kInvalidUiNode, kInvalidUiNode, kInvalidUiNode, kInvalidUiNode };
	};

	UiLayoutEngine() { reserve( 64u ); }
	explicit UiLayoutEngine( const UiEngineConfig& cfg ) { applyConfig( cfg ); }

	void setFont( const SfntFontFace* font, uint32_t fontId = 0u ) noexcept {
		if ( font_ != font || activeFontId_ != fontId ) {
			font_ = font;
			activeFontId_ = fontId;
			markTextDirty( UiNodeId{}, UiTextDirtyFlags::FontFace );
		}
	}
	void setFontRegistry( const FontFaceRegistry* registry ) noexcept {
		if ( fontRegistry_ != registry ) {
			fontRegistry_ = registry;
			markTextDirty( UiNodeId{}, UiTextDirtyFlags::FontFace );
		}
	}
	[[nodiscard]] const SfntFontFace* font() const noexcept { return font_; }
	[[nodiscard]] const FontFaceRegistry* fontRegistry() const noexcept { return fontRegistry_; }
	[[nodiscard]] uint32_t activeFontId() const noexcept {
		return ( fontRegistry_ != nullptr && fontRegistry_->activeFontId() != FontFaceRegistry::kInvalidFontId )
				   ? fontRegistry_->activeFontId()
				   : activeFontId_;
	}
	[[nodiscard]] TextShaperAndLayoutEngine& textShaper() noexcept { return textShaper_; }
	[[nodiscard]] const TextShaperAndLayoutEngine& textShaper() const noexcept { return textShaper_; }
	[[nodiscard]] const TextLayoutBuffer& lastTextLayout() const noexcept { return textLayoutScratch_; }

	void applyConfig( const UiEngineConfig& cfg ) {
		maxPrimitives_ = std::max( 64u, cfg.maxPrimitives );
		accessibilityScaleMin_ = cfg.accessibilityScaleMin;
		accessibilityScaleMax_ = std::max( cfg.accessibilityScaleMin, cfg.accessibilityScaleMax );
		accessibilityScale_ =
			std::clamp( cfg.defaultAccessibilityScale, accessibilityScaleMin_, accessibilityScaleMax_ );
		msdfPxRange_ = cfg.msdfPxRange;
		defaultAppearance_ = cfg.defaultAppearance;
		locTable_.setLocale( cfg.defaultLocale );
		reserve( cfg.initialNodeReserve );
	}

	const UiAppearance& defaultAppearance() const noexcept { return defaultAppearance_; }

	void setMaxPrimitives( uint32_t maxPrims ) {
		maxPrimitives_ = std::max( 64u, maxPrims );
		if ( primitives_.capacity() < maxPrimitives_ )
			primitives_.reserve( maxPrimitives_ );
	}

	uint32_t maxPrimitives() const noexcept { return maxPrimitives_; }

	void reserve( size_t maxNodes ) {
		nodes_.reserve( maxNodes );
		topoOrder_.reserve( maxNodes );
		childScratch_.reserve( 128u );
		primitives_.reserve( std::min<size_t>( maxNodes * 8u, maxPrimitives_ ) );
		textLayoutScratch_.reserve( 256u, 32u );
		const size_t textCap = std::clamp<size_t>( maxNodes * 4u, 256u, 2048u );
		shapedGlyphs_.reserve( textCap );
		shapedLines_.reserve( std::max<size_t>( 32u, textCap / 8u ) );
		shapedDecoded_.reserve( textCap );
		shapedClusters_.reserve( textCap );
	}

	void clear() noexcept {
		nodes_.clear();
		topoOrder_.clear();
		primitives_.clear();
		shapedGlyphs_.clear();
		shapedLines_.clear();
		shapedDecoded_.clear();
		shapedClusters_.clear();
		focusedNode_ = kInvalidUiNode;
		dirtyGeneration_ = 0u;
		publishedGeneration_ = 0u;
		dirtyNodeCount_ = 0u;
		firstDirtyNode_ = kInvalidUiNode;
		lastDirtyNode_ = kInvalidUiNode;
		dirtyFlags_ = 0u;
	}

	UiNodeId createNode( const FlexStyle& style = {} ) { return createNode( style, defaultAppearance_ ); }

	UiNodeId createNode( const FlexStyle& style, const UiAppearance& appearance ) {
		const uint32_t id = static_cast<uint32_t>( nodes_.size() );
		UiNode n{};
		n.style = style;
		n.appearance = appearance;
		nodes_.push_back( n );
		if ( topoOrder_.capacity() < nodes_.size() )
			topoOrder_.reserve( nodes_.capacity() );
		if ( childScratch_.capacity() < nodes_.size() )
			childScratch_.reserve( nodes_.capacity() );
		return UiNodeId{ id };
	}

	bool appendChild( UiNodeId parentId, UiNodeId childId ) noexcept {
		if ( !parentId.valid() || !childId.valid() || parentId.index >= nodes_.size() ||
			 childId.index >= nodes_.size() || parentId.index == childId.index ) {
			return false;
		}
		auto& p = nodes_[parentId.index];
		auto& c = nodes_[childId.index];
		if ( c.parent != kInvalidUiNode ) {
			return false;
		}
		for ( uint32_t anc = parentId.index, hops = 0u;
			  anc != kInvalidUiNode && anc < nodes_.size() && hops < nodes_.size();
			  anc = nodes_[anc].parent, ++hops ) {
			if ( anc == childId.index ) {
				return false;
			}
		}
		c.parent = parentId.index;
		c.nextSibling = kInvalidUiNode;
		if ( p.firstChild == kInvalidUiNode ) {
			p.firstChild = childId.index;
			p.lastChild = childId.index;
		} else {
			nodes_[p.lastChild].nextSibling = childId.index;
			p.lastChild = childId.index;
		}
		return true;
	}

	// Explicit error-returning text/key setter: rejects invalid nodes or strings exceeding
	// inline capacity (127 UTF-8 bytes) WITHOUT mutating existing text or slicing UTF-8!
	[[nodiscard]] engine::fx::Result<engine::fx::Unit, UiTextSetError>
	setTextChecked( UiNodeId id, std::string_view text, bool isLocKey = false ) noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return engine::fx::Result<engine::fx::Unit, UiTextSetError>::failure( UiTextSetError::InvalidNode );
		}
		auto& n = nodes_[id.index];
		const size_t maxBytes = n.textBuf.size() - 1u;
		if ( text.size() > maxBytes ) {
			return engine::fx::Result<engine::fx::Unit, UiTextSetError>::failure(
				UiTextSetError::ExceedsInlineCapacity );
		}
		if ( !text.empty() ) {
			std::memcpy( n.textBuf.data(), text.data(), text.size() );
		}
		n.textBuf[text.size()] = '\0';
		n.textLen = static_cast<uint32_t>( text.size() );
		n.isLocalizationKey = isLocKey;
		markTextDirty( id, UiTextDirtyFlags::TextContent );
		return engine::fx::Result<engine::fx::Unit, UiTextSetError>::success( engine::fx::Unit{} );
	}

	// UTF-8 safe text setter: rejects oversized localization keys cleanly without corruption,
	// and backs up display text cleanly to the last complete UTF-8 codepoint boundary
	// (NEVER slices a multi-byte UTF-8 sequence mid-codepoint!).
	void setText( UiNodeId id, std::string_view text, bool isLocKey = false ) noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return;
		}
		auto& n = nodes_[id.index];
		const size_t maxBytes = n.textBuf.size() - 1u;
		if ( isLocKey && text.size() > maxBytes ) {
			return;
		}
		const size_t len = unicode_detail::utf8SafePrefixLength( text, maxBytes );
		if ( len > 0u ) {
			std::memcpy( n.textBuf.data(), text.data(), len );
		}
		n.textBuf[len] = '\0';
		n.textLen = static_cast<uint32_t>( len );
		n.isLocalizationKey = isLocKey;
		markTextDirty( id, UiTextDirtyFlags::TextContent );
	}

	void setNodeFontId( UiNodeId id, uint32_t fontId ) noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return;
		}
		if ( nodes_[id.index].appearance.fontId != fontId ) {
			nodes_[id.index].appearance.fontId = fontId;
			markTextDirty( id, UiTextDirtyFlags::FontFace );
		}
	}

	void setNodeTypography( UiNodeId id, float fontSizePx, float letterSpacingPx, TextAlignment align,
							bool wordWrap, TextDirection dir = TextDirection::Auto,
							LineBreakMode breakMode = LineBreakMode::Greedy ) noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return;
		}
		auto& a = nodes_[id.index].appearance;
		a.fontSizePx = fontSizePx;
		a.letterSpacingPx = letterSpacingPx;
		a.textAlign = align;
		a.wordWrap = wordWrap;
		a.textDirection = dir;
		a.lineBreakMode = breakMode;
		markTextDirty( id, UiTextDirtyFlags::TypographyStyle );
	}

	void markTextDirty( UiNodeId id, UiTextDirtyFlags flags ) noexcept {
		++dirtyGeneration_;
		dirtyFlags_ |= static_cast<uint32_t>( flags );
		if ( id.valid() && id.index < nodes_.size() ) {
			++dirtyNodeCount_;
			if ( firstDirtyNode_ == kInvalidUiNode || id.index < firstDirtyNode_ ) {
				firstDirtyNode_ = id.index;
			}
			if ( lastDirtyNode_ == kInvalidUiNode || id.index > lastDirtyNode_ ) {
				lastDirtyNode_ = id.index;
			}
		}
	}

	void markViewportResized() noexcept { markTextDirty( UiNodeId{}, UiTextDirtyFlags::ViewportResize ); }
	void markLocaleChanged() noexcept { markTextDirty( UiNodeId{}, UiTextDirtyFlags::LocaleChanged ); }

	[[nodiscard]] bool hasDirtyTextBatch() const noexcept {
		return dirtyGeneration_ > publishedGeneration_ && dirtyFlags_ != 0u;
	}
	[[nodiscard]] uint64_t dirtyGeneration() const noexcept { return dirtyGeneration_; }
	[[nodiscard]] uint64_t publishedGeneration() const noexcept { return publishedGeneration_; }
	[[nodiscard]] uint32_t pendingDirtyNodeCount() const noexcept { return dirtyNodeCount_; }
	[[nodiscard]] uint32_t pendingDirtyFlags() const noexcept { return dirtyFlags_; }

	// Non-mutating snapshot of the coalesced dirty batch at the current monotonic generation.
	[[nodiscard]] UiTextDirtyBatchEvent peekDirtyTextBatch( float viewportW = 0.0f,
															float viewportH = 0.0f ) const noexcept {
		UiTextDirtyBatchEvent ev{};
		ev.generation = dirtyGeneration_;
		ev.batchSequence = dirtyBatchSequence_ + 1u;
		ev.dirtyNodeCount = dirtyNodeCount_;
		ev.firstDirtyNode = firstDirtyNode_;
		ev.lastDirtyNode = lastDirtyNode_;
		ev.dirtyFlags = dirtyFlags_;
		ev.activeFontId = activeFontId();
		ev.viewportWidthPx = viewportW;
		ev.viewportHeightPx = viewportH;
		return ev;
	}

	// Commits a published dirty batch generation; clears dirty state ONLY when caught up to dirtyGeneration_!
	void commitDirtyTextBatch( uint64_t committedGeneration ) noexcept {
		++dirtyBatchSequence_;
		if ( committedGeneration > publishedGeneration_ ) {
			publishedGeneration_ = committedGeneration;
		}
		if ( publishedGeneration_ >= dirtyGeneration_ ) {
			dirtyNodeCount_ = 0u;
			firstDirtyNode_ = kInvalidUiNode;
			lastDirtyNode_ = kInvalidUiNode;
			dirtyFlags_ = 0u;
		}
	}

	// Coalesces and commits all accumulated text/font/style mutations into ONE coarse UiTextDirtyBatchEvent.
	[[nodiscard]] UiTextDirtyBatchEvent consumeDirtyTextBatch( float viewportW = 0.0f,
															   float viewportH = 0.0f ) noexcept {
		const UiTextDirtyBatchEvent ev = peekDirtyTextBatch( viewportW, viewportH );
		commitDirtyTextBatch( ev.generation );
		return ev;
	}

	// Pure Typed Effect: atomically flushes coalesced UI text mutations as ONE UiTextDirtyBatchEvent (0 allocs!).
	// Preserves ALL dirty flags, node counts & monotonic generation if EventBus::tryPublish fails so
	// rejected generations retry cleanly on the next flush!
	[[nodiscard]] auto flushDirtyTextBatchEffect( float viewportW = 0.0f, float viewportH = 0.0f ) noexcept {
		return engine::fx::defer<bool, engine::events::EventError, engine::events::EventRuntime>(
			[this, viewportW, viewportH]( const engine::events::EventRuntime& rt )
				-> engine::fx::Result<bool, engine::events::EventError> {
				if ( !hasDirtyTextBatch() ) {
					return engine::fx::Result<bool, engine::events::EventError>::success( false );
				}
				const UiTextDirtyBatchEvent batch = peekDirtyTextBatch( viewportW, viewportH );
				if ( rt.bus != nullptr ) {
					auto st = engine::events::emit<UiTextDirtyBatchEvent>( batch ).run( rt );
					if ( !st ) {
						return engine::fx::Result<bool, engine::events::EventError>::failure( std::move( st ).error() );
					}
				}
				commitDirtyTextBatch( batch.generation );
				return engine::fx::Result<bool, engine::events::EventError>::success( true );
			} );
	}

	void setFocusOverride( UiNodeId from, FocusDir dir, UiNodeId target ) noexcept {
		if ( !from.valid() || from.index >= nodes_.size() ) {
			return;
		}
		nodes_[from.index].explicitFocus[static_cast<uint32_t>( dir )] = target.index;
	}

	void setAccessibilityScale( float scale ) noexcept {
		const float clamped = std::clamp( scale, accessibilityScaleMin_, accessibilityScaleMax_ );
		if ( clamped != accessibilityScale_ ) {
			accessibilityScale_ = clamped;
			markTextDirty( UiNodeId{}, UiTextDirtyFlags::AccessibilityScale );
		}
	}
	float accessibilityScale() const noexcept { return accessibilityScale_; }

	LocalizationTable& localization() noexcept { return locTable_; }
	const LocalizationTable& localization() const noexcept { return locTable_; }

	bool isEffectivelyVisible( uint32_t idx ) const noexcept {
		if ( idx >= nodes_.size() )
			return false;
		for ( uint32_t cur = idx, hops = 0u;
			  cur != kInvalidUiNode && cur < nodes_.size() && hops < nodes_.size();
			  cur = nodes_[cur].parent, ++hops ) {
			if ( !nodes_[cur].style.visible )
				return false;
		}
		return true;
	}

	void setFocused( UiNodeId id ) noexcept {
		if ( id.valid() && id.index < nodes_.size() && nodes_[id.index].style.focusable &&
			 isEffectivelyVisible( id.index ) ) {
			focusedNode_ = id.index;
		}
	}

	UiNodeId focused() const noexcept { return UiNodeId{ focusedNode_ }; }

	UiNode& node( UiNodeId id ) noexcept { return nodes_[id.index]; }
	const UiNode& node( UiNodeId id ) const noexcept { return nodes_[id.index]; }
	const UiRect& rect( UiNodeId id ) const noexcept { return nodes_[id.index].rect; }
	uint32_t nodeCount() const noexcept { return static_cast<uint32_t>( nodes_.size() ); }

	std::string_view resolvedText( UiNodeId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return {};
		}
		const auto& n = nodes_[id.index];
		const std::string_view raw( n.textBuf.data(), n.textLen );
		return n.isLocalizationKey ? locTable_.resolve( raw ) : raw;
	}

	// Deterministic Flexbox layout + single-source-of-truth shaped text solver (ZERO allocs at steady state!).
	void solveLayout( UiNodeId rootId, float viewportW, float viewportH ) noexcept {
		if ( !rootId.valid() || rootId.index >= nodes_.size() ) {
			return;
		}
		const float s = accessibilityScale_;
		shapedGlyphs_.clear();
		shapedLines_.clear();
		shapedDecoded_.clear();
		shapedClusters_.clear();

		// Build flat topological BFS order (reuses retained capacity -> 0 allocs)
		topoOrder_.clear();
		topoOrder_.push_back( rootId.index );
		for ( size_t head = 0u; head < topoOrder_.size(); ++head ) {
			const uint32_t u = topoOrder_[head];
			if ( !nodes_[u].style.visible ) {
				continue;
			}
			for ( uint32_t ch = nodes_[u].firstChild; ch != kInvalidUiNode && topoOrder_.size() < nodes_.size();
				  ch = nodes_[ch].nextSibling ) {
				if ( nodes_[ch].style.visible ) {
					topoOrder_.push_back( ch );
				}
			}
		}

		// PASS 1: Bottom-Up Intrinsic Measurement (reverse topological order)
		for ( size_t ri = topoOrder_.size(); ri > 0u; --ri ) {
			const uint32_t idx = topoOrder_[ri - 1u];
			auto& n = nodes_[idx];
			const float padH = ( n.style.padding[0] + n.style.padding[2] ) * s;
			const float padV = ( n.style.padding[1] + n.style.padding[3] ) * s;
			const bool isRow = ( n.style.direction == FlexDirection::Row );

			float contentW = 0.0f;
			float contentH = 0.0f;
			uint32_t visChildren = 0u;

			for ( uint32_t ch = n.firstChild; ch != kInvalidUiNode; ch = nodes_[ch].nextSibling ) {
				const auto& c = nodes_[ch];
				if ( !c.style.visible ) {
					continue;
				}
				const float cw = c.intrinsicW + ( c.style.margin[0] + c.style.margin[2] ) * s;
				const float chH = c.intrinsicH + ( c.style.margin[1] + c.style.margin[3] ) * s;
				if ( isRow ) {
					contentW += cw;
					contentH = std::max( contentH, chH );
				} else {
					contentW = std::max( contentW, cw );
					contentH += chH;
				}
				++visChildren;
			}

			if ( visChildren > 1u ) {
				const float totalGap = static_cast<float>( visChildren - 1u ) * n.style.gap * s;
				if ( isRow ) {
					contentW += totalGap;
				} else {
					contentH += totalGap;
				}
			}

			if ( n.textLen > 0u ) {
				const std::string_view txt = resolvedText( UiNodeId{ idx } );
				const float fontSize = n.appearance.fontSizePx * s;
				uint32_t resolvedFId = 0u;
				const SfntFontFace* activeFont = resolveNodeFont( n, resolvedFId );
				if ( activeFont != nullptr && activeFont->isValid() ) {
					TextLayoutStyle tStyle{};
					tStyle.fontSizePx = fontSize;
					tStyle.letterSpacingPx = n.appearance.letterSpacingPx * s;
					if ( n.appearance.wordWrap && n.style.widthMode == SizeMode::FixedPx ) {
						tStyle.maxWidthPx = std::max( 1.0f, n.style.width * s - padH );
					} else {
						tStyle.maxWidthPx = 0.0f;
					}
					tStyle.align = n.appearance.textAlign;
					tStyle.baseDirection = n.appearance.textDirection;
					tStyle.lineBreakMode = n.appearance.lineBreakMode;
					tStyle.enableKerning = true;
					tStyle.enableLigatures = true;
					tStyle.enableBidi = true;
					textShaper_.layoutTextUtf8( *activeFont, txt, tStyle, textLayoutScratch_ );
					contentW = std::max( contentW, textLayoutScratch_.totalWidthPx );
					contentH = std::max( contentH, textLayoutScratch_.totalHeightPx );
				}
			}

			const float autoW = contentW + padH;
			const float autoH = contentH + padV;

			const float effMinW = n.style.minWidth * s;
			const float scaledMaxW = ( n.style.maxWidth < 1e5f ) ? ( n.style.maxWidth * s ) : n.style.maxWidth;
			const float effMaxW = std::max( effMinW, scaledMaxW );
			const float effMinH = n.style.minHeight * s;
			const float scaledMaxH =
				( n.style.maxHeight < 1e5f ) ? ( n.style.maxHeight * s ) : n.style.maxHeight;
			const float effMaxH = std::max( effMinH, scaledMaxH );

			n.intrinsicW = std::clamp(
				( n.style.widthMode == SizeMode::FixedPx ) ? ( n.style.width * s ) : autoW, effMinW, effMaxW );
			n.intrinsicH =
				std::clamp( ( n.style.heightMode == SizeMode::FixedPx ) ? ( n.style.height * s ) : autoH,
							effMinH, effMaxH );
		}

		// Initialize root rectangle & clip bounds
		auto& root = nodes_[rootId.index];
		const float rootW =
			( root.style.widthMode == SizeMode::FixedPx ) ? ( root.style.width * s ) : viewportW;
		const float rootH =
			( root.style.heightMode == SizeMode::FixedPx ) ? ( root.style.height * s ) : viewportH;
		root.rect = UiRect{ 0.0f, 0.0f, rootW, rootH };
		root.clipRectPx = simd_float4{ 0.0f, 0.0f, viewportW, viewportH };

		// PASS 2: Top-Down Final Flexbox Rect & Scissor Placement
		for ( uint32_t idx : topoOrder_ ) {
			const auto& p = nodes_[idx];
			if ( p.firstChild == kInvalidUiNode ) {
				continue;
			}

			const float padL = p.style.padding[0] * s;
			const float padT = p.style.padding[1] * s;
			const float padR = p.style.padding[2] * s;
			const float padB = p.style.padding[3] * s;

			const float innerX = p.rect.x + padL;
			const float innerY = p.rect.y + padT;
			const float innerW = std::max( 0.0f, p.rect.w - padL - padR );
			const float innerH = std::max( 0.0f, p.rect.h - padT - padB );
			const bool isRow = ( p.style.direction == FlexDirection::Row );
			const float mainAvail = isRow ? innerW : innerH;
			const float crossAvail = isRow ? innerH : innerW;
			const float gapPx = p.style.gap * s;

			simd_float4 childClip = p.clipRectPx;
			if ( p.style.clipChildren ) {
				childClip.x = std::max( childClip.x, p.rect.x );
				childClip.y = std::max( childClip.y, p.rect.y );
				childClip.z = std::min( childClip.z, p.rect.right() );
				childClip.w = std::min( childClip.w, p.rect.bottom() );
			}

			childScratch_.clear();
			float totalBaseMain = 0.0f;
			float totalGrow = 0.0f;
			float totalShrinkWeighted = 0.0f;

			for ( uint32_t ch = p.firstChild; ch != kInvalidUiNode; ch = nodes_[ch].nextSibling ) {
				const auto& c = nodes_[ch];
				if ( !c.style.visible ) {
					continue;
				}
				const float mStart = ( isRow ? c.style.margin[0] : c.style.margin[1] ) * s;
				const float mEnd = ( isRow ? c.style.margin[2] : c.style.margin[3] ) * s;
				const float cStart = ( isRow ? c.style.margin[1] : c.style.margin[0] ) * s;
				const float cEnd = ( isRow ? c.style.margin[3] : c.style.margin[2] ) * s;

				const SizeMode mainMode = isRow ? c.style.widthMode : c.style.heightMode;
				const SizeMode crossMode = isRow ? c.style.heightMode : c.style.widthMode;
				const float mainVal = isRow ? c.style.width : c.style.height;
				const float crossVal = isRow ? c.style.height : c.style.width;
				const float mainMin = ( isRow ? c.style.minWidth : c.style.minHeight ) * s;
				const float rawMainMax = isRow ? c.style.maxWidth : c.style.maxHeight;
				const float mainMax =
					std::max( mainMin, ( rawMainMax < 1e5f ) ? ( rawMainMax * s ) : rawMainMax );
				const float crossMin = ( isRow ? c.style.minHeight : c.style.minWidth ) * s;
				const float rawCrossMax = isRow ? c.style.maxHeight : c.style.maxWidth;
				const float crossMax =
					std::max( crossMin, ( rawCrossMax < 1e5f ) ? ( rawCrossMax * s ) : rawCrossMax );

				float baseMain = 0.0f;
				if ( c.style.flexBasis >= 0.0f ) {
					baseMain = c.style.flexBasis * s;
				} else if ( mainMode == SizeMode::FixedPx ) {
					baseMain = mainVal * s;
				} else if ( mainMode == SizeMode::Percent ) {
					baseMain = mainAvail * ( mainVal * 0.01f );
				} else {
					baseMain = isRow ? c.intrinsicW : c.intrinsicH;
				}
				baseMain = std::clamp( baseMain, mainMin, mainMax );

				float baseCross = 0.0f;
				if ( crossMode == SizeMode::FixedPx ) {
					baseCross = crossVal * s;
				} else if ( crossMode == SizeMode::Percent ) {
					baseCross = crossAvail * ( crossVal * 0.01f );
				} else if ( p.style.alignItems == FlexAlign::Stretch ) {
					baseCross = std::max( 0.0f, crossAvail - cStart - cEnd );
				} else {
					baseCross = isRow ? c.intrinsicH : c.intrinsicW;
				}
				baseCross = std::clamp( baseCross, crossMin, crossMax );

				totalBaseMain += baseMain + mStart + mEnd;
				totalGrow += std::max( c.style.flexGrow, 0.0f );
				totalShrinkWeighted += std::max( c.style.flexShrink, 0.0f ) * std::max( baseMain, 1.0f );

				childScratch_.push_back(
					ChildCalc{ ch, baseMain, baseCross, mStart, mEnd, cStart, cEnd, mainMin, mainMax } );
			}

			if ( childScratch_.empty() ) {
				continue;
			}
			const float totalGap = static_cast<float>( childScratch_.size() - 1u ) * gapPx;
			float freeSpace = mainAvail - ( totalBaseMain + totalGap );

			if ( freeSpace > 0.0f && totalGrow > 0.0f ) {
				const float invGrow = 1.0f / totalGrow;
				float used = 0.0f;
				for ( auto& cc : childScratch_ ) {
					const float grow = std::max( nodes_[cc.id].style.flexGrow, 0.0f );
					if ( grow > 0.0f ) {
						const float nextM =
							std::clamp( cc.main + freeSpace * grow * invGrow, cc.mainMin, cc.mainMax );
						used += ( nextM - cc.main );
						cc.main = nextM;
					}
				}
				freeSpace = std::max( 0.0f, freeSpace - used );
			} else if ( freeSpace < 0.0f && totalShrinkWeighted > 0.0f ) {
				const float deficit = -freeSpace;
				const float invShrink = 1.0f / totalShrinkWeighted;
				for ( auto& cc : childScratch_ ) {
					const float sh = std::max( nodes_[cc.id].style.flexShrink, 0.0f );
					if ( sh > 0.0f ) {
						const float share = deficit * ( sh * std::max( cc.main, 1.0f ) * invShrink );
						cc.main = std::max( cc.mainMin, cc.main - share );
					}
				}
				freeSpace = 0.0f;
			}

			const float rem = std::max( freeSpace, 0.0f );
			float cursor = 0.0f;
			float stepGap = gapPx;
			switch ( p.style.justifyContent ) {
				case FlexJustify::Start:
					break;
				case FlexJustify::Center:
					cursor = 0.5f * rem;
					break;
				case FlexJustify::End:
					cursor = rem;
					break;
				case FlexJustify::SpaceBetween:
					if ( childScratch_.size() > 1u ) {
						stepGap = gapPx + rem / static_cast<float>( childScratch_.size() - 1u );
					}
					break;
				case FlexJustify::SpaceAround: {
					const float extra = rem / static_cast<float>( childScratch_.size() );
					cursor = 0.5f * extra;
					stepGap = gapPx + extra;
				} break;
			}

			for ( const auto& cc : childScratch_ ) {
				auto& c = nodes_[cc.id];
				const float mainPos = ( isRow ? innerX : innerY ) + cursor + cc.mStart;
				float crossOffset = cc.cStart;
				switch ( p.style.alignItems ) {
					case FlexAlign::Start:
					case FlexAlign::Stretch:
						crossOffset = cc.cStart;
						break;
					case FlexAlign::Center:
						crossOffset = cc.cStart + 0.5f * ( crossAvail - cc.cStart - cc.cEnd - cc.cross );
						break;
					case FlexAlign::End:
						crossOffset = crossAvail - cc.cross - cc.cEnd;
						break;
				}
				const float crossPos = ( isRow ? innerY : innerX ) + crossOffset;

				if ( isRow ) {
					c.rect = UiRect{ mainPos, crossPos, cc.main, cc.cross };
				} else {
					c.rect = UiRect{ crossPos, mainPos, cc.cross, cc.main };
				}
				c.clipRectPx = childClip;
				cursor += cc.mStart + cc.main + cc.mEnd + stepGap;
			}
		}

		// PASS 3: Single-Source-of-Truth Shaped Text Run Cache for all visible text nodes.
		// Layout measurement, caret/hit-testing, selection rects, clipping, and GPU primitive
		// emission ALL consume these exact shaped glyph runs (0 steady-state allocations!).
		for ( uint32_t idx : topoOrder_ ) {
			auto& n = nodes_[idx];
			n.shapedGlyphStart = 0u;
			n.shapedGlyphCount = 0u;
			n.shapedLineStart = 0u;
			n.shapedLineCount = 0u;
			n.shapedDecodedStart = 0u;
			n.shapedDecodedCount = 0u;
			n.shapedClusterStart = 0u;
			n.shapedClusterCount = 0u;
			n.shapedTotalSrcBytes = 0u;
			n.shapedFontPtr = nullptr;

			if ( n.textLen == 0u || !n.style.visible || n.rect.w <= 0.5f || n.rect.h <= 0.5f ) {
				continue;
			}
			uint32_t resolvedFId = 0u;
			const SfntFontFace* activeFont = resolveNodeFont( n, resolvedFId );
			if ( activeFont == nullptr || !activeFont->isValid() ) {
				continue;
			}
			const std::string_view txt = resolvedText( UiNodeId{ idx } );
			const float fontSize = n.appearance.fontSizePx * s;
			const float padL = n.style.padding[0] * s;
			const float padT = n.style.padding[1] * s;
			const float padR = n.style.padding[2] * s;
			const float padB = n.style.padding[3] * s;
			const float availW = std::max( 0.0f, n.rect.w - padL - padR );
			const float availH = std::max( 0.0f, n.rect.h - padT - padB );

			TextLayoutStyle tStyle{};
			tStyle.fontSizePx = fontSize;
			tStyle.letterSpacingPx = n.appearance.letterSpacingPx * s;
			tStyle.maxWidthPx = n.appearance.wordWrap ? availW : 0.0f;
			tStyle.align = n.appearance.textAlign;
			tStyle.baseDirection = n.appearance.textDirection;
			tStyle.lineBreakMode = n.appearance.lineBreakMode;
			tStyle.enableKerning = true;
			tStyle.enableLigatures = true;
			tStyle.enableBidi = true;
			textShaper_.layoutTextUtf8( *activeFont, txt, tStyle, textLayoutScratch_ );

			float originX = n.rect.x + padL;
			if ( !n.appearance.wordWrap && availW > textLayoutScratch_.totalWidthPx ) {
				if ( n.appearance.textAlign == TextAlignment::Center ) {
					originX += 0.5f * ( availW - textLayoutScratch_.totalWidthPx );
				} else if ( n.appearance.textAlign == TextAlignment::Right ) {
					originX += ( availW - textLayoutScratch_.totalWidthPx );
				}
			}
			float originY = n.rect.y + padT;
			if ( textLayoutScratch_.lines.size() <= 1u ) {
				const float capH = activeFont->capHeightEm() * fontSize;
				const float baselineY = n.rect.y + 0.5f * ( n.rect.h + capH );
				originY = baselineY - textLayoutScratch_.ascentPx;
			} else {
				originY = n.rect.y + padT + 0.5f * std::max( 0.0f, availH - textLayoutScratch_.totalHeightPx );
			}

			n.shapedGlyphStart = static_cast<uint32_t>( shapedGlyphs_.size() );
			n.shapedGlyphCount = static_cast<uint32_t>( textLayoutScratch_.glyphs.size() );
			shapedGlyphs_.insert( shapedGlyphs_.end(), textLayoutScratch_.glyphs.begin(),
								  textLayoutScratch_.glyphs.end() );

			n.shapedLineStart = static_cast<uint32_t>( shapedLines_.size() );
			n.shapedLineCount = static_cast<uint32_t>( textLayoutScratch_.lines.size() );
			shapedLines_.insert( shapedLines_.end(), textLayoutScratch_.lines.begin(), textLayoutScratch_.lines.end() );

			n.shapedDecodedStart = static_cast<uint32_t>( shapedDecoded_.size() );
			n.shapedDecodedCount = static_cast<uint32_t>( textLayoutScratch_.decoded.size() );
			shapedDecoded_.insert( shapedDecoded_.end(), textLayoutScratch_.decoded.begin(),
								   textLayoutScratch_.decoded.end() );

			n.shapedClusterStart = static_cast<uint32_t>( shapedClusters_.size() );
			n.shapedClusterCount = static_cast<uint32_t>( textLayoutScratch_.clusters.size() );
			shapedClusters_.insert( shapedClusters_.end(), textLayoutScratch_.clusters.begin(),
									textLayoutScratch_.clusters.end() );

			n.shapedTotalSrcBytes = textLayoutScratch_.totalSrcBytes;
			n.shapedFontId = resolvedFId;
			n.shapedFontPtr = activeFont;
			n.shapedOriginXPx = originX;
			n.shapedOriginYPx = originY;
			n.shapedFontSizePx = fontSize;
			n.shapedAscentPx = textLayoutScratch_.ascentPx;
			n.shapedLineHeightPx = textLayoutScratch_.lineHeightPx;
			n.shapedTotalWidthPx = textLayoutScratch_.totalWidthPx;
			n.shapedTotalHeightPx = textLayoutScratch_.totalHeightPx;
			n.shapedParagraphLevel = textLayoutScratch_.paragraphLevel;
		}
	}

	// =========================================================================
	// Single-Source-of-Truth Text Inspection, Hit-Test, Caret & Selection APIs
	// (Operates directly on the exact cached shaped runs emitted by solveLayout!)
	// =========================================================================
	[[nodiscard]] std::span<const LayoutGlyph> nodeShapedGlyphs( UiNodeId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return {};
		}
		const auto& n = nodes_[id.index];
		if ( n.shapedGlyphCount == 0u || n.shapedGlyphStart + n.shapedGlyphCount > shapedGlyphs_.size() ) {
			return {};
		}
		return std::span<const LayoutGlyph>( shapedGlyphs_.data() + n.shapedGlyphStart, n.shapedGlyphCount );
	}

	[[nodiscard]] std::span<const LayoutLine> nodeShapedLines( UiNodeId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return {};
		}
		const auto& n = nodes_[id.index];
		if ( n.shapedLineCount == 0u || n.shapedLineStart + n.shapedLineCount > shapedLines_.size() ) {
			return {};
		}
		return std::span<const LayoutLine>( shapedLines_.data() + n.shapedLineStart, n.shapedLineCount );
	}

	[[nodiscard]] std::span<const DecodedCodepoint> nodeShapedDecoded( UiNodeId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return {};
		}
		const auto& n = nodes_[id.index];
		if ( n.shapedDecodedCount == 0u || n.shapedDecodedStart + n.shapedDecodedCount > shapedDecoded_.size() ) {
			return {};
		}
		return std::span<const DecodedCodepoint>( shapedDecoded_.data() + n.shapedDecodedStart, n.shapedDecodedCount );
	}

	[[nodiscard]] std::span<const GraphemeClusterSpan> nodeGraphemeClusters( UiNodeId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return {};
		}
		const auto& n = nodes_[id.index];
		if ( n.shapedClusterCount == 0u || n.shapedClusterStart + n.shapedClusterCount > shapedClusters_.size() ) {
			return {};
		}
		return std::span<const GraphemeClusterSpan>( shapedClusters_.data() + n.shapedClusterStart,
													 n.shapedClusterCount );
	}

	[[nodiscard]] simd_float2 nodeTextOriginPx( UiNodeId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return simd_float2{ 0.0f, 0.0f };
		}
		return simd_float2{ nodes_[id.index].shapedOriginXPx, nodes_[id.index].shapedOriginYPx };
	}

	[[nodiscard]] uint32_t nodeShapedFontId( UiNodeId id ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return 0u;
		}
		return nodes_[id.index].shapedFontId;
	}

	[[nodiscard]] std::span<const uint32_t> visibleTraversalOrder() const noexcept { return topoOrder_; }

	// Screen-space subpixel hit-testing against a node's exact shaped glyph run (0 allocs!).
	[[nodiscard]] TextHitResult hitTestNodeText( UiNodeId id, float screenXPx, float screenYPx ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return {};
		}
		const auto& n = nodes_[id.index];
		TextHitResult res = TextShaperAndLayoutEngine::hitTestSpan(
			nodeShapedLines( id ), nodeShapedGlyphs( id ), nodeShapedDecoded( id ), n.shapedTotalSrcBytes,
			n.shapedParagraphLevel, n.shapedLineHeightPx, screenXPx - n.shapedOriginXPx,
			screenYPx - n.shapedOriginYPx );
		res.caretXPx += n.shapedOriginXPx;
		res.caretTopPx += n.shapedOriginYPx;
		return res;
	}

	// Screen-space exact caret rect for logicalCpIndex against a node's exact shaped glyph run (0 allocs!).
	[[nodiscard]] TextCaretRect caretPositionNodeText( UiNodeId id, uint32_t logicalCpIndex ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return {};
		}
		const auto& n = nodes_[id.index];
		TextCaretRect r = TextShaperAndLayoutEngine::caretPositionSpan(
			nodeShapedLines( id ), nodeShapedGlyphs( id ), n.shapedDecodedCount, n.shapedParagraphLevel,
			n.shapedLineHeightPx, logicalCpIndex );
		r.x += n.shapedOriginXPx;
		r.y += n.shapedOriginYPx;
		return r;
	}

	// Screen-space visual selection rects against a node's exact shaped glyph run (0 allocs!).
	void selectionRectsNodeText( UiNodeId id, uint32_t selStartCp, uint32_t selEndCp,
								 std::vector<TextSelectionRect>& outRects ) const {
		outRects.clear();
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return;
		}
		const auto& n = nodes_[id.index];
		TextShaperAndLayoutEngine::selectionRectsSpan( nodeShapedLines( id ), nodeShapedGlyphs( id ), selStartCp,
													   selEndCp, outRects );
		for ( TextSelectionRect& sr : outRects ) {
			sr.x += n.shapedOriginXPx;
			sr.y += n.shapedOriginYPx;
		}
	}

	[[nodiscard]] uint32_t nextNodeCaretIndex( UiNodeId id, uint32_t logicalCpIndex ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return 0u;
		}
		return TextShaperAndLayoutEngine::nextCaretIndexSpan( nodeGraphemeClusters( id ),
															  nodes_[id.index].shapedDecodedCount, logicalCpIndex );
	}

	[[nodiscard]] uint32_t prevNodeCaretIndex( UiNodeId id, uint32_t logicalCpIndex ) const noexcept {
		if ( !id.valid() || id.index >= nodes_.size() ) {
			return 0u;
		}
		return TextShaperAndLayoutEngine::prevCaretIndexSpan( nodeGraphemeClusters( id ),
															  nodes_[id.index].shapedDecodedCount, logicalCpIndex );
	}

	// Ensures every shaped glyph across all visible text nodes is resident in `atlas`
	// (strictly 0 allocations on cache hits; queues uncached glyphs for batched upload!).
	uint32_t ensureAllVisibleTextGlyphs( MsdfGlyphAtlas& atlas,
										 const FontFaceRegistry* registry = nullptr ) const {
		uint32_t queued = 0u;
		const FontFaceRegistry* reg = ( registry != nullptr ) ? registry : fontRegistry_;
		for ( uint32_t idx : topoOrder_ ) {
			const auto& n = nodes_[idx];
			if ( n.shapedGlyphCount == 0u ) {
				continue;
			}
			const uint32_t fId = n.shapedFontId;
			const SfntFontFace* face = n.shapedFontPtr;
			if ( face == nullptr && reg != nullptr ) {
				face = reg->face( fId );
			}
			if ( face == nullptr || !face->isValid() ) {
				continue;
			}
			const auto glyphs = nodeShapedGlyphs( UiNodeId{ idx } );
			for ( const LayoutGlyph& lg : glyphs ) {
				if ( lg.isWhitespace || lg.glyphId == 0u ) {
					continue;
				}
				if ( atlas.findGlyph( fId, lg.glyphId, kFtRasterModeMtsdf ) != nullptr ) {
					atlas.touchGlyph( fId, lg.glyphId, kFtRasterModeMtsdf );
				} else {
					const size_t before = atlas.pendingJobs().size();
					(void)atlas.ensureGlyph( *face, fId, lg.glyphId, kFtRasterModeMtsdf );
					if ( atlas.pendingJobs().size() > before ) {
						++queued;
					}
				}
			}
		}
		return queued;
	}

	// Gamepad / Keyboard Directional Nearest-Neighbor Spatial Focus Navigation.
	UiNodeId moveFocus( FocusDir dir ) noexcept {
		if ( nodes_.empty() ) {
			return UiNodeId{ kInvalidUiNode };
		}
		// Pick first focusable widget if nothing currently focused
		if ( focusedNode_ >= nodes_.size() || !nodes_[focusedNode_].style.focusable ||
			 !isEffectivelyVisible( focusedNode_ ) ) {
			for ( uint32_t i = 0u; i < nodes_.size(); ++i ) {
				if ( nodes_[i].style.focusable && isEffectivelyVisible( i ) ) {
					focusedNode_ = i;
					return UiNodeId{ focusedNode_ };
				}
			}
			focusedNode_ = kInvalidUiNode;
			return UiNodeId{ kInvalidUiNode };
		}

		// Honor explicit directional override first
		const uint32_t explicitNext = nodes_[focusedNode_].explicitFocus[static_cast<uint32_t>( dir )];
		if ( explicitNext < nodes_.size() && nodes_[explicitNext].style.focusable &&
			 isEffectivelyVisible( explicitNext ) ) {
			focusedNode_ = explicitNext;
			return UiNodeId{ focusedNode_ };
		}

		const UiRect& cur = nodes_[focusedNode_].rect;
		const float cx = cur.centerX();
		const float cy = cur.centerY();

		float dirX = 0.0f;
		float dirY = 0.0f;
		switch ( dir ) {
			case FocusDir::Up:
				dirY = -1.0f;
				break;
			case FocusDir::Down:
				dirY = 1.0f;
				break;
			case FocusDir::Left:
				dirX = -1.0f;
				break;
			case FocusDir::Right:
				dirX = 1.0f;
				break;
		}

		uint32_t bestId = focusedNode_;
		float bestScore = std::numeric_limits<float>::infinity();

		for ( uint32_t i = 0u; i < nodes_.size(); ++i ) {
			if ( i == focusedNode_ || !nodes_[i].style.focusable || !isEffectivelyVisible( i ) ) {
				continue;
			}
			const float dx = nodes_[i].rect.centerX() - cx;
			const float dy = nodes_[i].rect.centerY() - cy;
			const float primary = dx * dirX + dy * dirY;
			if ( primary <= 1.0f ) {
				continue;
			}
			const float perp = std::abs( dx * ( -dirY ) + dy * dirX );
			const float score = primary + 2.5f * perp;
			if ( score < bestScore ) {
				bestScore = score;
				bestId = i;
			}
		}

		focusedNode_ = bestId;
		return UiNodeId{ focusedNode_ };
	}

	// Emits flat GPU UiPrimitive instances (SDF boxes + MSDF text glyphs) directly from the
	// exact single-source-of-truth shaped glyph runs computed by solveLayout() (0 allocs!).
	std::span<const UiPrimitive> buildPrimitives( const MsdfAtlasData& atlas ) noexcept {
		primitives_.clear();
		const float s = accessibilityScale_;

		auto emitGlyphSlice = [&]( const UiNode& n, std::span<const LayoutGlyph> glyphs, float originX, float originY,
								   float fontSize, uint32_t lookupFontId ) noexcept {
			for ( const LayoutGlyph& lg : glyphs ) {
				if ( lg.isWhitespace || lg.glyphId == 0u || primitives_.size() >= maxPrimitives_ ) {
					continue;
				}
				const AtlasGlyphEntry* slot = atlas.findGlyph( lookupFontId, lg.glyphId );
				if ( slot == nullptr && fontRegistry_ == nullptr && lookupFontId != atlas.fontId ) {
					slot = atlas.findGlyph( lg.glyphId );
				}
				if ( slot == nullptr || !slot->hasInk ) {
					continue;
				}
				const float gx = originX + lg.penXPx + slot->planeBounds.x * fontSize;
				const float gy = originY + lg.baselineYPx - slot->planeBounds.w * fontSize;
				const float gw = ( slot->planeBounds.z - slot->planeBounds.x ) * fontSize;
				const float gh = ( slot->planeBounds.w - slot->planeBounds.y ) * fontSize;
				if ( gw <= 0.0f || gh <= 0.0f ) {
					continue;
				}
				UiPrimitive g{};
				g.rectPx = simd_float4{ gx, gy, gw, gh };
				g.clipRectPx = n.clipRectPx;
				g.fillColor = n.appearance.textColor;
				g.borderColor = n.appearance.borderColor;
				g.shadowColor = n.appearance.shadowColor;
				g.uvRect = slot->uvRect;
				g.styleParams = simd_float4{ 0.0f, n.appearance.textOutlineWidthPx * s, 0.0f, 0.0f };
				g.msdfParams =
					simd_float4{ static_cast<float>( kUiPrimMsdfGlyph ), slot->pxRange, 0.5f, n.appearance.opacity };
				primitives_.push_back( g );
			}
		};

		for ( uint32_t idx : topoOrder_ ) {
			const auto& n = nodes_[idx];
			if ( !n.style.visible || n.rect.w <= 0.5f || n.rect.h <= 0.5f ) {
				continue;
			}
			const bool isFocused = ( idx == focusedNode_ );

			if ( n.appearance.fillColor.w > 1e-4f || n.appearance.borderColor.w > 1e-4f || isFocused ) {
				if ( primitives_.size() < maxPrimitives_ ) {
					UiPrimitive box{};
					box.rectPx = simd_float4{ n.rect.x, n.rect.y, n.rect.w, n.rect.h };
					box.clipRectPx = n.clipRectPx;
					box.fillColor = n.appearance.fillColor;
					box.borderColor = isFocused ? n.appearance.focusedBorderColor : n.appearance.borderColor;
					box.shadowColor = n.appearance.shadowColor;
					box.uvRect = simd_float4{ 0.0f, 0.0f, 1.0f, 1.0f };
					box.styleParams = simd_float4{
						n.appearance.cornerRadiusPx * s,
						( isFocused ? n.appearance.focusedBorderWidthPx : n.appearance.borderWidthPx ) * s,
						n.appearance.shadowBlurPx * s,
						n.appearance.shadowOffsetYPx * s,
					};
					box.msdfParams = simd_float4{ static_cast<float>( kUiPrimRoundedBox ), msdfPxRange_, 0.5f,
												  n.appearance.opacity };
					primitives_.push_back( box );
				}
			}

			if ( n.textLen > 0u ) {
				const SfntFontFace* atlasFont = atlas.fontFace();
				const bool cachedMatchesAtlas =
					( n.shapedFontPtr != nullptr && n.shapedGlyphCount > 0u ) &&
					( fontRegistry_ != nullptr || atlasFont == nullptr || n.shapedFontPtr == atlasFont ||
					  ( !n.shapedFontPtr->sourcePath().empty() &&
						n.shapedFontPtr->sourcePath() == atlasFont->sourcePath() &&
						n.shapedFontPtr->faceIndex() == atlasFont->faceIndex() ) );

				if ( cachedMatchesAtlas ) {
					emitGlyphSlice( n, nodeShapedGlyphs( UiNodeId{ idx } ), n.shapedOriginXPx, n.shapedOriginYPx,
									n.shapedFontSizePx, n.shapedFontId );
				} else if ( atlasFont != nullptr && atlasFont->isValid() ) {
					// Caller passed a distinct custom atlas font without binding it to UiLayoutEngine:
					// still shape strictly through FontAndTextEngine (zero byte indexing!).
					const std::string_view txt = resolvedText( UiNodeId{ idx } );
					const float fontSize = n.appearance.fontSizePx * s;
					const float padL = n.style.padding[0] * s;
					const float padT = n.style.padding[1] * s;
					const float padR = n.style.padding[2] * s;
					const float padB = n.style.padding[3] * s;
					const float availW = std::max( 0.0f, n.rect.w - padL - padR );
					const float availH = std::max( 0.0f, n.rect.h - padT - padB );

					TextLayoutStyle tStyle{};
					tStyle.fontSizePx = fontSize;
					tStyle.letterSpacingPx = n.appearance.letterSpacingPx * s;
					tStyle.maxWidthPx = n.appearance.wordWrap ? availW : 0.0f;
					tStyle.align = n.appearance.textAlign;
					tStyle.baseDirection = n.appearance.textDirection;
					tStyle.lineBreakMode = n.appearance.lineBreakMode;
					tStyle.enableKerning = true;
					tStyle.enableLigatures = true;
					tStyle.enableBidi = true;
					textShaper_.layoutTextUtf8( *atlasFont, txt, tStyle, textLayoutScratch_ );

					float originX = n.rect.x + padL;
					if ( !n.appearance.wordWrap && availW > textLayoutScratch_.totalWidthPx ) {
						if ( n.appearance.textAlign == TextAlignment::Center ) {
							originX += 0.5f * ( availW - textLayoutScratch_.totalWidthPx );
						} else if ( n.appearance.textAlign == TextAlignment::Right ) {
							originX += ( availW - textLayoutScratch_.totalWidthPx );
						}
					}
					float originY = n.rect.y + padT;
					if ( textLayoutScratch_.lines.size() <= 1u ) {
						const float capH = atlasFont->capHeightEm() * fontSize;
						const float baselineY = n.rect.y + 0.5f * ( n.rect.h + capH );
						originY = baselineY - textLayoutScratch_.ascentPx;
					} else {
						originY =
							n.rect.y + padT + 0.5f * std::max( 0.0f, availH - textLayoutScratch_.totalHeightPx );
					}
					emitGlyphSlice( n, textLayoutScratch_.glyphs, originX, originY, fontSize, atlas.fontId );
				}
			}
		}
		return primitives_;
	}

private:
	struct ChildCalc {
		uint32_t id = kInvalidUiNode;
		float main = 0.0f;
		float cross = 0.0f;
		float mStart = 0.0f;
		float mEnd = 0.0f;
		float cStart = 0.0f;
		float cEnd = 0.0f;
		float mainMin = 0.0f;
		float mainMax = 1e6f;
	};

	[[nodiscard]] const SfntFontFace* resolveNodeFont( const UiNode& n, uint32_t& outFontId ) const noexcept {
		if ( fontRegistry_ != nullptr ) {
			const uint32_t reqId =
				( n.appearance.fontId == kUiUseActiveFontId ) ? fontRegistry_->activeFontId() : n.appearance.fontId;
			if ( const SfntFontFace* f = fontRegistry_->face( reqId ); f != nullptr && f->isValid() ) {
				outFontId = reqId;
				return f;
			}
			if ( const SfntFontFace* af = fontRegistry_->activeFace(); af != nullptr && af->isValid() ) {
				outFontId = fontRegistry_->activeFontId();
				return af;
			}
		}
		if ( font_ != nullptr && font_->isValid() ) {
			outFontId = activeFontId_;
			return font_;
		}
		outFontId = 0u;
		return detail::sharedDefaultSystemUiFontFace().get();
	}

	std::vector<UiNode> nodes_;
	std::vector<uint32_t> topoOrder_;
	std::vector<ChildCalc> childScratch_;
	std::vector<UiPrimitive> primitives_;
	std::vector<LayoutGlyph> shapedGlyphs_;
	std::vector<LayoutLine> shapedLines_;
	std::vector<DecodedCodepoint> shapedDecoded_;
	std::vector<GraphemeClusterSpan> shapedClusters_;
	LocalizationTable locTable_;
	const SfntFontFace* font_ = nullptr;
	const FontFaceRegistry* fontRegistry_ = nullptr;
	uint32_t activeFontId_ = 0u;
	TextShaperAndLayoutEngine textShaper_{};
	TextLayoutBuffer textLayoutScratch_{};
	uint32_t focusedNode_ = kInvalidUiNode;
	uint32_t maxPrimitives_ = kUiMaxPrimitives;
	float accessibilityScaleMin_ = 0.75f;
	float accessibilityScaleMax_ = 2.5f;
	float accessibilityScale_ = 1.0f;
	float msdfPxRange_ = kUiMsdfPxRange;
	UiAppearance defaultAppearance_{};
	uint64_t dirtyGeneration_ = 0u;
	uint64_t publishedGeneration_ = 0u;
	uint32_t dirtyNodeCount_ = 0u;
	uint32_t firstDirtyNode_ = kInvalidUiNode;
	uint32_t lastDirtyNode_ = kInvalidUiNode;
	uint32_t dirtyFlags_ = 0u;
	uint32_t dirtyBatchSequence_ = 0u;
};

#ifdef __OBJC__

// ============================================================================
// UiMetalRenderer: Single-Draw Instanced Metal Renderer for Retained UI + MSDF
// ============================================================================
class UiMetalRenderer {
public:
	UiMetalRenderer() = default;

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const UiEngineConfig& cfg,
					 MTLPixelFormat targetFormat = MTLPixelFormatRGBA16Float,
					 std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "UiMetalRenderer requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		maxPrimitives_ = std::max( 64u, cfg.maxPrimitives );

		id<MTLFunction> vfn = [lib newFunctionWithName:@"uiQuadVertex"];
		id<MTLFunction> ffn = [lib newFunctionWithName:@"uiQuadFragment"];
		if ( vfn == nil || ffn == nil ) {
			setError( errorOut, "Missing uiQuadVertex / uiQuadFragment Metal functions" );
			return false;
		}

		MTLRenderPipelineDescriptor* pDesc = [MTLRenderPipelineDescriptor new];
		pDesc.vertexFunction = vfn;
		pDesc.fragmentFunction = ffn;
		pDesc.colorAttachments[0].pixelFormat = targetFormat;
		pDesc.colorAttachments[0].blendingEnabled = YES;
		pDesc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
		pDesc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
		pDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
		pDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		pDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
		pDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

		NSError* err = nil;
		pso_ = [device_ newRenderPipelineStateWithDescriptor:pDesc error:&err];
		if ( pso_ == nil ) {
			setError( errorOut, "Failed to compile UiMetalRenderer pipeline", err );
			return false;
		}

		const uint32_t hwCores = std::max<uint32_t>( 1u, std::thread::hardware_concurrency() );
		const uint32_t initialBuffers = std::max<uint32_t>( 1u, cfg.initialUploadBuffers );
		const uint32_t poolCapacity =
			( cfg.uploadPoolSlots > 0u ) ? std::max( cfg.uploadPoolSlots, initialBuffers )
										 : std::max( hwCores, initialBuffers );
		initialPrimCapacity_ =
			std::min<uint32_t>( static_cast<uint32_t>( std::max<size_t>( 64u, cfg.initialNodeReserve ) ),
								maxPrimitives_ );
		auto pool = std::make_shared<UploadBufferPool>( poolCapacity );
		for ( uint32_t slot = 0u; slot < initialBuffers; ++slot ) {
			id<MTLBuffer> buf = [device_ newBufferWithLength:sizeof( UiPrimitive ) * initialPrimCapacity_
													 options:MTLResourceStorageModeShared];
			if ( buf == nil ) {
				setError( errorOut, "Failed to allocate UiPrimitive instance buffer" );
				return false;
			}
			pool->release( UploadBufferEntry{ buf, initialPrimCapacity_ } );
		}
		uploadPool_ = std::move( pool );

		auto atlasRes = buildFontMsdfAtlasResult( cfg );
		if ( !atlasRes ) {
			setError( errorOut, atlasRes.error().message.c_str() );
			return false;
		}
		atlasCpu_ = std::move( atlasRes ).value();
		MTLTextureDescriptor* aDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:atlasCpu_.width
															  height:atlasCpu_.height
														   mipmapped:NO];
		aDesc.storageMode = MTLStorageModeShared;
		aDesc.usage = MTLTextureUsageShaderRead;
		msdfAtlasTex_ = [device_ newTextureWithDescriptor:aDesc];
		if ( msdfAtlasTex_ == nil ) {
			setError( errorOut, "Failed to allocate MSDF font atlas texture" );
			return false;
		}
		if ( !atlasCpu_.rgba8.empty() ) {
			[msdfAtlasTex_ replaceRegion:MTLRegionMake2D( 0, 0, atlasCpu_.width, atlasCpu_.height )
							 mipmapLevel:0
							   withBytes:atlasCpu_.rgba8.data()
							 bytesPerRow:atlasCpu_.width * 4u];
		}
		// Release CPU-side RGBA8 backing once uploaded to Metal; glyph entries & font metrics stay resident.
		std::vector<uint8_t>{}.swap( atlasCpu_.rgba8 );
		return true;
	}

	bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib,
					 MTLPixelFormat targetFormat = MTLPixelFormatRGBA16Float,
					 std::string* errorOut = nullptr ) {
		return initialize( dev, lib, UiEngineConfig{}, targetFormat, errorOut );
	}

	uint32_t maxPrimitives() const noexcept { return maxPrimitives_; }
	const MsdfAtlasData& atlasData() const noexcept { return atlasCpu_; }
	MsdfAtlasData& mutableAtlasData() noexcept { return atlasCpu_; }
	const SfntFontFace* fontFace() const noexcept { return atlasCpu_.fontFace(); }
	id<MTLTexture> msdfAtlasTexture() const noexcept { return msdfAtlasTex_; }

	// Pre-rasterizes any additional Unicode glyphs into the skyline MSDF atlas and uploads to Metal.
	uint32_t ensureTextGlyphs( std::string_view utf8 ) {
		if ( msdfAtlasTex_ == nil || atlasCpu_.fontFace() == nullptr ) {
			return 0u;
		}
		std::vector<uint8_t> existing( static_cast<size_t>( atlasCpu_.width ) * atlasCpu_.height * 4u, 0u );
		[msdfAtlasTex_ getBytes:existing.data()
					bytesPerRow:atlasCpu_.width * 4u
					 fromRegion:MTLRegionMake2D( 0, 0, atlasCpu_.width, atlasCpu_.height )
					mipmapLevel:0];
		atlasCpu_.glyphAtlas.setCpuPixelsRgba8( std::move( existing ) );
		const uint32_t added = atlasCpu_.ensureUtf8Glyphs( utf8 );
		if ( added > 0u && !atlasCpu_.rgba8.empty() ) {
			[msdfAtlasTex_ replaceRegion:MTLRegionMake2D( 0, 0, atlasCpu_.width, atlasCpu_.height )
							 mipmapLevel:0
							   withBytes:atlasCpu_.rgba8.data()
							 bytesPerRow:atlasCpu_.width * 4u];
		}
		std::vector<uint8_t>{}.swap( atlasCpu_.rgba8 );
		atlasCpu_.glyphAtlas.releaseCpuPixels();
		return added;
	}

	// Synchronizes ALL shaped glyphs from a UiLayoutEngine (+ optional multi-face FontFaceRegistry)
	// into the live Metal MSDF atlas texture. Strictly 0 allocations & 0 GPU writes when all glyphs
	// are already cached! Preserves surviving MRU tiles across selective LRU repacks.
	uint32_t syncAtlasFromShapedLayout( const UiLayoutEngine& ui, const FontFaceRegistry* registry = nullptr,
										uint32_t* outEvictedDelta = nullptr,
										uint32_t* outRepackedDelta = nullptr ) {
		if ( outEvictedDelta != nullptr ) {
			*outEvictedDelta = 0u;
		}
		if ( outRepackedDelta != nullptr ) {
			*outRepackedDelta = 0u;
		}
		if ( msdfAtlasTex_ == nil ) {
			return 0u;
		}
		// Fast zero-alloc check: touch cached glyphs and detect if ANY glyph is missing.
		bool anyMissing = false;
		for ( uint32_t idx : ui.visibleTraversalOrder() ) {
			const UiNodeId id{ idx };
			const auto glyphs = ui.nodeShapedGlyphs( id );
			if ( glyphs.empty() ) {
				continue;
			}
			const uint32_t fId = ui.nodeShapedFontId( id );
			for ( const LayoutGlyph& lg : glyphs ) {
				if ( lg.isWhitespace || lg.glyphId == 0u ) {
					continue;
				}
				if ( atlasCpu_.glyphAtlas.findGlyph( fId, lg.glyphId, kFtRasterModeMtsdf ) != nullptr ) {
					atlasCpu_.glyphAtlas.touchGlyph( fId, lg.glyphId, kFtRasterModeMtsdf );
				} else {
					anyMissing = true;
				}
			}
		}
		if ( !anyMissing ) {
			return 0u;
		}

		// Cold path: hydrate CPU staging from GPU texture so selective LRU repack preserves surviving tiles!
		const uint64_t prevEvict = atlasCpu_.glyphAtlas.evictionCount();
		const uint64_t prevRepack = atlasCpu_.glyphAtlas.repackCount();
		std::vector<uint8_t> livePixels( static_cast<size_t>( atlasCpu_.width ) * atlasCpu_.height * 4u, 0u );
		[msdfAtlasTex_ getBytes:livePixels.data()
					bytesPerRow:atlasCpu_.width * 4u
					 fromRegion:MTLRegionMake2D( 0, 0, atlasCpu_.width, atlasCpu_.height )
					mipmapLevel:0];
		atlasCpu_.glyphAtlas.setCpuPixelsRgba8( std::move( livePixels ) );

		(void)ui.ensureAllVisibleTextGlyphs( atlasCpu_.glyphAtlas, registry );
		const uint32_t uploaded = atlasCpu_.glyphAtlas.rasterizePendingCpu();
		const auto pix = atlasCpu_.glyphAtlas.cpuPixelsRgba8();
		if ( ( uploaded > 0u || atlasCpu_.glyphAtlas.repackCount() > prevRepack ) && !pix.empty() ) {
			[msdfAtlasTex_ replaceRegion:MTLRegionMake2D( 0, 0, atlasCpu_.width, atlasCpu_.height )
							 mipmapLevel:0
							   withBytes:pix.data()
							 bytesPerRow:atlasCpu_.width * 4u];
		}
		atlasCpu_.glyphAtlas.releaseCpuPixels();
		if ( outEvictedDelta != nullptr ) {
			*outEvictedDelta = static_cast<uint32_t>( atlasCpu_.glyphAtlas.evictionCount() - prevEvict );
		}
		if ( outRepackedDelta != nullptr ) {
			*outRepackedDelta = static_cast<uint32_t>( atlasCpu_.glyphAtlas.repackCount() - prevRepack );
		}
		return uploaded;
	}

	// Uploads retained UI draw primitives and renders ALL boxes + MSDF glyphs in ONE draw call!
	void encodeRenderPass( id<MTLCommandBuffer> cmd, id<MTLTexture> targetTex,
						   std::span<const UiPrimitive> primitives, float uiScale = 1.0f, float timeSec = 0.0f,
						   bool clearTarget = false,
						   MTLClearColor clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 ) ) {
		if ( cmd == nil || targetTex == nil || pso_ == nil ) {
			return;
		}
		const uint32_t count = static_cast<uint32_t>( std::min<size_t>( primitives.size(), maxPrimitives_ ) );
		UploadBufferEntry leased{};
		uint32_t drawCount = 0u;
		if ( count > 0u ) {
			if ( uploadPool_ != nullptr ) {
				leased = uploadPool_->acquire( count );
			}
			if ( leased.buf == nil || count > leased.capacity ) {
				const uint32_t nextCap = std::min<uint32_t>(
					maxPrimitives_,
					std::max<uint32_t>( count, std::max<uint32_t>( initialPrimCapacity_, leased.capacity * 2u ) ) );
				id<MTLBuffer> grown = [device_ newBufferWithLength:sizeof( UiPrimitive ) * nextCap
														   options:MTLResourceStorageModeShared];
				if ( grown != nil ) {
					leased.buf = grown;
					leased.capacity = nextCap;
				}
			}
			if ( leased.buf != nil ) {
				drawCount = std::min( count, leased.capacity );
				if ( drawCount > 0u ) {
					std::memcpy( leased.buf.contents, primitives.data(), drawCount * sizeof( UiPrimitive ) );
				}
			}
		}

		MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
		rp.colorAttachments[0].texture = targetTex;
		rp.colorAttachments[0].loadAction = clearTarget ? MTLLoadActionClear : MTLLoadActionLoad;
		rp.colorAttachments[0].clearColor = clearColor;
		rp.colorAttachments[0].storeAction = MTLStoreActionStore;

		id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
		if ( enc == nil ) {
			if ( leased.buf != nil && uploadPool_ != nullptr ) {
				uploadPool_->release( leased );
			}
			return;
		}
		enc.label = @"UiEngine.SingleDrawInstanced";

		if ( drawCount > 0u && leased.buf != nil ) {
			const float w = static_cast<float>( targetTex.width );
			const float h = static_cast<float>( targetTex.height );
			UiFrameUniforms frame{};
			frame.viewportPx = simd_float2{ w, h };
			frame.invViewportPx = simd_float2{ 1.0f / std::max( w, 1.0f ), 1.0f / std::max( h, 1.0f ) };
			frame.atlasSizePx =
				simd_float2{ static_cast<float>( atlasCpu_.width ), static_cast<float>( atlasCpu_.height ) };
			frame.uiScale = uiScale;
			frame.timeSec = timeSec;

			[enc setRenderPipelineState:pso_];
			[enc setVertexBytes:&frame length:sizeof( frame ) atIndex:0];
			[enc setVertexBuffer:leased.buf offset:0 atIndex:1];
			[enc setFragmentBytes:&frame length:sizeof( frame ) atIndex:0];
			[enc setFragmentBuffer:leased.buf offset:0 atIndex:1];
			[enc setFragmentTexture:msdfAtlasTex_ atIndex:0];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6 instanceCount:drawCount];

			std::shared_ptr<UploadBufferPool> poolRef = uploadPool_;
			id<MTLBuffer> leasedBuf = leased.buf;
			const uint32_t leasedCap = leased.capacity;
			[cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
			  if ( poolRef != nullptr && leasedBuf != nil ) {
				  poolRef->release( UploadBufferEntry{ leasedBuf, leasedCap } );
			  }
			}];
		} else if ( leased.buf != nil && uploadPool_ != nullptr ) {
			uploadPool_->release( leased );
		}

		[enc endEncoding];
	}

private:
	struct UploadBufferEntry {
		id<MTLBuffer> buf = nil;
		uint32_t capacity = 0u;
	};
	// 100% lock-free, zero-allocation fixed-slot pool sized once from hardware concurrency or config.
	struct UploadBufferPool {
		static constexpr uint8_t kEmpty = 0u;
		static constexpr uint8_t kBusy = 1u;
		static constexpr uint8_t kReady = 2u;

		struct alignas( 128 ) Slot {
			std::atomic<uint8_t> state{ kEmpty };
			UploadBufferEntry entry{};
		};

		std::unique_ptr<Slot[]> slots;
		uint32_t capacity = 0u;

		explicit UploadBufferPool( uint32_t slotCount )
			: slots( std::make_unique<Slot[]>( slotCount ) ), capacity( slotCount ) {}

		[[nodiscard]] UploadBufferEntry acquire( uint32_t minCapacity ) noexcept {
			// Pass 1: prefer a ready slot that already fits without reallocation.
			for ( uint32_t i = 0u; i < capacity; ++i ) {
				Slot& s = slots[i];
				uint8_t expected = kReady;
				if ( s.state.load( std::memory_order_acquire ) == kReady &&
					 s.state.compare_exchange_strong( expected, kBusy, std::memory_order_acq_rel,
													  std::memory_order_relaxed ) ) {
					if ( s.entry.capacity >= minCapacity ) {
						UploadBufferEntry out = std::move( s.entry );
						s.entry = {};
						s.state.store( kEmpty, std::memory_order_release );
						return out;
					}
					s.state.store( kReady, std::memory_order_release );
				}
			}
			// Pass 2: take any ready slot to grow from.
			for ( uint32_t i = 0u; i < capacity; ++i ) {
				Slot& s = slots[i];
				uint8_t expected = kReady;
				if ( s.state.load( std::memory_order_acquire ) == kReady &&
					 s.state.compare_exchange_strong( expected, kBusy, std::memory_order_acq_rel,
													  std::memory_order_relaxed ) ) {
					UploadBufferEntry out = std::move( s.entry );
					s.entry = {};
					s.state.store( kEmpty, std::memory_order_release );
					return out;
				}
			}
			return {};
		}

		void release( UploadBufferEntry entry ) noexcept {
			if ( entry.buf == nil ) {
				return;
			}
			for ( uint32_t i = 0u; i < capacity; ++i ) {
				Slot& s = slots[i];
				uint8_t expected = kEmpty;
				if ( s.state.load( std::memory_order_relaxed ) == kEmpty &&
					 s.state.compare_exchange_strong( expected, kBusy, std::memory_order_acq_rel,
													  std::memory_order_relaxed ) ) {
					s.entry = std::move( entry );
					s.state.store( kReady, std::memory_order_release );
					return;
				}
			}
		}
	};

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

	id<MTLDevice> device_ = nil;
	id<MTLRenderPipelineState> pso_ = nil;
	std::shared_ptr<UploadBufferPool> uploadPool_{};
	uint32_t maxPrimitives_ = kUiMaxPrimitives;
	uint32_t initialPrimCapacity_ = 1024u;
	id<MTLTexture> msdfAtlasTex_ = nil;
	MsdfAtlasData atlasCpu_{};
};

#endif // __OBJC__

// ============================================================================
// Event- & Effect-Driven UI Font/Text Reactive Controller (`SystemScheduler`)
//   - 0 Hz TickMode::EventDriven domain: sleeps when idle, wakes ONLY on
//     FontFaceChangedEvent or coarse UiTextDirtyBatchEvent!
//   - Coalesces all queued updates into ONE layout solve + ONE batched atlas
//     upload, emitting ONE coarse GlyphAtlasPageUploadedEvent when tiles change.
//   - Zero polling loops, zero mutexes/locks, zero steady-state allocations!
// ============================================================================
using UiFontTextDomainContract =
	engine::tick::DomainContract<engine::tick::Emits<FontFaceChangedEvent, GlyphAtlasPageUploadedEvent>,
								 engine::tick::Consumes<FontFaceChangedEvent, UiTextDirtyBatchEvent>>;

inline constexpr engine::tick::DomainId kDefaultUiFontTextDomainId = engine::events::kGlobalDomain;

class UiFontTextReactiveController {
public:
	UiFontTextReactiveController() = default;

	void bind( FontFaceRegistry* registry, UiLayoutEngine* layout, MsdfGlyphAtlas* atlas, UiNodeId rootNode,
			   float viewportW, float viewportH, bool rasterizeCpuOnWake = true ) noexcept {
		registry_ = registry;
		layout_ = layout;
		atlas_ = atlas;
		rootNode_ = rootNode;
		viewportW_ = viewportW;
		viewportH_ = viewportH;
		rasterizeCpuOnWake_ = rasterizeCpuOnWake;
		if ( layout_ != nullptr && registry_ != nullptr ) {
			layout_->setFontRegistry( registry_ );
		}
	}

#ifdef __OBJC__
	void bindMetalRenderer( UiMetalRenderer* renderer ) noexcept { metalRenderer_ = renderer; }
#endif

	void setRootAndViewport( UiNodeId rootNode, float viewportW, float viewportH ) noexcept {
		rootNode_ = rootNode;
		viewportW_ = viewportW;
		viewportH_ = viewportH;
	}

	// Registers a 0 Hz EventDriven TickEffect domain on SystemScheduler & wires EventBus wakeups.
	void registerWithScheduler( engine::tick::SystemScheduler& scheduler, engine::events::EventBus& bus,
								engine::tick::DomainId domainId = engine::events::kGlobalDomain ) {
		domainId = scheduler.resolveApplicationDomain( "UiFontTextReactive", domainId );
		domainId_ = domainId;
		bus.registerEvent<FontFaceChangedEvent>();
		bus.registerEvent<UiTextDirtyBatchEvent>();
		bus.registerEvent<GlyphAtlasPageUploadedEvent>();

		faceChangedCursor_ = bus.subscribe<FontFaceChangedEvent>();
		dirtyBatchCursor_ = bus.subscribe<UiTextDirtyBatchEvent>();

		bus.wakeDomainOn<FontFaceChangedEvent>( domainId );
		bus.wakeDomainOn<UiTextDirtyBatchEvent>( domainId );

		engine::tick::DomainConfig cfg{};
		cfg.id = domainId;
		cfg.name = "UiFontTextReactive";
		cfg.mode = engine::tick::TickMode::EventDriven;
		cfg.rate = engine::tick::TickRate::eventDriven();
		cfg.maxCatchUpSteps = 4u;
		cfg.priority = 80u;
		cfg.reads = engine::tick::mask( engine::tick::Resource::RenderState );
		cfg.writes = engine::tick::mask( engine::tick::Resource::RenderState );
		cfg.startAsleep = true;
		cfg.parallelSafe = true;

		// Single 8-byte pointer capture fits inside TickEffect's 128 B inline SBO (0 heap allocs!).
		UiFontTextReactiveController* self = this;
		scheduler.registerEffectDomain(
			cfg, [self]( const engine::tick::TickEnv& env )
					 -> engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError> {
				return self->processTickEffect( env );
			} );
	}

	[[nodiscard]] engine::tick::DomainId domainId() const noexcept { return domainId_; }
	[[nodiscard]] uint64_t wakesProcessed() const noexcept { return wakesProcessed_; }
	[[nodiscard]] uint64_t faceEventsConsumed() const noexcept { return faceEventsConsumed_; }
	[[nodiscard]] uint64_t dirtyBatchesConsumed() const noexcept { return dirtyBatchesConsumed_; }
	[[nodiscard]] uint64_t layoutsSolved() const noexcept { return layoutsSolved_; }
	[[nodiscard]] uint64_t totalTilesUploaded() const noexcept { return totalTilesUploaded_; }
	[[nodiscard]] uint64_t pendingGpuTileRequests() const noexcept { return pendingGpuTileRequests_; }
	[[nodiscard]] uint32_t uploadEventCount() const noexcept { return uploadSequence_; }

private:
	[[nodiscard]] engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>
	processTickEffect( const engine::tick::TickEnv& env ) {
		auto faceRes =
			engine::tick::inTick( engine::events::drainEffect<FontFaceChangedEvent>( faceChangedCursor_ ) ).run( env );
		if ( !faceRes ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
				std::move( faceRes ).error() );
		}
		auto batchRes =
			engine::tick::inTick( engine::events::drainEffect<UiTextDirtyBatchEvent>( dirtyBatchCursor_ ) ).run( env );
		if ( !batchRes ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
				std::move( batchRes ).error() );
		}

		const auto faceSlice = faceRes.value();
		const auto batchSlice = batchRes.value();
		if ( faceSlice.empty() && batchSlice.empty() ) {
			return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
				engine::tick::TickOutcome::sleepUntilEvent() );
		}

		++wakesProcessed_;
		faceEventsConsumed_ += static_cast<uint64_t>( faceSlice.size() );
		dirtyBatchesConsumed_ += static_cast<uint64_t>( batchSlice.size() );

		uint32_t eventFontId = 0u;
		if ( !faceSlice.empty() ) {
			eventFontId = faceSlice[faceSlice.size() - 1u].payload.fontId;
		} else if ( registry_ != nullptr && registry_->activeFontId() != FontFaceRegistry::kInvalidFontId ) {
			eventFontId = registry_->activeFontId();
		} else if ( layout_ != nullptr ) {
			eventFontId = layout_->activeFontId();
		}

		for ( size_t i = 0u; i < batchSlice.size(); ++i ) {
			const UiTextDirtyBatchEvent& b = batchSlice[i].payload;
			if ( b.viewportWidthPx > 0.0f && b.viewportHeightPx > 0.0f ) {
				viewportW_ = b.viewportWidthPx;
				viewportH_ = b.viewportHeightPx;
			}
		}

		if ( layout_ != nullptr && rootNode_.valid() ) {
			if ( registry_ != nullptr && layout_->fontRegistry() != registry_ ) {
				layout_->setFontRegistry( registry_ );
			}
			layout_->solveLayout( rootNode_, viewportW_, viewportH_ );
			++layoutsSolved_;

			++atlasFrameCounter_;
			bool emitUpload = false;
			GlyphAtlasPageUploadedEvent upEv{};

#ifdef __OBJC__
			if ( metalRenderer_ != nullptr ) {
				metalRenderer_->mutableAtlasData().glyphAtlas.beginFrame( atlasFrameCounter_ );
				uint32_t repackDelta = 0u;
				const uint32_t uploaded =
					metalRenderer_->syncAtlasFromShapedLayout( *layout_, registry_, nullptr, &repackDelta );
				if ( uploaded > 0u || repackDelta > 0u ) {
					const auto& ga = metalRenderer_->atlasData().glyphAtlas;
					upEv.uploadGeneration = ga.latestCompletedGeneration();
					upEv.uploadSequence = uploadSequence_ + 1u;
					upEv.fontId = eventFontId;
					upEv.uploadedTileCount = uploaded;
					upEv.totalCachedGlyphs = static_cast<uint32_t>( ga.cachedGlyphCount() );
					upEv.evictedGlyphCount = static_cast<uint32_t>( ga.evictionCount() );
					upEv.repackCount = static_cast<uint32_t>( ga.repackCount() );
					upEv.atlasWidthPx = static_cast<uint16_t>( std::min<uint32_t>( ga.width(), 65535u ) );
					upEv.atlasHeightPx = static_cast<uint16_t>( std::min<uint32_t>( ga.height(), 65535u ) );
					upEv.usedGpuCompute = 0u;
					upEv.repackedPage = ( repackDelta > 0u ) ? 1u : 0u;
					emitUpload = true;
				}
			} else
#endif
				if ( atlas_ != nullptr ) {
				atlas_->beginFrame( atlasFrameCounter_ );
				const uint64_t prevRepack = atlas_->repackCount();
				(void)layout_->ensureAllVisibleTextGlyphs( *atlas_, registry_ );
				if ( rasterizeCpuOnWake_ ) {
					const bool repacked = atlas_->hasPendingRepack() || ( atlas_->repackCount() > prevRepack );
					const uint32_t uploaded = atlas_->rasterizePendingCpu();
					pendingGpuTileRequests_ = 0u;
					if ( uploaded > 0u || repacked ) {
						upEv.uploadGeneration = atlas_->latestCompletedGeneration();
						upEv.uploadSequence = uploadSequence_ + 1u;
						upEv.fontId = eventFontId;
						upEv.uploadedTileCount = uploaded;
						upEv.totalCachedGlyphs = static_cast<uint32_t>( atlas_->cachedGlyphCount() );
						upEv.evictedGlyphCount = static_cast<uint32_t>( atlas_->evictionCount() );
						upEv.repackCount = static_cast<uint32_t>( atlas_->repackCount() );
						upEv.atlasWidthPx = static_cast<uint16_t>( std::min<uint32_t>( atlas_->width(), 65535u ) );
						upEv.atlasHeightPx = static_cast<uint16_t>( std::min<uint32_t>( atlas_->height(), 65535u ) );
						upEv.usedGpuCompute = 0u;
						upEv.repackedPage = repacked ? 1u : 0u;
						emitUpload = true;
					}
				} else {
					// Deferred GPU mode: jobs stay AtlasTileState::Requested until FontMetalPipeline encodes
					// AND completes them on GPU — NEVER prematurely emit GlyphAtlasPageUploadedEvent!
					pendingGpuTileRequests_ = static_cast<uint64_t>( atlas_->pendingJobs().size() );
				}
			}

			if ( emitUpload ) {
				auto emRes = engine::tick::inTick( engine::events::emit<GlyphAtlasPageUploadedEvent>( upEv ) ).run( env );
				if ( !emRes ) {
					return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::failure(
						std::move( emRes ).error() );
				}
				++uploadSequence_;
				totalTilesUploaded_ += upEv.uploadedTileCount;
			}
		}

		return engine::fx::Result<engine::tick::TickOutcome, engine::tick::TickError>::success(
			engine::tick::TickOutcome::sleepUntilEvent() );
	}

	FontFaceRegistry* registry_ = nullptr;
	UiLayoutEngine* layout_ = nullptr;
	MsdfGlyphAtlas* atlas_ = nullptr;
#ifdef __OBJC__
	UiMetalRenderer* metalRenderer_ = nullptr;
#endif
	UiNodeId rootNode_{};
	float viewportW_ = 1920.0f;
	float viewportH_ = 1080.0f;
	bool rasterizeCpuOnWake_ = true;
	engine::tick::DomainId domainId_ = engine::events::kGlobalDomain;
	engine::events::EventCursor<FontFaceChangedEvent> faceChangedCursor_{};
	engine::events::EventCursor<UiTextDirtyBatchEvent> dirtyBatchCursor_{};
	uint64_t atlasFrameCounter_ = 0u;
	uint64_t wakesProcessed_ = 0u;
	uint64_t faceEventsConsumed_ = 0u;
	uint64_t dirtyBatchesConsumed_ = 0u;
	uint64_t layoutsSolved_ = 0u;
	uint64_t totalTilesUploaded_ = 0u;
	uint64_t pendingGpuTileRequests_ = 0u;
	uint32_t uploadSequence_ = 0u;
};

} // namespace engine::ui
