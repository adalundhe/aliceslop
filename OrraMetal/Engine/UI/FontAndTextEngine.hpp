#pragma once

// ============================================================================
// OrraMetal Native Font & Text Engine (Pure C++20 + Metal 3.1)
//
// Complete, zero-external-dependency typography pipeline:
//   1. Native Pure C++20 SFNT TrueType / OpenType Font Parser (.ttf/.otf/.ttc)
//      - Big-endian table directory, TTC collection index & checksum validation
//      - head, hhea, maxp, OS/2, cmap (Format 4 BMP + Format 12 full 32-bit),
//        hmtx, loca (16-bit & 32-bit), glyf (simple + composite 2x2 + offset +
//        matched-point assembly with exact implied on-curve quadratic Beziers),
//        kern (MS v0 + Apple v1 Format 0), GPOS (PairPos Format 1 & 2 ClassDef
//        + Extension), and GSUB (standard 'liga' ligatures + Extension)
//      - Optional #if defined(__APPLE__) dynamic CoreText / CoreGraphics path
//        (via POSIX dlopen/dlsym: zero extra link flags!) for CFF .otf outlines,
//        system font lookup & complex-script fallback
//   2. Exact Analytical Quadratic/Cubic/Linear Bezier SDF & 3-Channel MSDF
//      (MTSDF: RGB = Chlumsky edge-colored pseudo-distance, A = true SDF)
//      - Exact depressed cubic root solver for closest t in [0, 1]
//      - Eric Lengyel exact half-open (+X ray) quadratic Bezier winding number
//      - CPU reference rasterizer + Metal 3.1 GPU compute rasterizer into a
//        persistent skyline bin-packed glyph atlas with LRU eviction
//   3. Full Unicode Text Shaping, UAX #14 Line Breaking & UAX #9 BiDi Layout
//      - UTF-8 & UTF-16 decoding with U+FFFD replacement-character safety
//      - Pairwise kerning + GSUB standard ligatures (fi, fl, ffi, ffl)
//      - Greedy & optimal raggedness word wrapping (mandatory breaks, spaces,
//        soft hyphens U+00AD, CJK break opportunities, max-width bounds)
//      - UAX #9 LTR+RTL directional run reordering, bracket mirroring & Arabic
//        contextual joining; Left/Center/Right/Justified alignment
//      - Subpixel cursor hit-testing, caret positioning & selection rects
//      - Zero steady-state heap allocations via caller-owned TextLayoutBuffer
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/UI/FontAndTextEngine.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined( __APPLE__ )
#include <dlfcn.h>
#endif

#ifdef __OBJC__
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#endif

namespace engine::ui {

// ============================================================================
// 1. Strict Mirrored Configuration (`font_and_text_engine_config.json`)
// ============================================================================
struct FontAndTextEngineConfig {
	std::string defaultFontPath = "/System/Library/Fonts/Supplemental/Arial.ttf";
	std::vector<std::string> fallbackFontPaths = {
		"/System/Library/Fonts/Geneva.ttf",
		"/System/Library/Fonts/Helvetica.ttc",
		"/System/Library/Fonts/Supplemental/Verdana.ttf",
		"/System/Library/Fonts/Supplemental/Trebuchet MS.ttf",
	};
	uint32_t atlasWidthPx = 1024u;
	uint32_t atlasHeightPx = 512u;
	uint32_t msdfGlyphPx = 32u;
	float msdfPxRange = kFtDefaultMsdfPxRange;
	float msdfEdgeAngleThresholdRad = 3.0f;
	uint32_t atlasPaddingPx = 2u;
	bool enableKerning = true;
	bool enableLigatures = true;
	bool enableBidi = true;
	bool enableCoreTextFallback = true;
	uint32_t initialGlyphCacheCapacity = 512u;
	uint32_t maxCachedGlyphs = 0u; // 0 = unbounded (bounded only by atlas area + LRU)
	uint32_t initialLayoutGlyphCapacity = 1024u;
	uint32_t initialLayoutLineCapacity = 64u;
	uint32_t maxLayoutGlyphs = 0u; // 0 = unbounded dynamic growth
	float defaultLineHeightScale = 1.2f;
	uint32_t tabStopSpaces = 4u;
	float outlineWidthPx = 0.0f;
	simd_float2 shadowOffsetPx{ 0.0f, 2.0f };
	float shadowSoftnessPx = 2.0f;
	float glowRadiusPx = 0.0f;

	[[nodiscard]] static engine::core::ConfigResult<FontAndTextEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		FontAndTextEngineConfig cfg{};
		cfg.defaultFontPath = r.requireString( "default_font_path", true );
		cfg.fallbackFontPaths = r.requireStringVector( "fallback_font_paths", 0u, 64u, false );
		cfg.atlasWidthPx = r.requirePowerOfTwoUint( "atlas_width_px", 64u, 16384u );
		cfg.atlasHeightPx = r.requirePowerOfTwoUint( "atlas_height_px", 64u, 16384u );
		cfg.msdfGlyphPx = r.requireUint( "msdf_glyph_px", 8u, 512u );
		cfg.msdfPxRange = r.requireFloat( "msdf_px_range", 1.0f, 64.0f );
		cfg.msdfEdgeAngleThresholdRad = r.requireFloat( "msdf_edge_angle_threshold_rad", 0.1f, 3.14159f );
		cfg.atlasPaddingPx = r.requireUintAtLeast( "atlas_padding_px", 0u );
		cfg.enableKerning = r.requireBool( "enable_kerning" );
		cfg.enableLigatures = r.requireBool( "enable_ligatures" );
		cfg.enableBidi = r.requireBool( "enable_bidi" );
		cfg.enableCoreTextFallback = r.requireBool( "enable_coretext_fallback" );
		cfg.initialGlyphCacheCapacity = r.requireUintAtLeast( "initial_glyph_cache_capacity", 16u );
		cfg.maxCachedGlyphs = r.requireUintAtLeast( "max_cached_glyphs", 0u );
		cfg.initialLayoutGlyphCapacity = r.requireUintAtLeast( "initial_layout_glyph_capacity", 16u );
		cfg.initialLayoutLineCapacity = r.requireUintAtLeast( "initial_layout_line_capacity", 4u );
		cfg.maxLayoutGlyphs = r.requireUintAtLeast( "max_layout_glyphs", 0u );
		cfg.defaultLineHeightScale = r.requireFloat( "default_line_height_scale", 0.5f, 4.0f );
		cfg.tabStopSpaces = r.requireUint( "tab_stop_spaces", 1u, 32u );
		cfg.outlineWidthPx = r.requireFloat( "outline_width_px", 0.0f, 32.0f );
		std::array<float, 2> shadowOff{};
		r.requireFloatArray( "shadow_offset_px", shadowOff, -128.0f, 128.0f );
		cfg.shadowOffsetPx = simd_float2{ shadowOff[0], shadowOff[1] };
		cfg.shadowSoftnessPx = r.requireFloat( "shadow_softness_px", 0.0f, 64.0f );
		cfg.glowRadiusPx = r.requireFloat( "glow_radius_px", 0.0f, 64.0f );

		if ( r.ok() && cfg.msdfGlyphPx > std::min( cfg.atlasWidthPx, cfg.atlasHeightPx ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "msdf_glyph_px",
					"msdf_glyph_px must not exceed min(atlas_width_px, atlas_height_px)" );
		}
		if ( r.ok() && cfg.atlasPaddingPx * 2u + 4u > cfg.msdfGlyphPx ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "atlas_padding_px",
					"atlas_padding_px * 2 + 4 must fit inside msdf_glyph_px" );
		}
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<FontAndTextEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<FontAndTextEngineConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const FontAndTextEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<FontAndTextEngineConfig>( "UI/FontAndTextEngine" );
	}
};

// ============================================================================
// 1B. Explicit Typed Font Errors & Ordered EventBus Payloads (Zero Locks!)
// ============================================================================
enum class FontErrorCode : uint8_t {
	None = 0u,
	FileNotFound = 1u,
	FileTooSmall = 2u,
	ReadFailure = 3u,
	InvalidSignature = 4u,
	InvalidTtcFaceIndex = 5u,
	CorruptHeader = 6u,
	MissingRequiredTable = 7u,
	CorruptTableBounds = 8u,
	CorruptChecksum = 9u,
	UnsupportedCmap = 10u,
	InvalidFontId = 11u,
	NoActiveFont = 12u,
	EventDispatchFailed = 13u,
	GpuEncodeFailed = 14u,
	GpuExecutionFailed = 15u,
};

struct FontError {
	FontErrorCode code = FontErrorCode::None;
	std::string message{};
	std::string path{};

	[[nodiscard]] bool ok() const noexcept { return code == FontErrorCode::None; }
};

template <class T> using FontResult = engine::fx::Result<T, FontError>;

enum class FontFaceChangeKind : uint8_t {
	Loaded = 0u,
	Switched = 1u,
	Unloaded = 2u,
};

// Emitted on font load / dynamic face switch (trivially copyable for EventBus ring transport).
struct FontFaceChangedEvent {
	static constexpr size_t kRingCapacity = 64u;
	uint32_t fontId = 0u;
	uint32_t previousFontId = 0u;
	uint32_t ttcFaceIndex = 0u;
	uint32_t numGlyphs = 0u;
	uint16_t unitsPerEm = 0u;
	uint8_t changeKind = 0u; // FontFaceChangeKind
	uint8_t isBold = 0u;
	uint8_t isItalic = 0u;
	uint8_t reserved_[3]{};
};
static_assert( std::is_trivially_copyable_v<FontFaceChangedEvent> );

enum class UiTextDirtyFlags : uint32_t {
	None = 0u,
	TextContent = 1u << 0u,
	FontFace = 1u << 1u,
	TypographyStyle = 1u << 2u,
	AccessibilityScale = 1u << 3u,
	ViewportResize = 1u << 4u,
	LocaleChanged = 1u << 5u,
};

// Coarse coalesced UI text/layout dirty batch (NEVER 1 event per glyph/pixel!).
struct UiTextDirtyBatchEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint64_t generation = 0u;
	uint32_t batchSequence = 0u;
	uint32_t dirtyNodeCount = 0u;
	uint32_t firstDirtyNode = UINT32_MAX;
	uint32_t lastDirtyNode = UINT32_MAX;
	uint32_t dirtyFlags = 0u;
	uint32_t activeFontId = 0u;
	float viewportWidthPx = 0.0f;
	float viewportHeightPx = 0.0f;
};
static_assert( std::is_trivially_copyable_v<UiTextDirtyBatchEvent> );

// Explicit tile lifecycle state separating requested -> GPU encoded -> completed (ready to sample).
enum class AtlasTileState : uint8_t {
	Empty = 0u,
	Requested = 1u, // Queued in pendingJobs_, not yet rasterized or encoded
	Encoded = 2u,	// Encoded to an MTLCommandBuffer; GPU completion pending
	Completed = 3u, // Rasterized on CPU or completed on GPU; pixels valid & ready
};

struct GpuAtlasEncodeReceipt {
	uint64_t generation = 0u;
	uint32_t encodedTileCount = 0u;
	bool repackedPage = false;
};

// Coarse batched notification emitted ONLY once tiles are actually rasterized/completed and ready!
struct GlyphAtlasPageUploadedEvent {
	static constexpr size_t kRingCapacity = 128u;
	uint64_t uploadGeneration = 0u;
	uint32_t uploadSequence = 0u;
	uint32_t fontId = 0u;
	uint32_t uploadedTileCount = 0u;
	uint32_t totalCachedGlyphs = 0u;
	uint32_t evictedGlyphCount = 0u;
	uint32_t repackCount = 0u;
	uint16_t atlasWidthPx = 0u;
	uint16_t atlasHeightPx = 0u;
	uint8_t usedGpuCompute = 0u;
	uint8_t repackedPage = 0u;
	uint8_t reserved_[2]{};
};
static_assert( std::is_trivially_copyable_v<GlyphAtlasPageUploadedEvent> );

// ============================================================================
// 2. Shared Data Structures for Glyph Outlines & Font Metrics
// ============================================================================
struct GlyphHorizontalMetrics {
	uint16_t advanceWidth = 0u;
	int16_t leftSideBearing = 0;
};

struct GlyphOutline {
	uint16_t glyphId = 0u;
	int16_t xMin = 0;
	int16_t yMin = 0;
	int16_t xMax = 0;
	int16_t yMax = 0;
	uint32_t contourCount = 0u;
	uint32_t componentCount = 0u;
	bool isComposite = false;
	bool fromCoreText = false;
	std::vector<FtCurveSegment> segments{};

	[[nodiscard]] bool empty() const noexcept { return segments.empty(); }
};

struct FontMetrics {
	uint16_t unitsPerEm = 1000u;
	int16_t ascent = 800;
	int16_t descent = -200;
	int16_t lineGap = 0;
	int16_t xMin = 0;
	int16_t yMin = 0;
	int16_t xMax = 0;
	int16_t yMax = 0;
	uint16_t numGlyphs = 0u;
	uint16_t numHMetrics = 0u;
	int16_t indexToLocFormat = 0;
	uint16_t weightClass = 400u;
	uint16_t widthClass = 5u;
	int16_t xHeight = 500;
	int16_t capHeight = 700;
	bool isBold = false;
	bool isItalic = false;
	bool hasOs2 = false;
	bool hasGlyf = false;
	bool hasCff = false;
};

namespace ft_detail {

[[nodiscard]] inline constexpr uint32_t makeTag( char a, char b, char c, char d ) noexcept {
	return ( static_cast<uint32_t>( static_cast<uint8_t>( a ) ) << 24u ) |
		   ( static_cast<uint32_t>( static_cast<uint8_t>( b ) ) << 16u ) |
		   ( static_cast<uint32_t>( static_cast<uint8_t>( c ) ) << 8u ) |
		   static_cast<uint32_t>( static_cast<uint8_t>( d ) );
}

[[nodiscard]] inline uint16_t readU16BE( std::span<const uint8_t> data, size_t off ) noexcept {
	if ( off + 2u > data.size() ) {
		return 0u;
	}
	return static_cast<uint16_t>( ( static_cast<uint16_t>( data[off] ) << 8u ) |
								  static_cast<uint16_t>( data[off + 1u] ) );
}

[[nodiscard]] inline int16_t readI16BE( std::span<const uint8_t> data, size_t off ) noexcept {
	return static_cast<int16_t>( readU16BE( data, off ) );
}

[[nodiscard]] inline uint32_t readU32BE( std::span<const uint8_t> data, size_t off ) noexcept {
	if ( off + 4u > data.size() ) {
		return 0u;
	}
	return ( static_cast<uint32_t>( data[off] ) << 24u ) |
		   ( static_cast<uint32_t>( data[off + 1u] ) << 16u ) |
		   ( static_cast<uint32_t>( data[off + 2u] ) << 8u ) | static_cast<uint32_t>( data[off + 3u] );
}

[[nodiscard]] inline float readF2Dot14( std::span<const uint8_t> data, size_t off ) noexcept {
	return static_cast<float>( readI16BE( data, off ) ) / 16384.0f;
}

[[nodiscard]] inline uint32_t computeSfntTableChecksum( std::span<const uint8_t> data, uint32_t offset,
														uint32_t length, bool isHeadTable ) noexcept {
	if ( static_cast<uint64_t>( offset ) + static_cast<uint64_t>( length ) > data.size() ) {
		return 0u;
	}
	uint32_t sum = 0u;
	const uint32_t fullWords = length / 4u;
	for ( uint32_t i = 0u; i < fullWords; ++i ) {
		const size_t pos = static_cast<size_t>( offset ) + static_cast<size_t>( i ) * 4u;
		uint32_t w = readU32BE( data, pos );
		if ( isHeadTable && i == 2u ) {
			w = 0u; // OpenType spec: exclude head.checkSumAdjustment at byte offset 8..11
		}
		sum += w;
	}
	const uint32_t rem = length & 3u;
	if ( rem > 0u ) {
		uint32_t tail = 0u;
		const size_t pos = static_cast<size_t>( offset ) + static_cast<size_t>( fullWords ) * 4u;
		for ( uint32_t b = 0u; b < rem; ++b ) {
			tail |= static_cast<uint32_t>( data[pos + b] ) << ( 24u - b * 8u );
		}
		sum += tail;
	}
	return sum;
}

[[nodiscard]] inline uint32_t popcountValueFormat( uint16_t fmt ) noexcept {
	uint32_t c = 0u;
	uint16_t v = fmt & 0x00FFu;
	while ( v != 0u ) {
		c += ( v & 1u );
		v >>= 1u;
	}
	return c;
}

// ============================================================================
// 3. Optional Apple Dynamic CoreText / CoreGraphics Runtime (Zero Link Flags!)
// ============================================================================
#if defined( __APPLE__ )
class CoreTextDynamicRuntime {
public:
	using CFAllocatorRef = const void*;
	using CFTypeRef = const void*;
	using CFDataRef = const void*;
	using CFStringRef = const void*;
	using CGDataProviderRef = const void*;
	using CGFontRef = const void*;
	using CTFontRef = const void*;
	using CGPathRef = const void*;
	using CGFloat = double;
	using UniChar = uint16_t;
	using CGGlyph = uint16_t;

	struct CGPoint {
		CGFloat x;
		CGFloat y;
	};
	struct CGRect {
		CGPoint origin;
		struct {
			CGFloat width;
			CGFloat height;
		} size;
	};
	struct CGAffineTransform {
		CGFloat a, b, c, d, tx, ty;
	};
	struct CFRange {
		long location;
		long length;
	};
	enum CGPathElementType : int32_t {
		kMoveToPoint = 0,
		kAddLineToPoint = 1,
		kAddQuadCurveToPoint = 2,
		kAddCurveToPoint = 3,
		kCloseSubpath = 4,
	};
	struct CGPathElement {
		CGPathElementType type;
		CGPoint* points;
	};
	using CGPathApplierFunction = void ( * )( void* info, const CGPathElement* element );

	static const CoreTextDynamicRuntime& instance() noexcept {
		static const CoreTextDynamicRuntime rt{};
		return rt;
	}

	[[nodiscard]] bool available() const noexcept { return ready_; }

	[[nodiscard]] CTFontRef createFontFromBytes( std::span<const uint8_t> bytes, double sizePt ) const noexcept {
		if ( !ready_ || bytes.empty() ) {
			return nullptr;
		}
		CFDataRef cfData = cfDataCreate_( nullptr, bytes.data(), static_cast<long>( bytes.size() ) );
		if ( cfData == nullptr ) {
			return nullptr;
		}
		CGDataProviderRef prov = cgDataProviderCreateWithCFData_( cfData );
		cfRelease_( cfData );
		if ( prov == nullptr ) {
			return nullptr;
		}
		CGFontRef cgFont = cgFontCreateWithDataProvider_( prov );
		cgDataProviderRelease_( prov );
		if ( cgFont == nullptr ) {
			return nullptr;
		}
		CTFontRef ctFont = ctFontCreateWithGraphicsFont_( cgFont, sizePt, nullptr, nullptr );
		cgFontRelease_( cgFont );
		return ctFont;
	}

	[[nodiscard]] CTFontRef createFontByName( std::string_view name, double sizePt ) const noexcept {
		if ( !ready_ || name.empty() ) {
			return nullptr;
		}
		std::string tmp( name );
		CFStringRef cfName = cfStringCreateWithCString_( nullptr, tmp.c_str(), 0x08000100u ); // kCFStringEncodingUTF8
		if ( cfName == nullptr ) {
			return nullptr;
		}
		CTFontRef ctFont = ctFontCreateWithName_( cfName, sizePt, nullptr );
		cfRelease_( cfName );
		return ctFont;
	}

	void release( CFTypeRef obj ) const noexcept {
		if ( ready_ && obj != nullptr ) {
			cfRelease_( obj );
		}
	}

	[[nodiscard]] uint16_t codepointToGlyph( CTFontRef font, char32_t cp ) const noexcept {
		if ( !ready_ || font == nullptr ) {
			return 0u;
		}
		UniChar chars[2]{};
		CGGlyph glyphs[2]{};
		long count = 0;
		if ( cp <= 0xFFFFu ) {
			chars[0] = static_cast<UniChar>( cp );
			count = 1;
		} else if ( cp <= 0x10FFFFu ) {
			const uint32_t v = cp - 0x10000u;
			chars[0] = static_cast<UniChar>( 0xD800u + ( v >> 10u ) );
			chars[1] = static_cast<UniChar>( 0xDC00u + ( v & 0x3FFu ) );
			count = 2;
		} else {
			return 0u;
		}
		if ( ctFontGetGlyphsForCharacters_( font, chars, glyphs, count ) ) {
			return glyphs[0];
		}
		return 0u;
	}

	[[nodiscard]] CTFontRef createFallbackForCodepoint( CTFontRef baseFont, char32_t cp ) const noexcept {
		if ( !ready_ || baseFont == nullptr || ctFontCreateForString_ == nullptr ) {
			return nullptr;
		}
		UniChar chars[2]{};
		long count = 0;
		if ( cp <= 0xFFFFu ) {
			chars[0] = static_cast<UniChar>( cp );
			count = 1;
		} else if ( cp <= 0x10FFFFu ) {
			const uint32_t v = cp - 0x10000u;
			chars[0] = static_cast<UniChar>( 0xD800u + ( v >> 10u ) );
			chars[1] = static_cast<UniChar>( 0xDC00u + ( v & 0x3FFu ) );
			count = 2;
		} else {
			return nullptr;
		}
		CFStringRef str = cfStringCreateWithCharacters_( nullptr, chars, count );
		if ( str == nullptr ) {
			return nullptr;
		}
		CTFontRef fb = ctFontCreateForString_( baseFont, str, CFRange{ 0, count } );
		cfRelease_( str );
		return fb;
	}

	[[nodiscard]] bool extractOutline( CTFontRef font, uint16_t glyphId, GlyphOutline& out ) const {
		out = GlyphOutline{};
		out.glyphId = glyphId;
		out.fromCoreText = true;
		if ( !ready_ || font == nullptr || glyphId == 0u ) {
			return false;
		}
		CGPathRef path = ctFontCreatePathForGlyph_( font, glyphId, nullptr );
		if ( path == nullptr ) {
			return true; // Whitespace / empty glyph
		}

		struct PathCtx {
			GlyphOutline* outline = nullptr;
			simd_float2 startPt{ 0.0f, 0.0f };
			simd_float2 curPt{ 0.0f, 0.0f };
			bool hasOpen = false;
			uint32_t curContour = 0u;
			float minX = 1e30f;
			float minY = 1e30f;
			float maxX = -1e30f;
			float maxY = -1e30f;

			void expand( simd_float2 p ) noexcept {
				minX = std::min( minX, p.x );
				minY = std::min( minY, p.y );
				maxX = std::max( maxX, p.x );
				maxY = std::max( maxY, p.y );
			}
		};

		PathCtx ctx{};
		ctx.outline = &out;

		auto applier = []( void* info, const CGPathElement* elem ) {
			auto* c = static_cast<PathCtx*>( info );
			if ( c == nullptr || elem == nullptr ) {
				return;
			}
			auto toF2 = []( const CGPoint& pt ) noexcept {
				return simd_float2{ static_cast<float>( pt.x ), static_cast<float>( pt.y ) };
			};
			switch ( elem->type ) {
				case kMoveToPoint: {
					if ( c->hasOpen ) {
						++c->curContour;
					}
					c->startPt = toF2( elem->points[0] );
					c->curPt = c->startPt;
					c->hasOpen = true;
					c->expand( c->startPt );
					break;
				}
				case kAddLineToPoint: {
					const simd_float2 p1 = toF2( elem->points[0] );
					const simd_float2 d = p1 - c->curPt;
					if ( d.x * d.x + d.y * d.y > 1e-8f ) {
						FtCurveSegment seg{};
						seg.p0 = c->curPt;
						seg.p1 = p1;
						seg.kind = kFtSegmentLinear;
						seg.colorMask = kFtEdgeColorWhite;
						seg.contourIndex = c->curContour;
						c->outline->segments.push_back( seg );
						c->expand( p1 );
					}
					c->curPt = p1;
					break;
				}
				case kAddQuadCurveToPoint: {
					const simd_float2 p1 = toF2( elem->points[0] );
					const simd_float2 p2 = toF2( elem->points[1] );
					FtCurveSegment seg{};
					seg.p0 = c->curPt;
					seg.p1 = p1;
					seg.p2 = p2;
					seg.kind = kFtSegmentQuadratic;
					seg.colorMask = kFtEdgeColorWhite;
					seg.contourIndex = c->curContour;
					c->outline->segments.push_back( seg );
					c->expand( p1 );
					c->expand( p2 );
					c->curPt = p2;
					break;
				}
				case kAddCurveToPoint: {
					const simd_float2 p1 = toF2( elem->points[0] );
					const simd_float2 p2 = toF2( elem->points[1] );
					const simd_float2 p3 = toF2( elem->points[2] );
					FtCurveSegment seg{};
					seg.p0 = c->curPt;
					seg.p1 = p1;
					seg.p2 = p2;
					seg.p3 = p3;
					seg.kind = kFtSegmentCubic;
					seg.colorMask = kFtEdgeColorWhite;
					seg.contourIndex = c->curContour;
					c->outline->segments.push_back( seg );
					c->expand( p1 );
					c->expand( p2 );
					c->expand( p3 );
					c->curPt = p3;
					break;
				}
				case kCloseSubpath: {
					const simd_float2 d = c->startPt - c->curPt;
					if ( d.x * d.x + d.y * d.y > 1e-8f ) {
						FtCurveSegment seg{};
						seg.p0 = c->curPt;
						seg.p1 = c->startPt;
						seg.kind = kFtSegmentLinear;
						seg.colorMask = kFtEdgeColorWhite;
						seg.contourIndex = c->curContour;
						c->outline->segments.push_back( seg );
					}
					c->curPt = c->startPt;
					++c->curContour;
					c->hasOpen = false;
					break;
				}
			}
		};

		cgPathApply_( path, &ctx, applier );
		cgPathRelease_( path );

		if ( !out.segments.empty() ) {
			out.contourCount = ctx.hasOpen ? ( ctx.curContour + 1u ) : ctx.curContour;
			out.xMin = static_cast<int16_t>( std::floor( ctx.minX ) );
			out.yMin = static_cast<int16_t>( std::floor( ctx.minY ) );
			out.xMax = static_cast<int16_t>( std::ceil( ctx.maxX ) );
			out.yMax = static_cast<int16_t>( std::ceil( ctx.maxY ) );
		}
		return true;
	}

	[[nodiscard]] double advanceForGlyph( CTFontRef font, uint16_t glyphId ) const noexcept {
		if ( !ready_ || font == nullptr || ctFontGetAdvancesForGlyphs_ == nullptr ) {
			return 0.0;
		}
		const CGGlyph g = glyphId;
		return ctFontGetAdvancesForGlyphs_( font, 0, &g, nullptr, 1 );
	}

private:
	using FnCFRelease = void ( * )( CFTypeRef );
	using FnCFDataCreate = CFDataRef ( * )( CFAllocatorRef, const uint8_t*, long );
	using FnCFStringCreateWithCString = CFStringRef ( * )( CFAllocatorRef, const char*, uint32_t );
	using FnCFStringCreateWithCharacters = CFStringRef ( * )( CFAllocatorRef, const UniChar*, long );
	using FnCGDataProviderCreateWithCFData = CGDataProviderRef ( * )( CFDataRef );
	using FnCGDataProviderRelease = void ( * )( CGDataProviderRef );
	using FnCGFontCreateWithDataProvider = CGFontRef ( * )( CGDataProviderRef );
	using FnCGFontRelease = void ( * )( CGFontRef );
	using FnCGPathApply = void ( * )( CGPathRef, void*, CGPathApplierFunction );
	using FnCGPathRelease = void ( * )( CGPathRef );
	using FnCTFontCreateWithGraphicsFont = CTFontRef ( * )( CGFontRef, CGFloat, const CGAffineTransform*, const void* );
	using FnCTFontCreateWithName = CTFontRef ( * )( CFStringRef, CGFloat, const CGAffineTransform* );
	using FnCTFontCreatePathForGlyph = CGPathRef ( * )( CTFontRef, CGGlyph, const CGAffineTransform* );
	using FnCTFontGetGlyphsForCharacters = bool ( * )( CTFontRef, const UniChar*, CGGlyph*, long );
	using FnCTFontCreateForString = CTFontRef ( * )( CTFontRef, CFStringRef, CFRange );
	using FnCTFontGetAdvancesForGlyphs = double ( * )( CTFontRef, uint32_t, const CGGlyph*, void*, long );

	CoreTextDynamicRuntime() noexcept {
		void* cf = ::dlopen( "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_LAZY );
		void* cg = ::dlopen( "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics", RTLD_LAZY );
		void* ct = ::dlopen( "/System/Library/Frameworks/CoreText.framework/CoreText", RTLD_LAZY );
		if ( !cf || !cg || !ct ) {
			return;
		}
		cfRelease_ = reinterpret_cast<FnCFRelease>( ::dlsym( cf, "CFRelease" ) );
		cfDataCreate_ = reinterpret_cast<FnCFDataCreate>( ::dlsym( cf, "CFDataCreate" ) );
		cfStringCreateWithCString_ =
			reinterpret_cast<FnCFStringCreateWithCString>( ::dlsym( cf, "CFStringCreateWithCString" ) );
		cfStringCreateWithCharacters_ =
			reinterpret_cast<FnCFStringCreateWithCharacters>( ::dlsym( cf, "CFStringCreateWithCharacters" ) );
		cgDataProviderCreateWithCFData_ =
			reinterpret_cast<FnCGDataProviderCreateWithCFData>( ::dlsym( cg, "CGDataProviderCreateWithCFData" ) );
		cgDataProviderRelease_ =
			reinterpret_cast<FnCGDataProviderRelease>( ::dlsym( cg, "CGDataProviderRelease" ) );
		cgFontCreateWithDataProvider_ =
			reinterpret_cast<FnCGFontCreateWithDataProvider>( ::dlsym( cg, "CGFontCreateWithDataProvider" ) );
		cgFontRelease_ = reinterpret_cast<FnCGFontRelease>( ::dlsym( cg, "CGFontRelease" ) );
		cgPathApply_ = reinterpret_cast<FnCGPathApply>( ::dlsym( cg, "CGPathApply" ) );
		cgPathRelease_ = reinterpret_cast<FnCGPathRelease>( ::dlsym( cg, "CGPathRelease" ) );
		ctFontCreateWithGraphicsFont_ =
			reinterpret_cast<FnCTFontCreateWithGraphicsFont>( ::dlsym( ct, "CTFontCreateWithGraphicsFont" ) );
		ctFontCreateWithName_ =
			reinterpret_cast<FnCTFontCreateWithName>( ::dlsym( ct, "CTFontCreateWithName" ) );
		ctFontCreatePathForGlyph_ =
			reinterpret_cast<FnCTFontCreatePathForGlyph>( ::dlsym( ct, "CTFontCreatePathForGlyph" ) );
		ctFontGetGlyphsForCharacters_ =
			reinterpret_cast<FnCTFontGetGlyphsForCharacters>( ::dlsym( ct, "CTFontGetGlyphsForCharacters" ) );
		ctFontCreateForString_ =
			reinterpret_cast<FnCTFontCreateForString>( ::dlsym( ct, "CTFontCreateForString" ) );
		ctFontGetAdvancesForGlyphs_ =
			reinterpret_cast<FnCTFontGetAdvancesForGlyphs>( ::dlsym( ct, "CTFontGetAdvancesForGlyphs" ) );

		ready_ = ( cfRelease_ != nullptr && cfDataCreate_ != nullptr && cfStringCreateWithCString_ != nullptr &&
				   cfStringCreateWithCharacters_ != nullptr && cgDataProviderCreateWithCFData_ != nullptr &&
				   cgDataProviderRelease_ != nullptr && cgFontCreateWithDataProvider_ != nullptr &&
				   cgFontRelease_ != nullptr && cgPathApply_ != nullptr && cgPathRelease_ != nullptr &&
				   ctFontCreateWithGraphicsFont_ != nullptr && ctFontCreateWithName_ != nullptr &&
				   ctFontCreatePathForGlyph_ != nullptr && ctFontGetGlyphsForCharacters_ != nullptr );
	}

	bool ready_ = false;
	FnCFRelease cfRelease_ = nullptr;
	FnCFDataCreate cfDataCreate_ = nullptr;
	FnCFStringCreateWithCString cfStringCreateWithCString_ = nullptr;
	FnCFStringCreateWithCharacters cfStringCreateWithCharacters_ = nullptr;
	FnCGDataProviderCreateWithCFData cgDataProviderCreateWithCFData_ = nullptr;
	FnCGDataProviderRelease cgDataProviderRelease_ = nullptr;
	FnCGFontCreateWithDataProvider cgFontCreateWithDataProvider_ = nullptr;
	FnCGFontRelease cgFontRelease_ = nullptr;
	FnCGPathApply cgPathApply_ = nullptr;
	FnCGPathRelease cgPathRelease_ = nullptr;
	FnCTFontCreateWithGraphicsFont ctFontCreateWithGraphicsFont_ = nullptr;
	FnCTFontCreateWithName ctFontCreateWithName_ = nullptr;
	FnCTFontCreatePathForGlyph ctFontCreatePathForGlyph_ = nullptr;
	FnCTFontGetGlyphsForCharacters ctFontGetGlyphsForCharacters_ = nullptr;
	FnCTFontCreateForString ctFontCreateForString_ = nullptr;
	FnCTFontGetAdvancesForGlyphs ctFontGetAdvancesForGlyphs_ = nullptr;
};
#endif

// ============================================================================
// 4. Analytical Bezier Geometry, Winding & Chlumsky MSDF Edge Coloring (CPU)
//    Mirrors FontAndTextEngine.metal bit-for-bit in float32 texel coordinates.
// ============================================================================
[[nodiscard]] inline float cross2( simd_float2 a, simd_float2 b ) noexcept {
	return a.x * b.y - a.y * b.x;
}

[[nodiscard]] inline float dot2( simd_float2 a, simd_float2 b ) noexcept {
	return a.x * b.x + a.y * b.y;
}

[[nodiscard]] inline float len2( simd_float2 v ) noexcept {
	return std::sqrt( dot2( v, v ) );
}

[[nodiscard]] inline float median3( float a, float b, float c ) noexcept {
	return std::max( std::min( a, b ), std::min( std::max( a, b ), c ) );
}

[[nodiscard]] inline float nonZeroSign( float v ) noexcept {
	return ( v >= 0.0f ) ? 1.0f : -1.0f;
}

[[nodiscard]] inline simd_float2 safeNormalize( simd_float2 v ) noexcept {
	const float lsq = dot2( v, v );
	if ( lsq <= 1e-12f ) {
		return simd_float2{ 1.0f, 0.0f };
	}
	const float inv = 1.0f / std::sqrt( lsq );
	return simd_float2{ v.x * inv, v.y * inv };
}

[[nodiscard]] inline simd_float2 quadPoint( simd_float2 p0, simd_float2 p1, simd_float2 p2, float t ) noexcept {
	const float u = 1.0f - t;
	return simd_float2{ ( u * u ) * p0.x + ( 2.0f * u * t ) * p1.x + ( t * t ) * p2.x,
						( u * u ) * p0.y + ( 2.0f * u * t ) * p1.y + ( t * t ) * p2.y };
}

[[nodiscard]] inline simd_float2 quadDeriv( simd_float2 p0, simd_float2 p1, simd_float2 p2, float t ) noexcept {
	const float u = 1.0f - t;
	const simd_float2 d{ 2.0f * ( u * ( p1.x - p0.x ) + t * ( p2.x - p1.x ) ),
						 2.0f * ( u * ( p1.y - p0.y ) + t * ( p2.y - p1.y ) ) };
	return ( dot2( d, d ) > 1e-12f ) ? d : simd_float2{ p2.x - p0.x, p2.y - p0.y };
}

[[nodiscard]] inline simd_float2 cubicPoint( simd_float2 p0, simd_float2 p1, simd_float2 p2, simd_float2 p3,
											 float t ) noexcept {
	const float u = 1.0f - t;
	const float u2 = u * u;
	const float t2 = t * t;
	return simd_float2{
		( u2 * u ) * p0.x + ( 3.0f * u2 * t ) * p1.x + ( 3.0f * u * t2 ) * p2.x + ( t2 * t ) * p3.x,
		( u2 * u ) * p0.y + ( 3.0f * u2 * t ) * p1.y + ( 3.0f * u * t2 ) * p2.y + ( t2 * t ) * p3.y,
	};
}

[[nodiscard]] inline simd_float2 cubicDeriv( simd_float2 p0, simd_float2 p1, simd_float2 p2, simd_float2 p3,
											 float t ) noexcept {
	const float u = 1.0f - t;
	const simd_float2 d{
		3.0f * ( ( u * u ) * ( p1.x - p0.x ) + ( 2.0f * u * t ) * ( p2.x - p1.x ) + ( t * t ) * ( p3.x - p2.x ) ),
		3.0f * ( ( u * u ) * ( p1.y - p0.y ) + ( 2.0f * u * t ) * ( p2.y - p1.y ) + ( t * t ) * ( p3.y - p2.y ) ),
	};
	if ( dot2( d, d ) > 1e-12f ) {
		return d;
	}
	const simd_float2 d0{ p2.x - p0.x, p2.y - p0.y };
	if ( dot2( d0, d0 ) > 1e-12f ) {
		return d0;
	}
	return simd_float2{ p3.x - p0.x, p3.y - p0.y };
}

[[nodiscard]] inline simd_float2 cubicSecondDeriv( simd_float2 p0, simd_float2 p1, simd_float2 p2,
												   simd_float2 p3, float t ) noexcept {
	const float u = 1.0f - t;
	return simd_float2{
		6.0f * ( u * ( p2.x - 2.0f * p1.x + p0.x ) + t * ( p3.x - 2.0f * p2.x + p1.x ) ),
		6.0f * ( u * ( p2.y - 2.0f * p1.y + p0.y ) + t * ( p3.y - 2.0f * p2.y + p1.y ) ),
	};
}

[[nodiscard]] inline simd_float2 segmentStartDir( const FtCurveSegment& seg ) noexcept {
	if ( seg.kind == kFtSegmentLinear ) {
		return safeNormalize( seg.p1 - seg.p0 );
	}
	if ( seg.kind == kFtSegmentQuadratic ) {
		return safeNormalize( quadDeriv( seg.p0, seg.p1, seg.p2, 0.0f ) );
	}
	return safeNormalize( cubicDeriv( seg.p0, seg.p1, seg.p2, seg.p3, 0.0f ) );
}

[[nodiscard]] inline simd_float2 segmentEndDir( const FtCurveSegment& seg ) noexcept {
	if ( seg.kind == kFtSegmentLinear ) {
		return safeNormalize( seg.p1 - seg.p0 );
	}
	if ( seg.kind == kFtSegmentQuadratic ) {
		return safeNormalize( quadDeriv( seg.p0, seg.p1, seg.p2, 1.0f ) );
	}
	return safeNormalize( cubicDeriv( seg.p0, seg.p1, seg.p2, seg.p3, 1.0f ) );
}

[[nodiscard]] inline double segmentSignedArea2( const FtCurveSegment& seg ) noexcept {
	auto c = []( simd_float2 a, simd_float2 b ) noexcept {
		return static_cast<double>( a.x ) * static_cast<double>( b.y ) -
			   static_cast<double>( a.y ) * static_cast<double>( b.x );
	};
	if ( seg.kind == kFtSegmentLinear ) {
		return c( seg.p0, seg.p1 );
	}
	if ( seg.kind == kFtSegmentQuadratic ) {
		return ( 2.0 * c( seg.p0, seg.p1 ) + c( seg.p0, seg.p2 ) + 2.0 * c( seg.p1, seg.p2 ) ) / 3.0;
	}
	return ( 6.0 * c( seg.p0, seg.p1 ) + 3.0 * c( seg.p0, seg.p2 ) + c( seg.p0, seg.p3 ) +
			 3.0 * c( seg.p1, seg.p2 ) + 3.0 * c( seg.p1, seg.p3 ) + 6.0 * c( seg.p2, seg.p3 ) ) /
		   10.0;
}

inline void reverseSegmentInPlace( FtCurveSegment& seg ) noexcept {
	if ( seg.kind == kFtSegmentLinear ) {
		std::swap( seg.p0, seg.p1 );
	} else if ( seg.kind == kFtSegmentQuadratic ) {
		std::swap( seg.p0, seg.p2 );
	} else {
		std::swap( seg.p0, seg.p3 );
		std::swap( seg.p1, seg.p2 );
	}
}

inline void splitSegmentAtHalf( const FtCurveSegment& seg, FtCurveSegment& leftOut,
								FtCurveSegment& rightOut ) noexcept {
	leftOut = seg;
	rightOut = seg;
	if ( seg.kind == kFtSegmentLinear ) {
		const simd_float2 mid = 0.5f * ( seg.p0 + seg.p1 );
		leftOut.p1 = mid;
		rightOut.p0 = mid;
	} else if ( seg.kind == kFtSegmentQuadratic ) {
		const simd_float2 q0 = 0.5f * ( seg.p0 + seg.p1 );
		const simd_float2 q1 = 0.5f * ( seg.p1 + seg.p2 );
		const simd_float2 m = 0.5f * ( q0 + q1 );
		leftOut.p0 = seg.p0;
		leftOut.p1 = q0;
		leftOut.p2 = m;
		rightOut.p0 = m;
		rightOut.p1 = q1;
		rightOut.p2 = seg.p2;
	} else {
		const simd_float2 q0 = 0.5f * ( seg.p0 + seg.p1 );
		const simd_float2 q1 = 0.5f * ( seg.p1 + seg.p2 );
		const simd_float2 q2 = 0.5f * ( seg.p2 + seg.p3 );
		const simd_float2 r0 = 0.5f * ( q0 + q1 );
		const simd_float2 r1 = 0.5f * ( q1 + q2 );
		const simd_float2 m = 0.5f * ( r0 + r1 );
		leftOut.p0 = seg.p0;
		leftOut.p1 = q0;
		leftOut.p2 = r0;
		leftOut.p3 = m;
		rightOut.p0 = m;
		rightOut.p1 = r1;
		rightOut.p2 = q2;
		rightOut.p3 = seg.p3;
	}
}

// Normalizes glyph contour winding to CCW outer / CW inner holes (standard positive interior).
inline void normalizeOutlineOrientation( std::vector<FtCurveSegment>& segments ) {
	if ( segments.empty() ) {
		return;
	}
	double totalArea2 = 0.0;
	for ( const FtCurveSegment& seg : segments ) {
		totalArea2 += segmentSignedArea2( seg );
	}
	if ( totalArea2 < 0.0 ) {
		size_t start = 0u;
		while ( start < segments.size() ) {
			const uint32_t cid = segments[start].contourIndex;
			size_t end = start + 1u;
			while ( end < segments.size() && segments[end].contourIndex == cid ) {
				++end;
			}
			std::reverse( segments.begin() + static_cast<ptrdiff_t>( start ),
						  segments.begin() + static_cast<ptrdiff_t>( end ) );
			for ( size_t i = start; i < end; ++i ) {
				reverseSegmentInPlace( segments[i] );
			}
			start = end;
		}
	}
}

// Chlumsky (2015) MSDF sharp-corner edge coloring across R/G/B channels.
inline void colorOutlineContoursMsdf( std::vector<FtCurveSegment>& segments,
									  float angleThresholdRad = 3.0f ) {
	if ( segments.empty() ) {
		return;
	}
	const float crossThreshold = std::sin( std::clamp( angleThresholdRad, 0.05f, 3.14159f ) );
	auto isSharpCorner = [crossThreshold]( simd_float2 dOut, simd_float2 dIn ) noexcept {
		return ( dot2( dOut, dIn ) <= 0.0f ) || ( std::fabs( cross2( dOut, dIn ) ) > crossThreshold );
	};

	std::vector<FtCurveSegment> out;
	out.reserve( segments.size() + 8u );
	std::vector<size_t> corners;
	corners.reserve( 32u );

	constexpr std::array<uint32_t, 3> kCycle = { kFtEdgeColorMagenta, kFtEdgeColorCyan, kFtEdgeColorYellow };

	size_t cStart = 0u;
	while ( cStart < segments.size() ) {
		const uint32_t cid = segments[cStart].contourIndex;
		size_t cEnd = cStart + 1u;
		while ( cEnd < segments.size() && segments[cEnd].contourIndex == cid ) {
			++cEnd;
		}
		const size_t n = cEnd - cStart;
		corners.clear();
		for ( size_t i = 0u; i < n; ++i ) {
			const FtCurveSegment& prev = segments[cStart + ( i + n - 1u ) % n];
			const FtCurveSegment& cur = segments[cStart + i];
			if ( isSharpCorner( segmentEndDir( prev ), segmentStartDir( cur ) ) ) {
				corners.push_back( i );
			}
		}

		if ( corners.empty() ) {
			for ( size_t i = 0u; i < n; ++i ) {
				FtCurveSegment seg = segments[cStart + i];
				seg.colorMask = kFtEdgeColorWhite;
				out.push_back( seg );
			}
		} else if ( corners.size() == 1u ) {
			// Teardrop contour: split into >= 3 segments so R, G, B all have valid coverage.
			std::vector<FtCurveSegment> local;
			local.reserve( std::max<size_t>( n, 3u ) );
			const size_t c0 = corners[0];
			for ( size_t i = 0u; i < n; ++i ) {
				local.push_back( segments[cStart + ( c0 + i ) % n] );
			}
			while ( local.size() < 3u ) {
				FtCurveSegment a{};
				FtCurveSegment b{};
				splitSegmentAtHalf( local.back(), a, b );
				local.back() = a;
				local.push_back( b );
			}
			const size_t ln = local.size();
			for ( size_t i = 0u; i < ln; ++i ) {
				if ( i == 0u ) {
					local[i].colorMask = kFtEdgeColorMagenta;
				} else if ( i + 1u == ln ) {
					local[i].colorMask = kFtEdgeColorYellow;
				} else {
					local[i].colorMask = kFtEdgeColorWhite;
				}
				out.push_back( local[i] );
			}
		} else {
			const size_t k = corners.size();
			std::vector<uint32_t> chainColors( k, kFtEdgeColorMagenta );
			chainColors[0] = kCycle[0];
			for ( size_t ci = 1u; ci < k; ++ci ) {
				if ( ci + 1u == k ) {
					// Final chain must differ from both previous chain AND chain 0!
					uint32_t pick = kCycle[2];
					for ( uint32_t cand : kCycle ) {
						if ( cand != chainColors[ci - 1u] && cand != chainColors[0] ) {
							pick = cand;
							break;
						}
					}
					chainColors[ci] = pick;
				} else {
					chainColors[ci] = kCycle[ci % 3u];
					if ( chainColors[ci] == chainColors[ci - 1u] ) {
						chainColors[ci] = kCycle[( ci + 1u ) % 3u];
					}
				}
			}

			for ( size_t ci = 0u; ci < k; ++ci ) {
				const size_t segFrom = corners[ci];
				const size_t segTo = corners[( ci + 1u ) % k];
				size_t curIdx = segFrom;
				do {
					FtCurveSegment seg = segments[cStart + curIdx];
					seg.colorMask = chainColors[ci];
					out.push_back( seg );
					curIdx = ( curIdx + 1u ) % n;
				} while ( curIdx != segTo );
			}
		}
		cStart = cEnd;
	}

	segments.swap( out );
}

inline int solveCubicRealCpu( float a, float b, float c, float d, float roots[3] ) noexcept {
	if ( std::fabs( a ) < 1e-6f ) {
		if ( std::fabs( b ) < 1e-6f ) {
			if ( std::fabs( c ) < 1e-6f ) {
				return 0;
			}
			roots[0] = -d / c;
			return 1;
		}
		const float disc = c * c - 4.0f * b * d;
		if ( disc < 0.0f ) {
			return 0;
		}
		const float s = std::sqrt( disc );
		const float inv2b = 0.5f / b;
		roots[0] = ( -c - s ) * inv2b;
		roots[1] = ( -c + s ) * inv2b;
		return 2;
	}

	const float invA = 1.0f / a;
	const float B = b * invA;
	const float C = c * invA;
	const float D = d * invA;

	const float q = ( B * B - 3.0f * C ) * ( 1.0f / 9.0f );
	const float r = ( 2.0f * B * B * B - 9.0f * B * C + 27.0f * D ) * ( 1.0f / 54.0f );
	const float q3 = q * q * q;
	const float r2 = r * r;
	const float bDiv3 = B * ( 1.0f / 3.0f );

	if ( r2 < q3 && q > 0.0f ) {
		const float sqrtQ = std::sqrt( q );
		const float ratio = std::clamp( r / std::max( sqrtQ * q, 1e-12f ), -1.0f, 1.0f );
		const float theta = std::acos( ratio );
		const float s = -2.0f * sqrtQ;
		constexpr float kTwoPi = 6.2831853071795864769f;
		roots[0] = s * std::cos( theta * ( 1.0f / 3.0f ) ) - bDiv3;
		roots[1] = s * std::cos( ( theta + kTwoPi ) * ( 1.0f / 3.0f ) ) - bDiv3;
		roots[2] = s * std::cos( ( theta - kTwoPi ) * ( 1.0f / 3.0f ) ) - bDiv3;
		return 3;
	}

	const float sq = std::sqrt( std::max( r2 - q3, 0.0f ) );
	const float mag = std::fabs( r ) + sq;
	const float cbrtMag = ( mag > 0.0f ) ? std::pow( mag, 1.0f / 3.0f ) : 0.0f;
	const float A = ( r >= 0.0f ) ? -cbrtMag : cbrtMag;
	const float E = ( std::fabs( A ) > 1e-12f ) ? ( q / A ) : 0.0f;
	roots[0] = ( A + E ) - bDiv3;
	return 1;
}

struct SegEvalCpu {
	float signedDist;
	float absDist;
	float ortho;
	float pseudoDist;
};

[[nodiscard]] inline SegEvalCpu evalLinearCpu( simd_float2 p0, simd_float2 p1, simd_float2 p ) noexcept {
	const simd_float2 ab = p1 - p0;
	const float abLenSq = dot2( ab, ab );
	const simd_float2 dir = safeNormalize( ab );
	const float rawT = ( abLenSq > 1e-12f ) ? ( dot2( p - p0, ab ) / abLenSq ) : 0.0f;
	const float t = std::clamp( rawT, 0.0f, 1.0f );
	const simd_float2 q = p0 + t * ab;
	const simd_float2 pq = p - q;
	const float dist = len2( pq );
	const float crossVal = cross2( dir, pq );
	const float sgn = nonZeroSign( crossVal );
	const float ortho = ( dist > 1e-7f ) ? std::fabs( crossVal ) / dist : 1.0f;

	float pseudo = sgn * dist;
	if ( rawT < 0.0f ) {
		pseudo = cross2( dir, p - p0 );
	} else if ( rawT > 1.0f ) {
		pseudo = cross2( dir, p - p1 );
	}
	return SegEvalCpu{ sgn * dist, dist, ortho, pseudo };
}

[[nodiscard]] inline SegEvalCpu evalQuadraticCpu( simd_float2 p0, simd_float2 p1, simd_float2 p2,
												  simd_float2 p ) noexcept {
	const simd_float2 b1 = p1 - p0;
	const simd_float2 b2 = p2 - 2.0f * p1 + p0;
	const simd_float2 qp = p0 - p;

	const float a = dot2( b2, b2 );
	const float b = 3.0f * dot2( b1, b2 );
	const float c = 2.0f * dot2( b1, b1 ) + dot2( b2, qp );
	const float d = dot2( b1, qp );

	float roots[3]{};
	const int rootCount = solveCubicRealCpu( a, b, c, d, roots );

	float bestT = 0.0f;
	simd_float2 bestQ = p0;
	float bestDistSq = dot2( p - p0, p - p0 );

	const float d1Sq = dot2( p - p2, p - p2 );
	if ( d1Sq < bestDistSq ) {
		bestDistSq = d1Sq;
		bestT = 1.0f;
		bestQ = p2;
	}

	for ( int i = 0; i < rootCount; ++i ) {
		const float rt = roots[i];
		if ( rt > 0.0f && rt < 1.0f ) {
			const simd_float2 q = quadPoint( p0, p1, p2, rt );
			const float dSq = dot2( p - q, p - q );
			if ( dSq < bestDistSq ) {
				bestDistSq = dSq;
				bestT = rt;
				bestQ = q;
			}
		}
	}

	const float dist = std::sqrt( std::max( bestDistSq, 0.0f ) );
	const simd_float2 pq = p - bestQ;
	const simd_float2 dir = safeNormalize( quadDeriv( p0, p1, p2, bestT ) );
	const float crossVal = cross2( dir, pq );
	const float sgn = nonZeroSign( crossVal );
	const float ortho = ( dist > 1e-7f ) ? std::fabs( crossVal ) / dist : 1.0f;

	float pseudo = sgn * dist;
	if ( bestT <= 0.0f ) {
		const simd_float2 dir0 = safeNormalize( quadDeriv( p0, p1, p2, 0.0f ) );
		if ( dot2( p - p0, dir0 ) < 0.0f ) {
			pseudo = cross2( dir0, p - p0 );
		}
	} else if ( bestT >= 1.0f ) {
		const simd_float2 dir1 = safeNormalize( quadDeriv( p0, p1, p2, 1.0f ) );
		if ( dot2( p - p2, dir1 ) > 0.0f ) {
			pseudo = cross2( dir1, p - p2 );
		}
	}
	return SegEvalCpu{ sgn * dist, dist, ortho, pseudo };
}

[[nodiscard]] inline SegEvalCpu evalCubicCpu( simd_float2 p0, simd_float2 p1, simd_float2 p2, simd_float2 p3,
											  simd_float2 p ) noexcept {
	float bestT = 0.0f;
	simd_float2 bestQ = p0;
	float bestDistSq = dot2( p - p0, p - p0 );

	const float d1Sq = dot2( p - p3, p - p3 );
	if ( d1Sq < bestDistSq ) {
		bestDistSq = d1Sq;
		bestT = 1.0f;
		bestQ = p3;
	}

	for ( int s = 0; s <= 4; ++s ) {
		float t = static_cast<float>( s ) * 0.25f;
		for ( int it = 0; it < 5; ++it ) {
			const simd_float2 q = cubicPoint( p0, p1, p2, p3, t );
			const simd_float2 d1 = cubicDeriv( p0, p1, p2, p3, t );
			const simd_float2 d2 = cubicSecondDeriv( p0, p1, p2, p3, t );
			const simd_float2 diff = q - p;
			const float f = dot2( diff, d1 );
			const float fp = dot2( d1, d1 ) + dot2( diff, d2 );
			if ( std::fabs( fp ) < 1e-10f ) {
				break;
			}
			t = std::clamp( t - f / fp, 0.0f, 1.0f );
		}
		const simd_float2 q = cubicPoint( p0, p1, p2, p3, t );
		const float dSq = dot2( p - q, p - q );
		if ( dSq < bestDistSq ) {
			bestDistSq = dSq;
			bestT = t;
			bestQ = q;
		}
	}

	const float dist = std::sqrt( std::max( bestDistSq, 0.0f ) );
	const simd_float2 pq = p - bestQ;
	const simd_float2 dir = safeNormalize( cubicDeriv( p0, p1, p2, p3, bestT ) );
	const float crossVal = cross2( dir, pq );
	const float sgn = nonZeroSign( crossVal );
	const float ortho = ( dist > 1e-7f ) ? std::fabs( crossVal ) / dist : 1.0f;

	float pseudo = sgn * dist;
	if ( bestT <= 1e-6f ) {
		const simd_float2 dir0 = safeNormalize( cubicDeriv( p0, p1, p2, p3, 0.0f ) );
		if ( dot2( p - p0, dir0 ) < 0.0f ) {
			pseudo = cross2( dir0, p - p0 );
		}
	} else if ( bestT >= 1.0f - 1e-6f ) {
		const simd_float2 dir1 = safeNormalize( cubicDeriv( p0, p1, p2, p3, 1.0f ) );
		if ( dot2( p - p3, dir1 ) > 0.0f ) {
			pseudo = cross2( dir1, p - p3 );
		}
	}
	return SegEvalCpu{ sgn * dist, dist, ortho, pseudo };
}

[[nodiscard]] inline int windingLinearCpu( simd_float2 p0, simd_float2 p1, simd_float2 p ) noexcept {
	const bool s0 = ( p0.y > p.y );
	const bool s1 = ( p1.y > p.y );
	if ( s0 == s1 ) {
		return 0;
	}
	const float t = ( p.y - p0.y ) / ( p1.y - p0.y );
	const float xCross = p0.x + t * ( p1.x - p0.x );
	if ( xCross > p.x ) {
		return s1 ? 1 : -1;
	}
	return 0;
}

[[nodiscard]] inline int windingQuadraticCpu( simd_float2 p0, simd_float2 p1, simd_float2 p2,
											  simd_float2 p ) noexcept {
	const uint32_t s0 = ( p0.y > p.y ) ? 1u : 0u;
	const uint32_t s1 = ( p1.y > p.y ) ? 1u : 0u;
	const uint32_t s2 = ( p2.y > p.y ) ? 1u : 0u;
	const uint32_t code = s0 | ( s1 << 1u ) | ( s2 << 2u );
	const uint32_t mask = ( 0x2E74u >> ( code * 2u ) ) & 3u;
	if ( mask == 0u ) {
		return 0;
	}

	const float y0 = p0.y - p.y;
	const float y1 = p1.y - p.y;
	const float y2 = p2.y - p.y;
	const float a = y0 - 2.0f * y1 + y2;
	const float b = y0 - y1;
	const float c = y0;

	float t1 = 0.0f;
	float t2 = 0.0f;
	if ( std::fabs( a ) < 1e-7f ) {
		const float t = ( std::fabs( b ) > 1e-10f ) ? ( c / ( 2.0f * b ) ) : 0.0f;
		t1 = t;
		t2 = t;
	} else {
		const float disc = b * b - a * c;
		if ( disc < 0.0f ) {
			return 0;
		}
		const float sq = std::sqrt( disc );
		const float invA = 1.0f / a;
		t1 = ( b - sq ) * invA;
		t2 = ( b + sq ) * invA;
	}

	int w = 0;
	if ( ( mask & 1u ) != 0u ) {
		const float u = 1.0f - t1;
		const float x = ( u * u ) * p0.x + ( 2.0f * u * t1 ) * p1.x + ( t1 * t1 ) * p2.x;
		if ( x > p.x ) {
			w -= 1;
		}
	}
	if ( ( mask & 2u ) != 0u ) {
		const float u = 1.0f - t2;
		const float x = ( u * u ) * p0.x + ( 2.0f * u * t2 ) * p1.x + ( t2 * t2 ) * p2.x;
		if ( x > p.x ) {
			w += 1;
		}
	}
	return w;
}

[[nodiscard]] inline int windingCubicCpu( simd_float2 p0, simd_float2 p1, simd_float2 p2, simd_float2 p3,
										  simd_float2 p ) noexcept {
	const float minY = std::min( std::min( p0.y, p1.y ), std::min( p2.y, p3.y ) );
	const float maxY = std::max( std::max( p0.y, p1.y ), std::max( p2.y, p3.y ) );
	if ( p.y < minY || p.y >= maxY ) {
		return 0;
	}
	int w = 0;
	simd_float2 prev = p0;
	for ( int i = 1; i <= 8; ++i ) {
		const simd_float2 cur = cubicPoint( p0, p1, p2, p3, static_cast<float>( i ) * 0.125f );
		w += windingLinearCpu( prev, cur, p );
		prev = cur;
	}
	return w;
}

inline void rasterizeMsdfTileCpu( const FtMsdfTileJob& job, std::span<const FtCurveSegment> allSegments,
								  uint8_t* atlasRgba8, uint32_t atlasWidth, uint32_t atlasHeight ) noexcept {
	if ( atlasRgba8 == nullptr || job.tileWidth == 0u || job.tileHeight == 0u ) {
		return;
	}
	const float scale = job.mapping.x;
	const simd_float2 origin{ job.mapping.z, job.mapping.w };
	const float invRange = 1.0f / std::max( job.pxRange, 1e-4f );
	const size_t segBegin = job.segmentOffset;
	const size_t segEnd = std::min<size_t>( allSegments.size(), segBegin + job.segmentCount );

	auto encodeU8 = []( float v ) noexcept -> uint8_t {
		const float clamped = std::clamp( v, 0.0f, 1.0f );
		return static_cast<uint8_t>( std::lround( clamped * 255.0f ) );
	};

	for ( uint32_t ly = 0u; ly < job.tileHeight; ++ly ) {
		const uint32_t dy = job.atlasY + ly;
		if ( dy >= atlasHeight ) {
			continue;
		}
		for ( uint32_t lx = 0u; lx < job.tileWidth; ++lx ) {
			const uint32_t dx = job.atlasX + lx;
			if ( dx >= atlasWidth ) {
				continue;
			}
			const size_t dstIdx = ( static_cast<size_t>( dy ) * atlasWidth + dx ) * 4u;
			if ( segBegin >= segEnd ) {
				atlasRgba8[dstIdx + 0u] = 0u;
				atlasRgba8[dstIdx + 1u] = 0u;
				atlasRgba8[dstIdx + 2u] = 0u;
				atlasRgba8[dstIdx + 3u] = 0u;
				continue;
			}

			const simd_float2 p{ static_cast<float>( lx ) + 0.5f, -( static_cast<float>( ly ) + 0.5f ) };

			struct ChannelTrack {
				float absDist = 1e30f;
				float ortho = -1.0f;
				float pseudoDist = -1e30f;
			};
			ChannelTrack chR{};
			ChannelTrack chG{};
			ChannelTrack chB{};
			float minTrueAbsDist = 1e30f;
			int winding = 0;

			auto updateCh = []( ChannelTrack& best, const SegEvalCpu& cand ) noexcept {
				constexpr float kTieEps = 1e-4f;
				if ( cand.absDist < best.absDist - kTieEps ||
					 ( std::fabs( cand.absDist - best.absDist ) <= kTieEps && cand.ortho > best.ortho ) ) {
					best.absDist = cand.absDist;
					best.ortho = cand.ortho;
					best.pseudoDist = cand.pseudoDist;
				}
			};

			for ( size_t i = segBegin; i < segEnd; ++i ) {
				const FtCurveSegment& seg = allSegments[i];
				const simd_float2 p0 = ( seg.p0 - origin ) * scale;
				const simd_float2 p1 = ( seg.p1 - origin ) * scale;
				SegEvalCpu ev{};
				if ( seg.kind == kFtSegmentLinear ) {
					ev = evalLinearCpu( p0, p1, p );
					winding += windingLinearCpu( p0, p1, p );
				} else if ( seg.kind == kFtSegmentQuadratic ) {
					const simd_float2 p2 = ( seg.p2 - origin ) * scale;
					ev = evalQuadraticCpu( p0, p1, p2, p );
					winding += windingQuadraticCpu( p0, p1, p2, p );
				} else {
					const simd_float2 p2 = ( seg.p2 - origin ) * scale;
					const simd_float2 p3 = ( seg.p3 - origin ) * scale;
					ev = evalCubicCpu( p0, p1, p2, p3, p );
					winding += windingCubicCpu( p0, p1, p2, p3, p );
				}

				minTrueAbsDist = std::min( minTrueAbsDist, ev.absDist );

				if ( job.mode == kFtRasterModeMtsdf ) {
					if ( ( seg.colorMask & kFtEdgeColorRed ) != 0u ) {
						updateCh( chR, ev );
					}
					if ( ( seg.colorMask & kFtEdgeColorGreen ) != 0u ) {
						updateCh( chG, ev );
					}
					if ( ( seg.colorMask & kFtEdgeColorBlue ) != 0u ) {
						updateCh( chB, ev );
					}
				}
			}

			const bool isInside = ( winding != 0 );
			const float trueSignedDist = isInside ? minTrueAbsDist : -minTrueAbsDist;
			if ( job.mode == kFtRasterModeSdf ) {
				const uint8_t enc = encodeU8( 0.5f + trueSignedDist * invRange );
				atlasRgba8[dstIdx + 0u] = enc;
				atlasRgba8[dstIdx + 1u] = enc;
				atlasRgba8[dstIdx + 2u] = enc;
				atlasRgba8[dstIdx + 3u] = enc;
				continue;
			}

			float dR = chR.pseudoDist;
			float dG = chG.pseudoDist;
			float dB = chB.pseudoDist;
			const float med = median3( dR, dG, dB );
			if ( minTrueAbsDist > 1e-4f && ( ( med > 0.0f ) != isInside ) ) {
				dR = -dR;
				dG = -dG;
				dB = -dB;
			}

			atlasRgba8[dstIdx + 0u] = encodeU8( 0.5f + dR * invRange );
			atlasRgba8[dstIdx + 1u] = encodeU8( 0.5f + dG * invRange );
			atlasRgba8[dstIdx + 2u] = encodeU8( 0.5f + dB * invRange );
			atlasRgba8[dstIdx + 3u] = encodeU8( 0.5f + trueSignedDist * invRange );
		}
	}
}

} // namespace ft_detail

// ============================================================================
// 5. Pure C++20 Native SFNT TrueType / OpenType Font Parser (`SfntFontFace`)
// ============================================================================
class SfntFontFace {
public:
	struct TableRecord {
		uint32_t tag = 0u;
		uint32_t checkSum = 0u;
		uint32_t offset = 0u;
		uint32_t length = 0u;
	};

	struct LigatureRule {
		uint16_t firstGlyph = 0u;
		uint16_t ligatureGlyph = 0u;
		uint8_t componentCount = 0u; // total glyphs including firstGlyph (2..4)
		std::array<uint16_t, 3> restGlyphs{};
	};

	SfntFontFace() = default;
	~SfntFontFace() { releaseCoreTextFont(); }

	SfntFontFace( const SfntFontFace& ) = delete;
	SfntFontFace& operator=( const SfntFontFace& ) = delete;

	SfntFontFace( SfntFontFace&& other ) noexcept { moveFrom( std::move( other ) ); }
	SfntFontFace& operator=( SfntFontFace&& other ) noexcept {
		if ( this != &other ) {
			releaseCoreTextFont();
			moveFrom( std::move( other ) );
		}
		return *this;
	}

	[[nodiscard]] FontResult<engine::fx::Unit> loadFromFileResult( const std::filesystem::path& path,
																   uint32_t faceIndex = 0u,
																   bool enableCoreText = true,
																   bool strictChecksums = false ) {
		std::error_code ec{};
		if ( !std::filesystem::exists( path, ec ) || !std::filesystem::is_regular_file( path, ec ) ) {
			reset();
			sourcePath_.clear();
			return FontResult<engine::fx::Unit>::failure(
				FontError{ FontErrorCode::FileNotFound, "Font file not found: " + path.string(), path.string() } );
		}
		std::ifstream f( path, std::ios::binary | std::ios::ate );
		if ( !f ) {
			reset();
			sourcePath_.clear();
			return FontResult<engine::fx::Unit>::failure(
				FontError{ FontErrorCode::ReadFailure, "Unable to open font file: " + path.string(), path.string() } );
		}
		const std::streamoff sz = f.tellg();
		if ( sz < 12 ) {
			reset();
			sourcePath_.clear();
			return FontResult<engine::fx::Unit>::failure( FontError{
				FontErrorCode::FileTooSmall, "Font file too small (< 12 bytes): " + path.string(), path.string() } );
		}
		std::vector<uint8_t> bytes( static_cast<size_t>( sz ) );
		f.seekg( 0, std::ios::beg );
		if ( !f.read( reinterpret_cast<char*>( bytes.data() ), sz ) ) {
			reset();
			sourcePath_.clear();
			return FontResult<engine::fx::Unit>::failure(
				FontError{ FontErrorCode::ReadFailure, "Failed reading font bytes: " + path.string(), path.string() } );
		}
		auto res = loadFromMemoryResult( std::move( bytes ), faceIndex, enableCoreText, strictChecksums, path.string() );
		if ( res ) {
			sourcePath_ = path.string();
		}
		return res;
	}

	[[nodiscard]] FontResult<engine::fx::Unit> loadFromMemoryResult( std::vector<uint8_t> bytes,
																	 uint32_t faceIndex = 0u,
																	 bool enableCoreText = true,
																	 bool strictChecksums = false,
																	 std::string sourceLabel = {} ) {
		reset();
		sourcePath_.clear();
		data_ = std::move( bytes );
		enableCoreText_ = enableCoreText;
		faceIndex_ = faceIndex;
		return parseSfntResult( strictChecksums, sourceLabel );
	}

	[[nodiscard]] bool loadFromFile( const std::filesystem::path& path, uint32_t faceIndex = 0u,
									 bool enableCoreText = true, std::string* errorOut = nullptr ) {
		auto res = loadFromFileResult( path, faceIndex, enableCoreText, false );
		if ( !res ) {
			setError( errorOut, res.error().message );
			return false;
		}
		return true;
	}

	[[nodiscard]] bool loadFromMemory( std::vector<uint8_t> bytes, uint32_t faceIndex = 0u,
									   bool enableCoreText = true, std::string* errorOut = nullptr ) {
		auto res = loadFromMemoryResult( std::move( bytes ), faceIndex, enableCoreText, false, {} );
		if ( !res ) {
			setError( errorOut, res.error().message );
			return false;
		}
		return true;
	}

	[[nodiscard]] bool loadFromMemoryCopy( std::span<const uint8_t> bytes, uint32_t faceIndex = 0u,
										   bool enableCoreText = true, std::string* errorOut = nullptr ) {
		std::vector<uint8_t> copy( bytes.begin(), bytes.end() );
		return loadFromMemory( std::move( copy ), faceIndex, enableCoreText, errorOut );
	}

	[[nodiscard]] bool isValid() const noexcept { return valid_; }
	[[nodiscard]] const FontMetrics& metrics() const noexcept { return metrics_; }
	[[nodiscard]] uint32_t ttcFaceCount() const noexcept { return ttcFaceCount_; }
	[[nodiscard]] uint32_t faceIndex() const noexcept { return faceIndex_; }
	[[nodiscard]] const std::string& sourcePath() const noexcept { return sourcePath_; }
	[[nodiscard]] size_t tableCount() const noexcept { return tables_.size(); }
	[[nodiscard]] size_t kernPairCount() const noexcept { return kernPairs_.size(); }
	[[nodiscard]] size_t gposClassSubtableCount() const noexcept { return gposClassSubtables_.size(); }
	[[nodiscard]] size_t ligatureRuleCount() const noexcept { return ligatures_.size(); }
	[[nodiscard]] bool hasCmapFormat12() const noexcept { return cmapFormat12Off_ != 0u; }
	[[nodiscard]] bool hasCmapFormat4() const noexcept { return cmapFormat4Off_ != 0u; }
	[[nodiscard]] size_t rawDataBytes() const noexcept { return data_.size(); }

	[[nodiscard]] const TableRecord* findTable( uint32_t tag ) const noexcept {
		for ( const TableRecord& rec : tables_ ) {
			if ( rec.tag == tag ) {
				return &rec;
			}
		}
		return nullptr;
	}

	// Validates OpenType table directory checksums across every table in the face.
	[[nodiscard]] uint32_t countCorruptTableChecksums() const noexcept {
		uint32_t bad = 0u;
		constexpr uint32_t kTagHead = ft_detail::makeTag( 'h', 'e', 'a', 'd' );
		for ( const TableRecord& rec : tables_ ) {
			const uint32_t actual =
				ft_detail::computeSfntTableChecksum( data_, rec.offset, rec.length, rec.tag == kTagHead );
			if ( actual != rec.checkSum ) {
				++bad;
			}
		}
		return bad;
	}

	[[nodiscard]] bool verifyTableChecksums() const noexcept { return valid_ && countCorruptTableChecksums() == 0u; }

	// O(log N), zero-allocation Unicode codepoint -> glyph ID mapping (Format 12 -> Format 4 -> Format 6 -> Format 0).
	[[nodiscard]] uint16_t codepointToGlyph( char32_t cp ) const noexcept {
		if ( !valid_ ) {
			return 0u;
		}
		if ( cmapFormat12Off_ != 0u ) {
			const uint16_t g = lookupCmapFormat12( cp );
			if ( g != 0u ) {
				return g;
			}
		}
		if ( cmapFormat4Off_ != 0u && cp <= 0xFFFFu ) {
			const uint16_t g = lookupCmapFormat4( static_cast<uint16_t>( cp ) );
			if ( g != 0u ) {
				return g;
			}
		}
		if ( cmapFormat6Off_ != 0u && cp <= 0xFFFFu ) {
			const uint16_t g = lookupCmapFormat6( static_cast<uint16_t>( cp ) );
			if ( g != 0u ) {
				return g;
			}
		}
		if ( cmapFormat0Off_ != 0u && cp <= 0xFFu ) {
			const size_t pos = static_cast<size_t>( cmapFormat0Off_ ) + 6u + static_cast<size_t>( cp );
			if ( pos < data_.size() ) {
				return data_[pos];
			}
		}
		return 0u;
	}

	// O(1), zero-allocation exact horizontal metrics from hmtx.
	[[nodiscard]] GlyphHorizontalMetrics horizontalMetrics( uint16_t glyphId ) const noexcept {
		GlyphHorizontalMetrics out{};
		if ( !valid_ || hmtxOff_ == 0u || metrics_.numHMetrics == 0u || metrics_.numGlyphs == 0u ) {
			return out;
		}
		const uint16_t clamped = std::min<uint16_t>( glyphId, static_cast<uint16_t>( metrics_.numGlyphs - 1u ) );
		if ( clamped < metrics_.numHMetrics ) {
			const size_t pos = static_cast<size_t>( hmtxOff_ ) + static_cast<size_t>( clamped ) * 4u;
			out.advanceWidth = ft_detail::readU16BE( data_, pos );
			out.leftSideBearing = ft_detail::readI16BE( data_, pos + 2u );
		} else {
			const size_t lastAdvPos =
				static_cast<size_t>( hmtxOff_ ) + static_cast<size_t>( metrics_.numHMetrics - 1u ) * 4u;
			const size_t lsbPos = static_cast<size_t>( hmtxOff_ ) +
								  static_cast<size_t>( metrics_.numHMetrics ) * 4u +
								  static_cast<size_t>( clamped - metrics_.numHMetrics ) * 2u;
			out.advanceWidth = ft_detail::readU16BE( data_, lastAdvPos );
			out.leftSideBearing = ft_detail::readI16BE( data_, lsbPos );
		}
		return out;
	}

	[[nodiscard]] float advanceEm( uint16_t glyphId ) const noexcept {
		return static_cast<float>( horizontalMetrics( glyphId ).advanceWidth ) /
			   static_cast<float>( std::max<uint16_t>( 1u, metrics_.unitsPerEm ) );
	}

	[[nodiscard]] float ascentEm() const noexcept {
		return static_cast<float>( metrics_.ascent ) /
			   static_cast<float>( std::max<uint16_t>( 1u, metrics_.unitsPerEm ) );
	}

	[[nodiscard]] float descentEm() const noexcept {
		return static_cast<float>( metrics_.descent ) /
			   static_cast<float>( std::max<uint16_t>( 1u, metrics_.unitsPerEm ) );
	}

	[[nodiscard]] float capHeightEm() const noexcept {
		return static_cast<float>( metrics_.capHeight ) /
			   static_cast<float>( std::max<uint16_t>( 1u, metrics_.unitsPerEm ) );
	}

	// O(log N), zero-allocation pairwise kerning (GPOS PairPos Format 1/2 + kern Format 0).
	[[nodiscard]] int16_t kerningFUnits( uint16_t leftGlyph, uint16_t rightGlyph ) const noexcept {
		if ( !valid_ ) {
			return 0;
		}
		// 1. Check GPOS PairPos Format 1 & merged kern/GPOS explicit pair table first.
		const uint32_t key = ( static_cast<uint32_t>( leftGlyph ) << 16u ) | rightGlyph;
		auto it = std::lower_bound( gposPairs_.begin(), gposPairs_.end(), key,
									[]( const KernPair& kp, uint32_t k ) noexcept { return kp.key < k; } );
		if ( it != gposPairs_.end() && it->key == key ) {
			return it->value;
		}
		// 2. Check GPOS PairPos Format 2 ClassDef subtables.
		for ( const GposClassSubtable& sub : gposClassSubtables_ ) {
			if ( !sub.isCovered( leftGlyph ) ) {
				continue;
			}
			const uint16_t c1 = sub.class1( leftGlyph );
			const uint16_t c2 = sub.class2( rightGlyph );
			if ( c1 < sub.class1Count && c2 < sub.class2Count ) {
				const int16_t val = sub.values[static_cast<size_t>( c1 ) * sub.class2Count + c2];
				if ( val != 0 ) {
					return val;
				}
			}
		}
		// 3. Fallback to TrueType kern Format 0 pair table.
		auto kit = std::lower_bound( kernPairs_.begin(), kernPairs_.end(), key,
									 []( const KernPair& kp, uint32_t k ) noexcept { return kp.key < k; } );
		if ( kit != kernPairs_.end() && kit->key == key ) {
			return kit->value;
		}
		return 0;
	}

	[[nodiscard]] float kerningEm( uint16_t leftGlyph, uint16_t rightGlyph ) const noexcept {
		return static_cast<float>( kerningFUnits( leftGlyph, rightGlyph ) ) /
			   static_cast<float>( std::max<uint16_t>( 1u, metrics_.unitsPerEm ) );
	}

	// O(log N), zero-allocation GSUB 'liga' ligature matching (longest match first: ffi/ffl before fi/fl).
	[[nodiscard]] bool matchLigature( std::span<const uint16_t> glyphSeq, uint16_t& outLigGlyph,
									  uint32_t& outConsumed ) const noexcept {
		if ( glyphSeq.size() < 2u || ligatures_.empty() ) {
			return false;
		}
		const uint16_t first = glyphSeq[0];
		auto it = std::lower_bound( ligatures_.begin(), ligatures_.end(), first,
									[]( const LigatureRule& r, uint16_t g ) noexcept { return r.firstGlyph < g; } );
		for ( ; it != ligatures_.end() && it->firstGlyph == first; ++it ) {
			if ( it->componentCount < 2u || glyphSeq.size() < it->componentCount ) {
				continue;
			}
			bool match = true;
			for ( uint8_t k = 1u; k < it->componentCount; ++k ) {
				if ( glyphSeq[k] != it->restGlyphs[k - 1u] ) {
					match = false;
					break;
				}
			}
			if ( match ) {
				outLigGlyph = it->ligatureGlyph;
				outConsumed = it->componentCount;
				return true;
			}
		}
		return false;
	}

	// Extracts exact vector contour outline (TrueType glyf simple + composite, or CoreText CFF fallback).
	[[nodiscard]] bool extractGlyphOutline( uint16_t glyphId, GlyphOutline& out ) const {
		out = GlyphOutline{};
		out.glyphId = glyphId;
		if ( !valid_ || glyphId >= metrics_.numGlyphs ) {
			return false;
		}
		if ( metrics_.hasGlyf && glyfOff_ != 0u && locaOff_ != 0u ) {
			std::vector<RawPoint> pts;
			uint32_t contourCursor = 0u;
			const bool ok =
				extractGlyfRecursive( glyphId, 0u, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, out, pts, contourCursor );
			if ( ok && !out.segments.empty() ) {
				recomputeOutlineBounds( out );
				ft_detail::normalizeOutlineOrientation( out.segments );
			}
			return ok;
		}
#if defined( __APPLE__ )
		if ( enableCoreText_ && ensureCoreTextFont() ) {
			const bool ok = ft_detail::CoreTextDynamicRuntime::instance().extractOutline( ctFont_, glyphId, out );
			if ( ok && !out.segments.empty() ) {
				ft_detail::normalizeOutlineOrientation( out.segments );
			}
			return ok;
		}
#endif
		return false;
	}

private:
	struct KernPair {
		uint32_t key = 0u;
		int16_t value = 0;
	};

	struct ClassRange {
		uint16_t startGlyph = 0u;
		uint16_t endGlyph = 0u;
		uint16_t classId = 0u;
	};

	struct ClassDefTable {
		uint16_t format = 0u;
		uint16_t startGlyph = 0u;
		std::vector<uint16_t> glyphClasses{};
		std::vector<ClassRange> ranges{};

		[[nodiscard]] uint16_t lookup( uint16_t glyphId ) const noexcept {
			if ( format == 1u ) {
				if ( glyphId >= startGlyph && ( glyphId - startGlyph ) < glyphClasses.size() ) {
					return glyphClasses[glyphId - startGlyph];
				}
				return 0u;
			}
			if ( format == 2u && !ranges.empty() ) {
				auto it = std::lower_bound( ranges.begin(), ranges.end(), glyphId,
											[]( const ClassRange& r, uint16_t g ) noexcept {
												return r.endGlyph < g;
											} );
				if ( it != ranges.end() && glyphId >= it->startGlyph && glyphId <= it->endGlyph ) {
					return it->classId;
				}
			}
			return 0u;
		}
	};

	struct GposClassSubtable {
		std::vector<uint16_t> covGlyphs{};
		std::vector<std::pair<uint16_t, uint16_t>> covRanges{};
		ClassDefTable classDef1{};
		ClassDefTable classDef2{};
		uint16_t class1Count = 0u;
		uint16_t class2Count = 0u;
		std::vector<int16_t> values{};

		[[nodiscard]] bool isCovered( uint16_t glyphId ) const noexcept {
			if ( !covGlyphs.empty() ) {
				return std::binary_search( covGlyphs.begin(), covGlyphs.end(), glyphId );
			}
			if ( !covRanges.empty() ) {
				auto it = std::lower_bound( covRanges.begin(), covRanges.end(), glyphId,
											[]( const std::pair<uint16_t, uint16_t>& r, uint16_t g ) noexcept {
												return r.second < g;
											} );
				return it != covRanges.end() && glyphId >= it->first && glyphId <= it->second;
			}
			return false;
		}

		[[nodiscard]] uint16_t class1( uint16_t glyphId ) const noexcept { return classDef1.lookup( glyphId ); }
		[[nodiscard]] uint16_t class2( uint16_t glyphId ) const noexcept { return classDef2.lookup( glyphId ); }
	};

	struct RawPoint {
		float x = 0.0f;
		float y = 0.0f;
		bool onCurve = true;
	};

	void reset() noexcept {
		releaseCoreTextFont();
		valid_ = false;
		ttcFaceCount_ = 1u;
		metrics_ = FontMetrics{};
		tables_.clear();
		kernPairs_.clear();
		gposPairs_.clear();
		gposClassSubtables_.clear();
		ligatures_.clear();
		cmapFormat12Off_ = 0u;
		cmapFormat4Off_ = 0u;
		cmapFormat6Off_ = 0u;
		cmapFormat0Off_ = 0u;
		hmtxOff_ = 0u;
		locaOff_ = 0u;
		locaLen_ = 0u;
		glyfOff_ = 0u;
		glyfLen_ = 0u;
	}

	void moveFrom( SfntFontFace&& other ) noexcept {
		data_ = std::move( other.data_ );
		sourcePath_ = std::move( other.sourcePath_ );
		valid_ = other.valid_;
		enableCoreText_ = other.enableCoreText_;
		ttcFaceCount_ = other.ttcFaceCount_;
		faceIndex_ = other.faceIndex_;
		metrics_ = other.metrics_;
		tables_ = std::move( other.tables_ );
		kernPairs_ = std::move( other.kernPairs_ );
		gposPairs_ = std::move( other.gposPairs_ );
		gposClassSubtables_ = std::move( other.gposClassSubtables_ );
		ligatures_ = std::move( other.ligatures_ );
		cmapFormat12Off_ = other.cmapFormat12Off_;
		cmapFormat4Off_ = other.cmapFormat4Off_;
		cmapFormat6Off_ = other.cmapFormat6Off_;
		cmapFormat0Off_ = other.cmapFormat0Off_;
		hmtxOff_ = other.hmtxOff_;
		locaOff_ = other.locaOff_;
		locaLen_ = other.locaLen_;
		glyfOff_ = other.glyfOff_;
		glyfLen_ = other.glyfLen_;
#if defined( __APPLE__ )
		ctFont_ = other.ctFont_;
		other.ctFont_ = nullptr;
#endif
		other.valid_ = false;
	}

	void releaseCoreTextFont() noexcept {
#if defined( __APPLE__ )
		if ( ctFont_ != nullptr ) {
			ft_detail::CoreTextDynamicRuntime::instance().release( ctFont_ );
			ctFont_ = nullptr;
		}
#endif
	}

#if defined( __APPLE__ )
	[[nodiscard]] bool ensureCoreTextFont() const noexcept {
		if ( ctFont_ != nullptr ) {
			return true;
		}
		const auto& rt = ft_detail::CoreTextDynamicRuntime::instance();
		if ( !rt.available() || data_.empty() ) {
			return false;
		}
		ctFont_ = rt.createFontFromBytes( data_, static_cast<double>( metrics_.unitsPerEm ) );
		return ctFont_ != nullptr;
	}
#endif

	static void setError( std::string* out, std::string msg ) {
		if ( out != nullptr ) {
			*out = std::move( msg );
		}
	}

	[[nodiscard]] FontResult<engine::fx::Unit> parseSfntResult( bool strictChecksums,
																const std::string& sourceLabel ) {
		auto fail = [&]( FontErrorCode code, std::string msg ) {
			reset();
			return FontResult<engine::fx::Unit>::failure( FontError{ code, std::move( msg ), sourceLabel } );
		};
		if ( data_.size() < 12u ) {
			return fail( FontErrorCode::FileTooSmall, "SFNT buffer truncated (< 12 bytes)" );
		}
		size_t sfntOffset = 0u;
		const uint32_t magic = ft_detail::readU32BE( data_, 0u );
		if ( magic == ft_detail::makeTag( 't', 't', 'c', 'f' ) ) {
			if ( data_.size() < 16u ) {
				return fail( FontErrorCode::CorruptHeader, "TTC header truncated" );
			}
			ttcFaceCount_ = ft_detail::readU32BE( data_, 8u );
			if ( ttcFaceCount_ == 0u || faceIndex_ >= ttcFaceCount_ ) {
				return fail( FontErrorCode::InvalidTtcFaceIndex, "TTC faceIndex out of bounds" );
			}
			const size_t offsetEntry = 12u + static_cast<size_t>( faceIndex_ ) * 4u;
			if ( offsetEntry + 4u > data_.size() ) {
				return fail( FontErrorCode::CorruptHeader, "TTC offset table truncated" );
			}
			sfntOffset = ft_detail::readU32BE( data_, offsetEntry );
			if ( sfntOffset + 12u > data_.size() ) {
				return fail( FontErrorCode::CorruptHeader, "TTC face offset out of bounds" );
			}
		} else {
			ttcFaceCount_ = 1u;
		}

		const uint32_t sfntVer = ft_detail::readU32BE( data_, sfntOffset );
		const bool validVer = ( sfntVer == 0x00010000u ) ||
							  ( sfntVer == ft_detail::makeTag( 'O', 'T', 'T', 'O' ) ) ||
							  ( sfntVer == ft_detail::makeTag( 't', 'r', 'u', 'e' ) ) ||
							  ( sfntVer == ft_detail::makeTag( 't', 'y', 'p', '1' ) );
		if ( !validVer ) {
			return fail( FontErrorCode::InvalidSignature, "Unsupported SFNT sfntVersion signature" );
		}
		metrics_.hasCff = ( sfntVer == ft_detail::makeTag( 'O', 'T', 'T', 'O' ) );

		const uint16_t numTables = ft_detail::readU16BE( data_, sfntOffset + 4u );
		if ( numTables == 0u || sfntOffset + 12u + static_cast<size_t>( numTables ) * 16u > data_.size() ) {
			return fail( FontErrorCode::CorruptHeader, "SFNT table directory truncated" );
		}

		tables_.reserve( numTables );
		for ( uint16_t i = 0u; i < numTables; ++i ) {
			const size_t recOff = sfntOffset + 12u + static_cast<size_t>( i ) * 16u;
			TableRecord rec{};
			rec.tag = ft_detail::readU32BE( data_, recOff + 0u );
			rec.checkSum = ft_detail::readU32BE( data_, recOff + 4u );
			rec.offset = ft_detail::readU32BE( data_, recOff + 8u );
			rec.length = ft_detail::readU32BE( data_, recOff + 12u );
			if ( static_cast<uint64_t>( rec.offset ) + static_cast<uint64_t>( rec.length ) > data_.size() ) {
				return fail( FontErrorCode::CorruptTableBounds, "SFNT table extends past end of file" );
			}
			tables_.push_back( rec );
		}

		std::string tblErr{};
		if ( !parseHead( &tblErr ) ) {
			return fail( findTable( ft_detail::makeTag( 'h', 'e', 'a', 'd' ) ) == nullptr
							 ? FontErrorCode::MissingRequiredTable
							 : FontErrorCode::CorruptHeader,
						 std::move( tblErr ) );
		}
		if ( !parseMaxp( &tblErr ) ) {
			return fail( findTable( ft_detail::makeTag( 'm', 'a', 'x', 'p' ) ) == nullptr
							 ? FontErrorCode::MissingRequiredTable
							 : FontErrorCode::CorruptHeader,
						 std::move( tblErr ) );
		}
		if ( !parseHhea( &tblErr ) ) {
			return fail( findTable( ft_detail::makeTag( 'h', 'h', 'e', 'a' ) ) == nullptr
							 ? FontErrorCode::MissingRequiredTable
							 : FontErrorCode::CorruptHeader,
						 std::move( tblErr ) );
		}
		if ( !parseHmtx( &tblErr ) ) {
			return fail( findTable( ft_detail::makeTag( 'h', 'm', 't', 'x' ) ) == nullptr
							 ? FontErrorCode::MissingRequiredTable
							 : FontErrorCode::CorruptHeader,
						 std::move( tblErr ) );
		}
		if ( !parseCmap( &tblErr ) ) {
			return fail( findTable( ft_detail::makeTag( 'c', 'm', 'a', 'p' ) ) == nullptr
							 ? FontErrorCode::MissingRequiredTable
							 : FontErrorCode::UnsupportedCmap,
						 std::move( tblErr ) );
		}
		parseOs2();
		parseLocaAndGlyf();
		parseKern();
		parseGpos();
		parseGsub();

		valid_ = true;

		if ( strictChecksums && !verifyTableChecksums() ) {
			return fail( FontErrorCode::CorruptChecksum, "SFNT table directory checksum verification failed" );
		}

		// If OS/2 lacked xHeight / capHeight (v0/v1), measure exact glyph boxes for 'x' and 'H'.
		if ( metrics_.xHeight <= 0 ) {
			const uint16_t gx = codepointToGlyph( U'x' );
			GlyphOutline ox{};
			if ( gx != 0u && extractGlyphOutline( gx, ox ) && ox.yMax > 0 ) {
				metrics_.xHeight = ox.yMax;
			} else {
				metrics_.xHeight = static_cast<int16_t>( metrics_.ascent * 55 / 100 );
			}
		}
		if ( metrics_.capHeight <= 0 ) {
			const uint16_t gH = codepointToGlyph( U'H' );
			GlyphOutline oH{};
			if ( gH != 0u && extractGlyphOutline( gH, oH ) && oH.yMax > 0 ) {
				metrics_.capHeight = oH.yMax;
			} else {
				metrics_.capHeight = static_cast<int16_t>( metrics_.ascent * 75 / 100 );
			}
		}

		// Standard fallback Unicode ligatures if GSUB had no Latin 'liga' rules but cmap carries U+FB01..FB04.
		addUnicodeLigatureFallbacksIfMissing();
		return FontResult<engine::fx::Unit>::success( engine::fx::Unit{} );
	}

	[[nodiscard]] bool parseHead( std::string* errorOut ) {
		const TableRecord* t = findTable( ft_detail::makeTag( 'h', 'e', 'a', 'd' ) );
		if ( t == nullptr || t->length < 54u ) {
			setError( errorOut, "Missing or truncated 'head' table" );
			return false;
		}
		const uint32_t headMagic = ft_detail::readU32BE( data_, t->offset + 12u );
		if ( headMagic != 0x5F0F3CF5u ) {
			setError( errorOut, "Invalid 'head' table magicNumber" );
			return false;
		}
		metrics_.unitsPerEm = ft_detail::readU16BE( data_, t->offset + 18u );
		if ( metrics_.unitsPerEm < 16u || metrics_.unitsPerEm > 16384u ) {
			setError( errorOut, "Invalid unitsPerEm in 'head' table" );
			return false;
		}
		metrics_.xMin = ft_detail::readI16BE( data_, t->offset + 36u );
		metrics_.yMin = ft_detail::readI16BE( data_, t->offset + 38u );
		metrics_.xMax = ft_detail::readI16BE( data_, t->offset + 40u );
		metrics_.yMax = ft_detail::readI16BE( data_, t->offset + 42u );
		metrics_.indexToLocFormat = ft_detail::readI16BE( data_, t->offset + 50u );
		return true;
	}

	[[nodiscard]] bool parseMaxp( std::string* errorOut ) {
		const TableRecord* t = findTable( ft_detail::makeTag( 'm', 'a', 'x', 'p' ) );
		if ( t == nullptr || t->length < 6u ) {
			setError( errorOut, "Missing or truncated 'maxp' table" );
			return false;
		}
		metrics_.numGlyphs = ft_detail::readU16BE( data_, t->offset + 4u );
		if ( metrics_.numGlyphs == 0u ) {
			setError( errorOut, "Font 'maxp' reports 0 glyphs" );
			return false;
		}
		return true;
	}

	[[nodiscard]] bool parseHhea( std::string* errorOut ) {
		const TableRecord* t = findTable( ft_detail::makeTag( 'h', 'h', 'e', 'a' ) );
		if ( t == nullptr || t->length < 36u ) {
			setError( errorOut, "Missing or truncated 'hhea' table" );
			return false;
		}
		metrics_.ascent = ft_detail::readI16BE( data_, t->offset + 4u );
		metrics_.descent = ft_detail::readI16BE( data_, t->offset + 6u );
		metrics_.lineGap = ft_detail::readI16BE( data_, t->offset + 8u );
		metrics_.numHMetrics = ft_detail::readU16BE( data_, t->offset + 34u );
		if ( metrics_.numHMetrics == 0u ) {
			setError( errorOut, "Font 'hhea' reports 0 hMetrics" );
			return false;
		}
		return true;
	}

	[[nodiscard]] bool parseHmtx( std::string* errorOut ) {
		const TableRecord* t = findTable( ft_detail::makeTag( 'h', 'm', 't', 'x' ) );
		if ( t == nullptr ) {
			setError( errorOut, "Missing 'hmtx' table" );
			return false;
		}
		const size_t minBytes = static_cast<size_t>( metrics_.numHMetrics ) * 4u;
		if ( t->length < minBytes ) {
			setError( errorOut, "Truncated 'hmtx' table" );
			return false;
		}
		hmtxOff_ = t->offset;
		return true;
	}

	void parseOs2() noexcept {
		const TableRecord* t = findTable( ft_detail::makeTag( 'O', 'S', '/', '2' ) );
		if ( t == nullptr || t->length < 78u ) {
			return;
		}
		metrics_.hasOs2 = true;
		const uint16_t ver = ft_detail::readU16BE( data_, t->offset + 0u );
		metrics_.weightClass = ft_detail::readU16BE( data_, t->offset + 4u );
		metrics_.widthClass = ft_detail::readU16BE( data_, t->offset + 6u );
		const uint16_t fsSel = ft_detail::readU16BE( data_, t->offset + 62u );
		metrics_.isItalic = ( fsSel & 0x0001u ) != 0u;
		metrics_.isBold = ( fsSel & 0x0020u ) != 0u || ( metrics_.weightClass >= 600u );
		if ( ver >= 2u && t->length >= 90u ) {
			metrics_.xHeight = ft_detail::readI16BE( data_, t->offset + 86u );
			metrics_.capHeight = ft_detail::readI16BE( data_, t->offset + 88u );
		} else {
			metrics_.xHeight = 0;
			metrics_.capHeight = 0;
		}
	}

	[[nodiscard]] bool parseCmap( std::string* errorOut ) {
		const TableRecord* t = findTable( ft_detail::makeTag( 'c', 'm', 'a', 'p' ) );
		if ( t == nullptr || t->length < 4u ) {
			setError( errorOut, "Missing or truncated 'cmap' table" );
			return false;
		}
		const uint16_t numSub = ft_detail::readU16BE( data_, t->offset + 2u );
		if ( 4u + static_cast<size_t>( numSub ) * 8u > t->length ) {
			setError( errorOut, "Truncated 'cmap' encoding records" );
			return false;
		}

		int best12Score = -1;
		int best4Score = -1;
		for ( uint16_t i = 0u; i < numSub; ++i ) {
			const size_t rec = static_cast<size_t>( t->offset ) + 4u + static_cast<size_t>( i ) * 8u;
			const uint16_t plat = ft_detail::readU16BE( data_, rec + 0u );
			const uint16_t enc = ft_detail::readU16BE( data_, rec + 2u );
			const uint32_t subRel = ft_detail::readU32BE( data_, rec + 4u );
			if ( subRel + 2u > t->length ) {
				continue;
			}
			const uint32_t subAbs = t->offset + subRel;
			const uint16_t fmt = ft_detail::readU16BE( data_, subAbs );
			const int platScore = ( plat == 0u ) ? 3 : ( plat == 3u && ( enc == 10u || enc == 1u ) ? 2 : 1 );

			if ( fmt == 12u && subRel + 16u <= t->length ) {
				if ( platScore > best12Score ) {
					best12Score = platScore;
					cmapFormat12Off_ = subAbs;
				}
			} else if ( fmt == 4u && subRel + 16u <= t->length ) {
				if ( platScore > best4Score ) {
					best4Score = platScore;
					cmapFormat4Off_ = subAbs;
				}
			} else if ( fmt == 6u && cmapFormat6Off_ == 0u && subRel + 10u <= t->length ) {
				cmapFormat6Off_ = subAbs;
			} else if ( fmt == 0u && cmapFormat0Off_ == 0u && subRel + 262u <= t->length ) {
				cmapFormat0Off_ = subAbs;
			}
		}

		if ( cmapFormat12Off_ == 0u && cmapFormat4Off_ == 0u && cmapFormat6Off_ == 0u && cmapFormat0Off_ == 0u ) {
			setError( errorOut, "No supported 'cmap' subtable (Format 12/4/6/0) found" );
			return false;
		}
		return true;
	}

	void parseLocaAndGlyf() noexcept {
		const TableRecord* loca = findTable( ft_detail::makeTag( 'l', 'o', 'c', 'a' ) );
		const TableRecord* glyf = findTable( ft_detail::makeTag( 'g', 'l', 'y', 'f' ) );
		if ( loca != nullptr && glyf != nullptr ) {
			const size_t entrySize = ( metrics_.indexToLocFormat == 0 ) ? 2u : 4u;
			const size_t requiredLoca = ( static_cast<size_t>( metrics_.numGlyphs ) + 1u ) * entrySize;
			if ( loca->length >= requiredLoca ) {
				locaOff_ = loca->offset;
				locaLen_ = loca->length;
				glyfOff_ = glyf->offset;
				glyfLen_ = glyf->length;
				metrics_.hasGlyf = true;
			}
		}
	}

	[[nodiscard]] uint16_t lookupCmapFormat12( char32_t cp ) const noexcept {
		const uint32_t numGroups = ft_detail::readU32BE( data_, static_cast<size_t>( cmapFormat12Off_ ) + 12u );
		const size_t groupsBase = static_cast<size_t>( cmapFormat12Off_ ) + 16u;
		if ( groupsBase + static_cast<size_t>( numGroups ) * 12u > data_.size() ) {
			return 0u;
		}
		uint32_t lo = 0u;
		uint32_t hi = numGroups;
		while ( lo < hi ) {
			const uint32_t mid = lo + ( hi - lo ) / 2u;
			const size_t pos = groupsBase + static_cast<size_t>( mid ) * 12u;
			const uint32_t startC = ft_detail::readU32BE( data_, pos + 0u );
			const uint32_t endC = ft_detail::readU32BE( data_, pos + 4u );
			if ( cp < startC ) {
				hi = mid;
			} else if ( cp > endC ) {
				lo = mid + 1u;
			} else {
				const uint32_t startG = ft_detail::readU32BE( data_, pos + 8u );
				const uint32_t gid = startG + ( static_cast<uint32_t>( cp ) - startC );
				return ( gid < metrics_.numGlyphs ) ? static_cast<uint16_t>( gid ) : 0u;
			}
		}
		return 0u;
	}

	[[nodiscard]] uint16_t lookupCmapFormat4( uint16_t cp ) const noexcept {
		const size_t base = static_cast<size_t>( cmapFormat4Off_ );
		const uint16_t segCountX2 = ft_detail::readU16BE( data_, base + 6u );
		const uint16_t segCount = segCountX2 / 2u;
		if ( segCount == 0u ) {
			return 0u;
		}
		const size_t endCodeOff = base + 14u;
		const size_t startCodeOff = endCodeOff + segCountX2 + 2u;
		const size_t idDeltaOff = startCodeOff + segCountX2;
		const size_t idRangeOff = idDeltaOff + segCountX2;
		if ( idRangeOff + segCountX2 > data_.size() ) {
			return 0u;
		}

		uint16_t lo = 0u;
		uint16_t hi = segCount;
		while ( lo < hi ) {
			const uint16_t mid = static_cast<uint16_t>( lo + ( hi - lo ) / 2u );
			const uint16_t endC = ft_detail::readU16BE( data_, endCodeOff + static_cast<size_t>( mid ) * 2u );
			if ( endC < cp ) {
				lo = static_cast<uint16_t>( mid + 1u );
			} else {
				hi = mid;
			}
		}
		if ( lo >= segCount ) {
			return 0u;
		}
		const uint16_t startC = ft_detail::readU16BE( data_, startCodeOff + static_cast<size_t>( lo ) * 2u );
		if ( cp < startC ) {
			return 0u;
		}
		const int16_t idDelta = ft_detail::readI16BE( data_, idDeltaOff + static_cast<size_t>( lo ) * 2u );
		const size_t rangeEntryPos = idRangeOff + static_cast<size_t>( lo ) * 2u;
		const uint16_t rangeOff = ft_detail::readU16BE( data_, rangeEntryPos );
		const uint16_t g = static_cast<uint16_t>( static_cast<uint16_t>( cp ) + static_cast<uint16_t>( idDelta ) );
		if ( rangeOff == 0u ) {
			return ( g < metrics_.numGlyphs ) ? g : 0u;
		}
		const size_t glyphIndexAddr = rangeEntryPos + rangeOff + static_cast<size_t>( cp - startC ) * 2u;
		if ( glyphIndexAddr + 2u > data_.size() ) {
			return 0u;
		}
		const uint16_t raw = ft_detail::readU16BE( data_, glyphIndexAddr );
		if ( raw == 0u ) {
			return 0u;
		}
		const uint16_t mapped = static_cast<uint16_t>( raw + static_cast<uint16_t>( idDelta ) );
		return ( mapped < metrics_.numGlyphs ) ? mapped : 0u;
	}

	[[nodiscard]] uint16_t lookupCmapFormat6( uint16_t cp ) const noexcept {
		const size_t base = static_cast<size_t>( cmapFormat6Off_ );
		const uint16_t firstCode = ft_detail::readU16BE( data_, base + 6u );
		const uint16_t entryCount = ft_detail::readU16BE( data_, base + 8u );
		if ( cp < firstCode || ( cp - firstCode ) >= entryCount ) {
			return 0u;
		}
		const uint16_t gid = ft_detail::readU16BE( data_, base + 10u + static_cast<size_t>( cp - firstCode ) * 2u );
		return ( gid < metrics_.numGlyphs ) ? gid : 0u;
	}

	void parseKern() {
		const TableRecord* t = findTable( ft_detail::makeTag( 'k', 'e', 'r', 'n' ) );
		if ( t == nullptr || t->length < 4u ) {
			return;
		}
		const size_t base = t->offset;
		const size_t end = base + t->length;
		const uint16_t ver16 = ft_detail::readU16BE( data_, base );
		if ( ver16 == 0u ) {
			// Microsoft kern v0
			const uint16_t nTables = ft_detail::readU16BE( data_, base + 2u );
			size_t pos = base + 4u;
			for ( uint16_t s = 0u; s < nTables && pos + 6u <= end; ++s ) {
				const uint16_t subLen = ft_detail::readU16BE( data_, pos + 2u );
				const uint16_t cov = ft_detail::readU16BE( data_, pos + 4u );
				if ( subLen < 6u || pos + subLen > end ) {
					break;
				}
				const uint8_t fmt = static_cast<uint8_t>( cov >> 8u );
				const bool horiz = ( cov & 0x0001u ) != 0u;
				const bool minFlag = ( cov & 0x0002u ) != 0u;
				const bool crossStream = ( cov & 0x0004u ) != 0u;
				if ( fmt == 0u && horiz && !minFlag && !crossStream && pos + 14u <= end ) {
					const uint16_t nPairs = ft_detail::readU16BE( data_, pos + 6u );
					size_t p = pos + 14u;
					const size_t avail = std::min<size_t>( nPairs, ( pos + subLen - p ) / 6u );
					kernPairs_.reserve( kernPairs_.size() + avail );
					for ( size_t k = 0u; k < avail; ++k, p += 6u ) {
						const uint16_t l = ft_detail::readU16BE( data_, p );
						const uint16_t r = ft_detail::readU16BE( data_, p + 2u );
						const int16_t v = ft_detail::readI16BE( data_, p + 4u );
						if ( v != 0 ) {
							kernPairs_.push_back( KernPair{ ( static_cast<uint32_t>( l ) << 16u ) | r, v } );
						}
					}
				}
				pos += subLen;
			}
		} else if ( ft_detail::readU32BE( data_, base ) == 0x00010000u && t->length >= 8u ) {
			// Apple AAT kern v1.0
			const uint32_t nTables = ft_detail::readU32BE( data_, base + 4u );
			size_t pos = base + 8u;
			for ( uint32_t s = 0u; s < nTables && pos + 8u <= end; ++s ) {
				const uint32_t subLen = ft_detail::readU32BE( data_, pos );
				const uint16_t cov = ft_detail::readU16BE( data_, pos + 4u );
				if ( subLen < 8u || pos + subLen > end ) {
					break;
				}
				const uint8_t fmt = static_cast<uint8_t>( cov & 0x00FFu );
				const bool vertical = ( cov & 0x8000u ) != 0u;
				const bool crossStream = ( cov & 0x4000u ) != 0u;
				if ( fmt == 0u && !vertical && !crossStream && pos + 16u <= end ) {
					const uint16_t nPairs = ft_detail::readU16BE( data_, pos + 8u );
					size_t p = pos + 16u;
					const size_t avail = std::min<size_t>( nPairs, ( pos + subLen - p ) / 6u );
					kernPairs_.reserve( kernPairs_.size() + avail );
					for ( size_t k = 0u; k < avail; ++k, p += 6u ) {
						const uint16_t l = ft_detail::readU16BE( data_, p );
						const uint16_t r = ft_detail::readU16BE( data_, p + 2u );
						const int16_t v = ft_detail::readI16BE( data_, p + 4u );
						if ( v != 0 ) {
							kernPairs_.push_back( KernPair{ ( static_cast<uint32_t>( l ) << 16u ) | r, v } );
						}
					}
				}
				pos += subLen;
			}
		}

		std::sort( kernPairs_.begin(), kernPairs_.end(),
				   []( const KernPair& a, const KernPair& b ) noexcept { return a.key < b.key; } );
	}

	void parseCoverageGlyphs( size_t covOff, size_t tableEnd, std::vector<uint16_t>& outGlyphs ) const {
		outGlyphs.clear();
		if ( covOff + 4u > tableEnd ) {
			return;
		}
		const uint16_t fmt = ft_detail::readU16BE( data_, covOff );
		const uint16_t cnt = ft_detail::readU16BE( data_, covOff + 2u );
		if ( fmt == 1u ) {
			if ( covOff + 4u + static_cast<size_t>( cnt ) * 2u > tableEnd ) {
				return;
			}
			outGlyphs.reserve( cnt );
			for ( uint16_t i = 0u; i < cnt; ++i ) {
				outGlyphs.push_back( ft_detail::readU16BE( data_, covOff + 4u + static_cast<size_t>( i ) * 2u ) );
			}
		} else if ( fmt == 2u ) {
			if ( covOff + 4u + static_cast<size_t>( cnt ) * 6u > tableEnd ) {
				return;
			}
			for ( uint16_t i = 0u; i < cnt; ++i ) {
				const size_t ro = covOff + 4u + static_cast<size_t>( i ) * 6u;
				const uint16_t sG = ft_detail::readU16BE( data_, ro );
				const uint16_t eG = ft_detail::readU16BE( data_, ro + 2u );
				const uint16_t sCovIdx = ft_detail::readU16BE( data_, ro + 4u );
				if ( eG < sG ) {
					continue;
				}
				const size_t needed = static_cast<size_t>( sCovIdx ) + static_cast<size_t>( eG - sG ) + 1u;
				if ( needed > 65536u ) {
					continue;
				}
				if ( outGlyphs.size() < needed ) {
					outGlyphs.resize( needed, 0u );
				}
				for ( uint32_t g = sG; g <= eG; ++g ) {
					outGlyphs[static_cast<size_t>( sCovIdx ) + ( g - sG )] = static_cast<uint16_t>( g );
				}
			}
		}
	}

	void parseClassDef( size_t cdOff, size_t tableEnd, ClassDefTable& out ) const {
		out = ClassDefTable{};
		if ( cdOff + 4u > tableEnd ) {
			return;
		}
		out.format = ft_detail::readU16BE( data_, cdOff );
		if ( out.format == 1u ) {
			if ( cdOff + 6u > tableEnd ) {
				return;
			}
			out.startGlyph = ft_detail::readU16BE( data_, cdOff + 2u );
			const uint16_t cnt = ft_detail::readU16BE( data_, cdOff + 4u );
			if ( cdOff + 6u + static_cast<size_t>( cnt ) * 2u > tableEnd ) {
				return;
			}
			out.glyphClasses.reserve( cnt );
			for ( uint16_t i = 0u; i < cnt; ++i ) {
				out.glyphClasses.push_back(
					ft_detail::readU16BE( data_, cdOff + 6u + static_cast<size_t>( i ) * 2u ) );
			}
		} else if ( out.format == 2u ) {
			const uint16_t cnt = ft_detail::readU16BE( data_, cdOff + 2u );
			if ( cdOff + 4u + static_cast<size_t>( cnt ) * 6u > tableEnd ) {
				return;
			}
			out.ranges.reserve( cnt );
			for ( uint16_t i = 0u; i < cnt; ++i ) {
				const size_t ro = cdOff + 4u + static_cast<size_t>( i ) * 6u;
				out.ranges.push_back( ClassRange{
					ft_detail::readU16BE( data_, ro ),
					ft_detail::readU16BE( data_, ro + 2u ),
					ft_detail::readU16BE( data_, ro + 4u ),
				} );
			}
		}
	}

	void collectFeatureLookups( size_t otBase, size_t otEnd, uint32_t targetFeatureTag,
								std::vector<uint16_t>& outLookups ) const {
		outLookups.clear();
		if ( otBase + 10u > otEnd ) {
			return;
		}
		const uint16_t featListRel = ft_detail::readU16BE( data_, otBase + 6u );
		const size_t featList = otBase + featListRel;
		if ( featList + 2u > otEnd ) {
			return;
		}
		const uint16_t featCount = ft_detail::readU16BE( data_, featList );
		if ( featList + 2u + static_cast<size_t>( featCount ) * 6u > otEnd ) {
			return;
		}
		for ( uint16_t f = 0u; f < featCount; ++f ) {
			const size_t rec = featList + 2u + static_cast<size_t>( f ) * 6u;
			const uint32_t tag = ft_detail::readU32BE( data_, rec );
			if ( tag != targetFeatureTag ) {
				continue;
			}
			const uint16_t fRel = ft_detail::readU16BE( data_, rec + 4u );
			const size_t fOff = featList + fRel;
			if ( fOff + 4u > otEnd ) {
				continue;
			}
			const uint16_t lkCount = ft_detail::readU16BE( data_, fOff + 2u );
			if ( fOff + 4u + static_cast<size_t>( lkCount ) * 2u > otEnd ) {
				continue;
			}
			for ( uint16_t li = 0u; li < lkCount; ++li ) {
				const uint16_t lkIdx = ft_detail::readU16BE( data_, fOff + 4u + static_cast<size_t>( li ) * 2u );
				if ( std::find( outLookups.begin(), outLookups.end(), lkIdx ) == outLookups.end() ) {
					outLookups.push_back( lkIdx );
				}
			}
		}
	}

	void parseGposPairSubtable( size_t subOff, size_t otEnd ) {
		if ( subOff + 10u > otEnd ) {
			return;
		}
		const uint16_t posFormat = ft_detail::readU16BE( data_, subOff );
		const uint16_t covRel = ft_detail::readU16BE( data_, subOff + 2u );
		const uint16_t vf1 = ft_detail::readU16BE( data_, subOff + 4u );
		const uint16_t vf2 = ft_detail::readU16BE( data_, subOff + 6u );
		const size_t vr1Bytes = static_cast<size_t>( ft_detail::popcountValueFormat( vf1 ) ) * 2u;
		const size_t vr2Bytes = static_cast<size_t>( ft_detail::popcountValueFormat( vf2 ) ) * 2u;

		// Only horizontal XAdvance (bit 2 = 0x0004 in valueFormat1) affects pairwise advance kerning.
		if ( ( vf1 & 0x0004u ) == 0u ) {
			return;
		}
		size_t xAdvOffInVr1 = 0u;
		if ( ( vf1 & 0x0001u ) != 0u ) {
			xAdvOffInVr1 += 2u;
		}
		if ( ( vf1 & 0x0002u ) != 0u ) {
			xAdvOffInVr1 += 2u;
		}

		if ( posFormat == 1u ) {
			const uint16_t pairSetCount = ft_detail::readU16BE( data_, subOff + 8u );
			if ( subOff + 10u + static_cast<size_t>( pairSetCount ) * 2u > otEnd ) {
				return;
			}
			std::vector<uint16_t> firstGlyphs;
			parseCoverageGlyphs( subOff + covRel, otEnd, firstGlyphs );
			const size_t nSets = std::min<size_t>( pairSetCount, firstGlyphs.size() );
			const size_t recordSize = 2u + vr1Bytes + vr2Bytes;
			for ( size_t s = 0u; s < nSets; ++s ) {
				const uint16_t psRel = ft_detail::readU16BE( data_, subOff + 10u + s * 2u );
				const size_t psOff = subOff + psRel;
				if ( psOff + 2u > otEnd ) {
					continue;
				}
				const uint16_t pvCount = ft_detail::readU16BE( data_, psOff );
				if ( psOff + 2u + static_cast<size_t>( pvCount ) * recordSize > otEnd ) {
					continue;
				}
				const uint16_t leftG = firstGlyphs[s];
				for ( uint16_t pv = 0u; pv < pvCount; ++pv ) {
					const size_t recOff = psOff + 2u + static_cast<size_t>( pv ) * recordSize;
					const uint16_t rightG = ft_detail::readU16BE( data_, recOff );
					const int16_t xAdv = ft_detail::readI16BE( data_, recOff + 2u + xAdvOffInVr1 );
					if ( xAdv != 0 ) {
						gposPairs_.push_back(
							KernPair{ ( static_cast<uint32_t>( leftG ) << 16u ) | rightG, xAdv } );
					}
				}
			}
		} else if ( posFormat == 2u && subOff + 16u <= otEnd ) {
			const uint16_t cd1Rel = ft_detail::readU16BE( data_, subOff + 8u );
			const uint16_t cd2Rel = ft_detail::readU16BE( data_, subOff + 10u );
			const uint16_t c1Count = ft_detail::readU16BE( data_, subOff + 12u );
			const uint16_t c2Count = ft_detail::readU16BE( data_, subOff + 14u );
			const size_t cellBytes = vr1Bytes + vr2Bytes;
			const size_t totalCells = static_cast<size_t>( c1Count ) * static_cast<size_t>( c2Count );
			if ( totalCells == 0u || subOff + 16u + totalCells * cellBytes > otEnd ) {
				return;
			}
			GposClassSubtable sub{};
			const size_t covOff = subOff + covRel;
			if ( covOff + 4u <= otEnd ) {
				const uint16_t covFmt = ft_detail::readU16BE( data_, covOff );
				const uint16_t covCnt = ft_detail::readU16BE( data_, covOff + 2u );
				if ( covFmt == 1u && covOff + 4u + static_cast<size_t>( covCnt ) * 2u <= otEnd ) {
					sub.covGlyphs.reserve( covCnt );
					for ( uint16_t i = 0u; i < covCnt; ++i ) {
						sub.covGlyphs.push_back(
							ft_detail::readU16BE( data_, covOff + 4u + static_cast<size_t>( i ) * 2u ) );
					}
				} else if ( covFmt == 2u && covOff + 4u + static_cast<size_t>( covCnt ) * 6u <= otEnd ) {
					sub.covRanges.reserve( covCnt );
					for ( uint16_t i = 0u; i < covCnt; ++i ) {
						const size_t ro = covOff + 4u + static_cast<size_t>( i ) * 6u;
						sub.covRanges.emplace_back( ft_detail::readU16BE( data_, ro ),
													ft_detail::readU16BE( data_, ro + 2u ) );
					}
				}
			}
			parseClassDef( subOff + cd1Rel, otEnd, sub.classDef1 );
			parseClassDef( subOff + cd2Rel, otEnd, sub.classDef2 );
			sub.class1Count = c1Count;
			sub.class2Count = c2Count;
			sub.values.resize( totalCells, 0 );
			for ( size_t c1 = 0u; c1 < c1Count; ++c1 ) {
				for ( size_t c2 = 0u; c2 < c2Count; ++c2 ) {
					const size_t cellOff = subOff + 16u + ( c1 * c2Count + c2 ) * cellBytes;
					sub.values[c1 * c2Count + c2] = ft_detail::readI16BE( data_, cellOff + xAdvOffInVr1 );
				}
			}
			gposClassSubtables_.push_back( std::move( sub ) );
		}
	}

	void parseGpos() {
		const TableRecord* t = findTable( ft_detail::makeTag( 'G', 'P', 'O', 'S' ) );
		if ( t == nullptr || t->length < 10u ) {
			return;
		}
		const size_t base = t->offset;
		const size_t end = base + t->length;
		std::vector<uint16_t> kernLookups;
		collectFeatureLookups( base, end, ft_detail::makeTag( 'k', 'e', 'r', 'n' ), kernLookups );
		if ( kernLookups.empty() ) {
			return;
		}
		const size_t lkList = base + ft_detail::readU16BE( data_, base + 8u );
		if ( lkList + 2u > end ) {
			return;
		}
		const uint16_t lkCount = ft_detail::readU16BE( data_, lkList );
		for ( uint16_t lkIdx : kernLookups ) {
			if ( lkIdx >= lkCount ) {
				continue;
			}
			const size_t lkOff = lkList + ft_detail::readU16BE( data_, lkList + 2u + static_cast<size_t>( lkIdx ) * 2u );
			if ( lkOff + 6u > end ) {
				continue;
			}
			const uint16_t lkType = ft_detail::readU16BE( data_, lkOff );
			const uint16_t subCount = ft_detail::readU16BE( data_, lkOff + 4u );
			if ( lkOff + 6u + static_cast<size_t>( subCount ) * 2u > end ) {
				continue;
			}
			for ( uint16_t s = 0u; s < subCount; ++s ) {
				const size_t subOff = lkOff + ft_detail::readU16BE( data_, lkOff + 6u + static_cast<size_t>( s ) * 2u );
				if ( lkType == 2u ) {
					parseGposPairSubtable( subOff, end );
				} else if ( lkType == 9u && subOff + 8u <= end ) {
					// Extension Positioning Lookup
					const uint16_t extType = ft_detail::readU16BE( data_, subOff + 2u );
					const uint32_t extOff = ft_detail::readU32BE( data_, subOff + 4u );
					if ( extType == 2u && subOff + extOff < end ) {
						parseGposPairSubtable( subOff + extOff, end );
					}
				}
			}
		}

		std::sort( gposPairs_.begin(), gposPairs_.end(),
				   []( const KernPair& a, const KernPair& b ) noexcept { return a.key < b.key; } );
	}

	void parseGsubLigatureSubtable( size_t subOff, size_t otEnd ) {
		if ( subOff + 6u > otEnd ) {
			return;
		}
		const uint16_t fmt = ft_detail::readU16BE( data_, subOff );
		if ( fmt != 1u ) {
			return;
		}
		const uint16_t covRel = ft_detail::readU16BE( data_, subOff + 2u );
		const uint16_t ligSetCount = ft_detail::readU16BE( data_, subOff + 4u );
		if ( subOff + 6u + static_cast<size_t>( ligSetCount ) * 2u > otEnd ) {
			return;
		}
		std::vector<uint16_t> firstGlyphs;
		parseCoverageGlyphs( subOff + covRel, otEnd, firstGlyphs );
		const size_t nSets = std::min<size_t>( ligSetCount, firstGlyphs.size() );
		for ( size_t s = 0u; s < nSets; ++s ) {
			const uint16_t lsRel = ft_detail::readU16BE( data_, subOff + 6u + s * 2u );
			const size_t lsOff = subOff + lsRel;
			if ( lsOff + 2u > otEnd ) {
				continue;
			}
			const uint16_t ligCount = ft_detail::readU16BE( data_, lsOff );
			if ( lsOff + 2u + static_cast<size_t>( ligCount ) * 2u > otEnd ) {
				continue;
			}
			for ( uint16_t l = 0u; l < ligCount; ++l ) {
				const size_t lOff = lsOff + ft_detail::readU16BE( data_, lsOff + 2u + static_cast<size_t>( l ) * 2u );
				if ( lOff + 4u > otEnd ) {
					continue;
				}
				const uint16_t ligGlyph = ft_detail::readU16BE( data_, lOff );
				const uint16_t compCount = ft_detail::readU16BE( data_, lOff + 2u );
				if ( compCount < 2u || compCount > 4u || lOff + 4u + static_cast<size_t>( compCount - 1u ) * 2u > otEnd ) {
					continue;
				}
				LigatureRule rule{};
				rule.firstGlyph = firstGlyphs[s];
				rule.ligatureGlyph = ligGlyph;
				rule.componentCount = static_cast<uint8_t>( compCount );
				for ( uint16_t c = 0u; c + 1u < compCount; ++c ) {
					rule.restGlyphs[c] = ft_detail::readU16BE( data_, lOff + 4u + static_cast<size_t>( c ) * 2u );
				}
				ligatures_.push_back( rule );
			}
		}
	}

	void parseGsub() {
		const TableRecord* t = findTable( ft_detail::makeTag( 'G', 'S', 'U', 'B' ) );
		if ( t == nullptr || t->length < 10u ) {
			return;
		}
		const size_t base = t->offset;
		const size_t end = base + t->length;
		std::vector<uint16_t> ligaLookups;
		collectFeatureLookups( base, end, ft_detail::makeTag( 'l', 'i', 'g', 'a' ), ligaLookups );
		if ( ligaLookups.empty() ) {
			return;
		}
		const size_t lkList = base + ft_detail::readU16BE( data_, base + 8u );
		if ( lkList + 2u > end ) {
			return;
		}
		const uint16_t lkCount = ft_detail::readU16BE( data_, lkList );
		for ( uint16_t lkIdx : ligaLookups ) {
			if ( lkIdx >= lkCount ) {
				continue;
			}
			const size_t lkOff = lkList + ft_detail::readU16BE( data_, lkList + 2u + static_cast<size_t>( lkIdx ) * 2u );
			if ( lkOff + 6u > end ) {
				continue;
			}
			const uint16_t lkType = ft_detail::readU16BE( data_, lkOff );
			const uint16_t subCount = ft_detail::readU16BE( data_, lkOff + 4u );
			if ( lkOff + 6u + static_cast<size_t>( subCount ) * 2u > end ) {
				continue;
			}
			for ( uint16_t s = 0u; s < subCount; ++s ) {
				const size_t subOff = lkOff + ft_detail::readU16BE( data_, lkOff + 6u + static_cast<size_t>( s ) * 2u );
				if ( lkType == 4u ) {
					parseGsubLigatureSubtable( subOff, end );
				} else if ( lkType == 7u && subOff + 8u <= end ) {
					const uint16_t extType = ft_detail::readU16BE( data_, subOff + 2u );
					const uint32_t extOff = ft_detail::readU32BE( data_, subOff + 4u );
					if ( extType == 4u && subOff + extOff < end ) {
						parseGsubLigatureSubtable( subOff + extOff, end );
					}
				}
			}
		}

		// Sort by (firstGlyph ASC, componentCount DESC) so ffi/ffl match before fi/fl!
		std::sort( ligatures_.begin(), ligatures_.end(),
				   []( const LigatureRule& a, const LigatureRule& b ) noexcept {
					   if ( a.firstGlyph != b.firstGlyph ) {
						   return a.firstGlyph < b.firstGlyph;
					   }
					   return a.componentCount > b.componentCount;
				   } );
	}

	void addUnicodeLigatureFallbacksIfMissing() {
		const uint16_t gf = codepointToGlyph( U'f' );
		const uint16_t gi = codepointToGlyph( U'i' );
		const uint16_t gl = codepointToGlyph( U'l' );
		if ( gf == 0u || gi == 0u || gl == 0u ) {
			return;
		}
		auto hasRule = [&]( uint16_t first, uint8_t count, std::array<uint16_t, 3> rest ) noexcept {
			for ( const LigatureRule& r : ligatures_ ) {
				if ( r.firstGlyph == first && r.componentCount == count && r.restGlyphs == rest ) {
					return true;
				}
			}
			return false;
		};
		auto tryAdd = [&]( char32_t ligCp, uint8_t count, std::array<uint16_t, 3> rest ) {
			const uint16_t ligG = codepointToGlyph( ligCp );
			if ( ligG != 0u && !hasRule( gf, count, rest ) ) {
				ligatures_.push_back( LigatureRule{ gf, ligG, count, rest } );
			}
		};
		tryAdd( 0xFB03u, 3u, { gf, gi, 0u } ); // ffi
		tryAdd( 0xFB04u, 3u, { gf, gl, 0u } ); // ffl
		tryAdd( 0xFB01u, 2u, { gi, 0u, 0u } ); // fi
		tryAdd( 0xFB02u, 2u, { gl, 0u, 0u } ); // fl

		std::sort( ligatures_.begin(), ligatures_.end(),
				   []( const LigatureRule& a, const LigatureRule& b ) noexcept {
					   if ( a.firstGlyph != b.firstGlyph ) {
						   return a.firstGlyph < b.firstGlyph;
					   }
					   return a.componentCount > b.componentCount;
				   } );
	}

	[[nodiscard]] bool extractGlyfRecursive( uint16_t glyphId, uint32_t depth, float m00, float m01, float m10,
											 float m11, float tx, float ty, GlyphOutline& out,
											 std::vector<RawPoint>& outPoints, uint32_t& contourCursor ) const {
		if ( depth > 16u || glyphId >= metrics_.numGlyphs ) {
			return false;
		}
		uint32_t off0 = 0u;
		uint32_t off1 = 0u;
		if ( metrics_.indexToLocFormat == 0 ) {
			off0 = static_cast<uint32_t>( ft_detail::readU16BE( data_, locaOff_ + static_cast<size_t>( glyphId ) * 2u ) ) * 2u;
			off1 = static_cast<uint32_t>(
					   ft_detail::readU16BE( data_, locaOff_ + static_cast<size_t>( glyphId + 1u ) * 2u ) ) *
				   2u;
		} else {
			off0 = ft_detail::readU32BE( data_, locaOff_ + static_cast<size_t>( glyphId ) * 4u );
			off1 = ft_detail::readU32BE( data_, locaOff_ + static_cast<size_t>( glyphId + 1u ) * 4u );
		}
		if ( off0 == off1 ) {
			return true; // Whitespace / empty glyph
		}
		if ( off0 > off1 || off1 > glyfLen_ || ( off1 - off0 ) < 10u ) {
			return false;
		}

		const size_t gOff = static_cast<size_t>( glyfOff_ ) + off0;
		const size_t gEnd = static_cast<size_t>( glyfOff_ ) + off1;
		const int16_t numContours = ft_detail::readI16BE( data_, gOff );

		if ( depth == 0u ) {
			out.xMin = ft_detail::readI16BE( data_, gOff + 2u );
			out.yMin = ft_detail::readI16BE( data_, gOff + 4u );
			out.xMax = ft_detail::readI16BE( data_, gOff + 6u );
			out.yMax = ft_detail::readI16BE( data_, gOff + 8u );
		}

		if ( numContours >= 0 ) {
			if ( numContours == 0 ) {
				return true;
			}
			const size_t endPtsPos = gOff + 10u;
			if ( endPtsPos + static_cast<size_t>( numContours ) * 2u + 2u > gEnd ) {
				return false;
			}
			std::vector<uint16_t> endPts( static_cast<size_t>( numContours ) );
			for ( int16_t c = 0; c < numContours; ++c ) {
				endPts[static_cast<size_t>( c )] =
					ft_detail::readU16BE( data_, endPtsPos + static_cast<size_t>( c ) * 2u );
			}
			const uint32_t totalPts = static_cast<uint32_t>( endPts.back() ) + 1u;
			const size_t instrLenPos = endPtsPos + static_cast<size_t>( numContours ) * 2u;
			const uint16_t instrLen = ft_detail::readU16BE( data_, instrLenPos );
			size_t p = instrLenPos + 2u + instrLen;
			if ( p > gEnd ) {
				return false;
			}

			std::vector<uint8_t> flags;
			flags.reserve( totalPts );
			while ( flags.size() < totalPts && p < gEnd ) {
				const uint8_t f = data_[p++];
				flags.push_back( f );
				if ( ( f & 0x08u ) != 0u ) {
					if ( p >= gEnd ) {
						return false;
					}
					const uint8_t rep = data_[p++];
					for ( uint8_t r = 0u; r < rep && flags.size() < totalPts; ++r ) {
						flags.push_back( f );
					}
				}
			}
			if ( flags.size() != totalPts ) {
				return false;
			}

			std::vector<int32_t> xs( totalPts, 0 );
			int32_t curX = 0;
			for ( uint32_t i = 0u; i < totalPts; ++i ) {
				const uint8_t f = flags[i];
				if ( ( f & 0x02u ) != 0u ) {
					if ( p >= gEnd ) {
						return false;
					}
					const int32_t dx = static_cast<int32_t>( data_[p++] );
					curX += ( ( f & 0x10u ) != 0u ) ? dx : -dx;
				} else if ( ( f & 0x10u ) == 0u ) {
					if ( p + 2u > gEnd ) {
						return false;
					}
					curX += ft_detail::readI16BE( data_, p );
					p += 2u;
				}
				xs[i] = curX;
			}

			std::vector<int32_t> ys( totalPts, 0 );
			int32_t curY = 0;
			for ( uint32_t i = 0u; i < totalPts; ++i ) {
				const uint8_t f = flags[i];
				if ( ( f & 0x04u ) != 0u ) {
					if ( p >= gEnd ) {
						return false;
					}
					const int32_t dy = static_cast<int32_t>( data_[p++] );
					curY += ( ( f & 0x20u ) != 0u ) ? dy : -dy;
				} else if ( ( f & 0x20u ) == 0u ) {
					if ( p + 2u > gEnd ) {
						return false;
					}
					curY += ft_detail::readI16BE( data_, p );
					p += 2u;
				}
				ys[i] = curY;
			}

			const size_t ptBase = outPoints.size();
			outPoints.reserve( ptBase + totalPts );
			for ( uint32_t i = 0u; i < totalPts; ++i ) {
				const float rx = static_cast<float>( xs[i] );
				const float ry = static_cast<float>( ys[i] );
				// OpenType 2x2 transform: x' = m00*x + m10*y + tx, y' = m01*x + m11*y + ty
				const float px = m00 * rx + m10 * ry + tx;
				const float py = m01 * rx + m11 * ry + ty;
				outPoints.push_back( RawPoint{ px, py, ( flags[i] & 0x01u ) != 0u } );
			}

			const bool mirrored = ( m00 * m11 - m01 * m10 ) < 0.0f;
			uint32_t startPt = 0u;
			for ( int16_t c = 0; c < numContours; ++c ) {
				const uint32_t endPt = endPts[static_cast<size_t>( c )];
				if ( endPt < startPt || endPt >= totalPts ) {
					return false;
				}
				const size_t segStartIdx = out.segments.size();
				buildTrueTypeContourSegments( std::span<const RawPoint>( outPoints.data() + ptBase + startPt,
																		 endPt - startPt + 1u ),
											  contourCursor, out.segments );
				if ( mirrored && out.segments.size() > segStartIdx ) {
					std::reverse( out.segments.begin() + static_cast<ptrdiff_t>( segStartIdx ),
								  out.segments.end() );
					for ( size_t si = segStartIdx; si < out.segments.size(); ++si ) {
						ft_detail::reverseSegmentInPlace( out.segments[si] );
					}
				}
				if ( out.segments.size() > segStartIdx ) {
					++contourCursor;
					++out.contourCount;
				}
				startPt = endPt + 1u;
			}
			return true;
		}

		// Composite / Compound Glyph (numberOfContours < 0)
		if ( depth == 0u ) {
			out.isComposite = true;
		}
		size_t pos = gOff + 10u;
		uint16_t compFlags = 0u;
		do {
			if ( pos + 4u > gEnd ) {
				return false;
			}
			compFlags = ft_detail::readU16BE( data_, pos );
			const uint16_t compGlyph = ft_detail::readU16BE( data_, pos + 2u );
			pos += 4u;

			int32_t arg1 = 0;
			int32_t arg2 = 0;
			const bool argsAreWords = ( compFlags & 0x0001u ) != 0u;
			const bool argsAreXY = ( compFlags & 0x0002u ) != 0u;
			if ( argsAreWords ) {
				if ( pos + 4u > gEnd ) {
					return false;
				}
				if ( argsAreXY ) {
					arg1 = ft_detail::readI16BE( data_, pos );
					arg2 = ft_detail::readI16BE( data_, pos + 2u );
				} else {
					arg1 = static_cast<int32_t>( ft_detail::readU16BE( data_, pos ) );
					arg2 = static_cast<int32_t>( ft_detail::readU16BE( data_, pos + 2u ) );
				}
				pos += 4u;
			} else {
				if ( pos + 2u > gEnd ) {
					return false;
				}
				if ( argsAreXY ) {
					arg1 = static_cast<int8_t>( data_[pos] );
					arg2 = static_cast<int8_t>( data_[pos + 1u] );
				} else {
					arg1 = static_cast<uint8_t>( data_[pos] );
					arg2 = static_cast<uint8_t>( data_[pos + 1u] );
				}
				pos += 2u;
			}

			float c00 = 1.0f;
			float c01 = 0.0f;
			float c10 = 0.0f;
			float c11 = 1.0f;
			if ( ( compFlags & 0x0008u ) != 0u ) { // WE_HAVE_A_SCALE
				if ( pos + 2u > gEnd ) {
					return false;
				}
				c00 = c11 = ft_detail::readF2Dot14( data_, pos );
				pos += 2u;
			} else if ( ( compFlags & 0x0040u ) != 0u ) { // WE_HAVE_AN_X_AND_Y_SCALE
				if ( pos + 4u > gEnd ) {
					return false;
				}
				c00 = ft_detail::readF2Dot14( data_, pos );
				c11 = ft_detail::readF2Dot14( data_, pos + 2u );
				pos += 4u;
			} else if ( ( compFlags & 0x0080u ) != 0u ) { // WE_HAVE_A_TWO_BY_TWO
				if ( pos + 8u > gEnd ) {
					return false;
				}
				c00 = ft_detail::readF2Dot14( data_, pos );
				c01 = ft_detail::readF2Dot14( data_, pos + 2u );
				c10 = ft_detail::readF2Dot14( data_, pos + 4u );
				c11 = ft_detail::readF2Dot14( data_, pos + 6u );
				pos += 8u;
			}

			float dx = 0.0f;
			float dy = 0.0f;
			if ( argsAreXY ) {
				dx = static_cast<float>( arg1 );
				dy = static_cast<float>( arg2 );
				if ( ( compFlags & 0x0800u ) != 0u ) { // SCALED_COMPONENT_OFFSET
					const float sdx = c00 * dx + c10 * dy;
					const float sdy = c01 * dx + c11 * dy;
					dx = sdx;
					dy = sdy;
				}
			}

			// Compose parent affine (M, t) with component affine (C, d):
			// x'' = m00*(c00*x + c10*y + dx) + m10*(c01*x + c11*y + dy) + tx
			const float n00 = m00 * c00 + m10 * c01;
			const float n10 = m00 * c10 + m10 * c11;
			const float n01 = m01 * c00 + m11 * c01;
			const float n11 = m01 * c10 + m11 * c11;
			const float ntx = m00 * dx + m10 * dy + tx;
			const float nty = m01 * dx + m11 * dy + ty;

			const size_t segBase = out.segments.size();
			const size_t ptBase = outPoints.size();
			if ( !extractGlyfRecursive( compGlyph, depth + 1u, n00, n01, n10, n11, ntx, nty, out, outPoints,
										contourCursor ) ) {
				return false;
			}
			++out.componentCount;

			// Matched-point alignment when !ARGS_ARE_XY_VALUES: shift component so compPt[arg2] == parentPt[arg1]
			if ( !argsAreXY && arg1 >= 0 && arg2 >= 0 ) {
				const size_t parentIdx = static_cast<size_t>( arg1 );
				const size_t compIdx = ptBase + static_cast<size_t>( arg2 );
				if ( parentIdx < ptBase && compIdx < outPoints.size() ) {
					const simd_float2 delta{
						outPoints[parentIdx].x - outPoints[compIdx].x,
						outPoints[parentIdx].y - outPoints[compIdx].y,
					};
					for ( size_t pi = ptBase; pi < outPoints.size(); ++pi ) {
						outPoints[pi].x += delta.x;
						outPoints[pi].y += delta.y;
					}
					for ( size_t si = segBase; si < out.segments.size(); ++si ) {
						out.segments[si].p0 += delta;
						out.segments[si].p1 += delta;
						if ( out.segments[si].kind >= kFtSegmentQuadratic ) {
							out.segments[si].p2 += delta;
						}
						if ( out.segments[si].kind == kFtSegmentCubic ) {
							out.segments[si].p3 += delta;
						}
					}
				}
			}
		} while ( ( compFlags & 0x0020u ) != 0u ); // MORE_COMPONENTS

		return true;
	}

	static void buildTrueTypeContourSegments( std::span<const RawPoint> pts, uint32_t contourIdx,
											  std::vector<FtCurveSegment>& out ) {
		const size_t n = pts.size();
		if ( n < 2u ) {
			return;
		}
		auto pt = [&]( size_t idx ) noexcept -> simd_float2 {
			const RawPoint& r = pts[idx % n];
			return simd_float2{ r.x, r.y };
		};
		auto emitLine = [&]( simd_float2 a, simd_float2 b ) {
			const simd_float2 d = b - a;
			if ( d.x * d.x + d.y * d.y <= 1e-8f ) {
				return;
			}
			FtCurveSegment seg{};
			seg.p0 = a;
			seg.p1 = b;
			seg.kind = kFtSegmentLinear;
			seg.colorMask = kFtEdgeColorWhite;
			seg.contourIndex = contourIdx;
			out.push_back( seg );
		};
		auto emitQuad = [&]( simd_float2 a, simd_float2 c, simd_float2 b ) {
			const simd_float2 d1 = c - a;
			const simd_float2 d2 = b - c;
			if ( ( d1.x * d1.x + d1.y * d1.y <= 1e-8f ) && ( d2.x * d2.x + d2.y * d2.y <= 1e-8f ) ) {
				return;
			}
			FtCurveSegment seg{};
			seg.p0 = a;
			seg.p1 = c;
			seg.p2 = b;
			seg.kind = kFtSegmentQuadratic;
			seg.colorMask = kFtEdgeColorWhite;
			seg.contourIndex = contourIdx;
			out.push_back( seg );
		};

		// Find first on-curve point.
		size_t firstOn = n;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( pts[i].onCurve ) {
				firstOn = i;
				break;
			}
		}

		if ( firstOn == n ) {
			// All points off-curve: implied on-curve midpoints between every consecutive pair.
			simd_float2 cur = 0.5f * ( pt( n - 1u ) + pt( 0u ) );
			for ( size_t i = 0u; i < n; ++i ) {
				const simd_float2 ctrl = pt( i );
				const simd_float2 nextMid = 0.5f * ( ctrl + pt( i + 1u ) );
				emitQuad( cur, ctrl, nextMid );
				cur = nextMid;
			}
			return;
		}

		simd_float2 cur = pt( firstOn );
		size_t step = 1u;
		while ( step <= n ) {
			const size_t idx = ( firstOn + step ) % n;
			if ( pts[idx].onCurve ) {
				const simd_float2 dst = pt( idx );
				emitLine( cur, dst );
				cur = dst;
				++step;
			} else {
				const simd_float2 ctrl = pt( idx );
				const size_t nextIdx = ( firstOn + step + 1u ) % n;
				if ( pts[nextIdx].onCurve ) {
					const simd_float2 dst = pt( nextIdx );
					emitQuad( cur, ctrl, dst );
					cur = dst;
					step += 2u;
				} else {
					const simd_float2 impliedMid = 0.5f * ( ctrl + pt( nextIdx ) );
					emitQuad( cur, ctrl, impliedMid );
					cur = impliedMid;
					++step;
				}
			}
		}
	}

	static void recomputeOutlineBounds( GlyphOutline& out ) noexcept {
		if ( out.segments.empty() ) {
			return;
		}
		float minX = 1e30f;
		float minY = 1e30f;
		float maxX = -1e30f;
		float maxY = -1e30f;
		auto expand = [&]( simd_float2 p ) noexcept {
			minX = std::min( minX, p.x );
			minY = std::min( minY, p.y );
			maxX = std::max( maxX, p.x );
			maxY = std::max( maxY, p.y );
		};
		for ( const FtCurveSegment& seg : out.segments ) {
			expand( seg.p0 );
			expand( seg.p1 );
			if ( seg.kind >= kFtSegmentQuadratic ) {
				expand( seg.p2 );
			}
			if ( seg.kind == kFtSegmentCubic ) {
				expand( seg.p3 );
			}
		}
		out.xMin = static_cast<int16_t>( std::floor( minX ) );
		out.yMin = static_cast<int16_t>( std::floor( minY ) );
		out.xMax = static_cast<int16_t>( std::ceil( maxX ) );
		out.yMax = static_cast<int16_t>( std::ceil( maxY ) );
	}

	std::vector<uint8_t> data_{};
	std::string sourcePath_{};
	bool valid_ = false;
	bool enableCoreText_ = true;
	uint32_t ttcFaceCount_ = 1u;
	uint32_t faceIndex_ = 0u;
	FontMetrics metrics_{};
	std::vector<TableRecord> tables_{};
	std::vector<KernPair> kernPairs_{};
	std::vector<KernPair> gposPairs_{};
	std::vector<GposClassSubtable> gposClassSubtables_{};
	std::vector<LigatureRule> ligatures_{};
	uint32_t cmapFormat12Off_ = 0u;
	uint32_t cmapFormat4Off_ = 0u;
	uint32_t cmapFormat6Off_ = 0u;
	uint32_t cmapFormat0Off_ = 0u;
	uint32_t hmtxOff_ = 0u;
	uint32_t locaOff_ = 0u;
	uint32_t locaLen_ = 0u;
	uint32_t glyfOff_ = 0u;
	uint32_t glyfLen_ = 0u;
#if defined( __APPLE__ )
	mutable ft_detail::CoreTextDynamicRuntime::CTFontRef ctFont_ = nullptr;
#endif
};

// ============================================================================
// 6. Real Minimal SFNT TrueType Builder (Fallback ONLY if NO disk font exists)
//    Produces a valid big-endian SFNT TrueType file with real glyf contours
//    (parsed by SfntFontFace itself — never 8-box rectangles!).
// ============================================================================
namespace ft_detail {

inline void appendU16BE( std::vector<uint8_t>& b, uint16_t v ) {
	b.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( v & 0xFFu ) );
}
inline void appendI16BE( std::vector<uint8_t>& b, int16_t v ) {
	appendU16BE( b, static_cast<uint16_t>( v ) );
}
inline void appendU32BE( std::vector<uint8_t>& b, uint32_t v ) {
	b.push_back( static_cast<uint8_t>( ( v >> 24u ) & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( ( v >> 16u ) & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( ( v >> 8u ) & 0xFFu ) );
	b.push_back( static_cast<uint8_t>( v & 0xFFu ) );
}

[[nodiscard]] inline std::vector<uint8_t> buildMinimalTrueTypeFallbackBytes() {
	// Valid SFNT TrueType font with real closed polygonal/quadratic TrueType glyphs
	// for .notdef + ASCII 32..126, unitsPerEm = 1000, valid head/hhea/maxp/cmap/hmtx/loca/glyf.
	constexpr uint16_t kNumGlyphs = 96u; // 0 = .notdef, 1..95 = ASCII 32..126
	constexpr uint16_t kUpem = 1000u;

	struct SimpleGlyph {
		std::vector<std::vector<std::pair<int16_t, int16_t>>> contours; // CW outer, CCW hole
		uint16_t advance = 600u;
	};
	std::vector<SimpleGlyph> glyphs( kNumGlyphs );

	auto addRectCW = []( SimpleGlyph& g, int16_t x0, int16_t y0, int16_t x1, int16_t y1 ) {
		g.contours.push_back( { { x0, y0 }, { x0, y1 }, { x1, y1 }, { x1, y0 } } );
	};
	auto addRectCCW = []( SimpleGlyph& g, int16_t x0, int16_t y0, int16_t x1, int16_t y1 ) {
		g.contours.push_back( { { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } } );
	};

	// .notdef hollow frame
	addRectCW( glyphs[0], 80, 0, 520, 700 );
	addRectCCW( glyphs[0], 150, 70, 450, 630 );
	glyphs[0].advance = 600u;

	// Space (glyph 1 = ASCII 32)
	glyphs[1].advance = 320u;

	// Distinct real vector contours for uppercase/lowercase/digits/punctuation
	for ( uint16_t idx = 2u; idx < kNumGlyphs; ++idx ) {
		const char ch = static_cast<char>( 31u + idx );
		SimpleGlyph& g = glyphs[idx];
		g.advance = 600u;
		if ( ch == '.' ) {
			addRectCW( g, 140, 0, 260, 120 );
			g.advance = 380u;
		} else if ( ch == '-' ) {
			addRectCW( g, 80, 290, 420, 390 );
			g.advance = 500u;
		} else if ( ch == 'I' || ch == 'l' || ch == '1' ) {
			addRectCW( g, 160, 0, 270, 720 );
			g.advance = 430u;
		} else if ( ch == 'O' || ch == '0' || ch == 'o' ) {
			const int16_t top = ( ch == 'o' ) ? 520 : 720;
			addRectCW( g, 70, 0, 530, top );
			addRectCCW( g, 170, 100, 430, static_cast<int16_t>( top - 100 ) );
		} else if ( ch == 'A' || ch == 'a' ) {
			// True diagonal triangle outer + triangular counter hole!
			g.contours.push_back( { { 60, 0 }, { 260, 720 }, { 340, 720 }, { 540, 0 }, { 430, 0 },
									{ 380, 190 }, { 220, 190 }, { 170, 0 } } );
			g.contours.push_back( { { 248, 280 }, { 352, 280 }, { 300, 510 } } );
		} else {
			// Crisp proportional stem + top/bottom bar fallback glyph
			addRectCW( g, 80, 0, 190, 720 );
			addRectCW( g, 190, 610, 500, 720 );
			addRectCW( g, 190, 310, 440, 410 );
			if ( ( idx & 1u ) == 0u ) {
				addRectCW( g, 190, 0, 500, 110 );
			}
		}
	}

	// Encode glyf + loca (32-bit long offsets)
	std::vector<uint8_t> glyf;
	std::vector<uint8_t> loca;
	for ( uint16_t i = 0u; i < kNumGlyphs; ++i ) {
		appendU32BE( loca, static_cast<uint32_t>( glyf.size() ) );
		const SimpleGlyph& g = glyphs[i];
		if ( g.contours.empty() ) {
			continue;
		}
		int16_t xMin = 32767, yMin = 32767, xMax = -32768, yMax = -32768;
		uint16_t totalPts = 0u;
		for ( const auto& c : g.contours ) {
			totalPts = static_cast<uint16_t>( totalPts + c.size() );
			for ( const auto& pt : c ) {
				xMin = std::min( xMin, pt.first );
				yMin = std::min( yMin, pt.second );
				xMax = std::max( xMax, pt.first );
				yMax = std::max( yMax, pt.second );
			}
		}
		appendI16BE( glyf, static_cast<int16_t>( g.contours.size() ) );
		appendI16BE( glyf, xMin );
		appendI16BE( glyf, yMin );
		appendI16BE( glyf, xMax );
		appendI16BE( glyf, yMax );
		uint16_t running = 0u;
		for ( const auto& c : g.contours ) {
			running = static_cast<uint16_t>( running + c.size() );
			appendU16BE( glyf, static_cast<uint16_t>( running - 1u ) );
		}
		appendU16BE( glyf, 0u ); // instructionLength = 0
		for ( uint16_t p = 0u; p < totalPts; ++p ) {
			glyf.push_back( 0x01u ); // on-curve, 16-bit signed delta x & y
		}
		int16_t prevX = 0;
		for ( const auto& c : g.contours ) {
			for ( const auto& pt : c ) {
				appendI16BE( glyf, static_cast<int16_t>( pt.first - prevX ) );
				prevX = pt.first;
			}
		}
		int16_t prevY = 0;
		for ( const auto& c : g.contours ) {
			for ( const auto& pt : c ) {
				appendI16BE( glyf, static_cast<int16_t>( pt.second - prevY ) );
				prevY = pt.second;
			}
		}
		while ( ( glyf.size() & 3u ) != 0u ) {
			glyf.push_back( 0u );
		}
	}
	appendU32BE( loca, static_cast<uint32_t>( glyf.size() ) );

	// Encode head (54 bytes)
	std::vector<uint8_t> head( 54u, 0u );
	auto writeU16At = []( std::vector<uint8_t>& buf, size_t off, uint16_t v ) {
		buf[off] = static_cast<uint8_t>( v >> 8u );
		buf[off + 1u] = static_cast<uint8_t>( v & 0xFFu );
	};
	auto writeU32At = []( std::vector<uint8_t>& buf, size_t off, uint32_t v ) {
		buf[off] = static_cast<uint8_t>( v >> 24u );
		buf[off + 1u] = static_cast<uint8_t>( ( v >> 16u ) & 0xFFu );
		buf[off + 2u] = static_cast<uint8_t>( ( v >> 8u ) & 0xFFu );
		buf[off + 3u] = static_cast<uint8_t>( v & 0xFFu );
	};
	writeU32At( head, 0u, 0x00010000u );
	writeU32At( head, 4u, 0x00010000u );
	writeU32At( head, 12u, 0x5F0F3CF5u );
	writeU16At( head, 18u, kUpem );
	writeU16At( head, 36u, 0u );
	writeU16At( head, 38u, static_cast<uint16_t>( int16_t( -200 ) ) );
	writeU16At( head, 40u, 600u );
	writeU16At( head, 42u, 800u );
	writeU16At( head, 50u, 1u ); // indexToLocFormat = 1 (32-bit)

	// Encode hhea (36 bytes)
	std::vector<uint8_t> hhea( 36u, 0u );
	writeU32At( hhea, 0u, 0x00010000u );
	writeU16At( hhea, 4u, 800u );
	writeU16At( hhea, 6u, static_cast<uint16_t>( int16_t( -200 ) ) );
	writeU16At( hhea, 8u, 100u );
	writeU16At( hhea, 10u, 600u );
	writeU16At( hhea, 34u, kNumGlyphs );

	// Encode maxp (32 bytes)
	std::vector<uint8_t> maxp( 32u, 0u );
	writeU32At( maxp, 0u, 0x00010000u );
	writeU16At( maxp, 4u, kNumGlyphs );

	// Encode hmtx
	std::vector<uint8_t> hmtx;
	for ( uint16_t i = 0u; i < kNumGlyphs; ++i ) {
		appendU16BE( hmtx, glyphs[i].advance );
		appendI16BE( hmtx, 60 );
	}

	// Encode cmap (Format 4: 2 segments -> ASCII 32..126 mapped to glyph 1..95 + terminator 0xFFFF)
	std::vector<uint8_t> cmap;
	appendU16BE( cmap, 0u );  // version
	appendU16BE( cmap, 1u );  // numTables
	appendU16BE( cmap, 3u );  // platformID Windows
	appendU16BE( cmap, 1u );  // encodingID Unicode BMP
	appendU32BE( cmap, 12u ); // subtable offset
	appendU16BE( cmap, 4u );  // format 4
	appendU16BE( cmap, 32u ); // length
	appendU16BE( cmap, 0u );  // language
	appendU16BE( cmap, 4u );  // segCountX2 (2 segments)
	appendU16BE( cmap, 4u );  // searchRange
	appendU16BE( cmap, 1u );  // entrySelector
	appendU16BE( cmap, 0u );  // rangeShift
	appendU16BE( cmap, 126u );
	appendU16BE( cmap, 0xFFFFu );
	appendU16BE( cmap, 0u ); // reservedPad
	appendU16BE( cmap, 32u );
	appendU16BE( cmap, 0xFFFFu );
	appendI16BE( cmap, static_cast<int16_t>( -31 ) ); // 32 + (-31) = glyph 1
	appendI16BE( cmap, 1 );							  // 0xFFFF + 1 = 0
	appendU16BE( cmap, 0u );
	appendU16BE( cmap, 0u );

	// Assemble sorted SFNT table directory
	struct RawTbl {
		uint32_t tag;
		std::vector<uint8_t> bytes;
	};
	std::vector<RawTbl> tbls = {
		{ makeTag( 'c', 'm', 'a', 'p' ), std::move( cmap ) },
		{ makeTag( 'g', 'l', 'y', 'f' ), std::move( glyf ) },
		{ makeTag( 'h', 'e', 'a', 'd' ), std::move( head ) },
		{ makeTag( 'h', 'h', 'e', 'a' ), std::move( hhea ) },
		{ makeTag( 'h', 'm', 't', 'x' ), std::move( hmtx ) },
		{ makeTag( 'l', 'o', 'c', 'a' ), std::move( loca ) },
		{ makeTag( 'm', 'a', 'x', 'p' ), std::move( maxp ) },
	};

	const uint16_t nTbl = static_cast<uint16_t>( tbls.size() );
	std::vector<uint8_t> sfnt;
	appendU32BE( sfnt, 0x00010000u );
	appendU16BE( sfnt, nTbl );
	appendU16BE( sfnt, 64u );
	appendU16BE( sfnt, 2u );
	appendU16BE( sfnt, static_cast<uint16_t>( nTbl * 16u - 64u ) );

	uint32_t dataOff = 12u + static_cast<uint32_t>( nTbl ) * 16u;
	uint32_t headOff = 0u;
	for ( const RawTbl& t : tbls ) {
		const uint32_t len = static_cast<uint32_t>( t.bytes.size() );
		const uint32_t csum = computeSfntTableChecksum( t.bytes, 0u, len, t.tag == makeTag( 'h', 'e', 'a', 'd' ) );
		if ( t.tag == makeTag( 'h', 'e', 'a', 'd' ) ) {
			headOff = dataOff;
		}
		appendU32BE( sfnt, t.tag );
		appendU32BE( sfnt, csum );
		appendU32BE( sfnt, dataOff );
		appendU32BE( sfnt, len );
		dataOff += ( len + 3u ) & ~3u;
	}
	for ( const RawTbl& t : tbls ) {
		sfnt.insert( sfnt.end(), t.bytes.begin(), t.bytes.end() );
		while ( ( sfnt.size() & 3u ) != 0u ) {
			sfnt.push_back( 0u );
		}
	}
	const uint32_t wholeSum = computeSfntTableChecksum( sfnt, 0u, static_cast<uint32_t>( sfnt.size() ), false );
	const uint32_t adj = 0xB1B0AFBAu - wholeSum;
	writeU32At( sfnt, static_cast<size_t>( headOff ) + 8u, adj );
	return sfnt;
}

} // namespace ft_detail

// Helper: loads an explicitly configured font path (returning typed FontError on missing/corrupt file —
// NEVER silently substituting placeholder glyphs!), or probes system fallback paths ONLY when defaultFontPath is empty.
[[nodiscard]] inline FontResult<engine::fx::Unit>
loadConfiguredOrSystemFontResult( SfntFontFace& face, const FontAndTextEngineConfig& cfg,
								  bool strictChecksums = false ) {
	if ( !cfg.defaultFontPath.empty() ) {
		return face.loadFromFileResult( cfg.defaultFontPath, 0u, cfg.enableCoreTextFallback, strictChecksums );
	}
	for ( const std::string& fb : cfg.fallbackFontPaths ) {
		std::error_code ec{};
		if ( !fb.empty() && std::filesystem::is_regular_file( fb, ec ) ) {
			auto res = face.loadFromFileResult( fb, 0u, cfg.enableCoreTextFallback, strictChecksums );
			if ( res ) {
				return res;
			}
		}
	}
	// Guaranteed real binary SFNT TrueType fallback ONLY when no explicit path was configured and no disk font exists.
	return face.loadFromMemoryResult( ft_detail::buildMinimalTrueTypeFallbackBytes(), 0u, false, false,
									  "<embedded-sfnt-fallback>" );
}

[[nodiscard]] inline bool loadConfiguredOrSystemFont( SfntFontFace& face, const FontAndTextEngineConfig& cfg,
													  std::string* errorOut = nullptr ) {
	auto res = loadConfiguredOrSystemFontResult( face, cfg, false );
	if ( !res ) {
		if ( errorOut != nullptr ) {
			*errorOut = res.error().message;
		}
		return false;
	}
	return true;
}

#if defined( __APPLE__ )
// Optional Apple CoreText / CoreGraphics path: extracts exact vector contours (including
// CFF .otf curves and system font fallback via CTFontCreateForString) without requiring
// compile-time framework linking.
[[nodiscard]] inline bool extractCoreTextSystemFontOutline( std::string_view fontName, char32_t cp,
															GlyphOutline& outOutline, float& outAdvanceEm,
															uint16_t unitsPerEm = 1000u ) {
	outOutline = GlyphOutline{};
	outAdvanceEm = 0.0f;
	const auto& rt = ft_detail::CoreTextDynamicRuntime::instance();
	if ( !rt.available() ) {
		return false;
	}
	const double em = static_cast<double>( std::max<uint16_t>( 16u, unitsPerEm ) );
	auto baseFont = rt.createFontByName( fontName, em );
	if ( baseFont == nullptr ) {
		return false;
	}
	auto activeFont = baseFont;
	uint16_t gid = rt.codepointToGlyph( baseFont, cp );
	if ( gid == 0u ) {
		auto fbFont = rt.createFallbackForCodepoint( baseFont, cp );
		if ( fbFont != nullptr ) {
			const uint16_t fbGid = rt.codepointToGlyph( fbFont, cp );
			if ( fbGid != 0u ) {
				activeFont = fbFont;
				gid = fbGid;
			} else {
				rt.release( fbFont );
			}
		}
	}
	bool ok = false;
	if ( gid != 0u ) {
		ok = rt.extractOutline( activeFont, gid, outOutline );
		if ( ok ) {
			if ( !outOutline.segments.empty() ) {
				ft_detail::normalizeOutlineOrientation( outOutline.segments );
			}
			outAdvanceEm = static_cast<float>( rt.advanceForGlyph( activeFont, gid ) / em );
		}
	}
	if ( activeFont != baseFont ) {
		rt.release( activeFont );
	}
	rt.release( baseFont );
	return ok;
}
#endif

// ============================================================================
// 7. Skyline Bin-Packing Persistent MSDF Glyph Atlas (CPU Reference + GPU Queue)
// ============================================================================
struct AtlasTileCopyOp {
	uint16_t srcX = 0u;
	uint16_t srcY = 0u;
	uint16_t dstX = 0u;
	uint16_t dstY = 0u;
	uint16_t width = 0u;
	uint16_t height = 0u;
};

struct AtlasGlyphEntry {
	uint64_t key = 0u;
	uint32_t fontId = 0u;
	uint16_t glyphId = 0u;
	uint16_t rasterMode = 0u;
	uint16_t atlasX = 0u;
	uint16_t atlasY = 0u;
	uint16_t gpuAtlasX = 0u;
	uint16_t gpuAtlasY = 0u;
	uint16_t tileW = 0u;
	uint16_t tileH = 0u;
	simd_float4 uvRect{ 0.0f, 0.0f, 0.0f, 0.0f };	   // u0, v0, u1, v1
	simd_float4 planeBounds{ 0.0f, 0.0f, 0.0f, 0.0f }; // leftEm, bottomEm, rightEm, topEm (Y-up from baseline)
	float advanceEm = 0.0f;
	float lsbEm = 0.0f;
	float pxRange = kFtDefaultMsdfPxRange;
	uint64_t lastUsedFrame = 0u;
	uint64_t uploadGeneration = 0u;
	AtlasTileState tileState = AtlasTileState::Empty;
	bool hasInk = false;
	bool hasGpuPixels = false;
};

class SkylineBinPacker {
public:
	struct Node {
		uint16_t x = 0u;
		uint16_t y = 0u;
		uint16_t width = 0u;
	};

	void reset( uint32_t width, uint32_t height ) {
		width_ = static_cast<uint16_t>( std::min<uint32_t>( width, 65535u ) );
		height_ = static_cast<uint16_t>( std::min<uint32_t>( height, 65535u ) );
		skyline_.clear();
		skyline_.reserve( 256u );
		skyline_.push_back( Node{ 0u, 0u, width_ } );
	}

	[[nodiscard]] bool allocate( uint16_t reqW, uint16_t reqH, uint16_t& outX, uint16_t& outY ) {
		if ( reqW == 0u || reqH == 0u || reqW > width_ || reqH > height_ ) {
			return false;
		}
		int bestIdx = -1;
		uint32_t bestY = UINT32_MAX;
		uint32_t bestW = UINT32_MAX;
		uint16_t bestX = 0u;

		for ( size_t i = 0u; i < skyline_.size(); ++i ) {
			uint16_t y = 0u;
			if ( !fitsAt( i, reqW, reqH, y ) ) {
				continue;
			}
			if ( y + reqH < bestY || ( y + reqH == bestY && skyline_[i].width < bestW ) ) {
				bestIdx = static_cast<int>( i );
				bestY = static_cast<uint32_t>( y ) + reqH;
				bestW = skyline_[i].width;
				bestX = skyline_[i].x;
			}
		}

		if ( bestIdx < 0 ) {
			return false;
		}

		outX = bestX;
		outY = static_cast<uint16_t>( bestY - reqH );
		insertSkylineLevel( static_cast<size_t>( bestIdx ), outX, outY, reqW, reqH );
		return true;
	}

private:
	[[nodiscard]] bool fitsAt( size_t idx, uint16_t w, uint16_t h, uint16_t& outY ) const noexcept {
		const uint16_t x = skyline_[idx].x;
		if ( static_cast<uint32_t>( x ) + w > width_ ) {
			return false;
		}
		int32_t widthLeft = static_cast<int32_t>( w );
		size_t i = idx;
		uint16_t y = skyline_[idx].y;
		while ( widthLeft > 0 ) {
			if ( i >= skyline_.size() ) {
				return false;
			}
			y = std::max( y, skyline_[i].y );
			if ( static_cast<uint32_t>( y ) + h > height_ ) {
				return false;
			}
			widthLeft -= static_cast<int32_t>( skyline_[i].width );
			++i;
		}
		outY = y;
		return true;
	}

	void insertSkylineLevel( size_t idx, uint16_t x, uint16_t y, uint16_t w, uint16_t h ) {
		const Node newNode{ x, static_cast<uint16_t>( y + h ), w };
		skyline_.insert( skyline_.begin() + static_cast<ptrdiff_t>( idx ), newNode );
		for ( size_t i = idx + 1u; i < skyline_.size(); ++i ) {
			const uint32_t prevRight =
				static_cast<uint32_t>( skyline_[i - 1u].x ) + static_cast<uint32_t>( skyline_[i - 1u].width );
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
		for ( size_t i = 0u; i + 1u < skyline_.size(); ++i ) {
			if ( skyline_[i].y == skyline_[i + 1u].y ) {
				skyline_[i].width = static_cast<uint16_t>( skyline_[i].width + skyline_[i + 1u].width );
				skyline_.erase( skyline_.begin() + static_cast<ptrdiff_t>( i + 1u ) );
				--i;
			}
		}
	}

	uint16_t width_ = 0u;
	uint16_t height_ = 0u;
	std::vector<Node> skyline_{};
};

class MsdfGlyphAtlas {
public:
	MsdfGlyphAtlas() { configure( FontAndTextEngineConfig{} ); }
	explicit MsdfGlyphAtlas( const FontAndTextEngineConfig& cfg ) { configure( cfg ); }

	void configure( const FontAndTextEngineConfig& cfg, bool allocateCpuPixels = true ) {
		cfg_ = cfg;
		width_ = std::max<uint32_t>( 64u, cfg.atlasWidthPx );
		height_ = std::max<uint32_t>( 64u, cfg.atlasHeightPx );
		glyphPx_ = std::clamp( cfg.msdfGlyphPx, 8u, std::min( width_, height_ ) );
		pxRange_ = std::max( 1.0f, cfg.msdfPxRange );
		paddingPx_ = static_cast<uint16_t>( std::min<uint32_t>( cfg.atlasPaddingPx, 64u ) );
		angleThresholdRad_ = cfg.msdfEdgeAngleThresholdRad;
		maxCachedGlyphs_ = cfg.maxCachedGlyphs;

		packer_.reset( width_, height_ );
		entries_.clear();
		entries_.reserve( std::max<uint32_t>( 64u, cfg.initialGlyphCacheCapacity ) );
		keyToIndex_.clear();
		pendingJobs_.clear();
		pendingJobKeys_.clear();
		pendingSegments_.clear();
		pendingRepackCopies_.clear();
		pendingRepackNeedsClear_ = false;
		encodedBatches_.clear();
		nextUploadGeneration_ = 0u;
		latestEncodedGeneration_ = 0u;
		latestCompletedGeneration_ = 0u;
		if ( allocateCpuPixels ) {
			cpuRgba8_.assign( static_cast<size_t>( width_ ) * height_ * 4u, 0u );
		} else {
			std::vector<uint8_t>{}.swap( cpuRgba8_ );
		}
		currentFrame_ = 1u;
		evictionCount_ = 0u;
		repackCount_ = 0u;
	}

	void beginFrame( uint64_t frameIndex ) noexcept { currentFrame_ = frameIndex; }

	// O(1), strictly zero-allocation MRU touch for an already-cached glyph.
	void touchGlyph( uint32_t fontId, uint16_t glyphId, uint32_t mode = kFtRasterModeMtsdf ) noexcept {
		const uint64_t k = makeKey( fontId, glyphId, static_cast<uint16_t>( mode ) );
		if ( const uint32_t* idx = keyToIndex_.findPtr( k ); idx != nullptr && *idx < entries_.size() ) {
			entries_[*idx].lastUsedFrame = currentFrame_;
		}
	}

	[[nodiscard]] static constexpr uint64_t makeKey( uint32_t fontId, uint16_t glyphId,
													 uint16_t mode ) noexcept {
		return ( static_cast<uint64_t>( fontId ) << 32u ) | ( static_cast<uint64_t>( mode ) << 16u ) |
			   static_cast<uint64_t>( glyphId );
	}

	// O(1), strictly zero-allocation lookup for cached glyphs.
	[[nodiscard]] const AtlasGlyphEntry* findGlyph( uint32_t fontId, uint16_t glyphId,
													uint32_t mode = kFtRasterModeMtsdf ) const noexcept {
		const uint64_t k = makeKey( fontId, glyphId, static_cast<uint16_t>( mode ) );
		const uint32_t* idx = keyToIndex_.findPtr( k );
		if ( idx == nullptr || *idx >= entries_.size() ) {
			return nullptr;
		}
		return &entries_[*idx];
	}

	// Acquires (or queues MSDF rasterization for) a glyph from a parsed SFNT face.
	[[nodiscard]] const AtlasGlyphEntry* ensureGlyph( const SfntFontFace& face, uint32_t fontId,
													  uint16_t glyphId,
													  uint32_t mode = kFtRasterModeMtsdf ) {
		const uint64_t k = makeKey( fontId, glyphId, static_cast<uint16_t>( mode ) );
		if ( const uint32_t* idx = keyToIndex_.findPtr( k ); idx != nullptr && *idx < entries_.size() ) {
			entries_[*idx].lastUsedFrame = currentFrame_;
			return &entries_[*idx];
		}

		GlyphOutline outline{};
		(void)face.extractGlyphOutline( glyphId, outline );
		return insertOutlineGlyph( face.metrics().unitsPerEm, face.horizontalMetrics( glyphId ), fontId,
								   glyphId, outline, mode );
	}

	// Inserts a custom analytical vector outline directly (used for custom shapes & sharp-corner verification).
	[[nodiscard]] const AtlasGlyphEntry* insertCustomOutline( uint32_t fontId, uint16_t glyphId,
															  uint16_t unitsPerEm,
															  GlyphHorizontalMetrics hm,
															  const GlyphOutline& rawOutline,
															  uint32_t mode = kFtRasterModeMtsdf ) {
		GlyphOutline copy = rawOutline;
		if ( !copy.segments.empty() ) {
			ft_detail::normalizeOutlineOrientation( copy.segments );
		}
		return insertOutlineGlyph( unitsPerEm, hm, fontId, glyphId, copy, mode );
	}

	void ensureAsciiRange( const SfntFontFace& face, uint32_t fontId,
						   uint32_t mode = kFtRasterModeMtsdf ) {
		for ( char32_t cp = 32u; cp < 127u; ++cp ) {
			const uint16_t gid = face.codepointToGlyph( cp );
			if ( gid != 0u ) {
				(void)ensureGlyph( face, fontId, gid, mode );
			}
		}
	}

	// Rasterizes all queued pending glyph tiles on CPU using exact analytical MSDF math.
	uint32_t rasterizePendingCpu() {
		if ( pendingJobs_.empty() ) {
			if ( pendingRepackNeedsClear_ ) {
				markRepackSynced();
				++nextUploadGeneration_;
				latestCompletedGeneration_ = nextUploadGeneration_;
			}
			return 0u;
		}
		if ( cpuRgba8_.size() != static_cast<size_t>( width_ ) * height_ * 4u ) {
			cpuRgba8_.assign( static_cast<size_t>( width_ ) * height_ * 4u, 0u );
		}
		for ( const FtMsdfTileJob& job : pendingJobs_ ) {
			ft_detail::rasterizeMsdfTileCpu( job, pendingSegments_, cpuRgba8_.data(), width_, height_ );
		}
		const uint32_t count = static_cast<uint32_t>( pendingJobs_.size() );
		markRepackSynced();
		clearPendingJobs();
		return count;
	}

	void markRepackSynced() noexcept {
		for ( AtlasGlyphEntry& e : entries_ ) {
			if ( e.hasGpuPixels ) {
				e.gpuAtlasX = e.atlasX;
				e.gpuAtlasY = e.atlasY;
			}
		}
		pendingRepackCopies_.clear();
		pendingRepackNeedsClear_ = false;
	}

	// Marks all currently queued pending jobs as Completed (synchronous CPU path or explicit sync).
	void clearPendingJobs() noexcept {
		const uint64_t gen = ++nextUploadGeneration_;
		for ( uint64_t key : pendingJobKeys_ ) {
			if ( const uint32_t* idx = keyToIndex_.findPtr( key ); idx != nullptr && *idx < entries_.size() ) {
				AtlasGlyphEntry& e = entries_[*idx];
				e.gpuAtlasX = e.atlasX;
				e.gpuAtlasY = e.atlasY;
				e.hasGpuPixels = e.hasInk;
				e.tileState = AtlasTileState::Completed;
				e.uploadGeneration = gen;
			}
		}
		latestEncodedGeneration_ = std::max( latestEncodedGeneration_, gen );
		latestCompletedGeneration_ = std::max( latestCompletedGeneration_, gen );
		pendingJobs_.clear();
		pendingJobKeys_.clear();
		pendingSegments_.clear();
	}

	// Lockless GPU completion poll callback signature (0 = in-flight, 1 = completed, 2 = failed).
	using GpuCompletionPollFn = uint8_t ( * )( const void* ) noexcept;

	// Transitions currently queued Requested jobs & repack into Encoded state awaiting GPU completion.
	// Does NOT mark tiles Completed or emit ready events until GPU completes!
	[[nodiscard]] uint64_t markPendingEncoded( uint32_t fontId, bool repackedPage,
											   std::shared_ptr<void> pollContext = {},
											   GpuCompletionPollFn pollFn = nullptr ) {
		const uint64_t gen = ++nextUploadGeneration_;
		EncodedGpuBatch batch{};
		batch.generation = gen;
		batch.fontId = fontId;
		batch.tileCount = static_cast<uint32_t>( pendingJobs_.size() );
		batch.totalCachedGlyphs = static_cast<uint32_t>( entries_.size() );
		batch.evictedGlyphCount = static_cast<uint32_t>( evictionCount_ );
		batch.repackCount = static_cast<uint32_t>( repackCount_ );
		batch.repackedPage = repackedPage;
		batch.pollContext = std::move( pollContext );
		batch.pollFn = pollFn;
		batch.glyphKeys = pendingJobKeys_;

		for ( uint64_t key : batch.glyphKeys ) {
			if ( const uint32_t* idx = keyToIndex_.findPtr( key ); idx != nullptr && *idx < entries_.size() ) {
				AtlasGlyphEntry& e = entries_[*idx];
				e.tileState = AtlasTileState::Encoded;
				e.uploadGeneration = gen;
				e.hasGpuPixels = false;
			}
		}
		latestEncodedGeneration_ = gen;
		encodedBatches_.push_back( std::move( batch ) );

		pendingJobs_.clear();
		pendingJobKeys_.clear();
		pendingSegments_.clear();
		pendingRepackCopies_.clear();
		pendingRepackNeedsClear_ = false;
		return gen;
	}

	// Updates tile residency (`Encoded -> Completed`) for any GPU batches whose command buffer has
	// finished, while retaining them in `encodedBatches_` until their ready event is acknowledged.
	void syncGpuPixelResidencyFromCompletedTokens() noexcept {
		for ( EncodedGpuBatch& b : encodedBatches_ ) {
			if ( b.pixelsMarkedReady ) {
				continue;
			}
			const uint8_t st = queryBatchStatus( b );
			if ( st == 1u ) {
				applyBatchPixelCompletion( b );
			} else if ( st == 2u ) {
				b.failed = true;
			}
		}
	}

	// Explicit completion hook: transitions encoded generation `generation` to Completed (ready)
	// and optionally populates `outEvent` for ready-event publishing.
	[[nodiscard]] bool markGenerationCompleted( uint64_t generation,
												GlyphAtlasPageUploadedEvent* outEvent = nullptr,
												uint32_t* ioUploadSeq = nullptr ) noexcept {
		for ( size_t i = 0u; i < encodedBatches_.size(); ++i ) {
			EncodedGpuBatch& b = encodedBatches_[i];
			if ( b.generation != generation ) {
				continue;
			}
			b.explicitlyCompleted = true;
			applyBatchPixelCompletion( b );
			if ( outEvent != nullptr ) {
				const uint32_t seq = ( ioUploadSeq != nullptr ) ? ++( *ioUploadSeq ) : 0u;
				*outEvent = makeUploadedEventFromBatch( b, seq );
			}
			encodedBatches_.erase( encodedBatches_.begin() + static_cast<ptrdiff_t>( i ) );
			return true;
		}
		return false;
	}

	// Marks an encoded generation as Completed WITHOUT removing its pending ready notification
	// so callers using `peekNextCompletedGpuBatch` / `acknowledgeCompletedGpuBatch` can publish
	// atomically against EventBus backpressure!
	[[nodiscard]] bool markGenerationReadyForPublish( uint64_t generation ) noexcept {
		for ( EncodedGpuBatch& b : encodedBatches_ ) {
			if ( b.generation == generation ) {
				b.explicitlyCompleted = true;
				applyBatchPixelCompletion( b );
				return true;
			}
		}
		return false;
	}

	// Non-mutating peek of the oldest GPU-completed batch ready for GlyphAtlasPageUploadedEvent emission.
	// Pair with `acknowledgeCompletedGpuBatch(gen)` ONLY after EventBus::tryPublish succeeds!
	[[nodiscard]] bool peekNextCompletedGpuBatch( GlyphAtlasPageUploadedEvent& outEvent, uint64_t& outGeneration,
												  uint32_t nextUploadSeq ) noexcept {
		syncGpuPixelResidencyFromCompletedTokens();
		for ( const EncodedGpuBatch& b : encodedBatches_ ) {
			if ( b.pixelsMarkedReady && !b.failed ) {
				outGeneration = b.generation;
				outEvent = makeUploadedEventFromBatch( b, nextUploadSeq );
				return true;
			}
		}
		return false;
	}

	void acknowledgeCompletedGpuBatch( uint64_t generation ) noexcept {
		for ( size_t i = 0u; i < encodedBatches_.size(); ++i ) {
			if ( encodedBatches_[i].generation == generation ) {
				encodedBatches_.erase( encodedBatches_.begin() + static_cast<ptrdiff_t>( i ) );
				return;
			}
		}
	}

	[[nodiscard]] bool hasFailedGpuBatch( uint64_t* outGeneration = nullptr ) noexcept {
		syncGpuPixelResidencyFromCompletedTokens();
		for ( const EncodedGpuBatch& b : encodedBatches_ ) {
			if ( b.failed ) {
				if ( outGeneration != nullptr ) {
					*outGeneration = b.generation;
				}
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] AtlasTileState glyphTileState( uint32_t fontId, uint16_t glyphId,
												 uint32_t mode = kFtRasterModeMtsdf ) const noexcept {
		const AtlasGlyphEntry* e = findGlyph( fontId, glyphId, mode );
		return ( e != nullptr ) ? e->tileState : AtlasTileState::Empty;
	}

	void releaseCpuPixels() noexcept { std::vector<uint8_t>{}.swap( cpuRgba8_ ); }

	void setCpuPixelsRgba8( std::vector<uint8_t> pixels ) noexcept {
		if ( pixels.size() == static_cast<size_t>( width_ ) * height_ * 4u ) {
			cpuRgba8_ = std::move( pixels );
		}
	}

	[[nodiscard]] uint32_t width() const noexcept { return width_; }
	[[nodiscard]] uint32_t height() const noexcept { return height_; }
	[[nodiscard]] uint32_t glyphPx() const noexcept { return glyphPx_; }
	[[nodiscard]] float pxRange() const noexcept { return pxRange_; }
	[[nodiscard]] size_t cachedGlyphCount() const noexcept { return entries_.size(); }
	[[nodiscard]] size_t encodedBatchCount() const noexcept { return encodedBatches_.size(); }
	[[nodiscard]] uint64_t latestEncodedGeneration() const noexcept { return latestEncodedGeneration_; }
	[[nodiscard]] uint64_t latestCompletedGeneration() const noexcept { return latestCompletedGeneration_; }
	[[nodiscard]] uint64_t evictionCount() const noexcept { return evictionCount_; }
	[[nodiscard]] uint64_t repackCount() const noexcept { return repackCount_; }
	[[nodiscard]] bool hasPendingRepack() const noexcept { return pendingRepackNeedsClear_; }
	[[nodiscard]] std::span<const AtlasTileCopyOp> pendingRepackCopies() const noexcept {
		return pendingRepackCopies_;
	}
	[[nodiscard]] std::span<const uint8_t> cpuPixelsRgba8() const noexcept { return cpuRgba8_; }
	[[nodiscard]] std::span<const FtMsdfTileJob> pendingJobs() const noexcept { return pendingJobs_; }
	[[nodiscard]] std::span<const FtCurveSegment> pendingSegments() const noexcept { return pendingSegments_; }

	// Bilinear MSDF sample helper on CPU (for analytical verification / sharp-corner magnification proofs).
	[[nodiscard]] simd_float4 sampleCpuBilinear( float u, float v ) const noexcept {
		if ( cpuRgba8_.empty() || width_ == 0u || height_ == 0u ) {
			return simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f };
		}
		const float fx = std::clamp( u * static_cast<float>( width_ ) - 0.5f, 0.0f,
									 static_cast<float>( width_ - 1u ) );
		const float fy = std::clamp( v * static_cast<float>( height_ ) - 0.5f, 0.0f,
									 static_cast<float>( height_ - 1u ) );
		const uint32_t x0 = static_cast<uint32_t>( std::floor( fx ) );
		const uint32_t y0 = static_cast<uint32_t>( std::floor( fy ) );
		const uint32_t x1 = std::min( x0 + 1u, width_ - 1u );
		const uint32_t y1 = std::min( y0 + 1u, height_ - 1u );
		const float tx = fx - static_cast<float>( x0 );
		const float ty = fy - static_cast<float>( y0 );

		auto fetch = [&]( uint32_t x, uint32_t y ) noexcept {
			const size_t idx = ( static_cast<size_t>( y ) * width_ + x ) * 4u;
			constexpr float kInv = 1.0f / 255.0f;
			return simd_float4{
				static_cast<float>( cpuRgba8_[idx + 0u] ) * kInv,
				static_cast<float>( cpuRgba8_[idx + 1u] ) * kInv,
				static_cast<float>( cpuRgba8_[idx + 2u] ) * kInv,
				static_cast<float>( cpuRgba8_[idx + 3u] ) * kInv,
			};
		};

		const simd_float4 c00 = fetch( x0, y0 );
		const simd_float4 c10 = fetch( x1, y0 );
		const simd_float4 c01 = fetch( x0, y1 );
		const simd_float4 c11 = fetch( x1, y1 );
		const simd_float4 top = c00 * ( 1.0f - tx ) + c10 * tx;
		const simd_float4 bot = c01 * ( 1.0f - tx ) + c11 * tx;
		return top * ( 1.0f - ty ) + bot * ty;
	}

private:
	[[nodiscard]] const AtlasGlyphEntry* insertOutlineGlyph( uint16_t unitsPerEm, GlyphHorizontalMetrics hm,
															 uint32_t fontId, uint16_t glyphId,
															 const GlyphOutline& outline, uint32_t mode ) {
		const uint64_t k = makeKey( fontId, glyphId, static_cast<uint16_t>( mode ) );
		const float invUpem = 1.0f / static_cast<float>( std::max<uint16_t>( 1u, unitsPerEm ) );

		if ( outline.empty() ) {
			AtlasGlyphEntry e{};
			e.key = k;
			e.fontId = fontId;
			e.glyphId = glyphId;
			e.rasterMode = static_cast<uint16_t>( mode );
			e.advanceEm = static_cast<float>( hm.advanceWidth ) * invUpem;
			e.lsbEm = static_cast<float>( hm.leftSideBearing ) * invUpem;
			e.pxRange = pxRange_;
			e.lastUsedFrame = currentFrame_;
			e.tileState = AtlasTileState::Completed;
			e.hasInk = false;
			e.hasGpuPixels = false;
			const uint32_t newIdx = static_cast<uint32_t>( entries_.size() );
			entries_.push_back( e );
			keyToIndex_.insert_or_assign( k, newIdx );
			return &entries_[newIdx];
		}

		// Compute tight aspect-proportional MSDF tile dimensions with safe half-pxRange border margin.
		const float padTexels = std::max( 4.0f, 0.5f * pxRange_ + 2.0f );
		const float innerMax = std::max( 4.0f, static_cast<float>( glyphPx_ ) - 2.0f * padTexels );
		const float bboxW = std::max( 1.0f, static_cast<float>( outline.xMax - outline.xMin ) );
		const float bboxH = std::max( 1.0f, static_cast<float>( outline.yMax - outline.yMin ) );
		const float scale = innerMax / std::max( bboxW, bboxH );
		const uint16_t tileW = static_cast<uint16_t>(
			std::clamp<uint32_t>( static_cast<uint32_t>( std::ceil( bboxW * scale + 2.0f * padTexels ) ), 8u, glyphPx_ ) );
		const uint16_t tileH = static_cast<uint16_t>(
			std::clamp<uint32_t>( static_cast<uint32_t>( std::ceil( bboxH * scale + 2.0f * padTexels ) ), 8u, glyphPx_ ) );
		const uint16_t allocW = static_cast<uint16_t>( tileW + paddingPx_ );
		const uint16_t allocH = static_cast<uint16_t>( tileH + paddingPx_ );

		// Enforce optional maxCachedGlyphs cap or selectively evict LRU cold glyphs & repack MRU hot glyphs!
		if ( maxCachedGlyphs_ > 0u && entries_.size() >= maxCachedGlyphs_ ) {
			evictLruAndRepack( allocW, allocH );
		}
		uint16_t ax = 0u;
		uint16_t ay = 0u;
		if ( !packer_.allocate( allocW, allocH, ax, ay ) ) {
			evictLruAndRepack( allocW, allocH );
			if ( !packer_.allocate( allocW, allocH, ax, ay ) ) {
				evictAllAndResetPacker();
				if ( !packer_.allocate( allocW, allocH, ax, ay ) ) {
					return nullptr;
				}
			}
		}

		const float invScale = 1.0f / scale;
		const float midX = 0.5f * static_cast<float>( outline.xMin + outline.xMax );
		const float midY = 0.5f * static_cast<float>( outline.yMin + outline.yMax );
		const float originX = midX - 0.5f * static_cast<float>( tileW ) * invScale;
		const float originY = midY + 0.5f * static_cast<float>( tileH ) * invScale;

		// Edge-color contours for 3-channel MSDF.
		std::vector<FtCurveSegment> colored = outline.segments;
		if ( mode == kFtRasterModeMtsdf ) {
			ft_detail::colorOutlineContoursMsdf( colored, angleThresholdRad_ );
		}

		const uint32_t segOffset = static_cast<uint32_t>( pendingSegments_.size() );
		pendingSegments_.insert( pendingSegments_.end(), colored.begin(), colored.end() );

		FtMsdfTileJob job{};
		job.atlasX = ax;
		job.atlasY = ay;
		job.tileWidth = tileW;
		job.tileHeight = tileH;
		job.segmentOffset = segOffset;
		job.segmentCount = static_cast<uint32_t>( colored.size() );
		job.mode = mode;
		job.pxRange = pxRange_;
		job.glyphBounds = simd_float4{ static_cast<float>( outline.xMin ), static_cast<float>( outline.yMin ),
									   static_cast<float>( outline.xMax ), static_cast<float>( outline.yMax ) };
		job.mapping = simd_float4{ scale, invScale, originX, originY };
		pendingJobs_.push_back( job );
		pendingJobKeys_.push_back( k );

		const float invW = 1.0f / static_cast<float>( width_ );
		const float invH = 1.0f / static_cast<float>( height_ );

		AtlasGlyphEntry entry{};
		entry.key = k;
		entry.fontId = fontId;
		entry.glyphId = glyphId;
		entry.rasterMode = static_cast<uint16_t>( mode );
		entry.atlasX = ax;
		entry.atlasY = ay;
		entry.gpuAtlasX = ax;
		entry.gpuAtlasY = ay;
		entry.tileW = tileW;
		entry.tileH = tileH;
		entry.uvRect = simd_float4{
			static_cast<float>( ax ) * invW,
			static_cast<float>( ay ) * invH,
			static_cast<float>( ax + tileW ) * invW,
			static_cast<float>( ay + tileH ) * invH,
		};
		entry.planeBounds = simd_float4{
			originX * invUpem,
			( originY - static_cast<float>( tileH ) * invScale ) * invUpem,
			( originX + static_cast<float>( tileW ) * invScale ) * invUpem,
			originY * invUpem,
		};
		entry.advanceEm = static_cast<float>( hm.advanceWidth ) * invUpem;
		entry.lsbEm = static_cast<float>( hm.leftSideBearing ) * invUpem;
		entry.pxRange = pxRange_;
		entry.lastUsedFrame = currentFrame_;
		entry.uploadGeneration = 0u;
		entry.tileState = AtlasTileState::Requested;
		entry.hasInk = true;
		entry.hasGpuPixels = false;

		const uint32_t newIdx = static_cast<uint32_t>( entries_.size() );
		entries_.push_back( entry );
		keyToIndex_.insert_or_assign( k, newIdx );
		return &entries_[newIdx];
	}

	// Selective LRU eviction & skyline compaction: retains the hottest MRU ~50% glyphs
	// (preserving their CPU pixels & recording GPU blit copy ops) while evicting cold LRU glyphs!
	void evictLruAndRepack( uint16_t reqAllocW, uint16_t reqAllocH ) {
		syncGpuPixelResidencyFromCompletedTokens();
		if ( entries_.empty() ) {
			packer_.reset( width_, height_ );
			return;
		}
		const size_t totalCount = entries_.size();
		std::vector<size_t> mruOrder( totalCount );
		for ( size_t i = 0u; i < totalCount; ++i ) {
			mruOrder[i] = i;
		}
		std::stable_sort( mruOrder.begin(), mruOrder.end(), [&]( size_t a, size_t b ) noexcept {
			if ( entries_[a].lastUsedFrame != entries_[b].lastUsedFrame ) {
				return entries_[a].lastUsedFrame > entries_[b].lastUsedFrame;
			}
			return entries_[a].tileH > entries_[b].tileH;
		} );

		size_t keepLimit = totalCount / 2u;
		if ( maxCachedGlyphs_ > 0u ) {
			keepLimit = std::min<size_t>( keepLimit, ( maxCachedGlyphs_ > 1u ) ? ( maxCachedGlyphs_ - 1u ) : 0u );
		}
		const uint64_t totalArea = static_cast<uint64_t>( width_ ) * static_cast<uint64_t>( height_ );
		const uint64_t reqArea = static_cast<uint64_t>( reqAllocW ) * static_cast<uint64_t>( reqAllocH );
		const uint64_t maxKeepArea = ( totalArea > reqArea ) ? ( ( totalArea - reqArea ) * 60u / 100u ) : 0u;

		std::vector<size_t> selected;
		selected.reserve( keepLimit );
		uint64_t usedArea = 0u;
		for ( size_t idx : mruOrder ) {
			if ( selected.size() >= keepLimit ) {
				break;
			}
			const AtlasGlyphEntry& e = entries_[idx];
			if ( e.hasInk ) {
				const uint64_t area = static_cast<uint64_t>( e.tileW + paddingPx_ ) *
									  static_cast<uint64_t>( e.tileH + paddingPx_ );
				if ( usedArea + area > maxKeepArea ) {
					continue;
				}
				usedArea += area;
			}
			selected.push_back( idx );
		}

		// Pack kept entries tallest-first for minimal skyline fragmentation.
		std::sort( selected.begin(), selected.end(), [&]( size_t a, size_t b ) noexcept {
			if ( entries_[a].hasInk != entries_[b].hasInk ) {
				return entries_[a].hasInk > entries_[b].hasInk;
			}
			return entries_[a].tileH > entries_[b].tileH;
		} );

		const bool hasCpuBuf = ( cpuRgba8_.size() == static_cast<size_t>( width_ ) * height_ * 4u );
		std::vector<uint8_t> newCpuRgba8{};
		if ( hasCpuBuf ) {
			newCpuRgba8.assign( cpuRgba8_.size(), 0u );
		}

		packer_.reset( width_, height_ );
		pendingRepackCopies_.clear();
		pendingRepackNeedsClear_ = true;

		const float invW = 1.0f / static_cast<float>( width_ );
		const float invH = 1.0f / static_cast<float>( height_ );

		std::vector<AtlasGlyphEntry> keptEntries;
		keptEntries.reserve( selected.size() + 16u );
		engine::core::FlatHashMap<uint64_t, uint32_t> newKeyToIndex{};

		auto isPendingKey = [&]( uint64_t key ) noexcept -> bool {
			for ( uint64_t pk : pendingJobKeys_ ) {
				if ( pk == key ) {
					return true;
				}
			}
			return false;
		};

		for ( size_t idx : selected ) {
			AtlasGlyphEntry e = entries_[idx];
			if ( !e.hasInk ) {
				const uint32_t ni = static_cast<uint32_t>( keptEntries.size() );
				keptEntries.push_back( e );
				newKeyToIndex.insert_or_assign( e.key, ni );
				continue;
			}
			uint16_t nx = 0u;
			uint16_t ny = 0u;
			if ( !packer_.allocate( static_cast<uint16_t>( e.tileW + paddingPx_ ),
									static_cast<uint16_t>( e.tileH + paddingPx_ ), nx, ny ) ) {
				continue;
			}
			const uint16_t oldX = e.atlasX;
			const uint16_t oldY = e.atlasY;
			const bool pendingNow = isPendingKey( e.key );
			if ( hasCpuBuf && !pendingNow ) {
				for ( uint16_t row = 0u; row < e.tileH; ++row ) {
					const size_t srcOff = ( static_cast<size_t>( oldY + row ) * width_ + oldX ) * 4u;
					const size_t dstOff = ( static_cast<size_t>( ny + row ) * width_ + nx ) * 4u;
					std::memcpy( newCpuRgba8.data() + dstOff, cpuRgba8_.data() + srcOff,
								 static_cast<size_t>( e.tileW ) * 4u );
				}
			}
			if ( e.hasGpuPixels ) {
				pendingRepackCopies_.push_back(
					AtlasTileCopyOp{ e.gpuAtlasX, e.gpuAtlasY, nx, ny, e.tileW, e.tileH } );
			}
			e.atlasX = nx;
			e.atlasY = ny;
			e.uvRect = simd_float4{
				static_cast<float>( nx ) * invW,
				static_cast<float>( ny ) * invH,
				static_cast<float>( nx + e.tileW ) * invW,
				static_cast<float>( ny + e.tileH ) * invH,
			};
			const uint32_t ni = static_cast<uint32_t>( keptEntries.size() );
			keptEntries.push_back( e );
			newKeyToIndex.insert_or_assign( e.key, ni );
		}

		// Filter & relocate any in-flight pending jobs for surviving entries.
		std::vector<FtMsdfTileJob> survivingJobs;
		std::vector<uint64_t> survivingKeys;
		survivingJobs.reserve( pendingJobs_.size() );
		survivingKeys.reserve( pendingJobKeys_.size() );
		for ( size_t ji = 0u; ji < pendingJobs_.size() && ji < pendingJobKeys_.size(); ++ji ) {
			const uint64_t jk = pendingJobKeys_[ji];
			if ( const uint32_t* nIdx = newKeyToIndex.findPtr( jk ); nIdx != nullptr && *nIdx < keptEntries.size() ) {
				FtMsdfTileJob job = pendingJobs_[ji];
				job.atlasX = keptEntries[*nIdx].atlasX;
				job.atlasY = keptEntries[*nIdx].atlasY;
				survivingJobs.push_back( job );
				survivingKeys.push_back( jk );
			}
		}
		pendingJobs_.swap( survivingJobs );
		pendingJobKeys_.swap( survivingKeys );

		const size_t evicted = ( totalCount > keptEntries.size() ) ? ( totalCount - keptEntries.size() ) : 0u;
		evictionCount_ += evicted;
		++repackCount_;
		entries_.swap( keptEntries );
		keyToIndex_ = std::move( newKeyToIndex );
		if ( hasCpuBuf ) {
			cpuRgba8_.swap( newCpuRgba8 );
		}
	}

	void evictAllAndResetPacker() {
		if ( entries_.empty() ) {
			packer_.reset( width_, height_ );
			return;
		}
		evictionCount_ += entries_.size();
		++repackCount_;
		entries_.clear();
		keyToIndex_.clear();
		pendingJobs_.clear();
		pendingJobKeys_.clear();
		pendingSegments_.clear();
		pendingRepackCopies_.clear();
		pendingRepackNeedsClear_ = true;
		packer_.reset( width_, height_ );
		if ( !cpuRgba8_.empty() ) {
			std::fill( cpuRgba8_.begin(), cpuRgba8_.end(), 0u );
		}
	}

	struct EncodedGpuBatch {
		uint64_t generation = 0u;
		uint32_t fontId = 0u;
		uint32_t tileCount = 0u;
		uint32_t totalCachedGlyphs = 0u;
		uint32_t evictedGlyphCount = 0u;
		uint32_t repackCount = 0u;
		bool repackedPage = false;
		bool pixelsMarkedReady = false;
		bool explicitlyCompleted = false;
		bool failed = false;
		std::shared_ptr<void> pollContext{};
		GpuCompletionPollFn pollFn = nullptr;
		std::vector<uint64_t> glyphKeys{};
	};

	[[nodiscard]] static uint8_t queryBatchStatus( const EncodedGpuBatch& b ) noexcept {
		if ( b.explicitlyCompleted ) {
			return 1u;
		}
		if ( b.failed ) {
			return 2u;
		}
		if ( b.pollFn != nullptr && b.pollContext != nullptr ) {
			return b.pollFn( b.pollContext.get() );
		}
		return 0u;
	}

	void applyBatchPixelCompletion( EncodedGpuBatch& b ) noexcept {
		if ( b.pixelsMarkedReady ) {
			return;
		}
		if ( b.repackedPage ) {
			for ( AtlasGlyphEntry& e : entries_ ) {
				if ( e.hasGpuPixels ) {
					e.gpuAtlasX = e.atlasX;
					e.gpuAtlasY = e.atlasY;
				}
			}
		}
		for ( uint64_t key : b.glyphKeys ) {
			if ( const uint32_t* idx = keyToIndex_.findPtr( key ); idx != nullptr && *idx < entries_.size() ) {
				AtlasGlyphEntry& e = entries_[*idx];
				if ( e.uploadGeneration == b.generation || e.tileState == AtlasTileState::Encoded ) {
					e.gpuAtlasX = e.atlasX;
					e.gpuAtlasY = e.atlasY;
					e.hasGpuPixels = e.hasInk;
					e.tileState = AtlasTileState::Completed;
				}
			}
		}
		b.pixelsMarkedReady = true;
		latestCompletedGeneration_ = std::max( latestCompletedGeneration_, b.generation );
	}

	[[nodiscard]] GlyphAtlasPageUploadedEvent makeUploadedEventFromBatch( const EncodedGpuBatch& b,
																		  uint32_t seq ) const noexcept {
		GlyphAtlasPageUploadedEvent ev{};
		ev.uploadGeneration = b.generation;
		ev.uploadSequence = seq;
		ev.fontId = b.fontId;
		ev.uploadedTileCount = b.tileCount;
		ev.totalCachedGlyphs = b.totalCachedGlyphs;
		ev.evictedGlyphCount = b.evictedGlyphCount;
		ev.repackCount = b.repackCount;
		ev.atlasWidthPx = static_cast<uint16_t>( std::min<uint32_t>( width_, 65535u ) );
		ev.atlasHeightPx = static_cast<uint16_t>( std::min<uint32_t>( height_, 65535u ) );
		ev.usedGpuCompute = 1u;
		ev.repackedPage = b.repackedPage ? 1u : 0u;
		return ev;
	}

	FontAndTextEngineConfig cfg_{};
	uint32_t width_ = 1024u;
	uint32_t height_ = 512u;
	uint32_t glyphPx_ = 32u;
	float pxRange_ = kFtDefaultMsdfPxRange;
	uint16_t paddingPx_ = 2u;
	float angleThresholdRad_ = 3.0f;
	uint32_t maxCachedGlyphs_ = 0u;
	uint64_t currentFrame_ = 1u;
	uint64_t evictionCount_ = 0u;
	uint64_t repackCount_ = 0u;
	uint64_t nextUploadGeneration_ = 0u;
	uint64_t latestEncodedGeneration_ = 0u;
	uint64_t latestCompletedGeneration_ = 0u;

	SkylineBinPacker packer_{};
	std::vector<AtlasGlyphEntry> entries_{};
	engine::core::FlatHashMap<uint64_t, uint32_t> keyToIndex_{};
	std::vector<FtMsdfTileJob> pendingJobs_{};
	std::vector<uint64_t> pendingJobKeys_{};
	std::vector<FtCurveSegment> pendingSegments_{};
	std::vector<AtlasTileCopyOp> pendingRepackCopies_{};
	bool pendingRepackNeedsClear_ = false;
	std::vector<EncodedGpuBatch> encodedBatches_{};
	std::vector<uint8_t> cpuRgba8_{};
};

// ============================================================================
// 8. Full Unicode Text Shaping, UAX #14 Line Breaking & UAX #9 BiDi Engine
//    Strictly ZERO steady-state heap allocations via reusable TextLayoutBuffer!
// ============================================================================
enum class TextAlignment : uint8_t {
	Left = 0,
	Center = 1,
	Right = 2,
	Justified = 3,
};

enum class TextDirection : uint8_t {
	Auto = 0,
	Ltr = 1,
	Rtl = 2,
};

enum class LineBreakMode : uint8_t {
	Greedy = 0,
	Optimal = 1,
};

struct TextLayoutStyle {
	float fontSizePx = 24.0f;
	float maxWidthPx = 0.0f; // <= 0 means unbounded single-paragraph width (only explicit \n breaks)
	float lineHeightScale = 1.2f;
	float letterSpacingPx = 0.0f;
	TextAlignment align = TextAlignment::Left;
	TextDirection baseDirection = TextDirection::Auto;
	LineBreakMode lineBreakMode = LineBreakMode::Greedy;
	bool enableKerning = true;
	bool enableLigatures = true;
	bool enableBidi = true;
	uint32_t tabStopSpaces = 4u;
};

struct DecodedCodepoint {
	char32_t cp = 0u;
	uint32_t srcOffset = 0u; // UTF-8 byte offset or UTF-16 code-unit offset
	uint16_t srcLength = 0u;
	uint16_t flags = 0u;
};

struct GraphemeClusterSpan {
	uint32_t startCp = 0u;
	uint16_t cpCount = 1u;
	uint8_t flags = 0u; // bit 0: hasCombiningMark, bit 1: hasZwj, bit 2: isCrlf
	uint8_t reserved_ = 0u;
};

struct LayoutGlyph {
	char32_t logicalCodepoint = 0u;
	char32_t shapedCodepoint = 0u;
	uint16_t glyphId = 0u;
	uint16_t clusterLen = 1u; // > 1 for ligatures (fi=2, ffi=3) or combining clusters (e+acute=2)
	uint32_t logicalCpIndex = 0u;
	uint32_t srcOffset = 0u;
	uint32_t lineIndex = 0u;
	uint8_t bidiLevel = 0u;
	bool isRtl = false;
	bool mirrored = false;
	bool isWhitespace = false;
	bool isSyntheticHyphen = false;
	bool isCombiningMark = false;
	float penXPx = 0.0f;
	float baselineYPx = 0.0f;
	float advancePx = 0.0f;
	float kerningPx = 0.0f;
};

struct LayoutLine {
	uint32_t glyphStart = 0u;
	uint32_t glyphCount = 0u;
	uint32_t logicalStartCp = 0u;
	uint32_t logicalEndCp = 0u;
	float xOffsetPx = 0.0f;
	float widthPx = 0.0f;
	float topPx = 0.0f;
	float baselinePx = 0.0f;
	float heightPx = 0.0f;
	bool hardBreak = false;
};

struct TextHitResult {
	uint32_t logicalCodepointIndex = 0u;
	uint32_t srcOffset = 0u;
	uint32_t lineIndex = 0u;
	float caretXPx = 0.0f;
	float caretTopPx = 0.0f;
	float caretHeightPx = 0.0f;
	bool isTrailing = false;
	bool isRtl = false;
};

struct TextCaretRect {
	float x = 0.0f;
	float y = 0.0f;
	float height = 0.0f;
	uint32_t lineIndex = 0u;
	bool isRtl = false;
};

struct TextSelectionRect {
	float x = 0.0f;
	float y = 0.0f;
	float w = 0.0f;
	float h = 0.0f;
	uint32_t lineIndex = 0u;
};

// Reusable caller-owned layout & shaping workspace -> strictly 0 steady-state heap allocations!
struct TextLayoutBuffer {
	uint8_t paragraphLevel = 0u;
	float totalWidthPx = 0.0f;
	float totalHeightPx = 0.0f;
	float ascentPx = 0.0f;
	float descentPx = 0.0f;
	float lineHeightPx = 0.0f;
	uint32_t totalCodepoints = 0u;
	uint32_t totalSrcBytes = 0u;

	std::vector<DecodedCodepoint> decoded{};
	std::vector<GraphemeClusterSpan> clusters{};
	std::vector<LayoutGlyph> glyphs{};
	std::vector<LayoutLine> lines{};
	std::vector<FtGlyphQuad> quads{};

	// Internal reusable scratch vectors (never freed between layout ticks!)
	std::vector<uint8_t> bidiTypes{};
	std::vector<uint8_t> bidiOrigTypes{};
	std::vector<uint8_t> bidiLevels{};
	std::vector<uint8_t> breakOpp{}; // 0=no, 1=allow-after, 2=mandatory, 3=soft-hyphen
	std::vector<uint32_t> visualOrder{};
	std::vector<float> prefixWidth{};
	std::vector<uint32_t> lineStartScratch{};
	std::vector<uint32_t> lineEndScratch{};
	std::vector<uint8_t> lineHardScratch{};
	std::vector<uint8_t> lineSoftHyphScratch{};
	std::vector<uint32_t> breakIndices{};
	std::vector<float> dpCost{};
	std::vector<int32_t> dpPrev{};
	std::vector<uint16_t> runGlyphIds{};
	std::vector<uint32_t> runCpIndices{};
	std::vector<char32_t> runShapedCps{};
	std::vector<uint8_t> runMirrored{};
	std::vector<uint8_t> runIsCombining{};

	void reserve( size_t glyphCapacity, size_t lineCapacity = 64u ) {
		decoded.reserve( glyphCapacity );
		clusters.reserve( glyphCapacity );
		glyphs.reserve( glyphCapacity );
		lines.reserve( lineCapacity );
		quads.reserve( glyphCapacity );
		bidiTypes.reserve( glyphCapacity );
		bidiOrigTypes.reserve( glyphCapacity );
		bidiLevels.reserve( glyphCapacity );
		breakOpp.reserve( glyphCapacity );
		visualOrder.reserve( glyphCapacity );
		prefixWidth.reserve( glyphCapacity + 1u );
		lineStartScratch.reserve( lineCapacity );
		lineEndScratch.reserve( lineCapacity );
		lineHardScratch.reserve( lineCapacity );
		lineSoftHyphScratch.reserve( lineCapacity );
		breakIndices.reserve( glyphCapacity + 2u );
		dpCost.reserve( glyphCapacity + 2u );
		dpPrev.reserve( glyphCapacity + 2u );
		runGlyphIds.reserve( glyphCapacity );
		runCpIndices.reserve( glyphCapacity );
		runShapedCps.reserve( glyphCapacity );
		runMirrored.reserve( glyphCapacity );
		runIsCombining.reserve( glyphCapacity );
	}

	void clearForLayout() noexcept {
		paragraphLevel = 0u;
		totalWidthPx = 0.0f;
		totalHeightPx = 0.0f;
		ascentPx = 0.0f;
		descentPx = 0.0f;
		lineHeightPx = 0.0f;
		totalCodepoints = 0u;
		totalSrcBytes = 0u;
		decoded.clear();
		clusters.clear();
		glyphs.clear();
		lines.clear();
		quads.clear();
		bidiTypes.clear();
		bidiOrigTypes.clear();
		bidiLevels.clear();
		breakOpp.clear();
		visualOrder.clear();
		prefixWidth.clear();
		lineStartScratch.clear();
		lineEndScratch.clear();
		lineHardScratch.clear();
		lineSoftHyphScratch.clear();
		breakIndices.clear();
		dpCost.clear();
		dpPrev.clear();
	}
};

namespace unicode_detail {

inline constexpr char32_t kReplacementChar = 0xFFFDu;

// Returns the largest byte count <= maxBytes ending cleanly on a complete UTF-8 codepoint boundary
// (NEVER slices a 2-, 3-, or 4-byte UTF-8 sequence mid-codepoint!).
[[nodiscard]] inline size_t utf8SafePrefixLength( std::string_view text, size_t maxBytes ) noexcept {
	if ( text.size() <= maxBytes ) {
		return text.size();
	}
	size_t pos = 0u;
	while ( pos < maxBytes ) {
		const uint8_t b0 = static_cast<uint8_t>( text[pos] );
		size_t seqLen = 1u;
		if ( b0 < 0x80u ) {
			seqLen = 1u;
		} else if ( ( b0 & 0xE0u ) == 0xC0u ) {
			seqLen = 2u;
		} else if ( ( b0 & 0xF0u ) == 0xE0u ) {
			seqLen = 3u;
		} else if ( ( b0 & 0xF8u ) == 0xF0u ) {
			seqLen = 4u;
		} else {
			seqLen = 1u;
		}
		if ( pos + seqLen > maxBytes || pos + seqLen > text.size() ) {
			break;
		}
		bool validCont = true;
		for ( size_t k = 1u; k < seqLen; ++k ) {
			if ( ( static_cast<uint8_t>( text[pos + k] ) & 0xC0u ) != 0x80u ) {
				validCont = false;
				break;
			}
		}
		pos += validCont ? seqLen : 1u;
	}
	return pos;
}

// Strict UTF-8 decoder with replacement-character (U+FFFD) safety; zero allocs when out has capacity.
inline void decodeUtf8( std::string_view utf8, std::vector<DecodedCodepoint>& out ) {
	out.clear();
	const size_t n = utf8.size();
	size_t i = 0u;
	while ( i < n ) {
		const uint32_t startOff = static_cast<uint32_t>( i );
		const uint8_t b0 = static_cast<uint8_t>( utf8[i] );
		if ( b0 < 0x80u ) {
			out.push_back( DecodedCodepoint{ static_cast<char32_t>( b0 ), startOff, 1u, 0u } );
			++i;
			continue;
		}
		if ( ( b0 & 0xE0u ) == 0xC0u ) {
			if ( i + 1u < n ) {
				const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
				if ( ( b1 & 0xC0u ) == 0x80u ) {
					const char32_t cp = ( static_cast<char32_t>( b0 & 0x1Fu ) << 6u ) | ( b1 & 0x3Fu );
					if ( cp >= 0x80u ) {
						out.push_back( DecodedCodepoint{ cp, startOff, 2u, 0u } );
						i += 2u;
						continue;
					}
				}
			}
			out.push_back( DecodedCodepoint{ kReplacementChar, startOff, 1u, 1u } );
			++i;
			continue;
		}
		if ( ( b0 & 0xF0u ) == 0xE0u ) {
			if ( i + 2u < n ) {
				const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
				const uint8_t b2 = static_cast<uint8_t>( utf8[i + 2u] );
				if ( ( b1 & 0xC0u ) == 0x80u && ( b2 & 0xC0u ) == 0x80u ) {
					const char32_t cp = ( static_cast<char32_t>( b0 & 0x0Fu ) << 12u ) |
										( static_cast<char32_t>( b1 & 0x3Fu ) << 6u ) | ( b2 & 0x3Fu );
					if ( cp >= 0x800u && !( cp >= 0xD800u && cp <= 0xDFFFu ) ) {
						out.push_back( DecodedCodepoint{ cp, startOff, 3u, 0u } );
						i += 3u;
						continue;
					}
				}
			}
			out.push_back( DecodedCodepoint{ kReplacementChar, startOff, 1u, 1u } );
			++i;
			continue;
		}
		if ( ( b0 & 0xF8u ) == 0xF0u ) {
			if ( i + 3u < n ) {
				const uint8_t b1 = static_cast<uint8_t>( utf8[i + 1u] );
				const uint8_t b2 = static_cast<uint8_t>( utf8[i + 2u] );
				const uint8_t b3 = static_cast<uint8_t>( utf8[i + 3u] );
				if ( ( b1 & 0xC0u ) == 0x80u && ( b2 & 0xC0u ) == 0x80u && ( b3 & 0xC0u ) == 0x80u ) {
					const char32_t cp = ( static_cast<char32_t>( b0 & 0x07u ) << 18u ) |
										( static_cast<char32_t>( b1 & 0x3Fu ) << 12u ) |
										( static_cast<char32_t>( b2 & 0x3Fu ) << 6u ) | ( b3 & 0x3Fu );
					if ( cp >= 0x10000u && cp <= 0x10FFFFu ) {
						out.push_back( DecodedCodepoint{ cp, startOff, 4u, 0u } );
						i += 4u;
						continue;
					}
				}
			}
			out.push_back( DecodedCodepoint{ kReplacementChar, startOff, 1u, 1u } );
			++i;
			continue;
		}
		out.push_back( DecodedCodepoint{ kReplacementChar, startOff, 1u, 1u } );
		++i;
	}
}

// Strict UTF-16 decoder with surrogate pair assembly & U+FFFD lone-surrogate safety.
inline void decodeUtf16( std::u16string_view utf16, std::vector<DecodedCodepoint>& out ) {
	out.clear();
	const size_t n = utf16.size();
	size_t i = 0u;
	while ( i < n ) {
		const uint32_t startOff = static_cast<uint32_t>( i );
		const uint16_t w0 = static_cast<uint16_t>( utf16[i] );
		if ( w0 >= 0xD800u && w0 <= 0xDBFFu ) {
			if ( i + 1u < n ) {
				const uint16_t w1 = static_cast<uint16_t>( utf16[i + 1u] );
				if ( w1 >= 0xDC00u && w1 <= 0xDFFFu ) {
					const char32_t cp =
						0x10000u + ( ( static_cast<char32_t>( w0 - 0xD800u ) << 10u ) | ( w1 - 0xDC00u ) );
					out.push_back( DecodedCodepoint{ cp, startOff, 2u, 0u } );
					i += 2u;
					continue;
				}
			}
			out.push_back( DecodedCodepoint{ kReplacementChar, startOff, 1u, 1u } );
			++i;
		} else if ( w0 >= 0xDC00u && w0 <= 0xDFFFu ) {
			out.push_back( DecodedCodepoint{ kReplacementChar, startOff, 1u, 1u } );
			++i;
		} else {
			out.push_back( DecodedCodepoint{ static_cast<char32_t>( w0 ), startOff, 1u, 0u } );
			++i;
		}
	}
}

enum BidiCat : uint8_t {
	kBidiL = 0u,
	kBidiR = 1u,
	kBidiAL = 2u,
	kBidiEN = 3u,
	kBidiAN = 4u,
	kBidiES = 5u,
	kBidiET = 6u,
	kBidiCS = 7u,
	kBidiNSM = 8u,
	kBidiWS = 9u,
	kBidiON = 10u,
	kBidiB = 11u,
};

[[nodiscard]] inline bool isCombiningMark( char32_t cp ) noexcept {
	return ( cp >= 0x0300u && cp <= 0x036Fu ) || ( cp >= 0x0483u && cp <= 0x0489u ) ||
		   ( cp >= 0x0591u && cp <= 0x05C7u ) || ( cp >= 0x064Bu && cp <= 0x065Fu ) || cp == 0x0670u ||
		   ( cp >= 0x1AB0u && cp <= 0x1AFFu ) || ( cp >= 0x1DC0u && cp <= 0x1DFFu ) ||
		   ( cp >= 0x20D0u && cp <= 0x20FFu ) || ( cp >= 0xFE00u && cp <= 0xFE0Fu ) ||
		   ( cp >= 0xFE20u && cp <= 0xFE2Fu );
}

[[nodiscard]] inline bool isRegionalIndicator( char32_t cp ) noexcept {
	return cp >= 0x1F1E6u && cp <= 0x1F1FFu;
}

[[nodiscard]] inline bool isEmojiSkinModifier( char32_t cp ) noexcept {
	return cp >= 0x1F3FBu && cp <= 0x1F3FFu;
}

// UAX #29 Extended Grapheme Cluster segmentation (zero steady-state allocs via caller vector).
inline void segmentGraphemeClusters( std::span<const DecodedCodepoint> cps,
									 std::vector<GraphemeClusterSpan>& out ) {
	out.clear();
	const size_t n = cps.size();
	size_t i = 0u;
	while ( i < n ) {
		GraphemeClusterSpan span{};
		span.startCp = static_cast<uint32_t>( i );
		const char32_t first = cps[i].cp;
		size_t end = i + 1u;
		if ( first == U'\r' && end < n && cps[end].cp == U'\n' ) {
			++end;
			span.flags |= 4u;
		} else if ( isRegionalIndicator( first ) && end < n && isRegionalIndicator( cps[end].cp ) ) {
			++end;
		} else {
			while ( end < n ) {
				const char32_t nxt = cps[end].cp;
				if ( isCombiningMark( nxt ) || isEmojiSkinModifier( nxt ) || nxt == 0x200Cu ) {
					span.flags |= 1u;
					++end;
				} else if ( nxt == 0x200Du ) {
					span.flags |= 2u;
					++end;
					if ( end < n && cps[end].cp != U'\n' && cps[end].cp != U'\r' ) {
						++end;
					}
				} else {
					break;
				}
			}
		}
		span.cpCount = static_cast<uint16_t>( std::min<size_t>( end - i, 65535u ) );
		out.push_back( span );
		i = end;
	}
}

enum class ArabicJoinType : uint8_t {
	None = 0u,
	Right = 1u,
	Dual = 2u,
};

struct ArabicFormsEntry {
	ArabicJoinType joinType;
	char32_t isolated;
	char32_t finalForm;
	char32_t initialForm;
	char32_t medialForm;
};

// Standard Unicode Arabic Presentation Forms-B table for U+0621..U+064A (42 entries).
inline constexpr std::array<ArabicFormsEntry, 42> kArabicFormsB = { {
	{ ArabicJoinType::None, 0xFE80u, 0u, 0u, 0u },				  // 0621 HAMZA
	{ ArabicJoinType::Right, 0xFE81u, 0xFE82u, 0u, 0u },		  // 0622 ALEF MADDA
	{ ArabicJoinType::Right, 0xFE83u, 0xFE84u, 0u, 0u },		  // 0623 ALEF HAMZA ABOVE
	{ ArabicJoinType::Right, 0xFE85u, 0xFE86u, 0u, 0u },		  // 0624 WAW HAMZA
	{ ArabicJoinType::Right, 0xFE87u, 0xFE88u, 0u, 0u },		  // 0625 ALEF HAMZA BELOW
	{ ArabicJoinType::Dual, 0xFE89u, 0xFE8Au, 0xFE8Bu, 0xFE8Cu }, // 0626 YEH HAMZA
	{ ArabicJoinType::Right, 0xFE8Du, 0xFE8Eu, 0u, 0u },		  // 0627 ALEF
	{ ArabicJoinType::Dual, 0xFE8Fu, 0xFE90u, 0xFE91u, 0xFE92u }, // 0628 BEH
	{ ArabicJoinType::Right, 0xFE93u, 0xFE94u, 0u, 0u },		  // 0629 TEH MARBUTA
	{ ArabicJoinType::Dual, 0xFE95u, 0xFE96u, 0xFE97u, 0xFE98u }, // 062A TEH
	{ ArabicJoinType::Dual, 0xFE99u, 0xFE9Au, 0xFE9Bu, 0xFE9Cu }, // 062B THEH
	{ ArabicJoinType::Dual, 0xFE9Du, 0xFE9Eu, 0xFE9Fu, 0xFEA0u }, // 062C JEEM
	{ ArabicJoinType::Dual, 0xFEA1u, 0xFEA2u, 0xFEA3u, 0xFEA4u }, // 062D HAH
	{ ArabicJoinType::Dual, 0xFEA5u, 0xFEA6u, 0xFEA7u, 0xFEA8u }, // 062E KHAH
	{ ArabicJoinType::Right, 0xFEA9u, 0xFEAAu, 0u, 0u },		  // 062F DAL
	{ ArabicJoinType::Right, 0xFEABu, 0xFEACu, 0u, 0u },		  // 0630 THAL
	{ ArabicJoinType::Right, 0xFEADu, 0xFEAEu, 0u, 0u },		  // 0631 REH
	{ ArabicJoinType::Right, 0xFEAFu, 0xFEB0u, 0u, 0u },		  // 0632 ZAIN
	{ ArabicJoinType::Dual, 0xFEB1u, 0xFEB2u, 0xFEB3u, 0xFEB4u }, // 0633 SEEN
	{ ArabicJoinType::Dual, 0xFEB5u, 0xFEB6u, 0xFEB7u, 0xFEB8u }, // 0634 SHEEN
	{ ArabicJoinType::Dual, 0xFEB9u, 0xFEBAu, 0xFEBBu, 0xFEBCu }, // 0635 SAD
	{ ArabicJoinType::Dual, 0xFEBDu, 0xFEBEu, 0xFEBFu, 0xFEC0u }, // 0636 DAD
	{ ArabicJoinType::Dual, 0xFEC1u, 0xFEC2u, 0xFEC3u, 0xFEC4u }, // 0637 TAH
	{ ArabicJoinType::Dual, 0xFEC5u, 0xFEC6u, 0xFEC7u, 0xFEC8u }, // 0638 ZAH
	{ ArabicJoinType::Dual, 0xFEC9u, 0xFECAu, 0xFECBu, 0xFECCu }, // 0639 AIN
	{ ArabicJoinType::Dual, 0xFECDu, 0xFECEu, 0xFECFu, 0xFED0u }, // 063A GHAIN
	{ ArabicJoinType::None, 0u, 0u, 0u, 0u },					  // 063B
	{ ArabicJoinType::None, 0u, 0u, 0u, 0u },					  // 063C
	{ ArabicJoinType::None, 0u, 0u, 0u, 0u },					  // 063D
	{ ArabicJoinType::None, 0u, 0u, 0u, 0u },					  // 063E
	{ ArabicJoinType::None, 0u, 0u, 0u, 0u },					  // 063F
	{ ArabicJoinType::Dual, 0x0640u, 0x0640u, 0x0640u, 0x0640u }, // 0640 TATWEEL
	{ ArabicJoinType::Dual, 0xFED1u, 0xFED2u, 0xFED3u, 0xFED4u }, // 0641 FEH
	{ ArabicJoinType::Dual, 0xFED5u, 0xFED6u, 0xFED7u, 0xFED8u }, // 0642 QAF
	{ ArabicJoinType::Dual, 0xFED9u, 0xFEDAu, 0xFEDBu, 0xFEDCu }, // 0643 KAF
	{ ArabicJoinType::Dual, 0xFEDDu, 0xFEDEu, 0xFEDFu, 0xFEE0u }, // 0644 LAM
	{ ArabicJoinType::Dual, 0xFEE1u, 0xFEE2u, 0xFEE3u, 0xFEE4u }, // 0645 MEEM
	{ ArabicJoinType::Dual, 0xFEE5u, 0xFEE6u, 0xFEE7u, 0xFEE8u }, // 0646 NOON
	{ ArabicJoinType::Dual, 0xFEE9u, 0xFEEAu, 0xFEEBu, 0xFEECu }, // 0647 HEH
	{ ArabicJoinType::Right, 0xFEEDu, 0xFEEEu, 0u, 0u },		  // 0648 WAW
	{ ArabicJoinType::Right, 0xFEEFu, 0xFEF0u, 0u, 0u },		  // 0649 ALEF MAKSURA
	{ ArabicJoinType::Dual, 0xFEF1u, 0xFEF2u, 0xFEF3u, 0xFEF4u }, // 064A YEH
} };

[[nodiscard]] inline ArabicJoinType arabicJoinType( char32_t cp ) noexcept {
	if ( cp >= 0x0621u && cp <= 0x064Au ) {
		return kArabicFormsB[static_cast<size_t>( cp - 0x0621u )].joinType;
	}
	if ( cp == 0x200Du ) {
		return ArabicJoinType::Dual;
	}
	return ArabicJoinType::None;
}

[[nodiscard]] inline char32_t shapeArabicContextual( std::span<const DecodedCodepoint> cps, size_t idx ) noexcept {
	if ( idx >= cps.size() ) {
		return 0u;
	}
	const char32_t cp = cps[idx].cp;
	if ( cp < 0x0621u || cp > 0x064Au ) {
		return cp;
	}
	const ArabicFormsEntry& entry = kArabicFormsB[static_cast<size_t>( cp - 0x0621u )];
	if ( entry.isolated == 0u ) {
		return cp;
	}

	bool prevConnects = false;
	for ( size_t p = idx; p > 0u; --p ) {
		const char32_t pcp = cps[p - 1u].cp;
		if ( isCombiningMark( pcp ) ) {
			continue;
		}
		prevConnects = ( arabicJoinType( pcp ) == ArabicJoinType::Dual );
		break;
	}

	bool nextConnects = false;
	for ( size_t q = idx + 1u; q < cps.size(); ++q ) {
		const char32_t ncp = cps[q].cp;
		if ( isCombiningMark( ncp ) ) {
			continue;
		}
		const ArabicJoinType jt = arabicJoinType( ncp );
		nextConnects = ( jt == ArabicJoinType::Right || jt == ArabicJoinType::Dual );
		break;
	}

	if ( entry.joinType == ArabicJoinType::Dual ) {
		if ( prevConnects && nextConnects && entry.medialForm != 0u ) {
			return entry.medialForm;
		}
		if ( prevConnects && entry.finalForm != 0u ) {
			return entry.finalForm;
		}
		if ( nextConnects && entry.initialForm != 0u ) {
			return entry.initialForm;
		}
		return entry.isolated;
	}
	if ( entry.joinType == ArabicJoinType::Right ) {
		return ( prevConnects && entry.finalForm != 0u ) ? entry.finalForm : entry.isolated;
	}
	return entry.isolated;
}

[[nodiscard]] inline uint8_t classifyBidi( char32_t cp ) noexcept {
	if ( cp == U'\n' || cp == U'\r' || cp == 0x0085u || cp == 0x2029u ) {
		return kBidiB;
	}
	if ( isCombiningMark( cp ) || cp == 0x200Cu || cp == 0x200Du ) {
		return kBidiNSM;
	}
	if ( cp == U' ' || cp == U'\t' || cp == 0x00A0u || ( cp >= 0x2000u && cp <= 0x200Au ) ) {
		return kBidiWS;
	}
	if ( cp >= U'0' && cp <= U'9' ) {
		return kBidiEN;
	}
	if ( ( cp >= 0x0660u && cp <= 0x0669u ) || ( cp >= 0x06F0u && cp <= 0x06F9u ) ) {
		return kBidiAN;
	}
	if ( cp == U'+' || cp == U'-' ) {
		return kBidiES;
	}
	if ( cp == U'$' || cp == U'%' || cp == U'#' || cp == 0x20ACu || cp == 0x00A3u || cp == 0x00A5u ) {
		return kBidiET;
	}
	if ( cp == U',' || cp == U'.' || cp == U':' || cp == U'/' ) {
		return kBidiCS;
	}
	if ( ( cp >= 0x0590u && cp <= 0x05FFu ) || ( cp >= 0x0700u && cp <= 0x074Fu ) ||
		 ( cp >= 0x0780u && cp <= 0x07FFu ) || ( cp >= 0xFB1Du && cp <= 0xFB4Fu ) || cp == 0x200Fu ) {
		return kBidiR;
	}
	if ( ( cp >= 0x0600u && cp <= 0x06FFu ) || ( cp >= 0x0750u && cp <= 0x077Fu ) ||
		 ( cp >= 0x08A0u && cp <= 0x08FFu ) || ( cp >= 0xFB50u && cp <= 0xFDFFu ) ||
		 ( cp >= 0xFE70u && cp <= 0xFEFFu ) ) {
		return kBidiAL;
	}
	if ( ( cp >= 0x21u && cp <= 0x2Fu ) || ( cp >= 0x3Au && cp <= 0x40u ) ||
		 ( cp >= 0x5Bu && cp <= 0x60u ) || ( cp >= 0x7Bu && cp <= 0x7Eu ) ||
		 ( cp >= 0x2010u && cp <= 0x206Fu ) || cp == 0x00ABu || cp == 0x00BBu ) {
		return kBidiON;
	}
	return kBidiL;
}

[[nodiscard]] inline char32_t mirrorBracket( char32_t cp, bool& mirrored ) noexcept {
	mirrored = true;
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
			mirrored = false;
			return cp;
	}
}

[[nodiscard]] inline bool isCjkIdeograph( char32_t cp ) noexcept {
	return ( cp >= 0x3040u && cp <= 0x30FFu ) || ( cp >= 0x3400u && cp <= 0x4DBFu ) ||
		   ( cp >= 0x4E00u && cp <= 0x9FFFu ) || ( cp >= 0xAC00u && cp <= 0xD7AFu ) ||
		   ( cp >= 0xF900u && cp <= 0xFAFFu );
}

[[nodiscard]] inline bool isLineBreakClosingPunct( char32_t cp ) noexcept {
	return cp == U'.' || cp == U',' || cp == U'!' || cp == U'?' || cp == U';' || cp == U':' ||
		   cp == U')' || cp == U']' || cp == U'}' || cp == 0x3001u || cp == 0x3002u || cp == 0x300Du ||
		   cp == 0x300Fu || cp == 0xFF0Cu || cp == 0xFF0Eu;
}

[[nodiscard]] inline bool isLineBreakOpeningPunct( char32_t cp ) noexcept {
	return cp == U'(' || cp == U'[' || cp == U'{' || cp == 0x300Cu || cp == 0x300Eu || cp == 0xFF08u;
}

[[nodiscard]] inline bool isWhitespaceCp( char32_t cp ) noexcept {
	return cp == U' ' || cp == U'\t' || ( cp >= 0x2000u && cp <= 0x200Au );
}

[[nodiscard]] inline bool isHardBreakCp( char32_t cp ) noexcept {
	return cp == U'\n' || cp == U'\r' || cp == 0x0085u || cp == 0x2028u || cp == 0x2029u;
}

// Resolves UAX #9 paragraph embedding level & per-character implicit BiDi levels (0 allocs!).
inline void resolveBidiLevels( std::span<const DecodedCodepoint> cps, TextDirection baseDir,
							   bool enableBidi, uint8_t& outParagraphLevel, std::vector<uint8_t>& types,
							   std::vector<uint8_t>& origTypes, std::vector<uint8_t>& levels ) {
	const size_t n = cps.size();
	types.resize( n );
	origTypes.resize( n );
	levels.resize( n );

	if ( !enableBidi ) {
		outParagraphLevel = ( baseDir == TextDirection::Rtl ) ? 1u : 0u;
		std::fill( levels.begin(), levels.end(), outParagraphLevel );
		std::fill( origTypes.begin(), origTypes.end(), outParagraphLevel == 0u ? kBidiL : kBidiR );
		return;
	}

	for ( size_t i = 0u; i < n; ++i ) {
		const uint8_t c = classifyBidi( cps[i].cp );
		types[i] = c;
		origTypes[i] = c;
	}

	// P2 / P3: Determine paragraph embedding level.
	if ( baseDir == TextDirection::Ltr ) {
		outParagraphLevel = 0u;
	} else if ( baseDir == TextDirection::Rtl ) {
		outParagraphLevel = 1u;
	} else {
		outParagraphLevel = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			if ( types[i] == kBidiL ) {
				outParagraphLevel = 0u;
				break;
			}
			if ( types[i] == kBidiR || types[i] == kBidiAL ) {
				outParagraphLevel = 1u;
				break;
			}
		}
	}

	const uint8_t sos = ( outParagraphLevel == 0u ) ? kBidiL : kBidiR;

	// W1: NSM takes previous type
	for ( size_t i = 0u; i < n; ++i ) {
		if ( types[i] == kBidiNSM ) {
			types[i] = ( i == 0u ) ? sos : types[i - 1u];
		}
	}
	// W2: EN -> AN when preceded by AL
	uint8_t lastStrong = sos;
	for ( size_t i = 0u; i < n; ++i ) {
		if ( types[i] == kBidiL || types[i] == kBidiR || types[i] == kBidiAL ) {
			lastStrong = types[i];
		} else if ( types[i] == kBidiEN && lastStrong == kBidiAL ) {
			types[i] = kBidiAN;
		}
	}
	// W3: AL -> R
	for ( size_t i = 0u; i < n; ++i ) {
		if ( types[i] == kBidiAL ) {
			types[i] = kBidiR;
		}
	}
	// W4: Single ES between EN, CS between EN or AN
	for ( size_t i = 1u; i + 1u < n; ++i ) {
		if ( types[i] == kBidiES && types[i - 1u] == kBidiEN && types[i + 1u] == kBidiEN ) {
			types[i] = kBidiEN;
		} else if ( types[i] == kBidiCS && types[i - 1u] == types[i + 1u] &&
					( types[i - 1u] == kBidiEN || types[i - 1u] == kBidiAN ) ) {
			types[i] = types[i - 1u];
		}
	}
	// W5: ET adjacent to EN -> EN
	for ( size_t i = 0u; i < n; ++i ) {
		if ( types[i] != kBidiET ) {
			continue;
		}
		size_t j = i;
		while ( j < n && types[j] == kBidiET ) {
			++j;
		}
		const bool leftEn = ( i > 0u && types[i - 1u] == kBidiEN );
		const bool rightEn = ( j < n && types[j] == kBidiEN );
		if ( leftEn || rightEn ) {
			for ( size_t k = i; k < j; ++k ) {
				types[k] = kBidiEN;
			}
		}
		i = j - 1u;
	}
	// W6: Remaining ES, ET, CS -> ON
	for ( size_t i = 0u; i < n; ++i ) {
		if ( types[i] == kBidiES || types[i] == kBidiET || types[i] == kBidiCS ) {
			types[i] = kBidiON;
		}
	}
	// W7: EN preceded by strong L -> L
	lastStrong = sos;
	for ( size_t i = 0u; i < n; ++i ) {
		if ( types[i] == kBidiL || types[i] == kBidiR ) {
			lastStrong = types[i];
		} else if ( types[i] == kBidiEN && lastStrong == kBidiL ) {
			types[i] = kBidiL;
		}
	}

	// N0: Paired bracket resolution (UAX #9 Section 3.3.5, zero-alloc stack).
	{
		struct BracketEntry {
			size_t openIdx;
			char32_t expectedClose;
		};
		std::array<BracketEntry, 64> stack{};
		size_t sp = 0u;
		auto strongDirOf = []( uint8_t t ) noexcept -> uint8_t {
			if ( t == kBidiL ) {
				return kBidiL;
			}
			if ( t == kBidiR || t == kBidiEN || t == kBidiAN ) {
				return kBidiR;
			}
			return kBidiON;
		};
		for ( size_t i = 0u; i < n; ++i ) {
			const char32_t cp = cps[i].cp;
			char32_t closeChar = 0u;
			if ( cp == U'(' ) {
				closeChar = U')';
			} else if ( cp == U'[' ) {
				closeChar = U']';
			} else if ( cp == U'{' ) {
				closeChar = U'}';
			}
			if ( closeChar != 0u ) {
				if ( sp < stack.size() ) {
					stack[sp++] = BracketEntry{ i, closeChar };
				}
				continue;
			}
			if ( cp == U')' || cp == U']' || cp == U'}' ) {
				for ( size_t s = sp; s > 0u; --s ) {
					if ( stack[s - 1u].expectedClose == cp ) {
						const size_t openIdx = stack[s - 1u].openIdx;
						sp = s - 1u;
						bool hasEmbed = false;
						bool hasOpposite = false;
						const uint8_t opp = ( sos == kBidiL ) ? kBidiR : kBidiL;
						for ( size_t k = openIdx + 1u; k < i; ++k ) {
							const uint8_t sd = strongDirOf( types[k] );
							if ( sd == sos ) {
								hasEmbed = true;
							} else if ( sd == opp ) {
								hasOpposite = true;
							}
						}
						uint8_t resolved = kBidiON;
						if ( hasEmbed ) {
							resolved = sos;
						} else if ( hasOpposite ) {
							uint8_t ctxStrong = sos;
							for ( size_t k = openIdx; k > 0u; --k ) {
								const uint8_t sd = strongDirOf( types[k - 1u] );
								if ( sd != kBidiON ) {
									ctxStrong = sd;
									break;
								}
							}
							resolved = ( ctxStrong == opp ) ? opp : sos;
						}
						if ( resolved != kBidiON ) {
							types[openIdx] = resolved;
							types[i] = resolved;
						}
						break;
					}
				}
			}
		}
	}

	// N1 & N2: Resolve neutral sequences (WS / ON / B)
	auto isNeutral = []( uint8_t t ) noexcept { return t == kBidiWS || t == kBidiON || t == kBidiB; };
	auto strongForN1 = []( uint8_t t ) noexcept -> uint8_t {
		return ( t == kBidiEN || t == kBidiAN ) ? kBidiR : t;
	};
	for ( size_t i = 0u; i < n; ++i ) {
		if ( !isNeutral( types[i] ) ) {
			continue;
		}
		size_t j = i;
		while ( j < n && isNeutral( types[j] ) ) {
			++j;
		}
		const uint8_t leftS = ( i == 0u ) ? sos : strongForN1( types[i - 1u] );
		const uint8_t rightS = ( j >= n ) ? sos : strongForN1( types[j] );
		const uint8_t resolved = ( leftS == rightS ) ? leftS : sos;
		for ( size_t k = i; k < j; ++k ) {
			types[k] = resolved;
		}
		i = j - 1u;
	}

	// I1 & I2: Implicit embedding levels
	for ( size_t i = 0u; i < n; ++i ) {
		uint8_t lvl = outParagraphLevel;
		if ( ( outParagraphLevel & 1u ) == 0u ) {
			if ( types[i] == kBidiR ) {
				lvl = static_cast<uint8_t>( outParagraphLevel + 1u );
			} else if ( types[i] == kBidiAN || types[i] == kBidiEN ) {
				lvl = static_cast<uint8_t>( outParagraphLevel + 2u );
			}
		} else {
			if ( types[i] == kBidiL || types[i] == kBidiEN || types[i] == kBidiAN ) {
				lvl = static_cast<uint8_t>( outParagraphLevel + 1u );
			}
		}
		levels[i] = lvl;
	}
}

// Reorders logical range [lineStart..lineEnd) into visual L->R indices via UAX #9 L1 + L2 (0 allocs!).
inline void reorderLineVisual( size_t lineStart, size_t lineEnd, uint8_t paragraphLevel,
							   std::span<const uint8_t> origTypes, std::vector<uint8_t>& levels,
							   std::vector<uint32_t>& outOrder ) {
	outOrder.clear();
	if ( lineStart >= lineEnd ) {
		return;
	}
	// L1: Reset trailing whitespace on this line back to paragraph embedding level.
	for ( size_t i = lineEnd; i > lineStart; --i ) {
		const size_t idx = i - 1u;
		if ( origTypes[idx] == kBidiWS || origTypes[idx] == kBidiB ) {
			levels[idx] = paragraphLevel;
		} else {
			break;
		}
	}

	const size_t count = lineEnd - lineStart;
	outOrder.resize( count );
	uint8_t maxLevel = 0u;
	uint8_t minOddLevel = 255u;
	for ( size_t k = 0u; k < count; ++k ) {
		outOrder[k] = static_cast<uint32_t>( lineStart + k );
		const uint8_t lv = levels[lineStart + k];
		if ( lv > maxLevel ) {
			maxLevel = lv;
		}
		if ( ( lv & 1u ) != 0u && lv < minOddLevel ) {
			minOddLevel = lv;
		}
	}

	if ( minOddLevel == 255u || maxLevel == 0u ) {
		return;
	}

	// L2: Reverse contiguous sequences with level >= L, from maxLevel down to minOddLevel.
	for ( int lv = static_cast<int>( maxLevel ); lv >= static_cast<int>( minOddLevel ); --lv ) {
		size_t i = 0u;
		while ( i < count ) {
			if ( levels[outOrder[i]] < static_cast<uint8_t>( lv ) ) {
				++i;
				continue;
			}
			size_t j = i + 1u;
			while ( j < count && levels[outOrder[j]] >= static_cast<uint8_t>( lv ) ) {
				++j;
			}
			std::reverse( outOrder.begin() + static_cast<ptrdiff_t>( i ),
						  outOrder.begin() + static_cast<ptrdiff_t>( j ) );
			i = j;
		}
	}
}

} // namespace unicode_detail

class TextShaperAndLayoutEngine {
public:
	TextShaperAndLayoutEngine() = default;
	explicit TextShaperAndLayoutEngine( const FontAndTextEngineConfig& cfg ) : cfg_( cfg ) {}

	void configure( const FontAndTextEngineConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const FontAndTextEngineConfig& config() const noexcept { return cfg_; }

	// Layouts UTF-8 text into reusable caller-owned TextLayoutBuffer (0 steady-state allocations!).
	void layoutTextUtf8( const SfntFontFace& font, std::string_view utf8, const TextLayoutStyle& style,
						 TextLayoutBuffer& buf ) const {
		buf.clearForLayout();
		buf.totalSrcBytes = static_cast<uint32_t>( utf8.size() );
		unicode_detail::decodeUtf8( utf8, buf.decoded );
		layoutDecoded( font, style, buf );
	}

	// Layouts UTF-16 text into reusable caller-owned TextLayoutBuffer (0 steady-state allocations!).
	void layoutTextUtf16( const SfntFontFace& font, std::u16string_view utf16, const TextLayoutStyle& style,
						  TextLayoutBuffer& buf ) const {
		buf.clearForLayout();
		buf.totalSrcBytes = static_cast<uint32_t>( utf16.size() );
		unicode_detail::decodeUtf16( utf16, buf.decoded );
		layoutDecoded( font, style, buf );
	}

	// Fast zero-alloc single-line measurement (exact advance + kerning + ligatures).
	[[nodiscard]] simd_float2 measureSingleLineUtf8( const SfntFontFace& font, std::string_view utf8,
													 float fontSizePx, TextLayoutBuffer& scratch,
													 bool enableKerning = true,
													 bool enableLigatures = true ) const {
		TextLayoutStyle style{};
		style.fontSizePx = fontSizePx;
		style.maxWidthPx = 0.0f;
		style.lineHeightScale = cfg_.defaultLineHeightScale;
		style.enableKerning = enableKerning && cfg_.enableKerning;
		style.enableLigatures = enableLigatures && cfg_.enableLigatures;
		style.enableBidi = cfg_.enableBidi;
		style.tabStopSpaces = cfg_.tabStopSpaces;
		layoutTextUtf8( font, utf8, style, scratch );
		return simd_float2{ scratch.totalWidthPx, scratch.totalHeightPx };
	}

	// Emits subpixel-exact FtGlyphQuad instances into caller-owned outQuads (0 allocs when cached!).
	[[nodiscard]] std::span<const FtGlyphQuad>
	emitGlyphQuads( const TextLayoutBuffer& layout, const MsdfGlyphAtlas& atlas, uint32_t fontId,
					float originXPx, float originYPx, float fontSizePx, simd_float4 clipRectPx,
					simd_float4 fillColor, std::vector<FtGlyphQuad>& outQuads,
					simd_float4 outlineColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
					float outlineWidthPx = 0.0f,
					simd_float4 effectColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
					simd_float2 shadowOffsetPx = simd_float2{ 0.0f, 0.0f }, float shadowSoftnessPx = 0.0f,
					float glowRadiusPx = 0.0f, float opacity = 1.0f ) const {
		outQuads.clear();
		for ( const LayoutGlyph& g : layout.glyphs ) {
			if ( g.isWhitespace || g.glyphId == 0u ) {
				continue;
			}
			const AtlasGlyphEntry* slot = atlas.findGlyph( fontId, g.glyphId, kFtRasterModeMtsdf );
			if ( slot == nullptr || !slot->hasInk ) {
				continue;
			}
			const float gx = originXPx + g.penXPx + slot->planeBounds.x * fontSizePx;
			const float gy = originYPx + g.baselineYPx - slot->planeBounds.w * fontSizePx;
			const float gw = ( slot->planeBounds.z - slot->planeBounds.x ) * fontSizePx;
			const float gh = ( slot->planeBounds.w - slot->planeBounds.y ) * fontSizePx;
			if ( gw <= 0.0f || gh <= 0.0f ) {
				continue;
			}
			FtGlyphQuad q{};
			q.rectPx = simd_float4{ gx, gy, gw, gh };
			q.uvRect = slot->uvRect;
			q.clipRectPx = clipRectPx;
			q.fillColor = fillColor;
			q.outlineColor = outlineColor;
			q.effectColor = effectColor;
			q.params = simd_float4{ slot->pxRange, outlineWidthPx, shadowSoftnessPx, opacity };
			q.effectParams = simd_float4{ shadowOffsetPx.x, shadowOffsetPx.y, glowRadiusPx, 0.5f };
			outQuads.push_back( q );
		}
		return outQuads;
	}

	// Convenience overload writing directly into layout.quads (strictly zero allocations!).
	[[nodiscard]] std::span<const FtGlyphQuad>
	emitGlyphQuads( TextLayoutBuffer& layout, const MsdfGlyphAtlas& atlas, uint32_t fontId,
					float originXPx, float originYPx, float fontSizePx, simd_float4 clipRectPx,
					simd_float4 fillColor, simd_float4 outlineColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
					float outlineWidthPx = 0.0f,
					simd_float4 effectColor = simd_float4{ 0.0f, 0.0f, 0.0f, 0.0f },
					simd_float2 shadowOffsetPx = simd_float2{ 0.0f, 0.0f }, float shadowSoftnessPx = 0.0f,
					float glowRadiusPx = 0.0f, float opacity = 1.0f ) const {
		return emitGlyphQuads( layout, atlas, fontId, originXPx, originYPx, fontSizePx, clipRectPx, fillColor,
							   layout.quads, outlineColor, outlineWidthPx, effectColor, shadowOffsetPx,
							   shadowSoftnessPx, glowRadiusPx, opacity );
	}

	// Span-based core hit-testing (shared by both TextLayoutBuffer and UiLayoutEngine cached runs!).
	[[nodiscard]] static TextHitResult
	hitTestSpan( std::span<const LayoutLine> lines, std::span<const LayoutGlyph> glyphs,
				 std::span<const DecodedCodepoint> decoded, uint32_t totalSrcBytes, uint8_t paragraphLevel,
				 float lineHeightPx, float xPx, float yPx ) noexcept {
		TextHitResult res{};
		res.caretHeightPx = lineHeightPx;
		if ( lines.empty() ) {
			return res;
		}
		uint32_t lineIdx = 0u;
		for ( uint32_t li = 0u; li < static_cast<uint32_t>( lines.size() ); ++li ) {
			const LayoutLine& ln = lines[li];
			if ( yPx < ln.topPx + ln.heightPx || li + 1u == lines.size() ) {
				lineIdx = li;
				break;
			}
		}
		const LayoutLine& ln = lines[lineIdx];
		res.lineIndex = lineIdx;
		res.caretTopPx = ln.topPx;
		res.caretHeightPx = ln.heightPx;
		res.isRtl = ( paragraphLevel & 1u ) != 0u;

		auto srcOff = [&]( uint32_t cpIdx ) noexcept -> uint32_t {
			return ( cpIdx < decoded.size() ) ? decoded[cpIdx].srcOffset : totalSrcBytes;
		};

		if ( ln.glyphCount == 0u || ln.glyphStart >= glyphs.size() ) {
			res.logicalCodepointIndex = ln.logicalStartCp;
			res.srcOffset = srcOff( ln.logicalStartCp );
			res.caretXPx = ln.xOffsetPx;
			return res;
		}

		const uint32_t gBegin = ln.glyphStart;
		const uint32_t gEnd = std::min<uint32_t>( ln.glyphStart + ln.glyphCount, static_cast<uint32_t>( glyphs.size() ) );

		// Find first non-combining base glyph on this line.
		uint32_t firstBase = gBegin;
		while ( firstBase < gEnd && glyphs[firstBase].isCombiningMark ) {
			++firstBase;
		}
		if ( firstBase >= gEnd ) {
			res.logicalCodepointIndex = ln.logicalStartCp;
			res.srcOffset = srcOff( ln.logicalStartCp );
			res.caretXPx = ln.xOffsetPx;
			return res;
		}

		if ( xPx <= glyphs[firstBase].penXPx ) {
			const LayoutGlyph& first = glyphs[firstBase];
			res.isRtl = first.isRtl;
			res.isTrailing = first.isRtl;
			res.logicalCodepointIndex = first.isRtl ? ( first.logicalCpIndex + first.clusterLen ) : first.logicalCpIndex;
			res.caretXPx = first.penXPx;
			res.srcOffset = srcOff( res.logicalCodepointIndex );
			return res;
		}

		for ( uint32_t gi = firstBase; gi < gEnd; ++gi ) {
			const LayoutGlyph& g = glyphs[gi];
			if ( g.isCombiningMark ) {
				continue;
			}
			uint32_t nextBase = gi + 1u;
			while ( nextBase < gEnd && glyphs[nextBase].isCombiningMark ) {
				++nextBase;
			}
			const float left = g.penXPx;
			const float right =
				( nextBase < gEnd ) ? std::max( left, glyphs[nextBase].penXPx ) : ( g.penXPx + g.advancePx );
			if ( xPx <= right || nextBase >= gEnd ) {
				const float mid = 0.5f * ( left + right );
				const bool onRightHalf = ( xPx >= mid );
				res.isRtl = g.isRtl;
				if ( !g.isRtl ) {
					res.isTrailing = onRightHalf;
					res.logicalCodepointIndex = onRightHalf ? ( g.logicalCpIndex + g.clusterLen ) : g.logicalCpIndex;
					res.caretXPx = onRightHalf ? right : left;
				} else {
					res.isTrailing = !onRightHalf;
					res.logicalCodepointIndex = onRightHalf ? g.logicalCpIndex : ( g.logicalCpIndex + g.clusterLen );
					res.caretXPx = onRightHalf ? right : left;
				}
				res.srcOffset = srcOff( res.logicalCodepointIndex );
				return res;
			}
		}
		return res;
	}

	// Subpixel cursor hit-testing: screen (xPx, yPx) relative to text origin -> exact logical codepoint & caret!
	[[nodiscard]] TextHitResult hitTest( const TextLayoutBuffer& layout, float xPx, float yPx ) const noexcept {
		return hitTestSpan( layout.lines, layout.glyphs, layout.decoded, layout.totalSrcBytes, layout.paragraphLevel,
							layout.lineHeightPx, xPx, yPx );
	}

	// Span-based exact caret positioning (shared by TextLayoutBuffer and UiLayoutEngine!).
	[[nodiscard]] static TextCaretRect
	caretPositionSpan( std::span<const LayoutLine> lines, std::span<const LayoutGlyph> glyphs,
					   uint32_t totalCodepoints, uint8_t paragraphLevel, float lineHeightPx,
					   uint32_t logicalCpIndex ) noexcept {
		TextCaretRect r{};
		r.height = lineHeightPx;
		if ( lines.empty() ) {
			return r;
		}
		const uint32_t clamped = std::min( logicalCpIndex, totalCodepoints );

		for ( uint32_t li = 0u; li < static_cast<uint32_t>( lines.size() ); ++li ) {
			const LayoutLine& ln = lines[li];
			if ( clamped < ln.logicalStartCp ) {
				continue;
			}
			const bool isLastLine = ( li + 1u == lines.size() );
			const bool nextStartsHere =
				( !isLastLine && lines[li + 1u].logicalStartCp == clamped && clamped == ln.logicalEndCp );
			if ( nextStartsHere ) {
				continue;
			}
			if ( clamped <= ln.logicalEndCp || isLastLine ) {
				r.lineIndex = li;
				r.y = ln.topPx;
				r.height = ln.heightPx;
				r.x = ln.xOffsetPx;
				r.isRtl = ( paragraphLevel & 1u ) != 0u;

				const uint32_t gBegin = ln.glyphStart;
				const uint32_t gEnd =
					std::min<uint32_t>( ln.glyphStart + ln.glyphCount, static_cast<uint32_t>( glyphs.size() ) );
				for ( uint32_t gi = gBegin; gi < gEnd; ++gi ) {
					const LayoutGlyph& g = glyphs[gi];
					if ( g.isCombiningMark || g.clusterLen == 0u ) {
						continue;
					}
					if ( clamped >= g.logicalCpIndex && clamped < g.logicalCpIndex + g.clusterLen ) {
						// Combining-mark clusters stay snapped at cluster start; ligatures interpolate cleanly.
						const bool hasAttachedMark = ( gi + 1u < gEnd && glyphs[gi + 1u].isCombiningMark );
						const float frac = hasAttachedMark
											   ? 0.0f
											   : ( static_cast<float>( clamped - g.logicalCpIndex ) /
												   static_cast<float>( std::max<uint16_t>( 1u, g.clusterLen ) ) );
						r.isRtl = g.isRtl;
						r.x = g.isRtl ? ( g.penXPx + g.advancePx * ( 1.0f - frac ) )
									  : ( g.penXPx + g.advancePx * frac );
						return r;
					}
				}
				for ( uint32_t gi = gBegin; gi < gEnd; ++gi ) {
					const LayoutGlyph& g = glyphs[gi];
					if ( g.isCombiningMark || g.clusterLen == 0u ) {
						continue;
					}
					if ( g.logicalCpIndex + g.clusterLen == clamped ) {
						r.isRtl = g.isRtl;
						r.x = g.isRtl ? g.penXPx : ( g.penXPx + g.advancePx );
						return r;
					}
				}
				for ( uint32_t gi = gEnd; gi > gBegin; --gi ) {
					const LayoutGlyph& last = glyphs[gi - 1u];
					if ( !last.isCombiningMark ) {
						r.isRtl = last.isRtl;
						r.x = last.isRtl ? last.penXPx : ( last.penXPx + last.advancePx );
						break;
					}
				}
				return r;
			}
		}
		return r;
	}

	// Exact inverse of hitTest: logical codepoint index [0..totalCodepoints] -> subpixel caret rect.
	[[nodiscard]] TextCaretRect caretPosition( const TextLayoutBuffer& layout,
											   uint32_t logicalCpIndex ) const noexcept {
		return caretPositionSpan( layout.lines, layout.glyphs, layout.totalCodepoints, layout.paragraphLevel,
								  layout.lineHeightPx, logicalCpIndex );
	}

	// Span-based merged per-line visual selection rects (shared by TextLayoutBuffer and UiLayoutEngine!).
	static void selectionRectsSpan( std::span<const LayoutLine> lines, std::span<const LayoutGlyph> glyphs,
									uint32_t selStartCp, uint32_t selEndCp,
									std::vector<TextSelectionRect>& outRects ) {
		outRects.clear();
		if ( selStartCp == selEndCp || lines.empty() ) {
			return;
		}
		const uint32_t lo = std::min( selStartCp, selEndCp );
		const uint32_t hi = std::max( selStartCp, selEndCp );

		for ( uint32_t li = 0u; li < static_cast<uint32_t>( lines.size() ); ++li ) {
			const LayoutLine& ln = lines[li];
			if ( ln.logicalEndCp <= lo || ln.logicalStartCp >= hi ) {
				continue;
			}
			const uint32_t gBegin = ln.glyphStart;
			const uint32_t gEnd =
				std::min<uint32_t>( ln.glyphStart + ln.glyphCount, static_cast<uint32_t>( glyphs.size() ) );
			bool inSpan = false;
			float spanX0 = 0.0f;
			float spanX1 = 0.0f;
			for ( uint32_t gi = gBegin; gi < gEnd; ++gi ) {
				const LayoutGlyph& g = glyphs[gi];
				if ( g.isCombiningMark || g.clusterLen == 0u ) {
					continue;
				}
				const uint32_t gLo = g.logicalCpIndex;
				const uint32_t gHi = g.logicalCpIndex + g.clusterLen;
				const bool selected = ( gHi > lo && gLo < hi );
				if ( selected ) {
					const float x0 = g.penXPx;
					const float x1 = g.penXPx + g.advancePx;
					if ( !inSpan ) {
						inSpan = true;
						spanX0 = x0;
						spanX1 = x1;
					} else if ( x0 <= spanX1 + 0.5f ) {
						spanX1 = std::max( spanX1, x1 );
					} else {
						outRects.push_back( TextSelectionRect{ spanX0, ln.topPx, spanX1 - spanX0, ln.heightPx, li } );
						spanX0 = x0;
						spanX1 = x1;
					}
				} else if ( inSpan ) {
					outRects.push_back( TextSelectionRect{ spanX0, ln.topPx, spanX1 - spanX0, ln.heightPx, li } );
					inSpan = false;
				}
			}
			if ( inSpan ) {
				outRects.push_back( TextSelectionRect{ spanX0, ln.topPx, spanX1 - spanX0, ln.heightPx, li } );
			}
		}
	}

	// Emits merged per-line visual selection rectangles for [selStartCp..selEndCp) (0 allocs!).
	void selectionRects( const TextLayoutBuffer& layout, uint32_t selStartCp, uint32_t selEndCp,
						 std::vector<TextSelectionRect>& outRects ) const {
		selectionRectsSpan( layout.lines, layout.glyphs, selStartCp, selEndCp, outRects );
	}

	// UAX #29 cluster-atomic caret stepping (never splits combining marks, CRLF, or ZWJ clusters!).
	[[nodiscard]] static uint32_t nextCaretIndexSpan( std::span<const GraphemeClusterSpan> clusters,
													  uint32_t totalCodepoints, uint32_t logicalCpIndex ) noexcept {
		if ( logicalCpIndex >= totalCodepoints ) {
			return totalCodepoints;
		}
		for ( const GraphemeClusterSpan& c : clusters ) {
			const uint32_t cEnd = c.startCp + c.cpCount;
			if ( logicalCpIndex < cEnd ) {
				return std::min( cEnd, totalCodepoints );
			}
		}
		return totalCodepoints;
	}

	[[nodiscard]] static uint32_t prevCaretIndexSpan( std::span<const GraphemeClusterSpan> clusters,
													  uint32_t totalCodepoints, uint32_t logicalCpIndex ) noexcept {
		if ( logicalCpIndex == 0u || clusters.empty() ) {
			return 0u;
		}
		const uint32_t clamped = std::min( logicalCpIndex, totalCodepoints );
		for ( size_t i = clusters.size(); i > 0u; --i ) {
			const GraphemeClusterSpan& c = clusters[i - 1u];
			if ( c.startCp < clamped ) {
				return c.startCp;
			}
		}
		return 0u;
	}

	[[nodiscard]] static uint32_t snapCaretToClusterSpan( std::span<const GraphemeClusterSpan> clusters,
														  uint32_t totalCodepoints,
														  uint32_t logicalCpIndex ) noexcept {
		if ( logicalCpIndex >= totalCodepoints ) {
			return totalCodepoints;
		}
		for ( const GraphemeClusterSpan& c : clusters ) {
			if ( logicalCpIndex >= c.startCp && logicalCpIndex < c.startCp + c.cpCount ) {
				return c.startCp;
			}
		}
		return logicalCpIndex;
	}

	[[nodiscard]] uint32_t nextCaretIndex( const TextLayoutBuffer& layout, uint32_t logicalCpIndex ) const noexcept {
		return nextCaretIndexSpan( layout.clusters, layout.totalCodepoints, logicalCpIndex );
	}

	[[nodiscard]] uint32_t prevCaretIndex( const TextLayoutBuffer& layout, uint32_t logicalCpIndex ) const noexcept {
		return prevCaretIndexSpan( layout.clusters, layout.totalCodepoints, logicalCpIndex );
	}

	[[nodiscard]] uint32_t snapCaretToCluster( const TextLayoutBuffer& layout,
											   uint32_t logicalCpIndex ) const noexcept {
		return snapCaretToClusterSpan( layout.clusters, layout.totalCodepoints, logicalCpIndex );
	}

private:
	void layoutDecoded( const SfntFontFace& font, const TextLayoutStyle& style, TextLayoutBuffer& buf ) const {
		const float fontSize = std::max( 1.0f, style.fontSizePx );
		const float invUpem = 1.0f / static_cast<float>( std::max<uint16_t>( 1u, font.metrics().unitsPerEm ) );
		const float pxScale = fontSize * invUpem;
		buf.ascentPx = static_cast<float>( font.metrics().ascent ) * pxScale;
		buf.descentPx = static_cast<float>( font.metrics().descent ) * pxScale;
		const float rawLineH = ( buf.ascentPx - buf.descentPx ) + static_cast<float>( font.metrics().lineGap ) * pxScale;
		buf.lineHeightPx = std::max( fontSize * style.lineHeightScale, rawLineH );
		buf.totalCodepoints = static_cast<uint32_t>( buf.decoded.size() );

		const size_t n = buf.decoded.size();
		if ( n == 0u ) {
			buf.lines.push_back( LayoutLine{ 0u, 0u, 0u, 0u, 0.0f, 0.0f, 0.0f, buf.ascentPx, buf.lineHeightPx, false } );
			buf.totalHeightPx = buf.lineHeightPx;
			return;
		}

		// 0. Segment UAX #29 extended grapheme clusters (combining marks, CRLF, ZWJ, flags).
		unicode_detail::segmentGraphemeClusters( buf.decoded, buf.clusters );

		// 1. Resolve UAX #9 BiDi paragraph & character levels.
		const bool doBidi = style.enableBidi && cfg_.enableBidi;
		unicode_detail::resolveBidiLevels( buf.decoded, style.baseDirection, doBidi, buf.paragraphLevel,
										   buf.bidiTypes, buf.bidiOrigTypes, buf.bidiLevels );

		// 2. Compute per-codepoint nominal widths & UAX #14 break opportunities.
		const uint16_t spaceGlyph = font.codepointToGlyph( U' ' );
		const float spaceAdvPx =
			( spaceGlyph != 0u ) ? ( static_cast<float>( font.horizontalMetrics( spaceGlyph ).advanceWidth ) * pxScale )
								 : ( fontSize * 0.28f );
		const uint16_t hyphenGlyph = font.codepointToGlyph( U'-' );
		const float hyphenAdvPx =
			( hyphenGlyph != 0u )
				? ( static_cast<float>( font.horizontalMetrics( hyphenGlyph ).advanceWidth ) * pxScale )
				: ( fontSize * 0.35f );
		const float tabWidthPx = spaceAdvPx * static_cast<float>( std::max<uint32_t>( 1u, style.tabStopSpaces ) );

		buf.breakOpp.resize( n, 0u );
		buf.prefixWidth.resize( n + 1u, 0.0f );
		buf.prefixWidth[0] = 0.0f;

		const bool doKern = style.enableKerning && cfg_.enableKerning;
		uint16_t prevG = 0u;
		for ( size_t i = 0u; i < n; ++i ) {
			const char32_t cp = buf.decoded[i].cp;
			float adv = 0.0f;
			uint8_t brk = 0u;
			if ( unicode_detail::isHardBreakCp( cp ) ) {
				brk = 2u; // Mandatory break
				prevG = 0u;
			} else if ( unicode_detail::isCombiningMark( cp ) || cp == 0x200Cu || cp == 0x200Du ) {
				// Combining marks attach to their base with zero width and prohibit breaking before them.
				adv = 0.0f;
				brk = 0u;
				if ( i > 0u && buf.breakOpp[i - 1u] == 1u ) {
					buf.breakOpp[i - 1u] = 0u;
				}
			} else if ( cp == 0x00ADu ) {
				brk = 3u; // Soft hyphen (zero width unless broken!)
			} else if ( cp == 0x200Bu ) {
				brk = 1u; // Zero-width space break opportunity
			} else if ( cp == U'\t' ) {
				adv = tabWidthPx;
				brk = 1u;
				prevG = 0u;
			} else if ( cp == 0x00A0u || cp == 0x202Fu || cp == 0x2060u ) {
				// Non-breaking space / Word Joiner: suppresses break!
				adv = ( cp == 0x2060u ) ? 0.0f : spaceAdvPx;
				brk = 0u;
				prevG = 0u;
			} else {
				const uint16_t g = font.codepointToGlyph( cp );
				adv = static_cast<float>( font.horizontalMetrics( g ).advanceWidth ) * pxScale + style.letterSpacingPx;
				if ( doKern && prevG != 0u && g != 0u ) {
					adv += static_cast<float>( font.kerningFUnits( prevG, g ) ) * pxScale;
				}
				prevG = g;

				if ( unicode_detail::isWhitespaceCp( cp ) ) {
					brk = 1u;
				} else if ( ( cp == U'-' || cp == 0x2010u ) && i + 1u < n &&
							!unicode_detail::isLineBreakClosingPunct( buf.decoded[i + 1u].cp ) ) {
					brk = 1u;
				} else if ( unicode_detail::isCjkIdeograph( cp ) && i + 1u < n &&
							!unicode_detail::isLineBreakClosingPunct( buf.decoded[i + 1u].cp ) ) {
					brk = 1u;
				} else if ( i + 1u < n && unicode_detail::isCjkIdeograph( buf.decoded[i + 1u].cp ) &&
							!unicode_detail::isLineBreakOpeningPunct( cp ) ) {
					brk = 1u;
				}
			}
			buf.breakOpp[i] = brk;
			buf.prefixWidth[i + 1u] = buf.prefixWidth[i] + adv;
		}

		// 3. Segment decoded codepoints into visual lines via UAX #14 (Greedy or Optimal DP).
		auto computeTrimmedSpanWidth = [&]( size_t start, size_t end, bool withSoftHyphen ) noexcept -> float {
			size_t trimEnd = end;
			while ( trimEnd > start && ( unicode_detail::isWhitespaceCp( buf.decoded[trimEnd - 1u].cp ) ||
										 unicode_detail::isHardBreakCp( buf.decoded[trimEnd - 1u].cp ) ||
										 buf.decoded[trimEnd - 1u].cp == 0x00ADu ) ) {
				--trimEnd;
			}
			float w = buf.prefixWidth[trimEnd] - buf.prefixWidth[start];
			if ( withSoftHyphen ) {
				w += hyphenAdvPx;
			}
			return w;
		};

		const bool wrapEnabled = ( style.maxWidthPx > 0.0f );
		size_t paraStart = 0u;
		while ( paraStart < n ) {
			// Find next hard newline (\n, \r\n, \r, U+2028/2029).
			size_t paraEnd = paraStart;
			bool hasHardBreak = false;
			size_t nextParaStart = n;
			while ( paraEnd < n ) {
				if ( buf.breakOpp[paraEnd] == 2u ) {
					hasHardBreak = true;
					nextParaStart = paraEnd + 1u;
					if ( buf.decoded[paraEnd].cp == U'\r' && nextParaStart < n &&
						 buf.decoded[nextParaStart].cp == U'\n' ) {
						++nextParaStart;
					}
					break;
				}
				++paraEnd;
			}

			if ( !wrapEnabled || paraStart == paraEnd ) {
				buf.lineStartScratch.push_back( static_cast<uint32_t>( paraStart ) );
				buf.lineEndScratch.push_back( static_cast<uint32_t>( paraEnd ) );
				buf.lineHardScratch.push_back( hasHardBreak ? 1u : 0u );
				buf.lineSoftHyphScratch.push_back( 0u );
			} else if ( style.lineBreakMode == LineBreakMode::Optimal ) {
				breakParagraphOptimal( paraStart, paraEnd, hasHardBreak, style.maxWidthPx, hyphenAdvPx,
									   computeTrimmedSpanWidth, buf );
			} else {
				breakParagraphGreedy( paraStart, paraEnd, hasHardBreak, style.maxWidthPx,
									  computeTrimmedSpanWidth, buf );
			}

			paraStart = nextParaStart;
			if ( hasHardBreak && paraStart == n ) {
				// Trailing explicit newline produces an empty final line for exact caret positioning.
				buf.lineStartScratch.push_back( static_cast<uint32_t>( n ) );
				buf.lineEndScratch.push_back( static_cast<uint32_t>( n ) );
				buf.lineHardScratch.push_back( 0u );
				buf.lineSoftHyphScratch.push_back( 0u );
			}
		}

		// 4. Shape each line: UAX #9 L1+L2 BiDi reordering, Arabic joining, GSUB ligatures, GPOS/kern, alignment!
		const bool doLig = style.enableLigatures && cfg_.enableLigatures;
		const size_t lineCount = buf.lineStartScratch.size();
		buf.lines.reserve( lineCount );

		float maxLineW = 0.0f;
		for ( size_t li = 0u; li < lineCount; ++li ) {
			const size_t lStart = buf.lineStartScratch[li];
			const size_t lEnd = buf.lineEndScratch[li];
			const bool hardBrk = ( buf.lineHardScratch[li] != 0u );
			const bool appendSoftHyph = ( buf.lineSoftHyphScratch[li] != 0u );
			const float lineTop = static_cast<float>( li ) * buf.lineHeightPx;
			const float baselineY = lineTop + buf.ascentPx;
			const uint32_t glyphStart = static_cast<uint32_t>( buf.glyphs.size() );

			// Reorder logical codepoints [lStart..lEnd) into visual order.
			unicode_detail::reorderLineVisual( lStart, lEnd, buf.paragraphLevel, buf.bidiOrigTypes, buf.bidiLevels,
											   buf.visualOrder );

			// Shape contiguous same-direction runs inside visualOrder.
			float penX = 0.0f;
			size_t voIdx = 0u;
			const size_t voCount = buf.visualOrder.size();
			while ( voIdx < voCount ) {
				const uint8_t runLevel = buf.bidiLevels[buf.visualOrder[voIdx]];
				const bool runRtl = ( runLevel & 1u ) != 0u;
				size_t voEnd = voIdx + 1u;
				while ( voEnd < voCount && buf.bidiLevels[buf.visualOrder[voEnd]] == runLevel ) {
					++voEnd;
				}

				// Un-reverse [combining_mark..., base] back to [base, combining_mark...] inside RTL runs.
				if ( runRtl ) {
					size_t m = voIdx;
					while ( m < voEnd ) {
						if ( unicode_detail::isCombiningMark( buf.decoded[buf.visualOrder[m]].cp ) ) {
							size_t mEnd = m + 1u;
							while ( mEnd < voEnd &&
									unicode_detail::isCombiningMark( buf.decoded[buf.visualOrder[mEnd]].cp ) ) {
								++mEnd;
							}
							if ( mEnd < voEnd ) {
								std::reverse( buf.visualOrder.begin() + static_cast<ptrdiff_t>( m ),
											  buf.visualOrder.begin() + static_cast<ptrdiff_t>( mEnd + 1u ) );
								m = mEnd + 1u;
								continue;
							}
						}
						++m;
					}
				}

				buf.runGlyphIds.clear();
				buf.runCpIndices.clear();
				buf.runShapedCps.clear();
				buf.runMirrored.clear();
				buf.runIsCombining.clear();

				// Build directional glyph sequence with bracket mirroring & Arabic Presentation Forms-B joining.
				for ( size_t k = voIdx; k < voEnd; ++k ) {
					const uint32_t cpIdx = buf.visualOrder[k];
					const char32_t origCp = buf.decoded[cpIdx].cp;
					if ( origCp == 0x00ADu || origCp == 0x200Bu || origCp == 0x200Cu || origCp == 0x200Du ||
						 origCp == 0x2060u || unicode_detail::isHardBreakCp( origCp ) ) {
						continue;
					}
					bool didMirror = false;
					char32_t shapedCp = origCp;
					if ( runRtl ) {
						if ( origCp >= 0x0621u && origCp <= 0x064Au ) {
							shapedCp = unicode_detail::shapeArabicContextual( buf.decoded, cpIdx );
						} else {
							shapedCp = unicode_detail::mirrorBracket( origCp, didMirror );
						}
					}
					uint16_t gid = font.codepointToGlyph( shapedCp );
					if ( gid == 0u && shapedCp != origCp ) {
						gid = font.codepointToGlyph( origCp );
						shapedCp = origCp;
						didMirror = false;
					}
					buf.runGlyphIds.push_back( gid );
					buf.runCpIndices.push_back( cpIdx );
					buf.runShapedCps.push_back( shapedCp );
					buf.runMirrored.push_back( didMirror ? 1u : 0u );
					buf.runIsCombining.push_back( unicode_detail::isCombiningMark( origCp ) ? 1u : 0u );
				}

				uint16_t prevShapedGid = 0u;
				const size_t rn = buf.runGlyphIds.size();
				size_t ri = 0u;
				while ( ri < rn ) {
					if ( cfg_.maxLayoutGlyphs > 0u && buf.glyphs.size() >= cfg_.maxLayoutGlyphs ) {
						break;
					}
					uint16_t gid = buf.runGlyphIds[ri];
					uint32_t consumed = 1u;
					if ( doLig && !runRtl && buf.runIsCombining[ri] == 0u && ( ri + 1u < rn ) && gid != 0u ) {
						uint16_t ligGid = 0u;
						uint32_t ligConsumed = 0u;
						if ( font.matchLigature(
								 std::span<const uint16_t>( buf.runGlyphIds.data() + ri, rn - ri ), ligGid,
								 ligConsumed ) &&
							 ligConsumed >= 2u ) {
							gid = ligGid;
							consumed = ligConsumed;
						}
					}

					// Count combining marks attached immediately after this base glyph / ligature.
					uint32_t markCount = 0u;
					if ( buf.runIsCombining[ri] == 0u ) {
						while ( ri + consumed + markCount < rn &&
								buf.runIsCombining[ri + consumed + markCount] != 0u ) {
							++markCount;
						}
					}

					const uint32_t cpIdx = buf.runCpIndices[ri];
					const char32_t origCp = buf.decoded[cpIdx].cp;
					const bool isWs = unicode_detail::isWhitespaceCp( origCp );

					float kernPx = 0.0f;
					if ( doKern && !isWs && prevShapedGid != 0u && gid != 0u ) {
						kernPx = static_cast<float>( font.kerningFUnits( prevShapedGid, gid ) ) * pxScale;
					}
					penX += kernPx;

					float advPx = 0.0f;
					if ( origCp == U'\t' ) {
						const float nextStop = ( std::floor( penX / std::max( tabWidthPx, 1.0f ) ) + 1.0f ) * tabWidthPx;
						advPx = std::max( spaceAdvPx, nextStop - penX );
					} else {
						advPx = static_cast<float>( font.horizontalMetrics( gid ).advanceWidth ) * pxScale +
								style.letterSpacingPx;
					}

					const float basePenX = penX;
					LayoutGlyph lg{};
					lg.logicalCodepoint = origCp;
					lg.shapedCodepoint = buf.runShapedCps[ri];
					lg.glyphId = gid;
					lg.clusterLen = static_cast<uint16_t>( consumed + markCount );
					lg.logicalCpIndex = cpIdx;
					lg.srcOffset = buf.decoded[cpIdx].srcOffset;
					lg.lineIndex = static_cast<uint32_t>( li );
					lg.bidiLevel = runLevel;
					lg.isRtl = runRtl;
					lg.mirrored = ( buf.runMirrored[ri] != 0u );
					lg.isWhitespace = isWs;
					lg.isCombiningMark = false;
					lg.penXPx = basePenX;
					lg.baselineYPx = baselineY;
					lg.advancePx = advPx;
					lg.kerningPx = kernPx;
					buf.glyphs.push_back( lg );

					penX += advPx;

					// Emit attached zero-advance combining marks anchored directly to the base glyph.
					for ( uint32_t mc = 0u; mc < markCount; ++mc ) {
						if ( cfg_.maxLayoutGlyphs > 0u && buf.glyphs.size() >= cfg_.maxLayoutGlyphs ) {
							break;
						}
						const size_t mi = ri + consumed + mc;
						const uint32_t mCpIdx = buf.runCpIndices[mi];
						const uint16_t mGid = buf.runGlyphIds[mi];
						const float rawMarkAdv =
							static_cast<float>( font.horizontalMetrics( mGid ).advanceWidth ) * pxScale;
						LayoutGlyph mg{};
						mg.logicalCodepoint = buf.decoded[mCpIdx].cp;
						mg.shapedCodepoint = buf.runShapedCps[mi];
						mg.glyphId = mGid;
						mg.clusterLen = 0u;
						mg.logicalCpIndex = mCpIdx;
						mg.srcOffset = buf.decoded[mCpIdx].srcOffset;
						mg.lineIndex = static_cast<uint32_t>( li );
						mg.bidiLevel = runLevel;
						mg.isRtl = runRtl;
						mg.mirrored = false;
						mg.isWhitespace = false;
						mg.isCombiningMark = true;
						mg.penXPx =
							( rawMarkAdv <= 0.01f ) ? penX : ( basePenX + 0.5f * ( advPx - rawMarkAdv ) );
						mg.baselineYPx = baselineY;
						mg.advancePx = 0.0f;
						mg.kerningPx = 0.0f;
						buf.glyphs.push_back( mg );
					}

					prevShapedGid = isWs ? 0u : gid;
					ri += consumed + markCount;
				}
				voIdx = voEnd;
			}

			// Emit visible hyphen if line broke at a soft hyphen U+00AD!
			if ( appendSoftHyph && hyphenGlyph != 0u ) {
				LayoutGlyph hg{};
				hg.logicalCodepoint = U'-';
				hg.shapedCodepoint = U'-';
				hg.glyphId = hyphenGlyph;
				hg.clusterLen = 0u;
				hg.logicalCpIndex = static_cast<uint32_t>( lEnd );
				hg.srcOffset = ( lEnd < n ) ? buf.decoded[lEnd].srcOffset : buf.totalSrcBytes;
				hg.lineIndex = static_cast<uint32_t>( li );
				hg.bidiLevel = buf.paragraphLevel;
				hg.isRtl = ( buf.paragraphLevel & 1u ) != 0u;
				hg.isSyntheticHyphen = true;
				hg.penXPx = penX;
				hg.baselineYPx = baselineY;
				hg.advancePx = hyphenAdvPx;
				buf.glyphs.push_back( hg );
				penX += hyphenAdvPx;
			}

			const uint32_t glyphCount = static_cast<uint32_t>( buf.glyphs.size() ) - glyphStart;

			// Compute visible trimmed width (excluding trailing whitespace for alignment).
			float visibleWidth = penX;
			uint32_t visEnd = glyphStart + glyphCount;
			while ( visEnd > glyphStart && buf.glyphs[visEnd - 1u].isWhitespace ) {
				visibleWidth -= buf.glyphs[visEnd - 1u].advancePx;
				--visEnd;
			}

			// Apply alignment (Left / Center / Right / Justified).
			float xOff = 0.0f;
			const float alignTarget = ( style.maxWidthPx > 0.0f ) ? style.maxWidthPx : visibleWidth;
			const float extraSpace = std::max( 0.0f, alignTarget - visibleWidth );
			if ( style.align == TextAlignment::Center ) {
				xOff = 0.5f * extraSpace;
			} else if ( style.align == TextAlignment::Right ) {
				xOff = extraSpace;
			} else if ( style.align == TextAlignment::Justified && !hardBrk && ( li + 1u < lineCount ) &&
						extraSpace > 0.5f ) {
				uint32_t wsGaps = 0u;
				for ( uint32_t gi = glyphStart; gi < visEnd; ++gi ) {
					if ( buf.glyphs[gi].isWhitespace ) {
						++wsGaps;
					}
				}
				if ( wsGaps > 0u ) {
					const float perGap = extraSpace / static_cast<float>( wsGaps );
					float accum = 0.0f;
					for ( uint32_t gi = glyphStart; gi < glyphStart + glyphCount; ++gi ) {
						buf.glyphs[gi].penXPx += accum;
						if ( gi < visEnd && buf.glyphs[gi].isWhitespace ) {
							buf.glyphs[gi].advancePx += perGap;
							accum += perGap;
						}
					}
					visibleWidth = alignTarget;
				}
			}

			if ( xOff != 0.0f ) {
				for ( uint32_t gi = glyphStart; gi < glyphStart + glyphCount; ++gi ) {
					buf.glyphs[gi].penXPx += xOff;
				}
			}

			LayoutLine ln{};
			ln.glyphStart = glyphStart;
			ln.glyphCount = glyphCount;
			ln.logicalStartCp = static_cast<uint32_t>( lStart );
			ln.logicalEndCp = static_cast<uint32_t>( lEnd );
			ln.xOffsetPx = xOff;
			ln.widthPx = visibleWidth;
			ln.topPx = lineTop;
			ln.baselinePx = baselineY;
			ln.heightPx = buf.lineHeightPx;
			ln.hardBreak = hardBrk;
			buf.lines.push_back( ln );
			maxLineW = std::max( maxLineW, visibleWidth );
		}

		buf.totalWidthPx = maxLineW;
		buf.totalHeightPx = static_cast<float>( buf.lines.size() ) * buf.lineHeightPx;
	}

	template <class SpanWidthFn>
	static void breakParagraphGreedy( size_t paraStart, size_t paraEnd, bool hasHardBreak, float maxWidthPx,
									  SpanWidthFn&& spanWidth, TextLayoutBuffer& buf ) {
		size_t cur = paraStart;
		while ( cur < paraEnd ) {
			size_t bestBreak = paraEnd;
			bool bestSoftHyph = false;
			bool fitsAll = ( spanWidth( cur, paraEnd, false ) <= maxWidthPx + 1e-3f );
			if ( fitsAll ) {
				buf.lineStartScratch.push_back( static_cast<uint32_t>( cur ) );
				buf.lineEndScratch.push_back( static_cast<uint32_t>( paraEnd ) );
				buf.lineHardScratch.push_back( hasHardBreak ? 1u : 0u );
				buf.lineSoftHyphScratch.push_back( 0u );
				break;
			}

			// Find rightmost UAX #14 break opportunity that fits within maxWidthPx.
			size_t lastValidBreak = cur;
			bool lastSoftHyph = false;
			size_t lastFittingChar = cur + 1u;
			for ( size_t i = cur; i < paraEnd; ++i ) {
				const uint8_t opp = buf.breakOpp[i];
				const bool isShy = ( opp == 3u );
				const float w = spanWidth( cur, i + 1u, isShy );
				if ( w <= maxWidthPx + 1e-3f ) {
					lastFittingChar = i + 1u;
					if ( opp == 1u || opp == 3u ) {
						lastValidBreak = i + 1u;
						lastSoftHyph = isShy;
					}
				} else if ( i > cur && ( !isShy || spanWidth( cur, i + 1u, false ) > maxWidthPx + 1e-3f ) ) {
					break;
				}
			}

			if ( lastValidBreak > cur ) {
				bestBreak = lastValidBreak;
				bestSoftHyph = lastSoftHyph;
			} else {
				// Emergency grapheme/character break so even an oversized word respects maxWidthPx!
				bestBreak = std::max( cur + 1u, lastFittingChar );
				bestSoftHyph = false;
			}

			buf.lineStartScratch.push_back( static_cast<uint32_t>( cur ) );
			buf.lineEndScratch.push_back( static_cast<uint32_t>( bestBreak ) );
			buf.lineHardScratch.push_back( 0u );
			buf.lineSoftHyphScratch.push_back( bestSoftHyph ? 1u : 0u );

			// Advance past leading spaces on the next wrapped line (preserve intentional spaces only if mandatory).
			cur = bestBreak;
			while ( cur < paraEnd && unicode_detail::isWhitespaceCp( buf.decoded[cur].cp ) ) {
				++cur;
			}
		}
	}

	template <class SpanWidthFn>
	static void breakParagraphOptimal( size_t paraStart, size_t paraEnd, bool hasHardBreak, float maxWidthPx,
									   float /*hyphenAdvPx*/, SpanWidthFn&& spanWidth, TextLayoutBuffer& buf ) {
		// Knuth-Plass minimum raggedness DP over UAX #14 break points (0 allocs via reusable scratch!).
		buf.breakIndices.clear();
		buf.breakIndices.push_back( static_cast<uint32_t>( paraStart ) );
		for ( size_t i = paraStart; i < paraEnd; ++i ) {
			if ( buf.breakOpp[i] == 1u || buf.breakOpp[i] == 3u ) {
				buf.breakIndices.push_back( static_cast<uint32_t>( i + 1u ) );
			}
		}
		if ( buf.breakIndices.back() != static_cast<uint32_t>( paraEnd ) ) {
			buf.breakIndices.push_back( static_cast<uint32_t>( paraEnd ) );
		}

		const size_t m = buf.breakIndices.size();
		if ( m <= 2u || spanWidth( paraStart, paraEnd, false ) <= maxWidthPx + 1e-3f ) {
			breakParagraphGreedy( paraStart, paraEnd, hasHardBreak, maxWidthPx, spanWidth, buf );
			return;
		}

		buf.dpCost.clear();
		buf.dpCost.resize( m, std::numeric_limits<float>::infinity() );
		buf.dpPrev.clear();
		buf.dpPrev.resize( m, -1 );
		buf.dpCost[0] = 0.0f;

		for ( size_t i = 0u; i + 1u < m; ++i ) {
			if ( !std::isfinite( buf.dpCost[i] ) ) {
				continue;
			}
			size_t lineStart = buf.breakIndices[i];
			if ( i > 0u ) {
				while ( lineStart < paraEnd && unicode_detail::isWhitespaceCp( buf.decoded[lineStart].cp ) ) {
					++lineStart;
				}
			}
			for ( size_t j = i + 1u; j < m; ++j ) {
				const size_t lineEnd = buf.breakIndices[j];
				const bool isShy = ( lineEnd > paraStart && buf.breakOpp[lineEnd - 1u] == 3u && lineEnd < paraEnd );
				const float w = spanWidth( lineStart, lineEnd, isShy );
				if ( w > maxWidthPx + 1e-3f ) {
					if ( j == i + 1u ) {
						// Oversized single word: allow fallback with heavy penalty
						const float pen = ( w - maxWidthPx ) * ( w - maxWidthPx ) * 100.0f + 1e6f;
						if ( buf.dpCost[i] + pen < buf.dpCost[j] ) {
							buf.dpCost[j] = buf.dpCost[i] + pen;
							buf.dpPrev[j] = static_cast<int32_t>( i );
						}
					}
					break;
				}
				const float slack = maxWidthPx - w;
				// Last line carries zero raggedness penalty (standard Knuth-Plass rule).
				const float pen = ( j + 1u == m ) ? 0.0f : ( slack * slack + ( isShy ? 2500.0f : 0.0f ) );
				if ( buf.dpCost[i] + pen < buf.dpCost[j] ) {
					buf.dpCost[j] = buf.dpCost[i] + pen;
					buf.dpPrev[j] = static_cast<int32_t>( i );
				}
			}
		}

		if ( buf.dpPrev[m - 1u] < 0 ) {
			breakParagraphGreedy( paraStart, paraEnd, hasHardBreak, maxWidthPx, spanWidth, buf );
			return;
		}

		// Reconstruct optimal break chain in reverse, then emit forward.
		const size_t outBase = buf.lineStartScratch.size();
		int32_t cur = static_cast<int32_t>( m - 1u );
		while ( cur > 0 ) {
			const int32_t prev = buf.dpPrev[static_cast<size_t>( cur )];
			size_t ls = buf.breakIndices[static_cast<size_t>( prev )];
			if ( prev > 0 ) {
				while ( ls < paraEnd && unicode_detail::isWhitespaceCp( buf.decoded[ls].cp ) ) {
					++ls;
				}
			}
			const size_t le = buf.breakIndices[static_cast<size_t>( cur )];
			const bool isLast = ( cur == static_cast<int32_t>( m - 1u ) );
			const bool isShy = ( !isLast && le > paraStart && buf.breakOpp[le - 1u] == 3u );
			buf.lineStartScratch.push_back( static_cast<uint32_t>( ls ) );
			buf.lineEndScratch.push_back( static_cast<uint32_t>( le ) );
			buf.lineHardScratch.push_back( ( isLast && hasHardBreak ) ? 1u : 0u );
			buf.lineSoftHyphScratch.push_back( isShy ? 1u : 0u );
			cur = prev;
		}
		std::reverse( buf.lineStartScratch.begin() + static_cast<ptrdiff_t>( outBase ), buf.lineStartScratch.end() );
		std::reverse( buf.lineEndScratch.begin() + static_cast<ptrdiff_t>( outBase ), buf.lineEndScratch.end() );
		std::reverse( buf.lineHardScratch.begin() + static_cast<ptrdiff_t>( outBase ), buf.lineHardScratch.end() );
		std::reverse( buf.lineSoftHyphScratch.begin() + static_cast<ptrdiff_t>( outBase ),
					  buf.lineSoftHyphScratch.end() );
	}

	FontAndTextEngineConfig cfg_{};
};

// ============================================================================
// 8B. Multi-Face Font Registry & Pure Typed `engine::fx` Effect Operations
//     Lockless hot reads, dynamic face switching, explicit typed FontError
//     reporting, and ordered EventBus publication (zero polling!).
// ============================================================================
class FontFaceRegistry {
public:
	static constexpr uint32_t kInvalidFontId = UINT32_MAX;

	explicit FontFaceRegistry( bool enableCoreText = true ) noexcept : enableCoreText_( enableCoreText ) {}

	void setEnableCoreText( bool enable ) noexcept { enableCoreText_ = enable; }
	[[nodiscard]] bool enableCoreText() const noexcept { return enableCoreText_; }

	[[nodiscard]] FontResult<uint32_t> loadFaceFromFile( const std::filesystem::path& path,
														 uint32_t ttcFaceIndex = 0u, bool makeActive = false,
														 bool strictChecksums = false ) {
		auto face = std::make_shared<SfntFontFace>();
		auto res = face->loadFromFileResult( path, ttcFaceIndex, enableCoreText_, strictChecksums );
		if ( !res ) {
			return FontResult<uint32_t>::failure( std::move( res ).error() );
		}
		return registerExistingFace( std::move( face ), makeActive );
	}

	[[nodiscard]] FontResult<uint32_t> loadFaceFromMemory( std::vector<uint8_t> bytes, uint32_t ttcFaceIndex = 0u,
														   bool makeActive = false, bool strictChecksums = false,
														   std::string label = {} ) {
		auto face = std::make_shared<SfntFontFace>();
		auto res =
			face->loadFromMemoryResult( std::move( bytes ), ttcFaceIndex, enableCoreText_, strictChecksums, label );
		if ( !res ) {
			return FontResult<uint32_t>::failure( std::move( res ).error() );
		}
		return registerExistingFace( std::move( face ), makeActive );
	}

	[[nodiscard]] FontResult<uint32_t> registerExistingFace( std::shared_ptr<SfntFontFace> face,
															 bool makeActive = false ) {
		if ( face == nullptr || !face->isValid() ) {
			return FontResult<uint32_t>::failure(
				FontError{ FontErrorCode::NoActiveFont, "Cannot register null or invalid SfntFontFace", {} } );
		}
		const uint32_t newId = static_cast<uint32_t>( faces_.size() );
		faces_.push_back( std::move( face ) );
		if ( makeActive || activeFontId_ == kInvalidFontId ) {
			activeFontId_ = newId;
		}
		return FontResult<uint32_t>::success( newId );
	}

	[[nodiscard]] FontResult<uint32_t> switchActiveFace( uint32_t fontId ) {
		if ( !hasFace( fontId ) ) {
			return FontResult<uint32_t>::failure(
				FontError{ FontErrorCode::InvalidFontId, "Requested fontId is not registered", {} } );
		}
		activeFontId_ = fontId;
		return FontResult<uint32_t>::success( fontId );
	}

	// O(1), strictly lockless, zero-allocation face queries on the hot path.
	[[nodiscard]] bool hasFace( uint32_t fontId ) const noexcept {
		return fontId < faces_.size() && faces_[fontId] != nullptr && faces_[fontId]->isValid();
	}

	[[nodiscard]] const SfntFontFace* face( uint32_t fontId ) const noexcept {
		return hasFace( fontId ) ? faces_[fontId].get() : nullptr;
	}

	[[nodiscard]] const SfntFontFace* activeFace() const noexcept {
		return ( activeFontId_ != kInvalidFontId ) ? face( activeFontId_ ) : nullptr;
	}

	[[nodiscard]] std::shared_ptr<const SfntFontFace> sharedFace( uint32_t fontId ) const noexcept {
		return hasFace( fontId ) ? std::shared_ptr<const SfntFontFace>( faces_[fontId] )
								 : std::shared_ptr<const SfntFontFace>{};
	}

	[[nodiscard]] uint32_t activeFontId() const noexcept { return activeFontId_; }
	[[nodiscard]] uint32_t faceCount() const noexcept { return static_cast<uint32_t>( faces_.size() ); }
	[[nodiscard]] uint32_t nextUploadSequence() noexcept { return ++uploadSequence_; }

	// Pure Typed Effect: atomic load from disk + ordered FontFaceChangedEvent!
	// Does NOT mutate registry faces_ or activeFontId_ if EventBus notification fails.
	[[nodiscard]] auto loadFaceFromFileEffect( std::filesystem::path path, uint32_t ttcFaceIndex = 0u,
											   bool makeActive = true, bool strictChecksums = false ) {
		return engine::fx::defer<uint32_t, FontError, engine::events::EventRuntime>(
			[this, path = std::move( path ), ttcFaceIndex, makeActive,
			 strictChecksums]( const engine::events::EventRuntime& rt ) -> FontResult<uint32_t> {
				auto parsed = std::make_shared<SfntFontFace>();
				auto parseRes = parsed->loadFromFileResult( path, ttcFaceIndex, enableCoreText_, strictChecksums );
				if ( !parseRes ) {
					return FontResult<uint32_t>::failure( std::move( parseRes ).error() );
				}
				const uint32_t prevId = activeFontId_;
				const uint32_t stagedId = static_cast<uint32_t>( faces_.size() );
				if ( rt.bus != nullptr ) {
					const FontFaceChangedEvent ev =
						makeFaceChangedEventForFace( stagedId, prevId, *parsed, FontFaceChangeKind::Loaded );
					auto st = engine::events::emit<FontFaceChangedEvent>( ev ).run( rt );
					if ( !st ) {
						return FontResult<uint32_t>::failure( FontError{
							FontErrorCode::EventDispatchFailed, "Failed publishing FontFaceChangedEvent", {} } );
					}
				}
				faces_.push_back( std::move( parsed ) );
				if ( makeActive || activeFontId_ == kInvalidFontId ) {
					activeFontId_ = stagedId;
				}
				return FontResult<uint32_t>::success( stagedId );
			} );
	}

	// Pure Typed Effect: atomic load from memory + ordered FontFaceChangedEvent!
	// Does NOT mutate registry faces_ or activeFontId_ if EventBus notification fails.
	[[nodiscard]] auto loadFaceFromMemoryEffect( std::vector<uint8_t> bytes, uint32_t ttcFaceIndex = 0u,
												 bool makeActive = true, bool strictChecksums = false,
												 std::string label = {} ) {
		return engine::fx::defer<uint32_t, FontError, engine::events::EventRuntime>(
			[this, bytes = std::move( bytes ), ttcFaceIndex, makeActive, strictChecksums,
			 label = std::move( label )]( const engine::events::EventRuntime& rt ) -> FontResult<uint32_t> {
				auto parsed = std::make_shared<SfntFontFace>();
				auto parseRes =
					parsed->loadFromMemoryResult( bytes, ttcFaceIndex, enableCoreText_, strictChecksums, label );
				if ( !parseRes ) {
					return FontResult<uint32_t>::failure( std::move( parseRes ).error() );
				}
				const uint32_t prevId = activeFontId_;
				const uint32_t stagedId = static_cast<uint32_t>( faces_.size() );
				if ( rt.bus != nullptr ) {
					const FontFaceChangedEvent ev =
						makeFaceChangedEventForFace( stagedId, prevId, *parsed, FontFaceChangeKind::Loaded );
					auto st = engine::events::emit<FontFaceChangedEvent>( ev ).run( rt );
					if ( !st ) {
						return FontResult<uint32_t>::failure( FontError{
							FontErrorCode::EventDispatchFailed, "Failed publishing FontFaceChangedEvent", {} } );
					}
				}
				faces_.push_back( std::move( parsed ) );
				if ( makeActive || activeFontId_ == kInvalidFontId ) {
					activeFontId_ = stagedId;
				}
				return FontResult<uint32_t>::success( stagedId );
			} );
	}

	// Pure Typed Effect: atomic zero-allocation active-face switch + ordered FontFaceChangedEvent!
	// Emits BEFORE committing activeFontId_ so failed dispatch NEVER leaves active face half-committed!
	[[nodiscard]] auto switchActiveFaceEffect( uint32_t fontId ) noexcept {
		return engine::fx::defer<uint32_t, FontError, engine::events::EventRuntime>(
			[this, fontId]( const engine::events::EventRuntime& rt ) -> FontResult<uint32_t> {
				if ( !hasFace( fontId ) ) {
					return FontResult<uint32_t>::failure(
						FontError{ FontErrorCode::InvalidFontId, "Requested fontId is not registered", {} } );
				}
				const uint32_t prevId = activeFontId_;
				if ( rt.bus != nullptr ) {
					const FontFaceChangedEvent ev =
						makeFaceChangedEvent( fontId, prevId, FontFaceChangeKind::Switched );
					auto st = engine::events::emit<FontFaceChangedEvent>( ev ).run( rt );
					if ( !st ) {
						return FontResult<uint32_t>::failure( FontError{
							FontErrorCode::EventDispatchFailed, "Failed publishing FontFaceChangedEvent", {} } );
					}
				}
				activeFontId_ = fontId;
				return FontResult<uint32_t>::success( fontId );
			} );
	}

	// Pure Typed Effect: CPU rasterize pending atlas batch & emit ONE coarse GlyphAtlasPageUploadedEvent!
	[[nodiscard]] auto uploadPendingAtlasCpuEffect( MsdfGlyphAtlas& atlas, uint32_t fontId ) noexcept {
		return engine::fx::defer<uint32_t, FontError, engine::events::EventRuntime>(
			[this, &atlas, fontId]( const engine::events::EventRuntime& rt ) -> FontResult<uint32_t> {
				const bool repacked = atlas.hasPendingRepack();
				const uint32_t uploaded = atlas.rasterizePendingCpu();
				if ( ( uploaded > 0u || repacked ) && rt.bus != nullptr ) {
					GlyphAtlasPageUploadedEvent ev{};
					ev.uploadGeneration = atlas.latestCompletedGeneration();
					ev.uploadSequence = uploadSequence_ + 1u;
					ev.fontId = fontId;
					ev.uploadedTileCount = uploaded;
					ev.totalCachedGlyphs = static_cast<uint32_t>( atlas.cachedGlyphCount() );
					ev.evictedGlyphCount = static_cast<uint32_t>( atlas.evictionCount() );
					ev.repackCount = static_cast<uint32_t>( atlas.repackCount() );
					ev.atlasWidthPx = static_cast<uint16_t>( std::min<uint32_t>( atlas.width(), 65535u ) );
					ev.atlasHeightPx = static_cast<uint16_t>( std::min<uint32_t>( atlas.height(), 65535u ) );
					ev.usedGpuCompute = 0u;
					ev.repackedPage = repacked ? 1u : 0u;
					auto st = engine::events::emit<GlyphAtlasPageUploadedEvent>( ev ).run( rt );
					if ( !st ) {
						return FontResult<uint32_t>::failure( FontError{
							FontErrorCode::EventDispatchFailed, "Failed publishing GlyphAtlasPageUploadedEvent", {} } );
					}
					++uploadSequence_;
				}
				return FontResult<uint32_t>::success( uploaded );
			} );
	}

private:
	[[nodiscard]] static FontFaceChangedEvent makeFaceChangedEventForFace( uint32_t fontId, uint32_t prevId,
																		   const SfntFontFace& f,
																		   FontFaceChangeKind kind ) noexcept {
		FontFaceChangedEvent ev{};
		ev.fontId = fontId;
		ev.previousFontId = prevId;
		ev.changeKind = static_cast<uint8_t>( kind );
		ev.ttcFaceIndex = f.faceIndex();
		ev.numGlyphs = f.metrics().numGlyphs;
		ev.unitsPerEm = f.metrics().unitsPerEm;
		ev.isBold = f.metrics().isBold ? 1u : 0u;
		ev.isItalic = f.metrics().isItalic ? 1u : 0u;
		return ev;
	}

	[[nodiscard]] FontFaceChangedEvent makeFaceChangedEvent( uint32_t fontId, uint32_t prevId,
															 FontFaceChangeKind kind ) const noexcept {
		if ( const SfntFontFace* f = face( fontId ) ) {
			return makeFaceChangedEventForFace( fontId, prevId, *f, kind );
		}
		FontFaceChangedEvent ev{};
		ev.fontId = fontId;
		ev.previousFontId = prevId;
		ev.changeKind = static_cast<uint8_t>( kind );
		return ev;
	}

	std::vector<std::shared_ptr<SfntFontFace>> faces_{};
	uint32_t activeFontId_ = kInvalidFontId;
	uint32_t uploadSequence_ = 0u;
	bool enableCoreText_ = true;
};

// ============================================================================
// 9. Metal 3.1 GPU MSDF Atlas Rasterizer & Standalone Text Renderer (__OBJC__)
// ============================================================================
#ifdef __OBJC__

class FontMetalPipeline {
public:
	FontMetalPipeline() = default;

	[[nodiscard]] bool initialize( id<MTLDevice> dev, id<MTLLibrary> lib, const FontAndTextEngineConfig& cfg,
								   MTLPixelFormat targetFormat = MTLPixelFormatRGBA8Unorm,
								   std::string* errorOut = nullptr ) {
		if ( dev == nil || lib == nil ) {
			setError( errorOut, "FontMetalPipeline requires valid Metal device and library" );
			return false;
		}
		device_ = dev;
		atlasWidth_ = std::max<uint32_t>( 64u, cfg.atlasWidthPx );
		atlasHeight_ = std::max<uint32_t>( 64u, cfg.atlasHeightPx );

		id<MTLFunction> genFn = [lib newFunctionWithName:@"fontMsdfGenerateTilesKernel"];
		id<MTLFunction> vFn = [lib newFunctionWithName:@"fontTextVertex"];
		id<MTLFunction> fFn = [lib newFunctionWithName:@"fontTextFragment"];
		if ( genFn == nil || vFn == nil || fFn == nil ) {
			setError( errorOut, "Missing FontAndTextEngine Metal functions in library" );
			return false;
		}

		NSError* err = nil;
		msdfGenPso_ = [device_ newComputePipelineStateWithFunction:genFn error:&err];
		if ( msdfGenPso_ == nil ) {
			setError( errorOut, "Failed compiling fontMsdfGenerateTilesKernel pipeline", err );
			return false;
		}

		MTLRenderPipelineDescriptor* rpDesc = [MTLRenderPipelineDescriptor new];
		rpDesc.vertexFunction = vFn;
		rpDesc.fragmentFunction = fFn;
		rpDesc.colorAttachments[0].pixelFormat = targetFormat;
		rpDesc.colorAttachments[0].blendingEnabled = YES;
		rpDesc.colorAttachments[0].rgbBlendOperation = MTLBlendOperationAdd;
		rpDesc.colorAttachments[0].alphaBlendOperation = MTLBlendOperationAdd;
		rpDesc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
		rpDesc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
		rpDesc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorOne;
		rpDesc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

		textRenderPso_ = [device_ newRenderPipelineStateWithDescriptor:rpDesc error:&err];
		if ( textRenderPso_ == nil ) {
			setError( errorOut, "Failed compiling fontTextVertex/fontTextFragment pipeline", err );
			return false;
		}

		MTLTextureDescriptor* aDesc =
			[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
															   width:atlasWidth_
															  height:atlasHeight_
														   mipmapped:NO];
		aDesc.storageMode = MTLStorageModeShared;
		aDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
		atlasTex_ = [device_ newTextureWithDescriptor:aDesc];
		if ( atlasTex_ == nil ) {
			setError( errorOut, "Failed creating persistent GPU MSDF atlas texture" );
			return false;
		}
		repackScratchTex_ = nil;
		repackZeroBuf_ = nil;
		// Zero-initialize persistent GPU atlas texture once.
		std::vector<uint8_t> zeros( static_cast<size_t>( atlasWidth_ ) * atlasHeight_ * 4u, 0u );
		[atlasTex_ replaceRegion:MTLRegionMake2D( 0u, 0u, atlasWidth_, atlasHeight_ )
					 mipmapLevel:0u
					   withBytes:zeros.data()
					 bytesPerRow:atlasWidth_ * 4u];
		return true;
	}

	[[nodiscard]] id<MTLTexture> atlasTexture() const noexcept { return atlasTex_; }
	[[nodiscard]] uint32_t atlasWidth() const noexcept { return atlasWidth_; }
	[[nodiscard]] uint32_t atlasHeight() const noexcept { return atlasHeight_; }

	// Executes GPU-side selective LRU repack blit (preserving MRU hot tiles on GPU!) and dispatches
	// fontMsdfGenerateTilesKernel to rasterize all pending MSDF tiles directly into atlasTex_.
	// Preserves ALL pending work if encoding fails; marks encoded work `AtlasTileState::Encoded`
	// and arms an atomic Metal `addCompletedHandler` so completion/ready notifications fire ONLY
	// after the command buffer actually completes!
	uint32_t encodeGeneratePendingTiles( id<MTLCommandBuffer> cmd, MsdfGlyphAtlas& atlas, uint32_t fontId = 0u,
										 uint64_t* outGeneration = nullptr ) {
		if ( outGeneration != nullptr ) {
			*outGeneration = 0u;
		}
		atlas.syncGpuPixelResidencyFromCompletedTokens();
		if ( cmd == nil || cmd.status >= MTLCommandBufferStatusCommitted || msdfGenPso_ == nil || atlasTex_ == nil ) {
			return 0u;
		}

		const bool needsRepack = atlas.hasPendingRepack();
		const auto jobs = atlas.pendingJobs();
		const auto segs = atlas.pendingSegments();
		if ( !needsRepack && jobs.empty() ) {
			return 0u;
		}

		// Pre-validate & allocate ALL required Metal buffers/textures BEFORE mutating atlas or encoding!
		const size_t atlasBytes = static_cast<size_t>( atlasWidth_ ) * atlasHeight_ * 4u;
		if ( needsRepack ) {
			if ( repackScratchTex_ == nil ) {
				MTLTextureDescriptor* sDesc =
					[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
																	   width:atlasWidth_
																	  height:atlasHeight_
																   mipmapped:NO];
				sDesc.storageMode = MTLStorageModeShared;
				sDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
				repackScratchTex_ = [device_ newTextureWithDescriptor:sDesc];
			}
			if ( repackZeroBuf_ == nil || repackZeroBuf_.length < atlasBytes ) {
				repackZeroBuf_ = [device_ newBufferWithLength:atlasBytes options:MTLResourceStorageModeShared];
				if ( repackZeroBuf_ != nil ) {
					std::memset( repackZeroBuf_.contents, 0, atlasBytes );
				}
			}
			if ( repackScratchTex_ == nil || repackZeroBuf_ == nil ) {
				return 0u;
			}
		}

		FtMsdfDispatchUniforms u{};
		if ( !jobs.empty() ) {
			uint32_t maxW = 1u;
			uint32_t maxH = 1u;
			for ( const FtMsdfTileJob& j : jobs ) {
				maxW = std::max( maxW, j.tileWidth );
				maxH = std::max( maxH, j.tileHeight );
			}
			u.jobCount = static_cast<uint32_t>( jobs.size() );
			u.maxTileWidth = maxW;
			u.maxTileHeight = maxH;
			u.atlasWidth = atlasWidth_;

			const size_t jobBytes = jobs.size() * sizeof( FtMsdfTileJob );
			const size_t segBytes = std::max<size_t>( 1u, segs.size() ) * sizeof( FtCurveSegment );
			if ( jobBuf_ == nil || jobBuf_.length < jobBytes ) {
				jobBuf_ = [device_ newBufferWithLength:std::max<size_t>( jobBytes, 4096u )
											   options:MTLResourceStorageModeShared];
			}
			if ( segBuf_ == nil || segBuf_.length < segBytes ) {
				segBuf_ = [device_ newBufferWithLength:std::max<size_t>( segBytes, 16384u )
											   options:MTLResourceStorageModeShared];
			}
			if ( jobBuf_ == nil || segBuf_ == nil ) {
				return 0u;
			}
			std::memcpy( jobBuf_.contents, jobs.data(), jobBytes );
			if ( !segs.empty() ) {
				std::memcpy( segBuf_.contents, segs.data(), segs.size() * sizeof( FtCurveSegment ) );
			}
		}

		// 1. Encode GPU selective LRU repack blit (preserving surviving MRU tiles on GPU).
		if ( needsRepack ) {
			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			if ( blit == nil ) {
				return 0u;
			}
			blit.label = @"FontAndTextEngine.LruAtlasRepackBlit";
			[blit copyFromBuffer:repackZeroBuf_
						 sourceOffset:0u
					sourceBytesPerRow:atlasWidth_ * 4u
				  sourceBytesPerImage:atlasBytes
						   sourceSize:MTLSizeMake( atlasWidth_, atlasHeight_, 1u )
							toTexture:repackScratchTex_
					 destinationSlice:0u
					 destinationLevel:0u
					destinationOrigin:MTLOriginMake( 0u, 0u, 0u )];
			for ( const AtlasTileCopyOp& op : atlas.pendingRepackCopies() ) {
				if ( op.width == 0u || op.height == 0u ) {
					continue;
				}
				if ( static_cast<uint32_t>( op.srcX ) + op.width > atlasWidth_ ||
					 static_cast<uint32_t>( op.srcY ) + op.height > atlasHeight_ ||
					 static_cast<uint32_t>( op.dstX ) + op.width > atlasWidth_ ||
					 static_cast<uint32_t>( op.dstY ) + op.height > atlasHeight_ ) {
					continue;
				}
				[blit copyFromTexture:atlasTex_
						  sourceSlice:0u
						  sourceLevel:0u
						 sourceOrigin:MTLOriginMake( op.srcX, op.srcY, 0u )
						   sourceSize:MTLSizeMake( op.width, op.height, 1u )
							toTexture:repackScratchTex_
					 destinationSlice:0u
					 destinationLevel:0u
					destinationOrigin:MTLOriginMake( op.dstX, op.dstY, 0u )];
			}
			[blit copyFromTexture:repackScratchTex_
					  sourceSlice:0u
					  sourceLevel:0u
					 sourceOrigin:MTLOriginMake( 0u, 0u, 0u )
					   sourceSize:MTLSizeMake( atlasWidth_, atlasHeight_, 1u )
						toTexture:atlasTex_
				 destinationSlice:0u
				 destinationLevel:0u
				destinationOrigin:MTLOriginMake( 0u, 0u, 0u )];
			[blit endEncoding];
		}

		// 2. Dispatch Metal 3.1 MSDF compute rasterizer for newly queued tiles.
		if ( !jobs.empty() ) {
			id<MTLComputeCommandEncoder> enc = [cmd computeCommandEncoder];
			if ( enc == nil ) {
				return 0u;
			}
			enc.label = @"FontAndTextEngine.MsdfAtlasGen";
			[enc setComputePipelineState:msdfGenPso_];
			[enc setBytes:&u length:sizeof( u ) atIndex:0];
			[enc setBuffer:jobBuf_ offset:0 atIndex:1];
			[enc setBuffer:segBuf_ offset:0 atIndex:2];
			[enc setTexture:atlasTex_ atIndex:0];
			[enc dispatchThreads:MTLSizeMake( u.maxTileWidth, u.maxTileHeight, u.jobCount )
				threadsPerThreadgroup:MTLSizeMake( 8u, 8u, 1u )];
			[enc endEncoding];
		}

		// 3. Arm lockless Metal completion tracker & transition tiles Requested -> Encoded!
		auto box = std::make_shared<GpuCmdCompletionBox>();
		box->cmd = cmd;
		[cmd addCompletedHandler:^( id<MTLCommandBuffer> cb ) {
		  const uint8_t done = ( cb.status == MTLCommandBufferStatusCompleted ) ? 1u : 2u;
		  box->state.store( done, std::memory_order_release );
		}];
		const uint64_t gen = atlas.markPendingEncoded( fontId, needsRepack, box, &pollMetalCmdBox );
		if ( outGeneration != nullptr ) {
			*outGeneration = gen;
		}
		return u.jobCount;
	}

	// Pure Typed Effect: encodes pending GPU repack + compute tiles and transitions them
	// Requested -> Encoded WITHOUT prematurely publishing GlyphAtlasPageUploadedEvent!
	// Preserves all pending work if `cmd == nil` or encoding fails.
	[[nodiscard]] auto encodeGeneratePendingTilesEffect( id<MTLCommandBuffer> cmd, MsdfGlyphAtlas& atlas,
														 uint32_t fontId ) {
		return engine::fx::defer<GpuAtlasEncodeReceipt, FontError, engine::events::EventRuntime>(
			[this, cmd, &atlas, fontId]( const engine::events::EventRuntime& ) -> FontResult<GpuAtlasEncodeReceipt> {
				const bool hadRepack = atlas.hasPendingRepack();
				const bool hadJobs = !atlas.pendingJobs().empty();
				if ( !hadRepack && !hadJobs ) {
					return FontResult<GpuAtlasEncodeReceipt>::success( GpuAtlasEncodeReceipt{} );
				}
				uint64_t gen = 0u;
				const uint32_t encoded = encodeGeneratePendingTiles( cmd, atlas, fontId, &gen );
				if ( gen == 0u ) {
					return FontResult<GpuAtlasEncodeReceipt>::failure( FontError{
						FontErrorCode::GpuEncodeFailed,
						"Failed encoding GPU MSDF atlas tile batch (pending work preserved)",
						{},
					} );
				}
				return FontResult<GpuAtlasEncodeReceipt>::success(
					GpuAtlasEncodeReceipt{ gen, encoded, hadRepack } );
			} );
	}

	// Pure Typed Effect: publishes GlyphAtlasPageUploadedEvent ONLY for GPU batches whose Metal
	// command buffer has ACTUALLY completed (transitioning tiles Encoded -> Completed).
	// Atomic against EventBus backpressure: retains un-published completed batches on failure!
	[[nodiscard]] static auto publishCompletedGpuUploadsEffect( MsdfGlyphAtlas& atlas, uint32_t& uploadSeq ) noexcept {
		return engine::fx::defer<uint32_t, engine::events::EventError, engine::events::EventRuntime>(
			[&atlas, &uploadSeq]( const engine::events::EventRuntime& rt )
				-> engine::fx::Result<uint32_t, engine::events::EventError> {
				uint32_t published = 0u;
				GlyphAtlasPageUploadedEvent ev{};
				uint64_t gen = 0u;
				while ( atlas.peekNextCompletedGpuBatch( ev, gen, uploadSeq + 1u ) ) {
					if ( rt.bus != nullptr ) {
						auto st = engine::events::emit<GlyphAtlasPageUploadedEvent>( ev ).run( rt );
						if ( !st ) {
							return engine::fx::Result<uint32_t, engine::events::EventError>::failure(
								std::move( st ).error() );
						}
					}
					++uploadSeq;
					atlas.acknowledgeCompletedGpuBatch( gen );
					++published;
				}
				return engine::fx::Result<uint32_t, engine::events::EventError>::success( published );
			} );
	}

	// Pure Typed Effect: explicit GPU completion hook for external fence/completion callbacks.
	// Marks `generation` Completed and atomically publishes ONE GlyphAtlasPageUploadedEvent.
	[[nodiscard]] static auto markGenerationCompletedEffect( MsdfGlyphAtlas& atlas, uint64_t generation,
															 uint32_t& uploadSeq ) noexcept {
		return engine::fx::defer<bool, engine::events::EventError, engine::events::EventRuntime>(
			[&atlas, generation, &uploadSeq]( const engine::events::EventRuntime& rt )
				-> engine::fx::Result<bool, engine::events::EventError> {
				if ( !atlas.markGenerationReadyForPublish( generation ) ) {
					return engine::fx::Result<bool, engine::events::EventError>::success( false );
				}
				GlyphAtlasPageUploadedEvent ev{};
				uint64_t peekGen = 0u;
				while ( atlas.peekNextCompletedGpuBatch( ev, peekGen, uploadSeq + 1u ) ) {
					if ( rt.bus != nullptr ) {
						auto st = engine::events::emit<GlyphAtlasPageUploadedEvent>( ev ).run( rt );
						if ( !st ) {
							return engine::fx::Result<bool, engine::events::EventError>::failure(
								std::move( st ).error() );
						}
					}
					++uploadSeq;
					atlas.acknowledgeCompletedGpuBatch( peekGen );
					if ( peekGen == generation ) {
						return engine::fx::Result<bool, engine::events::EventError>::success( true );
					}
				}
				return engine::fx::Result<bool, engine::events::EventError>::success( true );
			} );
	}

	// Single-draw instanced GPU text pass with outline, drop shadow & outer glow.
	void encodeRenderTextQuads( id<MTLCommandBuffer> cmd, id<MTLTexture> targetTex,
								std::span<const FtGlyphQuad> quads, float dpiScale = 1.0f, float timeSec = 0.0f,
								bool clearTarget = false,
								MTLClearColor clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 0.0 ) ) {
		if ( cmd == nil || targetTex == nil || textRenderPso_ == nil || atlasTex_ == nil ) {
			return;
		}
		const size_t quadBytes = quads.size() * sizeof( FtGlyphQuad );
		if ( !quads.empty() ) {
			if ( quadBuf_ == nil || quadBuf_.length < quadBytes ) {
				quadBuf_ = [device_ newBufferWithLength:std::max<size_t>( quadBytes, 8192u )
												options:MTLResourceStorageModeShared];
			}
			if ( quadBuf_ != nil ) {
				std::memcpy( quadBuf_.contents, quads.data(), quadBytes );
			}
		}

		MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
		rp.colorAttachments[0].texture = targetTex;
		rp.colorAttachments[0].loadAction = clearTarget ? MTLLoadActionClear : MTLLoadActionLoad;
		rp.colorAttachments[0].clearColor = clearColor;
		rp.colorAttachments[0].storeAction = MTLStoreActionStore;

		id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
		if ( enc == nil ) {
			return;
		}
		enc.label = @"FontAndTextEngine.MsdfTextPass";

		if ( !quads.empty() && quadBuf_ != nil ) {
			const float w = static_cast<float>( targetTex.width );
			const float h = static_cast<float>( targetTex.height );
			FtTextFrameUniforms frame{};
			frame.viewportPx = simd_float2{ w, h };
			frame.invViewportPx = simd_float2{ 1.0f / std::max( w, 1.0f ), 1.0f / std::max( h, 1.0f ) };
			frame.atlasSizePx = simd_float2{ static_cast<float>( atlasWidth_ ), static_cast<float>( atlasHeight_ ) };
			frame.dpiScale = dpiScale;
			frame.timeSec = timeSec;

			[enc setRenderPipelineState:textRenderPso_];
			[enc setVertexBytes:&frame length:sizeof( frame ) atIndex:0];
			[enc setVertexBuffer:quadBuf_ offset:0 atIndex:1];
			[enc setFragmentBytes:&frame length:sizeof( frame ) atIndex:0];
			[enc setFragmentBuffer:quadBuf_ offset:0 atIndex:1];
			[enc setFragmentTexture:atlasTex_ atIndex:0];
			[enc drawPrimitives:MTLPrimitiveTypeTriangle
					vertexStart:0
					vertexCount:6
				  instanceCount:static_cast<NSUInteger>( quads.size() )];
		}

		[enc endEncoding];
	}

private:
	struct GpuCmdCompletionBox {
		mutable std::atomic<uint8_t> state{ 0u }; // 0=in-flight, 1=completed, 2=failed
#if __has_feature( objc_arc )
		__weak id<MTLCommandBuffer> cmd = nil;
#else
		id<MTLCommandBuffer> cmd = nil;
#endif
	};

	static uint8_t pollMetalCmdBox( const void* p ) noexcept {
		if ( p == nullptr ) {
			return 0u;
		}
		const auto* box = static_cast<const GpuCmdCompletionBox*>( p );
		const uint8_t cur = box->state.load( std::memory_order_acquire );
		if ( cur != 0u ) {
			return cur;
		}
		id<MTLCommandBuffer> strongCmd = box->cmd;
		if ( strongCmd != nil ) {
			const MTLCommandBufferStatus st = strongCmd.status;
			if ( st == MTLCommandBufferStatusCompleted ) {
				box->state.store( 1u, std::memory_order_release );
				return 1u;
			}
			if ( st == MTLCommandBufferStatusError ) {
				box->state.store( 2u, std::memory_order_release );
				return 2u;
			}
		}
		return 0u;
	}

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
	id<MTLComputePipelineState> msdfGenPso_ = nil;
	id<MTLRenderPipelineState> textRenderPso_ = nil;
	id<MTLTexture> atlasTex_ = nil;
	id<MTLTexture> repackScratchTex_ = nil;
	id<MTLBuffer> repackZeroBuf_ = nil;
	id<MTLBuffer> jobBuf_ = nil;
	id<MTLBuffer> segBuf_ = nil;
	id<MTLBuffer> quadBuf_ = nil;
	uint32_t atlasWidth_ = 1024u;
	uint32_t atlasHeight_ = 512u;
};

#endif // __OBJC__

} // namespace engine::ui
