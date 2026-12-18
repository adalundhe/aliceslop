#pragma once

// Pure C++20 header-only Frontier UI/Input/Accessibility/Haptics subsystem mirroring
// `OrraMetal/Engine/Config/UI/Frontier/accessibility_haptics_input_and_diegetic_ui_config.json`.
// Opt-in zero-cost when disabled; zero steady-state heap allocations on all hot paths;
// zero __OBJC__ or Game/ dependencies.

#include "Engine/Core/Config.hpp"
#include "Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace engine::ui::frontier {

namespace ahid_detail {

[[nodiscard]] inline float sanitizeFinite( float value, float fallback = 0.0f ) noexcept {
	return std::isfinite( value ) ? value : fallback;
}

[[nodiscard]] inline double sanitizeFiniteDouble( double value, double fallback = 0.0 ) noexcept {
	return std::isfinite( value ) ? value : fallback;
}

[[nodiscard]] inline float clamp01( float value ) noexcept {
	const float v = sanitizeFinite( value, 0.0f );
	return std::clamp( v, 0.0f, 1.0f );
}

[[nodiscard]] inline float dot3( UiVec3 a, UiVec3 b ) noexcept {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] inline UiVec3 sub3( UiVec3 a, UiVec3 b ) noexcept {
	return UiVec3{ a.x - b.x, a.y - b.y, a.z - b.z };
}

[[nodiscard]] inline UiVec3 add3( UiVec3 a, UiVec3 b ) noexcept {
	return UiVec3{ a.x + b.x, a.y + b.y, a.z + b.z };
}

[[nodiscard]] inline UiVec3 scale3( UiVec3 a, float s ) noexcept {
	return UiVec3{ a.x * s, a.y * s, a.z * s };
}

[[nodiscard]] inline UiVec3 cross3( UiVec3 a, UiVec3 b ) noexcept {
	return UiVec3{ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

[[nodiscard]] inline float lengthSq3( UiVec3 a ) noexcept {
	return dot3( a, a );
}

[[nodiscard]] inline float length3( UiVec3 a ) noexcept {
	const float lsq = sanitizeFinite( lengthSq3( a ), 0.0f );
	return ( lsq > 0.0f ) ? std::sqrt( lsq ) : 0.0f;
}

[[nodiscard]] inline UiVec3 safeNormalize3( UiVec3 a, UiVec3 fallback ) noexcept {
	const UiVec3 clean{ sanitizeFinite( a.x ), sanitizeFinite( a.y ), sanitizeFinite( a.z ) };
	const float len = length3( clean );
	if ( len <= 1e-7f ) {
		return fallback;
	}
	const float inv = 1.0f / len;
	return UiVec3{ clean.x * inv, clean.y * inv, clean.z * inv };
}

[[nodiscard]] inline bool rectContains( UiRect2D r, float px, float py ) noexcept {
	if ( !std::isfinite( px ) || !std::isfinite( py ) ) {
		return false;
	}
	return px >= r.x && px <= ( r.x + r.width ) && py >= r.y && py <= ( r.y + r.height );
}

[[nodiscard]] inline float pointToSegmentDistance2D( UiVec2 p, UiVec2 a, UiVec2 b, float& outT ) noexcept {
	const float vx = b.x - a.x;
	const float vy = b.y - a.y;
	const float wx = p.x - a.x;
	const float wy = p.y - a.y;
	const float lenSq = vx * vx + vy * vy;
	float t = 0.0f;
	if ( lenSq > 1e-10f ) {
		t = std::clamp( ( wx * vx + wy * vy ) / lenSq, 0.0f, 1.0f );
	}
	outT = t;
	const float cx = a.x + t * vx - p.x;
	const float cy = a.y + t * vy - p.y;
	return std::sqrt( std::max( 0.0f, cx * cx + cy * cy ) );
}

// Zero-allocation bounded RFC 8259 JSON text writer targeting a caller-owned char span.
class BoundedJsonWriter {
	std::span<char> buf_{};
	size_t pos_ = 0u;
	bool overflow_ = false;

public:
	explicit BoundedJsonWriter( std::span<char> buffer ) noexcept : buf_( buffer ) {
		if ( !buf_.empty() ) {
			buf_[0] = '\0';
		} else {
			overflow_ = true;
		}
	}

	void appendChar( char c ) noexcept {
		if ( overflow_ || pos_ + 1u >= buf_.size() ) {
			overflow_ = true;
			return;
		}
		buf_[pos_++] = c;
		buf_[pos_] = '\0';
	}

	void appendRaw( std::string_view text ) noexcept {
		if ( overflow_ || text.empty() ) {
			return;
		}
		if ( pos_ + text.size() >= buf_.size() ) {
			overflow_ = true;
			return;
		}
		std::memcpy( buf_.data() + pos_, text.data(), text.size() );
		pos_ += text.size();
		buf_[pos_] = '\0';
	}

	void appendEscapedString( std::string_view text ) noexcept {
		appendChar( '"' );
		for ( const char ch : text ) {
			const unsigned char u = static_cast<unsigned char>( ch );
			if ( ch == '"' ) {
				appendRaw( "\\\"" );
			} else if ( ch == '\\' ) {
				appendRaw( "\\\\" );
			} else if ( ch == '\n' ) {
				appendRaw( "\\n" );
			} else if ( ch == '\r' ) {
				appendRaw( "\\r" );
			} else if ( ch == '\t' ) {
				appendRaw( "\\t" );
			} else if ( u < 0x20u ) {
				char esc[8];
				const int n = std::snprintf( esc, sizeof( esc ), "\\u%04x", static_cast<unsigned>( u ) );
				if ( n > 0 ) {
					appendRaw( std::string_view( esc, static_cast<size_t>( n ) ) );
				}
			} else {
				appendChar( ch );
			}
		}
		appendChar( '"' );
	}

	void appendFloat( float rawValue ) noexcept {
		const float safe = std::clamp( sanitizeFinite( rawValue, 0.0f ), -1e12f, 1e12f );
		char tmp[64];
		const int n = std::snprintf( tmp, sizeof( tmp ), "%.6f", static_cast<double>( safe ) );
		if ( n <= 0 ) {
			appendRaw( "0.0" );
			return;
		}
		size_t len = static_cast<size_t>( std::min<int>( n, static_cast<int>( sizeof( tmp ) - 1u ) ) );
		const size_t dotPos = std::string_view( tmp, len ).find( '.' );
		if ( dotPos != std::string_view::npos ) {
			while ( len > dotPos + 2u && tmp[len - 1u] == '0' ) {
				--len;
			}
			if ( len == dotPos + 1u ) {
				appendRaw( std::string_view( tmp, len ) );
				appendChar( '0' );
				return;
			}
		}
		if ( len >= 2u && tmp[0] == '-' && std::string_view( tmp, len ) == "-0.0" ) {
			appendRaw( "0.0" );
			return;
		}
		appendRaw( std::string_view( tmp, len ) );
	}

	[[nodiscard]] size_t size() const noexcept { return pos_; }
	[[nodiscard]] bool overflowed() const noexcept { return overflow_; }
	[[nodiscard]] std::string_view view() const noexcept {
		return buf_.empty() ? std::string_view{} : std::string_view( buf_.data(), pos_ );
	}
};

} // namespace ahid_detail

// Zero-allocation fixed-capacity UTF-8 inline string buffer.
template <size_t CapacityBytes> struct FixedText {
	static_assert( CapacityBytes >= 2u, "FixedText requires at least 2 bytes" );
	std::array<char, CapacityBytes> data{};
	uint16_t length = 0u;

	void clear() noexcept {
		data[0] = '\0';
		length = 0u;
	}

	void assign( std::string_view text ) noexcept {
		const size_t n = std::min<size_t>( text.size(), CapacityBytes - 1u );
		if ( n > 0u ) {
			std::memcpy( data.data(), text.data(), n );
		}
		data[n] = '\0';
		length = static_cast<uint16_t>( n );
	}

	[[nodiscard]] std::string_view view() const noexcept {
		return std::string_view( data.data(), static_cast<size_t>( length ) );
	}
	[[nodiscard]] const char* cStr() const noexcept { return data.data(); }
	[[nodiscard]] bool empty() const noexcept { return length == 0u; }
	[[nodiscard]] size_t size() const noexcept { return static_cast<size_t>( length ); }
};

// Strict mirrored configuration matching:
// OrraMetal/Engine/Config/UI/Frontier/accessibility_haptics_input_and_diegetic_ui_config.json
struct AccessibilityHapticsInputAndDiegeticUiConfig {
	bool enabled = true;

	uint32_t a11yMaxNodes = 256u;
	uint32_t a11yAnnouncementCapacity = 64u;
	float wcagAaNormalRatio = 4.5f;
	float wcagAaLargeRatio = 3.0f;
	float wcagAaaNormalRatio = 7.0f;
	float wcagAaaLargeRatio = 4.5f;
	float uiScaleMin = 0.75f;
	float uiScaleMax = 2.5f;
	float dyslexiaLineHeightMultiplier = 1.5f;
	float dyslexiaLetterSpacingEm = 0.12f;
	float dyslexiaWordSpacingEm = 0.16f;

	uint32_t captionMaxVisible = 6u;
	uint32_t captionQueueCapacity = 32u;
	float captionDefaultDurationSec = 4.0f;
	float captionMinDurationSec = 1.0f;
	float captionMaxDurationSec = 15.0f;
	uint32_t soundRadarMaxArcs = 16u;
	float soundRadarArcHalfSpanDeg = 18.0f;
	float soundRadarDefaultTtlSec = 1.25f;
	float soundRadarMaxDistanceM = 40.0f;

	float holdToggleDebounceMs = 35.0f;
	float rapidTapToHoldPulseHz = 10.0f;

	uint32_t hapticSampleRateHz = 1000u;
	uint32_t hapticMaxEvents = 64u;
	uint32_t hapticAhapBufferBytes = 16384u;
	float triggerMaxForceNewtons = 14.0f;
	float triggerBreakWallDropRatio = 0.25f;
	float triggerEngineDefaultHz = 32.0f;

	uint32_t inputMaxActions = 64u;
	uint32_t inputMaxBindings = 128u;
	float inputDefaultDeadzone = 0.15f;
	float inputHoldThresholdMs = 350.0f;
	float inputDoubleTapWindowMs = 280.0f;
	float inputChordWindowMs = 90.0f;
	float inputComboWindowMs = 400.0f;
	float inputCombatBufferMs = 100.0f;
	float gyroSensitivityScale = 1.0f;
	float steeringWheelMaxLockDeg = 900.0f;
	float hotasThrottleDetentPos = 0.8f;
	float hotasThrottleDetentHalfWidth = 0.03f;

	uint32_t diegeticMaxPanels = 16u;
	uint32_t diegeticMaxWidgetsPerPanel = 64u;
	float diegeticReferenceDistanceM = 1.5f;
	float diegeticMinReadabilityScale = 0.65f;
	float diegeticMaxReadabilityScale = 2.5f;

	uint32_t dockMaxNodes = 64u;
	float dockMinPaneSizePx = 48.0f;
	uint32_t inspectorMaxFields = 128u;
	uint32_t nodeGraphMaxNodes = 128u;
	uint32_t nodeGraphMaxEdges = 256u;
	float nodeGraphPinHitRadiusPx = 8.0f;
	float nodeGraphEdgeHitThresholdPx = 6.0f;
	float nodeGraphMinZoom = 0.25f;
	float nodeGraphMaxZoom = 4.0f;

	[[nodiscard]] bool
	operator==( const AccessibilityHapticsInputAndDiegeticUiConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<AccessibilityHapticsInputAndDiegeticUiConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		AccessibilityHapticsInputAndDiegeticUiConfig c{};

		c.enabled = r.requireBool( "enabled" );
		c.a11yMaxNodes = r.requireUintAtLeast( "a11y_max_nodes", 4u );
		c.a11yAnnouncementCapacity = r.requireUintAtLeast( "a11y_announcement_capacity", 4u );
		c.wcagAaNormalRatio = r.requireFloat( "wcag_aa_normal_ratio", 1.0f, 21.0f );
		c.wcagAaLargeRatio = r.requireFloat( "wcag_aa_large_ratio", 1.0f, 21.0f );
		c.wcagAaaNormalRatio = r.requireFloat( "wcag_aaa_normal_ratio", 1.0f, 21.0f );
		c.wcagAaaLargeRatio = r.requireFloat( "wcag_aaa_large_ratio", 1.0f, 21.0f );
		c.uiScaleMin = r.requireFloat( "ui_scale_min", 0.25f, 4.0f );
		c.uiScaleMax = r.requireFloat( "ui_scale_max", 0.5f, 8.0f );
		c.dyslexiaLineHeightMultiplier = r.requireFloat( "dyslexia_line_height_multiplier", 1.0f, 4.0f );
		c.dyslexiaLetterSpacingEm = r.requireFloat( "dyslexia_letter_spacing_em", 0.0f, 1.0f );
		c.dyslexiaWordSpacingEm = r.requireFloat( "dyslexia_word_spacing_em", 0.0f, 1.0f );

		c.captionMaxVisible = r.requireUintAtLeast( "caption_max_visible", 1u );
		c.captionQueueCapacity = r.requireUintAtLeast( "caption_queue_capacity", 1u );
		c.captionDefaultDurationSec = r.requireFloat( "caption_default_duration_sec", 0.1f, 120.0f );
		c.captionMinDurationSec = r.requireFloat( "caption_min_duration_sec", 0.1f, 60.0f );
		c.captionMaxDurationSec = r.requireFloat( "caption_max_duration_sec", 0.2f, 300.0f );
		c.soundRadarMaxArcs = r.requireUintAtLeast( "sound_radar_max_arcs", 1u );
		c.soundRadarArcHalfSpanDeg = r.requireFloat( "sound_radar_arc_half_span_deg", 1.0f, 90.0f );
		c.soundRadarDefaultTtlSec = r.requireFloat( "sound_radar_default_ttl_sec", 0.05f, 30.0f );
		c.soundRadarMaxDistanceM = r.requireFloat( "sound_radar_max_distance_m", 0.5f, 10000.0f );

		c.holdToggleDebounceMs = r.requireFloat( "hold_toggle_debounce_ms", 0.0f, 1000.0f );
		c.rapidTapToHoldPulseHz = r.requireFloat( "rapid_tap_to_hold_pulse_hz", 1.0f, 120.0f );

		c.hapticSampleRateHz = r.requireUint( "haptic_sample_rate_hz", 60u, 96000u );
		c.hapticMaxEvents = r.requireUintAtLeast( "haptic_max_events", 1u );
		c.hapticAhapBufferBytes = r.requireUintAtLeast( "haptic_ahap_buffer_bytes", 256u );
		c.triggerMaxForceNewtons = r.requireFloat( "trigger_max_force_newtons", 0.5f, 50.0f );
		c.triggerBreakWallDropRatio = r.requireFloat( "trigger_break_wall_drop_ratio", 0.0f, 0.95f );
		c.triggerEngineDefaultHz = r.requireFloat( "trigger_engine_default_hz", 1.0f, 250.0f );

		c.inputMaxActions = r.requireUintAtLeast( "input_max_actions", 1u );
		c.inputMaxBindings = r.requireUintAtLeast( "input_max_bindings", 1u );
		c.inputDefaultDeadzone = r.requireFloat( "input_default_deadzone", 0.0f, 0.9f );
		c.inputHoldThresholdMs = r.requireFloat( "input_hold_threshold_ms", 10.0f, 5000.0f );
		c.inputDoubleTapWindowMs = r.requireFloat( "input_double_tap_window_ms", 20.0f, 2000.0f );
		c.inputChordWindowMs = r.requireFloat( "input_chord_window_ms", 5.0f, 1000.0f );
		c.inputComboWindowMs = r.requireFloat( "input_combo_window_ms", 20.0f, 3000.0f );
		c.inputCombatBufferMs = r.requireFloat( "input_combat_buffer_ms", 0.0f, 1000.0f );
		c.gyroSensitivityScale = r.requireFloat( "gyro_sensitivity_scale", 0.01f, 20.0f );
		c.steeringWheelMaxLockDeg = r.requireFloat( "steering_wheel_max_lock_deg", 90.0f, 1800.0f );
		c.hotasThrottleDetentPos = r.requireFloat( "hotas_throttle_detent_pos", 0.05f, 0.95f );
		c.hotasThrottleDetentHalfWidth = r.requireFloat( "hotas_throttle_detent_half_width", 0.0f, 0.25f );

		c.diegeticMaxPanels = r.requireUintAtLeast( "diegetic_max_panels", 1u );
		c.diegeticMaxWidgetsPerPanel = r.requireUintAtLeast( "diegetic_max_widgets_per_panel", 1u );
		c.diegeticReferenceDistanceM = r.requireFloat( "diegetic_reference_distance_m", 0.1f, 100.0f );
		c.diegeticMinReadabilityScale = r.requireFloat( "diegetic_min_readability_scale", 0.1f, 4.0f );
		c.diegeticMaxReadabilityScale = r.requireFloat( "diegetic_max_readability_scale", 0.25f, 16.0f );

		c.dockMaxNodes = r.requireUintAtLeast( "dock_max_nodes", 1u );
		c.dockMinPaneSizePx = r.requireFloat( "dock_min_pane_size_px", 1.0f, 2048.0f );
		c.inspectorMaxFields = r.requireUintAtLeast( "inspector_max_fields", 1u );
		c.nodeGraphMaxNodes = r.requireUintAtLeast( "node_graph_max_nodes", 1u );
		c.nodeGraphMaxEdges = r.requireUintAtLeast( "node_graph_max_edges", 1u );
		c.nodeGraphPinHitRadiusPx = r.requireFloat( "node_graph_pin_hit_radius_px", 1.0f, 64.0f );
		c.nodeGraphEdgeHitThresholdPx = r.requireFloat( "node_graph_edge_hit_threshold_px", 1.0f, 64.0f );
		c.nodeGraphMinZoom = r.requireFloat( "node_graph_min_zoom", 0.05f, 4.0f );
		c.nodeGraphMaxZoom = r.requireFloat( "node_graph_max_zoom", 0.25f, 32.0f );

		if ( r.ok() && c.uiScaleMax <= c.uiScaleMin ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "ui_scale_max",
					"ui_scale_max must be strictly greater than ui_scale_min" );
		}
		if ( r.ok() && c.wcagAaaNormalRatio < c.wcagAaNormalRatio ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "wcag_aaa_normal_ratio",
					"wcag_aaa_normal_ratio must be >= wcag_aa_normal_ratio" );
		}
		if ( r.ok() && c.wcagAaaLargeRatio < c.wcagAaLargeRatio ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "wcag_aaa_large_ratio",
					"wcag_aaa_large_ratio must be >= wcag_aa_large_ratio" );
		}
		if ( r.ok() && c.captionMaxVisible > c.captionQueueCapacity ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "caption_max_visible",
					"caption_max_visible must be <= caption_queue_capacity" );
		}
		if ( r.ok() && ( c.captionDefaultDurationSec < c.captionMinDurationSec ||
						 c.captionDefaultDurationSec > c.captionMaxDurationSec ) ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "caption_default_duration_sec",
					"caption_default_duration_sec must lie in [caption_min_duration_sec, "
					"caption_max_duration_sec]" );
		}
		if ( r.ok() && c.diegeticMaxReadabilityScale < c.diegeticMinReadabilityScale ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "diegetic_max_readability_scale",
					"diegetic_max_readability_scale must be >= diegetic_min_readability_scale" );
		}
		if ( r.ok() && c.nodeGraphMaxZoom <= c.nodeGraphMinZoom ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "node_graph_max_zoom",
					"node_graph_max_zoom must be strictly greater than node_graph_min_zoom" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<AccessibilityHapticsInputAndDiegeticUiConfig>(
				std::move( st ).error() );
		}
		return engine::core::configOk<AccessibilityHapticsInputAndDiegeticUiConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const AccessibilityHapticsInputAndDiegeticUiConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<AccessibilityHapticsInputAndDiegeticUiConfig>(
			"UI/Frontier/AccessibilityHapticsInputAndDiegeticUi" );
	}
};

// ----------------------------------------------------------------------------
// 1. Comprehensive Accessibility Engine:
//    - WCAG 2.1 AA/AAA Contrast Verifier & Auto-Adjuster
//    - Live Semantic Accessibility Tree & VoiceOver/Screen-Reader Announcements
//    - Closed-Captioning & 360-Degree Directional Sound Radar
//    - Visual / Cognitive / Motor Accessibility Preferences & Remaps
// ----------------------------------------------------------------------------

struct WcagContrastReport {
	float ratio = 1.0f;
	float requiredRatio = 4.5f;
	bool passesAA = false;
	bool passesAAA = false;
	bool passesRequested = false;
};

struct WcagAdjustedPair {
	UiRgba foreground{};
	UiRgba background{};
	float achievedRatio = 1.0f;
	bool backgroundModified = false;
};

class WcagContrastEngine {
public:
	// W3C WCAG 2.1 relative luminance linearization (IEC 61966-2-1 threshold 0.04045) in double precision.
	[[nodiscard]] static double linearizeSrgbChannelDouble( double channel01 ) noexcept {
		const double c = std::clamp( ahid_detail::sanitizeFiniteDouble( channel01, 0.0 ), 0.0, 1.0 );
		if ( c <= 0.04045 ) {
			return c / 12.92;
		}
		return std::pow( ( c + 0.055 ) / 1.055, 2.4 );
	}

	[[nodiscard]] static float linearizeSrgbChannel( float channel01 ) noexcept {
		return static_cast<float>( linearizeSrgbChannelDouble( static_cast<double>( channel01 ) ) );
	}

	[[nodiscard]] static UiRgba compositeOver( UiRgba fg, UiRgba bg ) noexcept {
		const float a = ahid_detail::clamp01( fg.a );
		const float invA = 1.0f - a;
		return UiRgba{
			ahid_detail::clamp01( fg.r ) * a + ahid_detail::clamp01( bg.r ) * invA,
			ahid_detail::clamp01( fg.g ) * a + ahid_detail::clamp01( bg.g ) * invA,
			ahid_detail::clamp01( fg.b ) * a + ahid_detail::clamp01( bg.b ) * invA,
			1.0f,
		};
	}

	// W3C WCAG 2.1 relative luminance: L = 0.2126*R + 0.7152*G + 0.0722*B.
	[[nodiscard]] static double relativeLuminanceDouble( UiRgba srgb ) noexcept {
		return 0.2126 * linearizeSrgbChannelDouble( static_cast<double>( srgb.r ) ) +
			   0.7152 * linearizeSrgbChannelDouble( static_cast<double>( srgb.g ) ) +
			   0.0722 * linearizeSrgbChannelDouble( static_cast<double>( srgb.b ) );
	}

	[[nodiscard]] static float relativeLuminance( UiRgba srgb ) noexcept {
		return static_cast<float>( relativeLuminanceDouble( srgb ) );
	}

	// W3C WCAG 2.1 contrast ratio in double precision: (L_lighter + 0.05) / (L_darker + 0.05) in [1, 21].
	[[nodiscard]] static double contrastRatioDouble( UiRgba foreground, UiRgba background ) noexcept {
		const double a = std::clamp( ahid_detail::sanitizeFiniteDouble( foreground.a, 0.0 ), 0.0, 1.0 );
		const double invA = 1.0 - a;
		const double bgR = std::clamp( ahid_detail::sanitizeFiniteDouble( background.r, 0.0 ), 0.0, 1.0 );
		const double bgG = std::clamp( ahid_detail::sanitizeFiniteDouble( background.g, 0.0 ), 0.0, 1.0 );
		const double bgB = std::clamp( ahid_detail::sanitizeFiniteDouble( background.b, 0.0 ), 0.0, 1.0 );
		const double effR =
			std::clamp( ahid_detail::sanitizeFiniteDouble( foreground.r, 0.0 ), 0.0, 1.0 ) * a + bgR * invA;
		const double effG =
			std::clamp( ahid_detail::sanitizeFiniteDouble( foreground.g, 0.0 ), 0.0, 1.0 ) * a + bgG * invA;
		const double effB =
			std::clamp( ahid_detail::sanitizeFiniteDouble( foreground.b, 0.0 ), 0.0, 1.0 ) * a + bgB * invA;
		const double l1 = 0.2126 * linearizeSrgbChannelDouble( effR ) +
						  0.7152 * linearizeSrgbChannelDouble( effG ) +
						  0.0722 * linearizeSrgbChannelDouble( effB );
		const double l2 = 0.2126 * linearizeSrgbChannelDouble( bgR ) +
						  0.7152 * linearizeSrgbChannelDouble( bgG ) +
						  0.0722 * linearizeSrgbChannelDouble( bgB );
		const double lighter = std::max( l1, l2 );
		const double darker = std::min( l1, l2 );
		return ( lighter + 0.05 ) / ( darker + 0.05 );
	}

	[[nodiscard]] static float contrastRatio( UiRgba foreground, UiRgba background ) noexcept {
		return static_cast<float>( contrastRatioDouble( foreground, background ) );
	}

	[[nodiscard]] static WcagContrastReport
	verify( UiRgba foreground, UiRgba background, WcagConformanceLevel level, bool isLargeText,
			const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) noexcept {
		const float ratio = contrastRatio( foreground, background );
		const float aaReq = isLargeText ? cfg.wcagAaLargeRatio : cfg.wcagAaNormalRatio;
		const float aaaReq = isLargeText ? cfg.wcagAaaLargeRatio : cfg.wcagAaaNormalRatio;
		const float req = ( level == kWcagLevelAAA ) ? aaaReq : aaReq;
		return WcagContrastReport{
			ratio, req, ratio >= aaReq, ratio >= aaaReq, ratio >= req,
		};
	}

	[[nodiscard]] static UiRgba lerpRgb( UiRgba a, UiRgba b, float t ) noexcept {
		const float k = ahid_detail::clamp01( t );
		if ( k <= 0.0f ) {
			return UiRgba{ a.r, a.g, a.b, 1.0f };
		}
		if ( k >= 1.0f ) {
			return UiRgba{ b.r, b.g, b.b, 1.0f };
		}
		return UiRgba{
			a.r + ( b.r - a.r ) * k,
			a.g + ( b.g - a.g ) * k,
			a.b + ( b.b - a.b ) * k,
			1.0f,
		};
	}

	// Adjusts foreground luminance (and minimally shifts background only if the background
	// lies in mid-luminance where neither pure black nor pure white alone can reach targetRatio).
	// Evaluates contrast in exact W3C double precision so returned float sRGB colors strictly meet goal.
	[[nodiscard]] static WcagAdjustedPair autoAdjust( UiRgba foreground, UiRgba background,
													  float targetRatio ) noexcept {
		const float goal = std::clamp( ahid_detail::sanitizeFinite( targetRatio, 4.5f ), 1.0f, 21.0f );
		const double goalD = static_cast<double>( goal );
		const UiRgba cleanFg{ ahid_detail::clamp01( foreground.r ), ahid_detail::clamp01( foreground.g ),
							  ahid_detail::clamp01( foreground.b ), ahid_detail::clamp01( foreground.a ) };
		const UiRgba cleanBg{ ahid_detail::clamp01( background.r ), ahid_detail::clamp01( background.g ),
							  ahid_detail::clamp01( background.b ), 1.0f };

		const double initialRatioD = contrastRatioDouble( cleanFg, cleanBg );
		if ( initialRatioD >= goalD ) {
			return WcagAdjustedPair{ cleanFg, cleanBg, static_cast<float>( initialRatioD ), false };
		}

		const UiRgba opaqueFg = compositeOver( cleanFg, cleanBg );
		const UiRgba white{ 1.0f, 1.0f, 1.0f, 1.0f };
		const UiRgba black{ 0.0f, 0.0f, 0.0f, 1.0f };

		const double ratioToWhiteD = contrastRatioDouble( white, cleanBg );
		const double ratioToBlackD = contrastRatioDouble( black, cleanBg );
		const double fgLum = relativeLuminanceDouble( opaqueFg );
		const double bgLum = relativeLuminanceDouble( cleanBg );

		bool goLighter = false;
		if ( ratioToWhiteD >= goalD && ratioToBlackD >= goalD ) {
			goLighter = ( fgLum >= bgLum );
		} else if ( ratioToWhiteD >= goalD ) {
			goLighter = true;
		} else if ( ratioToBlackD >= goalD ) {
			goLighter = false;
		} else {
			goLighter = ( ratioToWhiteD >= ratioToBlackD );
		}

		const UiRgba fgTarget = goLighter ? white : black;
		const double maxFgRatioD = goLighter ? ratioToWhiteD : ratioToBlackD;

		if ( maxFgRatioD >= goalD ) {
			float lo = 0.0f;
			float hi = 1.0f;
			for ( uint32_t iter = 0u; iter < 28u; ++iter ) {
				const float mid = 0.5f * ( lo + hi );
				const UiRgba cand = lerpRgb( opaqueFg, fgTarget, mid );
				if ( contrastRatioDouble( cand, cleanBg ) >= goalD ) {
					hi = mid;
				} else {
					lo = mid;
				}
			}
			const UiRgba finalFg = lerpRgb( opaqueFg, fgTarget, hi );
			return WcagAdjustedPair{ finalFg, cleanBg,
									 static_cast<float>( contrastRatioDouble( finalFg, cleanBg ) ), false };
		}

		// Mid-gray background cannot hit AAA with foreground shift alone; shift background opposite.
		const UiRgba bgTarget = goLighter ? black : white;
		float lo = 0.0f;
		float hi = 1.0f;
		for ( uint32_t iter = 0u; iter < 28u; ++iter ) {
			const float mid = 0.5f * ( lo + hi );
			const UiRgba candBg = lerpRgb( cleanBg, bgTarget, mid );
			if ( contrastRatioDouble( fgTarget, candBg ) >= goalD ) {
				hi = mid;
			} else {
				lo = mid;
			}
		}
		const UiRgba finalBg = lerpRgb( cleanBg, bgTarget, hi );
		return WcagAdjustedPair{ fgTarget, finalBg,
								 static_cast<float>( contrastRatioDouble( fgTarget, finalBg ) ), true };
	}
};

struct SemanticNode {
	uint32_t id = kAhidInvalidId;
	uint32_t parentId = kAhidInvalidId;
	SemanticRole role = kSemanticRoleRegion;
	LiveRegionMode liveRegion = kLiveRegionOff;
	int32_t tabOrder = 0;
	bool focusable = false;
	bool enabled = true;
	bool visible = true;
	bool checked = false;
	bool expanded = false;
	bool modalTrap = false;
	UiRect2D boundsPx{};
	float valueMin = 0.0f;
	float valueMax = 1.0f;
	float valueCurrent = 0.0f;
	FixedText<64> label{};
	FixedText<64> valueText{};
	FixedText<64> hint{};
};

struct LiveAnnouncement {
	uint64_t sequenceId = 0u;
	uint32_t sourceNodeId = kAhidInvalidId;
	LiveRegionMode politeness = kLiveRegionPolite;
	double timestampSec = 0.0;
	FixedText<192> message{};
};

class SemanticAccessibilityTree {
	uint32_t maxNodes_ = 256u;
	std::vector<SemanticNode> nodes_{};
	std::vector<LiveAnnouncement> announcementRing_{};
	std::vector<uint32_t> focusOrderScratch_{};
	uint32_t ringHead_ = 0u;
	uint32_t ringCount_ = 0u;
	uint64_t nextAnnouncementSeq_ = 1u;
	uint32_t focusedNodeId_ = kAhidInvalidId;
	uint32_t activeModalDialogId_ = kAhidInvalidId;

	[[nodiscard]] bool isDescendantOf( uint32_t nodeId, uint32_t ancestorId ) const noexcept {
		if ( ancestorId == kAhidInvalidId ) {
			return true;
		}
		uint32_t cur = nodeId;
		uint32_t guard = 0u;
		const uint32_t n = static_cast<uint32_t>( nodes_.size() );
		while ( cur < n && guard <= n ) {
			if ( cur == ancestorId ) {
				return true;
			}
			cur = nodes_[cur].parentId;
			++guard;
		}
		return false;
	}

	[[nodiscard]] bool isEligibleFocusTarget( uint32_t nodeId ) const noexcept {
		if ( nodeId >= nodes_.size() ) {
			return false;
		}
		const SemanticNode& node = nodes_[nodeId];
		if ( !node.focusable || !node.enabled || !node.visible ) {
			return false;
		}
		if ( activeModalDialogId_ != kAhidInvalidId && !isDescendantOf( nodeId, activeModalDialogId_ ) ) {
			return false;
		}
		return true;
	}

	void rebuildFocusOrderScratch() noexcept {
		focusOrderScratch_.clear();
		const uint32_t n = static_cast<uint32_t>( nodes_.size() );
		for ( uint32_t i = 0u; i < n; ++i ) {
			if ( isEligibleFocusTarget( i ) ) {
				focusOrderScratch_.push_back( i );
			}
		}
		// Zero-allocation insertion sort by (tabOrder ASC, id ASC).
		for ( size_t i = 1u; i < focusOrderScratch_.size(); ++i ) {
			const uint32_t keyId = focusOrderScratch_[i];
			const int32_t keyTab = nodes_[keyId].tabOrder;
			size_t j = i;
			while ( j > 0u ) {
				const uint32_t prevId = focusOrderScratch_[j - 1u];
				const int32_t prevTab = nodes_[prevId].tabOrder;
				if ( prevTab < keyTab || ( prevTab == keyTab && prevId < keyId ) ) {
					break;
				}
				focusOrderScratch_[j] = prevId;
				--j;
			}
			focusOrderScratch_[j] = keyId;
		}
	}

public:
	void configure( uint32_t maxNodes, uint32_t announcementCapacity ) {
		maxNodes_ = std::max<uint32_t>( 4u, maxNodes );
		nodes_.clear();
		nodes_.reserve( maxNodes_ );
		focusOrderScratch_.clear();
		focusOrderScratch_.reserve( maxNodes_ );
		const uint32_t cap = std::max<uint32_t>( 4u, announcementCapacity );
		announcementRing_.assign( cap, LiveAnnouncement{} );
		ringHead_ = 0u;
		ringCount_ = 0u;
		nextAnnouncementSeq_ = 1u;
		focusedNodeId_ = kAhidInvalidId;
		activeModalDialogId_ = kAhidInvalidId;
	}

	void releaseMemory() noexcept {
		nodes_.clear();
		nodes_.shrink_to_fit();
		focusOrderScratch_.clear();
		focusOrderScratch_.shrink_to_fit();
		announcementRing_.clear();
		announcementRing_.shrink_to_fit();
		ringHead_ = 0u;
		ringCount_ = 0u;
		focusedNodeId_ = kAhidInvalidId;
		activeModalDialogId_ = kAhidInvalidId;
	}

	void beginFrame() noexcept {
		nodes_.clear();
		focusOrderScratch_.clear();
		focusedNodeId_ = kAhidInvalidId;
		activeModalDialogId_ = kAhidInvalidId;
	}

	uint64_t pushAnnouncement( LiveRegionMode politeness, uint32_t sourceNodeId, std::string_view message,
							   double timestampSec = 0.0 ) noexcept {
		if ( politeness == kLiveRegionOff || announcementRing_.empty() ) {
			return 0u;
		}
		const uint32_t cap = static_cast<uint32_t>( announcementRing_.size() );
		const uint32_t writeIdx = ( ringHead_ + ringCount_ ) % cap;
		if ( ringCount_ == cap ) {
			ringHead_ = ( ringHead_ + 1u ) % cap;
		} else {
			++ringCount_;
		}
		LiveAnnouncement& slot = announcementRing_[writeIdx];
		slot.sequenceId = nextAnnouncementSeq_++;
		slot.sourceNodeId = sourceNodeId;
		slot.politeness = politeness;
		slot.timestampSec = ahid_detail::sanitizeFiniteDouble( timestampSec, 0.0 );
		slot.message.assign( message );
		return slot.sequenceId;
	}

	[[nodiscard]] bool popAnnouncement( LiveAnnouncement& out ) noexcept {
		if ( ringCount_ == 0u || announcementRing_.empty() ) {
			return false;
		}
		out = announcementRing_[ringHead_];
		ringHead_ = ( ringHead_ + 1u ) % static_cast<uint32_t>( announcementRing_.size() );
		--ringCount_;
		return true;
	}

	[[nodiscard]] uint32_t addNode( SemanticRole role, std::string_view label, UiRect2D boundsPx,
									uint32_t parentId = kAhidInvalidId, bool focusable = false,
									int32_t tabOrder = 0, LiveRegionMode liveRegion = kLiveRegionOff,
									double timestampSec = 0.0 ) noexcept {
		if ( nodes_.size() >= maxNodes_ ) {
			return kAhidInvalidId;
		}
		const uint32_t id = static_cast<uint32_t>( nodes_.size() );
		SemanticNode node{};
		node.id = id;
		node.parentId = parentId;
		node.role = role;
		node.liveRegion =
			( role == kSemanticRoleAlert && liveRegion == kLiveRegionOff ) ? kLiveRegionAssertive : liveRegion;
		node.tabOrder = tabOrder;
		node.focusable = focusable;
		node.boundsPx = boundsPx;
		node.label.assign( label );
		nodes_.push_back( node );

		if ( node.liveRegion != kLiveRegionOff && !label.empty() ) {
			(void)pushAnnouncement( node.liveRegion, id, label, timestampSec );
		}
		return id;
	}

	void setNodeValue( uint32_t nodeId, float minVal, float maxVal, float currentVal,
					   std::string_view valueText, double timestampSec = 0.0 ) noexcept {
		if ( nodeId >= nodes_.size() ) {
			return;
		}
		SemanticNode& node = nodes_[nodeId];
		const float lo = ahid_detail::sanitizeFinite( minVal, 0.0f );
		const float hi = std::max( lo, ahid_detail::sanitizeFinite( maxVal, lo ) );
		const float clamped = std::clamp( ahid_detail::sanitizeFinite( currentVal, lo ), lo, hi );
		const bool changed =
			( std::fabs( clamped - node.valueCurrent ) > 1e-6f ) || ( node.valueText.view() != valueText );
		node.valueMin = lo;
		node.valueMax = hi;
		node.valueCurrent = clamped;
		node.valueText.assign( valueText );
		if ( changed && node.liveRegion != kLiveRegionOff && !valueText.empty() ) {
			(void)pushAnnouncement( node.liveRegion, nodeId, valueText, timestampSec );
		}
	}

	void setNodeHint( uint32_t nodeId, std::string_view hint ) noexcept {
		if ( nodeId < nodes_.size() ) {
			nodes_[nodeId].hint.assign( hint );
		}
	}

	void setNodeState( uint32_t nodeId, bool enabled, bool visible, bool checked = false,
					   bool expanded = false ) noexcept {
		if ( nodeId >= nodes_.size() ) {
			return;
		}
		SemanticNode& node = nodes_[nodeId];
		node.enabled = enabled;
		node.visible = visible;
		node.checked = checked;
		node.expanded = expanded;
	}

	void setActiveModalDialog( uint32_t dialogId, double timestampSec = 0.0 ) noexcept {
		if ( activeModalDialogId_ < nodes_.size() ) {
			nodes_[activeModalDialogId_].modalTrap = false;
		}
		activeModalDialogId_ = dialogId;
		if ( dialogId < nodes_.size() ) {
			nodes_[dialogId].modalTrap = true;
		}
		if ( focusedNodeId_ != kAhidInvalidId && !isEligibleFocusTarget( focusedNodeId_ ) ) {
			focusedNodeId_ = kAhidInvalidId;
			(void)focusNext( timestampSec );
		}
	}

	void clearModalDialog() noexcept {
		if ( activeModalDialogId_ < nodes_.size() ) {
			nodes_[activeModalDialogId_].modalTrap = false;
		}
		activeModalDialogId_ = kAhidInvalidId;
	}

	bool setFocus( uint32_t nodeId, double timestampSec = 0.0 ) noexcept {
		if ( !isEligibleFocusTarget( nodeId ) ) {
			return false;
		}
		focusedNodeId_ = nodeId;
		(void)pushAnnouncement( kLiveRegionPolite, nodeId, nodes_[nodeId].label.view(), timestampSec );
		return true;
	}

	[[nodiscard]] size_t buildFocusTraversalOrder( std::span<uint32_t> outOrder ) noexcept {
		rebuildFocusOrderScratch();
		const size_t n = std::min( outOrder.size(), focusOrderScratch_.size() );
		for ( size_t i = 0u; i < n; ++i ) {
			outOrder[i] = focusOrderScratch_[i];
		}
		return n;
	}

	uint32_t focusNext( double timestampSec = 0.0 ) noexcept {
		rebuildFocusOrderScratch();
		if ( focusOrderScratch_.empty() ) {
			focusedNodeId_ = kAhidInvalidId;
			return kAhidInvalidId;
		}
		size_t nextIdx = 0u;
		for ( size_t i = 0u; i < focusOrderScratch_.size(); ++i ) {
			if ( focusOrderScratch_[i] == focusedNodeId_ ) {
				nextIdx = ( i + 1u ) % focusOrderScratch_.size();
				break;
			}
		}
		focusedNodeId_ = focusOrderScratch_[nextIdx];
		(void)pushAnnouncement( kLiveRegionPolite, focusedNodeId_, nodes_[focusedNodeId_].label.view(),
								timestampSec );
		return focusedNodeId_;
	}

	uint32_t focusPrevious( double timestampSec = 0.0 ) noexcept {
		rebuildFocusOrderScratch();
		if ( focusOrderScratch_.empty() ) {
			focusedNodeId_ = kAhidInvalidId;
			return kAhidInvalidId;
		}
		size_t prevIdx = focusOrderScratch_.size() - 1u;
		for ( size_t i = 0u; i < focusOrderScratch_.size(); ++i ) {
			if ( focusOrderScratch_[i] == focusedNodeId_ ) {
				prevIdx = ( i == 0u ) ? ( focusOrderScratch_.size() - 1u ) : ( i - 1u );
				break;
			}
		}
		focusedNodeId_ = focusOrderScratch_[prevIdx];
		(void)pushAnnouncement( kLiveRegionPolite, focusedNodeId_, nodes_[focusedNodeId_].label.view(),
								timestampSec );
		return focusedNodeId_;
	}

	[[nodiscard]] uint32_t focusedNodeId() const noexcept { return focusedNodeId_; }
	[[nodiscard]] uint32_t nodeCount() const noexcept { return static_cast<uint32_t>( nodes_.size() ); }
	[[nodiscard]] const SemanticNode& node( uint32_t id ) const noexcept { return nodes_[id]; }
	[[nodiscard]] uint32_t pendingAnnouncementCount() const noexcept { return ringCount_; }
};

// Spatial sound event input for Closed-Captioning & 360-degree Directional Sound Radar.
struct SpatialSoundCue {
	uint32_t speakerId = 0u;
	SoundRadarCategory category = kSoundCategoryAmbient;
	uint32_t priority = 0u;
	UiVec3 worldPosition{};
	float loudness01 = 1.0f;
	float durationSec = 0.0f;
	FixedText<32> speakerTag{};
	FixedText<128> captionText{};
};

struct ActiveCaptionEntry {
	uint64_t sequenceId = 0u;
	uint32_t speakerId = 0u;
	SoundRadarCategory category = kSoundCategoryAmbient;
	uint32_t priority = 0u;
	float azimuthDeg = 0.0f;
	float remainingSec = 0.0f;
	float totalDurationSec = 0.0f;
	FixedText<32> speakerTag{};
	FixedText<128> captionText{};
};

class ClosedCaptionAndSoundRadar {
	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	std::vector<ActiveCaptionEntry> captions_{};
	std::vector<SoundRadarArcGpu> arcs_{};
	uint64_t nextSeq_ = 1u;

	void sortCaptionsByPriority() noexcept {
		for ( size_t i = 1u; i < captions_.size(); ++i ) {
			const ActiveCaptionEntry key = captions_[i];
			size_t j = i;
			while ( j > 0u ) {
				const ActiveCaptionEntry& prev = captions_[j - 1u];
				if ( prev.priority > key.priority ||
					 ( prev.priority == key.priority && prev.sequenceId > key.sequenceId ) ) {
					break;
				}
				captions_[j] = prev;
				--j;
			}
			captions_[j] = key;
		}
	}

	void sortArcsByPriority() noexcept {
		for ( size_t i = 1u; i < arcs_.size(); ++i ) {
			const SoundRadarArcGpu key = arcs_[i];
			size_t j = i;
			while ( j > 0u ) {
				const SoundRadarArcGpu& prev = arcs_[j - 1u];
				if ( prev.priority > key.priority ||
					 ( prev.priority == key.priority && prev.intensity01 >= key.intensity01 ) ) {
					break;
				}
				arcs_[j] = prev;
				--j;
			}
			arcs_[j] = key;
		}
	}

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		captions_.clear();
		captions_.reserve( cfg.captionQueueCapacity );
		arcs_.clear();
		arcs_.reserve( cfg.soundRadarMaxArcs );
		nextSeq_ = 1u;
	}

	void releaseMemory() noexcept {
		captions_.clear();
		captions_.shrink_to_fit();
		arcs_.clear();
		arcs_.shrink_to_fit();
	}

	void clear() noexcept {
		captions_.clear();
		arcs_.clear();
	}

	// Returns horizontal azimuth in [0, 2*pi): 0 = +forward, pi/2 = +right, pi = behind, 3pi/2 = +left.
	[[nodiscard]] static float computeAzimuthRad( UiVec3 listenerPos, UiVec3 listenerForward,
												  UiVec3 listenerRight, UiVec3 soundWorldPos,
												  float& outDistanceMeters ) noexcept {
		const UiVec3 fwd = ahid_detail::safeNormalize3( listenerForward, UiVec3{ 0.0f, 0.0f, -1.0f } );
		const UiVec3 fallbackUp =
			( std::fabs( fwd.y ) < 0.9f ) ? UiVec3{ 0.0f, 1.0f, 0.0f } : UiVec3{ 0.0f, 0.0f, -1.0f };
		const UiVec3 defaultRight =
			ahid_detail::safeNormalize3( ahid_detail::cross3( fwd, fallbackUp ), UiVec3{ 1.0f, 0.0f, 0.0f } );
		const UiVec3 rawRight =
			( ahid_detail::lengthSq3( listenerRight ) > 1e-8f ) ? listenerRight : defaultRight;
		const UiVec3 orthoRight = ahid_detail::safeNormalize3(
			ahid_detail::sub3( rawRight, ahid_detail::scale3( fwd, ahid_detail::dot3( rawRight, fwd ) ) ),
			defaultRight );

		const UiVec3 rel{
			ahid_detail::sanitizeFinite( soundWorldPos.x ) - ahid_detail::sanitizeFinite( listenerPos.x ),
			ahid_detail::sanitizeFinite( soundWorldPos.y ) - ahid_detail::sanitizeFinite( listenerPos.y ),
			ahid_detail::sanitizeFinite( soundWorldPos.z ) - ahid_detail::sanitizeFinite( listenerPos.z ),
		};
		outDistanceMeters = ahid_detail::length3( rel );
		const float fwdDot = ahid_detail::dot3( rel, fwd );
		const float rightDot = ahid_detail::dot3( rel, orthoRight );
		if ( std::fabs( fwdDot ) <= 1e-7f && std::fabs( rightDot ) <= 1e-7f ) {
			return 0.0f;
		}
		float az = std::atan2( rightDot, fwdDot );
		if ( az < 0.0f ) {
			az += kAhidUiTwoPi;
		}
		if ( az >= kAhidUiTwoPi ) {
			az = 0.0f;
		}
		return az;
	}

	void submitSoundEvent( const SpatialSoundCue& cue, UiVec3 listenerPos, UiVec3 listenerForward,
						   UiVec3 listenerRight ) noexcept {
		float distM = 0.0f;
		const float azRad =
			computeAzimuthRad( listenerPos, listenerForward, listenerRight, cue.worldPosition, distM );
		const float azDeg = azRad * kAhidUiRadToDeg;
		const float loudness = ahid_detail::clamp01( cue.loudness01 );
		const float distAtten =
			ahid_detail::clamp01( 1.0f - distM / std::max( 0.5f, cfg_.soundRadarMaxDistanceM ) );
		const float intensity = loudness * ( 0.15f + 0.85f * distAtten );

		// Insert or refresh directional radar arc (0 allocs).
		if ( cfg_.soundRadarMaxArcs > 0u ) {
			SoundRadarArcGpu arc{};
			arc.azimuthRad = azRad;
			arc.halfSpanRad = cfg_.soundRadarArcHalfSpanDeg * kAhidUiDegToRad;
			arc.intensity01 = ahid_detail::clamp01( intensity );
			arc.distanceMeters = distM;
			arc.category = static_cast<uint32_t>( cue.category );
			arc.priority = cue.priority;
			arc.speakerId = cue.speakerId;
			arc.ttlSeconds = cfg_.soundRadarDefaultTtlSec;

			bool updated = false;
			for ( SoundRadarArcGpu& existing : arcs_ ) {
				if ( existing.speakerId == arc.speakerId && existing.category == arc.category ) {
					existing = arc;
					updated = true;
					break;
				}
			}
			if ( !updated ) {
				if ( arcs_.size() < cfg_.soundRadarMaxArcs ) {
					arcs_.push_back( arc );
				} else if ( !arcs_.empty() && arc.priority >= arcs_.back().priority ) {
					arcs_.back() = arc;
				}
			}
			sortArcsByPriority();
		}

		// Insert closed caption if caption text is non-empty (0 allocs).
		if ( !cue.captionText.empty() && cfg_.captionQueueCapacity > 0u ) {
			const float reqDur = ( cue.durationSec > 0.0f ) ? cue.durationSec : cfg_.captionDefaultDurationSec;
			const float clampedDur =
				std::clamp( ahid_detail::sanitizeFinite( reqDur, cfg_.captionDefaultDurationSec ),
							cfg_.captionMinDurationSec, cfg_.captionMaxDurationSec );

			ActiveCaptionEntry entry{};
			entry.sequenceId = nextSeq_++;
			entry.speakerId = cue.speakerId;
			entry.category = cue.category;
			entry.priority = cue.priority;
			entry.azimuthDeg = azDeg;
			entry.remainingSec = clampedDur;
			entry.totalDurationSec = clampedDur;
			entry.speakerTag = cue.speakerTag;
			entry.captionText = cue.captionText;

			if ( captions_.size() < cfg_.captionQueueCapacity ) {
				captions_.push_back( entry );
				sortCaptionsByPriority();
			} else if ( !captions_.empty() && entry.priority >= captions_.back().priority ) {
				captions_.back() = entry;
				sortCaptionsByPriority();
			}
		}
	}

	void tick( float dtSec ) noexcept {
		const float dt = std::max( 0.0f, ahid_detail::sanitizeFinite( dtSec, 0.0f ) );
		if ( dt <= 0.0f ) {
			return;
		}
		size_t writeCap = 0u;
		for ( size_t i = 0u; i < captions_.size(); ++i ) {
			captions_[i].remainingSec -= dt;
			if ( captions_[i].remainingSec > 0.0f ) {
				if ( writeCap != i ) {
					captions_[writeCap] = captions_[i];
				}
				++writeCap;
			}
		}
		captions_.resize( writeCap );

		size_t writeArc = 0u;
		for ( size_t i = 0u; i < arcs_.size(); ++i ) {
			arcs_[i].ttlSeconds -= dt;
			if ( arcs_[i].ttlSeconds > 0.0f ) {
				if ( writeArc != i ) {
					arcs_[writeArc] = arcs_[i];
				}
				++writeArc;
			}
		}
		arcs_.resize( writeArc );
	}

	[[nodiscard]] std::span<const ActiveCaptionEntry> visibleCaptions() const noexcept {
		const size_t n = std::min<size_t>( captions_.size(), cfg_.captionMaxVisible );
		return std::span<const ActiveCaptionEntry>( captions_.data(), n );
	}

	[[nodiscard]] std::span<const ActiveCaptionEntry> allActiveCaptions() const noexcept {
		return std::span<const ActiveCaptionEntry>( captions_.data(), captions_.size() );
	}

	[[nodiscard]] std::span<const SoundRadarArcGpu> activeRadarArcs() const noexcept {
		return std::span<const SoundRadarArcGpu>( arcs_.data(), arcs_.size() );
	}
};

// Standard canonical gamepad control codes for one-handed preset mirroring.
enum CanonicalGamepadCode : uint16_t {
	kPadSouth = 1u,
	kPadEast = 2u,
	kPadWest = 3u,
	kPadNorth = 4u,
	kPadDpadDown = 5u,
	kPadDpadRight = 6u,
	kPadDpadLeft = 7u,
	kPadDpadUp = 8u,
	kPadLeftShoulder = 9u,
	kPadRightShoulder = 10u,
	kPadLeftTrigger = 11u,
	kPadRightTrigger = 12u,
	kPadLeftStickPress = 13u,
	kPadRightStickPress = 14u,
	kPadLeftStick2D = 15u,
	kPadRightStick2D = 16u,
};

struct MotorAssistOutput {
	bool virtualDown = false;
	bool virtualPressedEdge = false;
	bool virtualReleasedEdge = false;
	uint32_t syntheticPulseCount = 0u;
};

struct MotorAssistChannelState {
	MotorAssistKind mode = kMotorAssistNone;
	bool prevPhysicalDown = false;
	bool prevVirtualDown = false;
	bool latchedToggleOn = false;
	double lastToggleTimeSec = -1e9;
	double pulseAccumulatorSec = 0.0;
};

struct AccessibilitySettings {
	float uiScale = 1.0f;
	bool dyslexiaFriendlySpacing = false;
	bool reducedMotion = false;
	bool highContrast = false;
	bool screenReaderActive = false;
	bool closedCaptionsEnabled = true;
	bool soundRadarEnabled = true;
	WcagConformanceLevel wcagLevel = kWcagLevelAA;
	OneHandedPreset oneHandedPreset = kOneHandedOff;
};

class AccessibilitySuite {
	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	AccessibilitySettings settings_{};
	SemanticAccessibilityTree tree_{};
	ClosedCaptionAndSoundRadar captionsAndRadar_{};

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		settings_.uiScale = std::clamp( settings_.uiScale, cfg.uiScaleMin, cfg.uiScaleMax );
		tree_.configure( cfg.a11yMaxNodes, cfg.a11yAnnouncementCapacity );
		captionsAndRadar_.configure( cfg );
	}

	void releaseMemory() noexcept {
		tree_.releaseMemory();
		captionsAndRadar_.releaseMemory();
	}

	void setUiScale( float scale ) noexcept {
		settings_.uiScale =
			std::clamp( ahid_detail::sanitizeFinite( scale, 1.0f ), cfg_.uiScaleMin, cfg_.uiScaleMax );
	}
	void setDyslexiaFriendlySpacing( bool enable ) noexcept { settings_.dyslexiaFriendlySpacing = enable; }
	void setReducedMotion( bool enable ) noexcept { settings_.reducedMotion = enable; }
	void setHighContrast( bool enable ) noexcept { settings_.highContrast = enable; }
	void setScreenReaderActive( bool enable ) noexcept { settings_.screenReaderActive = enable; }
	void setClosedCaptionsEnabled( bool enable ) noexcept { settings_.closedCaptionsEnabled = enable; }
	void setSoundRadarEnabled( bool enable ) noexcept { settings_.soundRadarEnabled = enable; }
	void setWcagLevel( WcagConformanceLevel level ) noexcept { settings_.wcagLevel = level; }
	void setOneHandedPreset( OneHandedPreset preset ) noexcept { settings_.oneHandedPreset = preset; }

	[[nodiscard]] const AccessibilitySettings& settings() const noexcept { return settings_; }
	[[nodiscard]] SemanticAccessibilityTree& tree() noexcept { return tree_; }
	[[nodiscard]] const SemanticAccessibilityTree& tree() const noexcept { return tree_; }
	[[nodiscard]] ClosedCaptionAndSoundRadar& captionsAndRadar() noexcept { return captionsAndRadar_; }
	[[nodiscard]] const ClosedCaptionAndSoundRadar& captionsAndRadar() const noexcept {
		return captionsAndRadar_;
	}

	[[nodiscard]] float effectiveLineHeightMultiplier() const noexcept {
		return settings_.dyslexiaFriendlySpacing ? cfg_.dyslexiaLineHeightMultiplier : 1.2f;
	}
	[[nodiscard]] float effectiveLetterSpacingEm() const noexcept {
		return settings_.dyslexiaFriendlySpacing ? cfg_.dyslexiaLetterSpacingEm : 0.0f;
	}
	[[nodiscard]] float effectiveWordSpacingEm() const noexcept {
		return settings_.dyslexiaFriendlySpacing ? cfg_.dyslexiaWordSpacingEm : 0.0f;
	}

	[[nodiscard]] float filterMotionDuration( float durationSec ) const noexcept {
		const float safe = std::max( 0.0f, ahid_detail::sanitizeFinite( durationSec, 0.0f ) );
		return settings_.reducedMotion ? 0.0f : safe;
	}

	[[nodiscard]] float filterMotionAmplitude( float amplitude ) const noexcept {
		const float safe = ahid_detail::sanitizeFinite( amplitude, 0.0f );
		return settings_.reducedMotion ? 0.0f : safe;
	}

	[[nodiscard]] AccessibilityMetricsSnapshot buildMetricsSnapshot() const noexcept {
		AccessibilityMetricsSnapshot s{};
		s.uiScale = settings_.uiScale;
		s.lineHeightMultiplier = effectiveLineHeightMultiplier();
		s.letterSpacingEm = effectiveLetterSpacingEm();
		s.wordSpacingEm = effectiveWordSpacingEm();
		s.contrastTargetRatio =
			( settings_.wcagLevel == kWcagLevelAAA ) ? cfg_.wcagAaaNormalRatio : cfg_.wcagAaNormalRatio;
		uint32_t f = kA11yFlagNone;
		if ( settings_.reducedMotion ) {
			f |= kA11yFlagReducedMotion;
		}
		if ( settings_.dyslexiaFriendlySpacing ) {
			f |= kA11yFlagDyslexiaSpacing;
		}
		if ( settings_.highContrast ) {
			f |= kA11yFlagHighContrast;
		}
		if ( settings_.screenReaderActive ) {
			f |= kA11yFlagScreenReaderActive;
		}
		if ( settings_.soundRadarEnabled ) {
			f |= kA11yFlagSoundRadarEnabled;
		}
		if ( settings_.closedCaptionsEnabled ) {
			f |= kA11yFlagClosedCaptionsEnabled;
		}
		if ( settings_.oneHandedPreset == kOneHandedLeft ) {
			f |= kA11yFlagOneHandedLeft;
		} else if ( settings_.oneHandedPreset == kOneHandedRight ) {
			f |= kA11yFlagOneHandedRight;
		}
		s.flags = f;
		s.wcagLevel = static_cast<uint32_t>( settings_.wcagLevel );
		s.activeRadarArcCount = static_cast<uint32_t>( captionsAndRadar_.activeRadarArcs().size() );
		return s;
	}

	// Bidirectional one-handed preset mirror mapping for gamepad controls.
	[[nodiscard]] static uint16_t remapOneHandedCode( uint16_t code, OneHandedPreset preset ) noexcept {
		if ( preset == kOneHandedOff ) {
			return code;
		}
		// Left-handed preset maps right-side primary controls onto left-half controls (and vice versa).
		switch ( code ) {
			case kPadSouth:
				return ( preset == kOneHandedLeft ) ? kPadDpadDown : code;
			case kPadEast:
				return ( preset == kOneHandedLeft ) ? kPadDpadRight : code;
			case kPadWest:
				return ( preset == kOneHandedLeft ) ? kPadDpadLeft : code;
			case kPadNorth:
				return ( preset == kOneHandedLeft ) ? kPadDpadUp : code;
			case kPadDpadDown:
				return ( preset == kOneHandedRight ) ? kPadSouth : code;
			case kPadDpadRight:
				return ( preset == kOneHandedRight ) ? kPadEast : code;
			case kPadDpadLeft:
				return ( preset == kOneHandedRight ) ? kPadWest : code;
			case kPadDpadUp:
				return ( preset == kOneHandedRight ) ? kPadNorth : code;
			case kPadRightShoulder:
				return ( preset == kOneHandedLeft ) ? kPadLeftShoulder : code;
			case kPadLeftShoulder:
				return ( preset == kOneHandedRight ) ? kPadRightShoulder : code;
			case kPadRightTrigger:
				return ( preset == kOneHandedLeft ) ? kPadLeftTrigger : code;
			case kPadLeftTrigger:
				return ( preset == kOneHandedRight ) ? kPadRightTrigger : code;
			case kPadRightStickPress:
				return ( preset == kOneHandedLeft ) ? kPadLeftStickPress : code;
			case kPadLeftStickPress:
				return ( preset == kOneHandedRight ) ? kPadRightStickPress : code;
			case kPadRightStick2D:
				return ( preset == kOneHandedLeft ) ? kPadLeftStick2D : code;
			case kPadLeftStick2D:
				return ( preset == kOneHandedRight ) ? kPadRightStick2D : code;
			default:
				return code;
		}
	}

	[[nodiscard]] MotorAssistOutput stepMotorAssist( MotorAssistChannelState& state, bool physicalDown,
													 double nowSec, float dtSec ) const noexcept {
		const double now = ahid_detail::sanitizeFiniteDouble( nowSec, 0.0 );
		const double dt = ( std::isfinite( dtSec ) && dtSec > 0.0f ) ? static_cast<double>( dtSec ) : 0.0;
		const bool physRising = physicalDown && !state.prevPhysicalDown;
		MotorAssistOutput out{};

		switch ( state.mode ) {
			case kMotorAssistNone: {
				out.virtualDown = physicalDown;
				out.virtualPressedEdge = physicalDown && !state.prevVirtualDown;
				out.virtualReleasedEdge = !physicalDown && state.prevVirtualDown;
				break;
			}
			case kMotorAssistHoldToToggle: {
				const double debounceSec = static_cast<double>( cfg_.holdToggleDebounceMs ) * 0.001;
				if ( physRising && ( now - state.lastToggleTimeSec ) >= debounceSec ) {
					state.latchedToggleOn = !state.latchedToggleOn;
					state.lastToggleTimeSec = now;
				}
				out.virtualDown = state.latchedToggleOn;
				out.virtualPressedEdge = out.virtualDown && !state.prevVirtualDown;
				out.virtualReleasedEdge = !out.virtualDown && state.prevVirtualDown;
				break;
			}
			case kMotorAssistRapidTapToHold: {
				const double pulseHz = std::max( 1.0, static_cast<double>( ahid_detail::sanitizeFinite(
														  cfg_.rapidTapToHoldPulseHz, 10.0f ) ) );
				const double periodSec = 1.0 / pulseHz;
				if ( physicalDown ) {
					out.virtualDown = true;
					if ( physRising ) {
						state.pulseAccumulatorSec = 0.0;
						out.syntheticPulseCount = 1u;
						out.virtualPressedEdge = true;
					} else {
						const double baseAcc =
							( std::isfinite( state.pulseAccumulatorSec ) && state.pulseAccumulatorSec >= 0.0 )
								? state.pulseAccumulatorSec
								: 0.0;
						const double acc = baseAcc + dt;
						if ( !std::isfinite( acc ) ) {
							state.pulseAccumulatorSec = 0.0;
							out.syntheticPulseCount = std::numeric_limits<uint32_t>::max();
						} else if ( acc >= periodSec ) {
							constexpr double kMaxUint32D =
								static_cast<double>( std::numeric_limits<uint32_t>::max() );
							const double pulsesD = std::floor( acc / periodSec );
							if ( !std::isfinite( pulsesD ) || pulsesD >= kMaxUint32D ) {
								out.syntheticPulseCount = std::numeric_limits<uint32_t>::max();
							} else {
								out.syntheticPulseCount = static_cast<uint32_t>( std::max( 1.0, pulsesD ) );
							}
							const double rem = std::fmod( acc, periodSec );
							state.pulseAccumulatorSec = ( std::isfinite( rem ) && rem >= 0.0 ) ? rem : 0.0;
						} else {
							state.pulseAccumulatorSec = acc;
						}
						out.virtualPressedEdge = ( out.syntheticPulseCount > 0u );
					}
				} else {
					state.pulseAccumulatorSec = 0.0;
					out.virtualDown = false;
					out.virtualReleasedEdge = state.prevVirtualDown;
				}
				break;
			}
		}

		state.prevPhysicalDown = physicalDown;
		state.prevVirtualDown = out.virtualDown;
		return out;
	}
};

// ----------------------------------------------------------------------------
// 2. CoreHaptics / DualSense AHAP Waveform & Adaptive-Trigger Synthesizer
// ----------------------------------------------------------------------------

class HapticsAndTriggerSynth {
	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	std::vector<HapticEnvelopeParams> events_{};
	std::vector<char> ahapBuffer_{};

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		events_.clear();
		events_.reserve( cfg.hapticMaxEvents );
		ahapBuffer_.assign( cfg.hapticAhapBufferBytes, '\0' );
	}

	void releaseMemory() noexcept {
		events_.clear();
		events_.shrink_to_fit();
		ahapBuffer_.clear();
		ahapBuffer_.shrink_to_fit();
	}

	void clearPattern() noexcept { events_.clear(); }

	bool addTransient( float startTimeSec, float intensity01, float sharpness01,
					   uint32_t channelMask = 3u ) noexcept {
		if ( events_.size() >= cfg_.hapticMaxEvents ) {
			return false;
		}
		HapticEnvelopeParams e{};
		e.kind = kHapticTransient;
		e.startTimeSec = std::max( 0.0f, ahid_detail::sanitizeFinite( startTimeSec, 0.0f ) );
		e.durationSec = 0.015f;
		e.intensity01 = ahid_detail::clamp01( intensity01 );
		e.sharpness01 = ahid_detail::clamp01( sharpness01 );
		e.sustainLevel01 = 0.0f;
		e.carrierFreqHz = 80.0f + 240.0f * e.sharpness01;
		e.channelMask = channelMask;
		events_.push_back( e );
		return true;
	}

	bool addContinuous( float startTimeSec, float durationSec, float intensity01, float sharpness01,
						float attackSec, float decaySec, float sustainLevel01, float releaseSec,
						uint32_t channelMask = 3u ) noexcept {
		if ( events_.size() >= cfg_.hapticMaxEvents ) {
			return false;
		}
		const float dur = std::max( 0.0f, ahid_detail::sanitizeFinite( durationSec, 0.0f ) );
		if ( dur <= 0.0f ) {
			return false;
		}
		HapticEnvelopeParams e{};
		e.kind = kHapticContinuous;
		e.startTimeSec = std::max( 0.0f, ahid_detail::sanitizeFinite( startTimeSec, 0.0f ) );
		e.durationSec = dur;
		e.intensity01 = ahid_detail::clamp01( intensity01 );
		e.sharpness01 = ahid_detail::clamp01( sharpness01 );
		e.attackSec = std::clamp( ahid_detail::sanitizeFinite( attackSec, 0.0f ), 0.0f, dur );
		e.decaySec = std::clamp( ahid_detail::sanitizeFinite( decaySec, 0.0f ), 0.0f, dur - e.attackSec );
		e.sustainLevel01 = ahid_detail::clamp01( sustainLevel01 );
		e.releaseSec = std::clamp( ahid_detail::sanitizeFinite( releaseSec, 0.0f ), 0.0f, dur );
		e.carrierFreqHz = 80.0f + 240.0f * e.sharpness01;
		e.channelMask = channelMask;
		events_.push_back( e );
		return true;
	}

	[[nodiscard]] static float evaluateEnvelopeAmplitude( const HapticEnvelopeParams& e,
														  float timeSec ) noexcept {
		const float t = ahid_detail::sanitizeFinite( timeSec, -1.0f ) - e.startTimeSec;
		if ( t < 0.0f ) {
			return 0.0f;
		}
		if ( e.kind == kHapticTransient ) {
			const float decayDur = std::max( 0.005f, e.durationSec );
			if ( t > decayDur * 4.0f ) {
				return 0.0f;
			}
			const float decayRate = 4.6f / decayDur;
			return e.intensity01 * std::exp( -decayRate * t );
		}

		const float dur = std::max( 0.0f, e.durationSec );
		if ( dur <= 0.0f || t > dur ) {
			return 0.0f;
		}
		const float relStart = std::max( 0.0f, dur - e.releaseSec );
		float env = e.sustainLevel01;
		if ( e.attackSec > 1e-6f && t < e.attackSec ) {
			env = t / e.attackSec;
		} else if ( e.decaySec > 1e-6f && t < ( e.attackSec + e.decaySec ) ) {
			const float u = ( t - e.attackSec ) / e.decaySec;
			env = 1.0f + ( e.sustainLevel01 - 1.0f ) * u;
		} else {
			env = e.sustainLevel01;
		}

		if ( e.releaseSec > 1e-6f && t > relStart ) {
			const float relU = std::clamp( ( t - relStart ) / e.releaseSec, 0.0f, 1.0f );
			env *= ( 1.0f - relU );
		}
		return ahid_detail::clamp01( e.intensity01 * env );
	}

	void synthesizeWaveform( float startTimeSec, std::span<float> outWaveform,
							 std::span<float> outEnvelope ) const noexcept {
		const float sr = static_cast<float>( std::max<uint32_t>( 60u, cfg_.hapticSampleRateHz ) );
		const float invSr = 1.0f / sr;
		const float baseT = ahid_detail::sanitizeFinite( startTimeSec, 0.0f );
		for ( size_t i = 0u; i < outWaveform.size(); ++i ) {
			const float t = baseT + static_cast<float>( i ) * invSr;
			float waveSum = 0.0f;
			float envSum = 0.0f;
			for ( const HapticEnvelopeParams& e : events_ ) {
				const float amp = evaluateEnvelopeAmplitude( e, t );
				if ( amp <= 0.0f ) {
					continue;
				}
				const float phase = kAhidUiTwoPi * e.carrierFreqHz * ( t - e.startTimeSec );
				waveSum += amp * std::sin( phase );
				envSum += amp;
			}
			outWaveform[i] = std::tanh( waveSum );
			if ( i < outEnvelope.size() ) {
				outEnvelope[i] = ahid_detail::clamp01( envSum );
			}
		}
	}

	// Zero-allocation Apple CoreHaptics AHAP 1.0 JSON export into caller-owned buffer.
	[[nodiscard]] size_t exportAhapJson( std::span<char> outBuffer, bool& outTruncated ) const noexcept {
		ahid_detail::BoundedJsonWriter w( outBuffer );
		w.appendRaw( "{\"Version\":1.0,\"Metadata\":{\"Project\":\"OrraMetal\",\"Description\":"
					 "\"CoreHapticsAHAP\"},\"Pattern\":[" );
		bool firstItem = true;
		for ( const HapticEnvelopeParams& e : events_ ) {
			if ( !firstItem ) {
				w.appendChar( ',' );
			}
			firstItem = false;
			w.appendRaw( "{\"Event\":{\"Time\":" );
			w.appendFloat( e.startTimeSec );
			w.appendRaw( ",\"EventType\":" );
			w.appendEscapedString( ( e.kind == kHapticTransient ) ? "HapticTransient" : "HapticContinuous" );
			if ( e.kind == kHapticContinuous ) {
				w.appendRaw( ",\"EventDuration\":" );
				w.appendFloat( e.durationSec );
			}
			w.appendRaw( ",\"EventParameters\":[{\"ParameterID\":\"HapticIntensity\",\"ParameterValue\":" );
			w.appendFloat( e.intensity01 );
			w.appendRaw( "},{\"ParameterID\":\"HapticSharpness\",\"ParameterValue\":" );
			w.appendFloat( e.sharpness01 );
			w.appendRaw( "}]}}" );

			if ( e.kind == kHapticContinuous &&
				 ( e.attackSec > 1e-6f || e.decaySec > 1e-6f || e.releaseSec > 1e-6f ) ) {
				w.appendRaw( ",{\"ParameterCurve\":{\"ParameterID\":\"HapticIntensityControl\",\"Time\":" );
				w.appendFloat( e.startTimeSec );
				w.appendRaw( ",\"ParameterCurveControlPoints\":[" );
				const float relStart = std::max( e.attackSec + e.decaySec, e.durationSec - e.releaseSec );
				float lastPtTime = 0.0f;
				w.appendRaw( "{\"Time\":0.0,\"ParameterValue\":" );
				w.appendFloat( ( e.attackSec > 1e-6f ) ? 0.0f : 1.0f );
				w.appendRaw( "}" );
				if ( e.attackSec > 1e-6f ) {
					w.appendRaw( ",{\"Time\":" );
					w.appendFloat( e.attackSec );
					w.appendRaw( ",\"ParameterValue\":1.0}" );
					lastPtTime = e.attackSec;
				}
				if ( e.decaySec > 1e-6f && ( e.attackSec + e.decaySec ) > lastPtTime + 1e-6f ) {
					lastPtTime = e.attackSec + e.decaySec;
					w.appendRaw( ",{\"Time\":" );
					w.appendFloat( lastPtTime );
					w.appendRaw( ",\"ParameterValue\":" );
					w.appendFloat( e.sustainLevel01 );
					w.appendRaw( "}" );
				}
				if ( relStart > lastPtTime + 1e-6f && relStart < e.durationSec - 1e-6f ) {
					lastPtTime = relStart;
					w.appendRaw( ",{\"Time\":" );
					w.appendFloat( lastPtTime );
					w.appendRaw( ",\"ParameterValue\":" );
					w.appendFloat( e.sustainLevel01 );
					w.appendRaw( "}" );
				}
				if ( e.durationSec > lastPtTime + 1e-6f ) {
					w.appendRaw( ",{\"Time\":" );
					w.appendFloat( e.durationSec );
					w.appendRaw( ",\"ParameterValue\":" );
					w.appendFloat( ( e.releaseSec > 1e-6f ) ? 0.0f : e.sustainLevel01 );
					w.appendRaw( "}" );
				}
				w.appendRaw( "]}}" );
			}
		}
		w.appendRaw( "]}" );
		outTruncated = w.overflowed();
		return w.size();
	}

	// Zero-allocation AHAP JSON export using internal pre-allocated buffer.
	[[nodiscard]] std::string_view exportAhapJsonToScratch( bool& outTruncated ) noexcept {
		const size_t n =
			exportAhapJson( std::span<char>( ahapBuffer_.data(), ahapBuffer_.size() ), outTruncated );
		return ahapBuffer_.empty() ? std::string_view{} : std::string_view( ahapBuffer_.data(), n );
	}

	[[nodiscard]] AdaptiveTriggerProfile makeOffTriggerProfile() const noexcept {
		AdaptiveTriggerProfile p{};
		p.kind = kTriggerProfileOff;
		p.maxForceN = cfg_.triggerMaxForceNewtons;
		return p;
	}

	[[nodiscard]] AdaptiveTriggerProfile
	makeWeaponBreakWallProfile( float startPos01 = 0.15f, float breakPos01 = 0.60f, float endPos01 = 0.95f,
								float wallPeakForceN = 12.0f ) const noexcept {
		AdaptiveTriggerProfile p{};
		p.kind = kTriggerProfileWeaponBreakWall;
		p.startPos01 = std::clamp( ahid_detail::sanitizeFinite( startPos01, 0.15f ), 0.01f, 0.85f );
		p.breakPos01 =
			std::clamp( ahid_detail::sanitizeFinite( breakPos01, 0.60f ), p.startPos01 + 0.05f, 0.92f );
		p.endPos01 = std::clamp( ahid_detail::sanitizeFinite( endPos01, 0.95f ), p.breakPos01 + 0.03f, 1.0f );
		p.maxForceN = cfg_.triggerMaxForceNewtons;
		p.wallPeakForceN =
			std::clamp( ahid_detail::sanitizeFinite( wallPeakForceN, 12.0f ), 0.5f, p.maxForceN );
		p.preBreakForceN = p.wallPeakForceN * 0.2f;
		p.postBreakForceN = p.wallPeakForceN * cfg_.triggerBreakWallDropRatio;
		return p;
	}

	[[nodiscard]] AdaptiveTriggerProfile
	makeBowProgressiveTensionProfile( float startPos01 = 0.10f, float endPos01 = 0.95f, float maxForceN = 13.0f,
									  float exponent = 1.65f ) const noexcept {
		AdaptiveTriggerProfile p{};
		p.kind = kTriggerProfileBowProgressiveTension;
		p.startPos01 = std::clamp( ahid_detail::sanitizeFinite( startPos01, 0.10f ), 0.0f, 0.85f );
		p.endPos01 = std::clamp( ahid_detail::sanitizeFinite( endPos01, 0.95f ), p.startPos01 + 0.05f, 1.0f );
		p.maxForceN = std::clamp( ahid_detail::sanitizeFinite( maxForceN, cfg_.triggerMaxForceNewtons ), 0.1f,
								  cfg_.triggerMaxForceNewtons );
		p.exponent = std::clamp( ahid_detail::sanitizeFinite( exponent, 1.65f ), 0.5f, 4.0f );
		return p;
	}

	[[nodiscard]] AdaptiveTriggerProfile makeEngineVibrationProfile( float startPos01 = 0.10f,
																	 float baseForceN = 4.5f,
																	 float freqHz = 0.0f,
																	 float ampN = 2.5f ) const noexcept {
		AdaptiveTriggerProfile p{};
		p.kind = kTriggerProfileEngineVibration;
		p.startPos01 = std::clamp( ahid_detail::sanitizeFinite( startPos01, 0.10f ), 0.0f, 0.9f );
		p.endPos01 = 1.0f;
		p.maxForceN = cfg_.triggerMaxForceNewtons;
		p.preBreakForceN = std::clamp( ahid_detail::sanitizeFinite( baseForceN, 4.5f ), 0.0f, p.maxForceN );
		p.vibrationFreqHz = std::max(
			1.0f, ( freqHz > 0.0f ) ? ahid_detail::sanitizeFinite( freqHz, cfg_.triggerEngineDefaultHz )
									: cfg_.triggerEngineDefaultHz );
		p.vibrationAmpN = std::clamp( ahid_detail::sanitizeFinite( ampN, 2.5f ), 0.0f, p.maxForceN );
		return p;
	}

	// Evaluates DualSense-style adaptive trigger force & stiffness at pull position in [0, 1].
	[[nodiscard]] static AdaptiveTriggerSample
	evaluateTrigger( const AdaptiveTriggerProfile& p, float pullPos01, double timeSec = 0.0 ) noexcept {
		const float pos = ahid_detail::clamp01( pullPos01 );
		const double t = ahid_detail::sanitizeFiniteDouble( timeSec, 0.0 );
		const float maxForce = std::isfinite( p.maxForceN ) ? std::max( 0.0f, p.maxForceN ) : 0.0f;
		AdaptiveTriggerSample out{};

		switch ( p.kind ) {
			case kTriggerProfileOff:
				return out;

			case kTriggerProfileWeaponBreakWall: {
				const float startP =
					std::clamp( ahid_detail::sanitizeFinite( p.startPos01, 0.15f ), 0.01f, 0.85f );
				const float breakP =
					std::clamp( ahid_detail::sanitizeFinite( p.breakPos01, 0.60f ), startP + 0.02f, 0.95f );
				const float endP =
					std::clamp( ahid_detail::sanitizeFinite( p.endPos01, 0.95f ), breakP + 0.02f, 1.0f );
				const float preBreakF = std::max( 0.0f, ahid_detail::sanitizeFinite( p.preBreakForceN, 0.0f ) );
				const float wallPeakF = std::max( 0.0f, ahid_detail::sanitizeFinite( p.wallPeakForceN, 0.0f ) );
				const float postBreakF =
					std::max( 0.0f, ahid_detail::sanitizeFinite( p.postBreakForceN, 0.0f ) );
				if ( pos < startP ) {
					const float u = pos / startP;
					out.forceNewtons = preBreakF * u;
					out.stiffnessNPerUnit = preBreakF / startP;
					out.pastBreakWall = 0u;
				} else if ( pos < breakP ) {
					const float span = breakP - startP;
					const float u = ( pos - startP ) / span;
					// Progressive pre-sear wall buildup peaking at wallPeakForceN just before breakPos01.
					out.forceNewtons = preBreakF + ( wallPeakF - preBreakF ) * ( u * u );
					out.stiffnessNPerUnit = 2.0f * ( wallPeakF - preBreakF ) * u / span;
					out.pastBreakWall = 0u;
				} else {
					// Crisp sear break discontinuity: immediate drop to postBreakForceN.
					const float span = std::max( 1e-4f, endP - breakP );
					const float u = std::clamp( ( pos - breakP ) / span, 0.0f, 1.0f );
					const float overtravelGain = 0.15f * postBreakF;
					out.forceNewtons = postBreakF + overtravelGain * u;
					out.stiffnessNPerUnit = overtravelGain / span;
					out.pastBreakWall = 1u;
				}
				out.forceNewtons =
					std::clamp( ahid_detail::sanitizeFinite( out.forceNewtons, 0.0f ), 0.0f, maxForce );
				out.stiffnessNPerUnit = ahid_detail::sanitizeFinite( out.stiffnessNPerUnit, 0.0f );
				return out;
			}

			case kTriggerProfileBowProgressiveTension: {
				const float startP =
					std::clamp( ahid_detail::sanitizeFinite( p.startPos01, 0.10f ), 0.0f, 0.9f );
				const float endP =
					std::clamp( ahid_detail::sanitizeFinite( p.endPos01, 0.95f ), startP + 0.02f, 1.0f );
				if ( pos <= startP ) {
					return out;
				}
				const float span = endP - startP;
				const float u = std::clamp( ( pos - startP ) / span, 0.0f, 1.0f );
				const float expP = std::clamp( ahid_detail::sanitizeFinite( p.exponent, 1.6f ), 0.5f, 4.0f );
				const float rawForce = ahid_detail::sanitizeFinite( maxForce * std::pow( u, expP ), 0.0f );
				out.forceNewtons = std::clamp( rawForce, 0.0f, maxForce );
				out.stiffnessNPerUnit = ( u > 1e-5f )
											? ahid_detail::sanitizeFinite(
												  maxForce * expP * std::pow( u, expP - 1.0f ) / span, 0.0f )
											: 0.0f;
				return out;
			}

			case kTriggerProfileEngineVibration: {
				const float startP =
					std::clamp( ahid_detail::sanitizeFinite( p.startPos01, 0.10f ), 0.0f, 0.9f );
				if ( pos < startP ) {
					return out;
				}
				const float depth =
					std::clamp( ( pos - startP ) / std::max( 0.05f, 1.0f - startP ), 0.0f, 1.0f );
				const float vibFreqHz =
					std::max( 0.0f, ahid_detail::sanitizeFinite( p.vibrationFreqHz, 0.0f ) );
				const float vibAmpN = std::max( 0.0f, ahid_detail::sanitizeFinite( p.vibrationAmpN, 0.0f ) );
				const float baseForceN =
					std::max( 0.0f, ahid_detail::sanitizeFinite( p.preBreakForceN, 0.0f ) );
				const double phaseRad =
					std::fmod( static_cast<double>( kAhidUiTwoPi ) * static_cast<double>( vibFreqHz ) * t,
							   static_cast<double>( kAhidUiTwoPi ) );
				const float osc = std::isfinite( phaseRad ) ? static_cast<float>( std::sin( phaseRad ) ) : 0.0f;
				out.vibrationOffsetN = ahid_detail::sanitizeFinite( vibAmpN * depth * osc, 0.0f );
				const float rawForce =
					ahid_detail::sanitizeFinite( baseForceN * depth + out.vibrationOffsetN, 0.0f );
				out.forceNewtons = std::clamp( rawForce, 0.0f, maxForce );
				out.stiffnessNPerUnit =
					ahid_detail::sanitizeFinite( baseForceN / std::max( 0.05f, 1.0f - startP ), 0.0f );
				return out;
			}

			default:
				return out;
		}
	}

	[[nodiscard]] size_t eventCount() const noexcept { return events_.size(); }
	[[nodiscard]] std::span<const HapticEnvelopeParams> events() const noexcept {
		return std::span<const HapticEnvelopeParams>( events_.data(), events_.size() );
	}
};

// ----------------------------------------------------------------------------
// 3. Broad Multi-Modal Input Action & Chord Engine
// ----------------------------------------------------------------------------

enum class InputDoubleTapPhase : uint8_t {
	Idle = 0,
	FirstDown = 1,
	WaitingSecond = 2,
};

struct InputActionSpec {
	uint32_t actionId = 0u;
	uint32_t contextLayer = 0u;
	InputTriggerKind triggerKind = kTriggerPressed;
	MotorAssistKind motorAssist = kMotorAssistNone;
	float holdThresholdMs = 0.0f;	// 0 => config default
	float doubleTapWindowMs = 0.0f; // 0 => config default
	float chordWindowMs = 0.0f;		// 0 => config default
	float comboWindowMs = 0.0f;		// 0 => config default
	float combatBufferMs = 0.0f;	// 0 => config default
	FixedText<32> name{};
};

struct InputBindingSpec {
	uint32_t actionId = 0u;
	uint32_t contextLayer = 0u;
	InputDeviceKind device = kDeviceGamepad;
	InputControlKind controlKind = kControlDigital;
	uint16_t primaryCode = 0u;
	uint16_t secondaryChordCode = 0u;
	uint16_t comboLength = 0u;
	std::array<uint16_t, 4> comboCodes{};
	InputDeadzoneMode deadzoneMode = kDeadzoneRadial;
	float innerDeadzone = 0.15f;
	float outerDeadzone = 0.05f;
	InputCurveKind curveKind = kCurveLinear;
	float curveParam = 1.0f;
	TouchGestureKind gestureKind = kGestureNone;
	bool enabled = true;
};

struct InputBindingConflict {
	uint32_t bindingIndexA = 0u;
	uint32_t bindingIndexB = 0u;
	uint32_t actionIdA = 0u;
	uint32_t actionIdB = 0u;
	uint16_t conflictingCode = 0u;
};

struct InputActionState {
	uint32_t actionId = 0u;
	bool active = false;
	bool justTriggered = false;
	bool justReleased = false;
	float scalarValue = 0.0f;
	UiVec2 axis2D{};
	UiVec3 gyroDegPerSec{};
	float holdElapsedSec = 0.0f;
	double lastTriggeredTimeSec = -1e9;
	double bufferedUntilSec = -1e9;
	uint32_t triggerCount = 0u;
	uint32_t syntheticTapPulses = 0u;
};

class MultiModalInputEngine {
	struct DigitalKey {
		uint32_t device = 0u;
		uint16_t code = 0u;
		bool down = false;
		bool prevDown = false;
		double lastPressTimeSec = -1e9;
	};

	struct Analog1DChannel {
		uint32_t device = 0u;
		uint16_t code = 0u;
		float rawValue = 0.0f;
	};

	struct Axis2DChannel {
		uint32_t device = 0u;
		uint16_t code = 0u;
		UiVec2 rawValue{};
	};

	struct ActionRuntime {
		InputActionSpec spec{};
		InputActionState state{};
		MotorAssistChannelState motor{};
		InputDoubleTapPhase dtPhase = InputDoubleTapPhase::Idle;
		double dtFirstPressSec = -1e9;
		bool holdFired = false;
		uint16_t comboProgress = 0u;
		double comboLastStepSec = -1e9;
	};

	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	std::vector<ActionRuntime> actions_{};
	std::vector<InputBindingSpec> bindings_{};
	std::vector<DigitalKey> digitalKeys_{};
	std::vector<Analog1DChannel> analog1D_{};
	std::vector<Axis2DChannel> axis2D_{};
	UiVec3 latestGyroDegPerSec_{};
	TouchGestureKind frameGesture_ = kGestureNone;
	float frameGestureMagnitude_ = 0.0f;
	float frameWheelAngleDeg_ = 0.0f;
	float frameHotasThrottle01_ = 0.0f;
	bool frameHotasInDetent_ = false;
	double nowSec_ = 0.0;
	float dtSec_ = 0.0f;

	[[nodiscard]] DigitalKey* findOrCreateDigital( InputDeviceKind device, uint16_t code ) noexcept {
		const uint32_t d = static_cast<uint32_t>( device );
		for ( DigitalKey& k : digitalKeys_ ) {
			if ( k.device == d && k.code == code ) {
				return &k;
			}
		}
		if ( digitalKeys_.size() >= digitalKeys_.capacity() ) {
			return nullptr;
		}
		digitalKeys_.push_back( DigitalKey{ d, code, false, false, -1e9 } );
		return &digitalKeys_.back();
	}

	[[nodiscard]] const DigitalKey* findDigital( InputDeviceKind device, uint16_t code ) const noexcept {
		const uint32_t d = static_cast<uint32_t>( device );
		for ( const DigitalKey& k : digitalKeys_ ) {
			if ( k.device == d && k.code == code ) {
				return &k;
			}
		}
		return nullptr;
	}

	[[nodiscard]] Analog1DChannel* findOrCreateAnalog1D( InputDeviceKind device, uint16_t code ) noexcept {
		const uint32_t d = static_cast<uint32_t>( device );
		for ( Analog1DChannel& ch : analog1D_ ) {
			if ( ch.device == d && ch.code == code ) {
				return &ch;
			}
		}
		if ( analog1D_.size() >= analog1D_.capacity() ) {
			return nullptr;
		}
		analog1D_.push_back( Analog1DChannel{ d, code, 0.0f } );
		return &analog1D_.back();
	}

	[[nodiscard]] Axis2DChannel* findOrCreateAxis2D( InputDeviceKind device, uint16_t code ) noexcept {
		const uint32_t d = static_cast<uint32_t>( device );
		for ( Axis2DChannel& ch : axis2D_ ) {
			if ( ch.device == d && ch.code == code ) {
				return &ch;
			}
		}
		if ( axis2D_.size() >= axis2D_.capacity() ) {
			return nullptr;
		}
		axis2D_.push_back( Axis2DChannel{ d, code, UiVec2{} } );
		return &axis2D_.back();
	}

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		actions_.clear();
		actions_.reserve( cfg.inputMaxActions );
		bindings_.clear();
		bindings_.reserve( cfg.inputMaxBindings );
		digitalKeys_.clear();
		digitalKeys_.reserve( std::max<uint32_t>( 64u, cfg.inputMaxBindings ) );
		analog1D_.clear();
		analog1D_.reserve( std::max<uint32_t>( 32u, cfg.inputMaxBindings ) );
		axis2D_.clear();
		axis2D_.reserve( std::max<uint32_t>( 16u, cfg.inputMaxBindings ) );
		latestGyroDegPerSec_ = UiVec3{};
		frameGesture_ = kGestureNone;
		frameGestureMagnitude_ = 0.0f;
		frameWheelAngleDeg_ = 0.0f;
		frameHotasThrottle01_ = 0.0f;
		frameHotasInDetent_ = false;
		nowSec_ = 0.0;
		dtSec_ = 0.0f;
	}

	void releaseMemory() noexcept {
		actions_.clear();
		actions_.shrink_to_fit();
		bindings_.clear();
		bindings_.shrink_to_fit();
		digitalKeys_.clear();
		digitalKeys_.shrink_to_fit();
		analog1D_.clear();
		analog1D_.shrink_to_fit();
		axis2D_.clear();
		axis2D_.shrink_to_fit();
	}

	[[nodiscard]] static float applyResponseCurve( float magnitude01, InputCurveKind kind,
												   float param ) noexcept {
		const float x = ahid_detail::clamp01( magnitude01 );
		const float p = std::clamp( ahid_detail::sanitizeFinite( param, 1.0f ), 0.1f, 8.0f );
		switch ( kind ) {
			case kCurveLinear:
				return x;
			case kCurveExponential:
				return std::pow( x, p );
			case kCurveSCurve: {
				if ( x <= 0.0f ) {
					return 0.0f;
				}
				if ( x >= 1.0f ) {
					return 1.0f;
				}
				const float xp = std::pow( x, p );
				const float omp = std::pow( 1.0f - x, p );
				const float denom = xp + omp;
				return ( denom > 1e-12f ) ? ( xp / denom ) : x;
			}
			default:
				return x;
		}
	}

	[[nodiscard]] static float applyDeadzone1D( float rawVal, float innerDz, float outerDz ) noexcept {
		const float v = std::clamp( ahid_detail::sanitizeFinite( rawVal, 0.0f ), -1.0f, 1.0f );
		const float inDz = std::clamp( ahid_detail::sanitizeFinite( innerDz, 0.0f ), 0.0f, 0.95f );
		const float outDz = std::clamp( ahid_detail::sanitizeFinite( outerDz, 0.0f ), 0.0f, 0.45f );
		const float mag = std::fabs( v );
		if ( mag <= inDz ) {
			return 0.0f;
		}
		const float span = std::max( 1e-4f, 1.0f - outDz - inDz );
		const float scaled = std::clamp( ( mag - inDz ) / span, 0.0f, 1.0f );
		return ( v < 0.0f ) ? -scaled : scaled;
	}

	[[nodiscard]] static UiVec2 applyDeadzone2D( UiVec2 raw, float innerDz, float outerDz,
												 InputDeadzoneMode mode, InputCurveKind curveKind,
												 float curveParam ) noexcept {
		const float rx = std::clamp( ahid_detail::sanitizeFinite( raw.x, 0.0f ), -1.0f, 1.0f );
		const float ry = std::clamp( ahid_detail::sanitizeFinite( raw.y, 0.0f ), -1.0f, 1.0f );
		if ( mode == kDeadzoneAxial ) {
			const float ax = applyDeadzone1D( rx, innerDz, outerDz );
			const float ay = applyDeadzone1D( ry, innerDz, outerDz );
			const float sx =
				( ax < 0.0f ? -1.0f : 1.0f ) * applyResponseCurve( std::fabs( ax ), curveKind, curveParam );
			const float sy =
				( ay < 0.0f ? -1.0f : 1.0f ) * applyResponseCurve( std::fabs( ay ), curveKind, curveParam );
			return UiVec2{ sx, sy };
		}
		const float len = std::sqrt( rx * rx + ry * ry );
		const float inDz = std::clamp( ahid_detail::sanitizeFinite( innerDz, 0.0f ), 0.0f, 0.95f );
		const float outDz = std::clamp( ahid_detail::sanitizeFinite( outerDz, 0.0f ), 0.0f, 0.45f );
		if ( len <= inDz || len <= 1e-7f ) {
			return UiVec2{ 0.0f, 0.0f };
		}
		const float span = std::max( 1e-4f, 1.0f - outDz - inDz );
		const float normMag = std::clamp( ( len - inDz ) / span, 0.0f, 1.0f );
		const float curvedMag = applyResponseCurve( normMag, curveKind, curveParam );
		const float invLen = 1.0f / len;
		return UiVec2{ rx * invLen * curvedMag, ry * invLen * curvedMag };
	}

	bool registerAction( const InputActionSpec& spec ) noexcept {
		if ( actions_.size() >= cfg_.inputMaxActions ) {
			return false;
		}
		for ( const ActionRuntime& a : actions_ ) {
			if ( a.spec.actionId == spec.actionId ) {
				return false;
			}
		}
		ActionRuntime rt{};
		rt.spec = spec;
		rt.state.actionId = spec.actionId;
		rt.motor.mode = spec.motorAssist;
		actions_.push_back( rt );
		return true;
	}

	bool addBinding( const InputBindingSpec& binding ) noexcept {
		if ( bindings_.size() >= cfg_.inputMaxBindings ) {
			return false;
		}
		bindings_.push_back( binding );
		return true;
	}

	bool rebind( uint32_t bindingIndex, InputDeviceKind newDevice, InputControlKind newControlKind,
				 uint16_t newPrimaryCode, uint16_t newSecondaryChordCode = 0u ) noexcept {
		if ( bindingIndex >= bindings_.size() ) {
			return false;
		}
		InputBindingSpec& b = bindings_[bindingIndex];
		b.device = newDevice;
		b.controlKind = newControlKind;
		b.primaryCode = newPrimaryCode;
		b.secondaryChordCode = newSecondaryChordCode;
		return true;
	}

	bool setActionMotorAssist( uint32_t actionId, MotorAssistKind mode ) noexcept {
		for ( ActionRuntime& rt : actions_ ) {
			if ( rt.spec.actionId == actionId ) {
				rt.spec.motorAssist = mode;
				rt.motor = MotorAssistChannelState{};
				rt.motor.mode = mode;
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] size_t detectBindingConflicts( std::span<InputBindingConflict> outConflicts,
												 OneHandedPreset preset = kOneHandedOff ) const noexcept {
		size_t count = 0u;
		const size_t n = bindings_.size();
		for ( size_t i = 0u; i < n; ++i ) {
			const InputBindingSpec& a = bindings_[i];
			if ( !a.enabled ) {
				continue;
			}
			const uint16_t aCode = ( a.device == kDeviceGamepad )
									   ? AccessibilitySuite::remapOneHandedCode( a.primaryCode, preset )
									   : a.primaryCode;
			const uint16_t aChord = ( a.device == kDeviceGamepad && a.secondaryChordCode != 0u )
										? AccessibilitySuite::remapOneHandedCode( a.secondaryChordCode, preset )
										: a.secondaryChordCode;
			for ( size_t j = i + 1u; j < n; ++j ) {
				const InputBindingSpec& b = bindings_[j];
				if ( !b.enabled || a.contextLayer != b.contextLayer || a.device != b.device ||
					 a.controlKind != b.controlKind ) {
					continue;
				}
				const uint16_t bCode = ( b.device == kDeviceGamepad )
										   ? AccessibilitySuite::remapOneHandedCode( b.primaryCode, preset )
										   : b.primaryCode;
				const uint16_t bChord =
					( b.device == kDeviceGamepad && b.secondaryChordCode != 0u )
						? AccessibilitySuite::remapOneHandedCode( b.secondaryChordCode, preset )
						: b.secondaryChordCode;

				const bool sameSingle = ( aCode == bCode ) && ( aChord == bChord );
				const bool swappedChord =
					( aChord != 0u && bChord != 0u && aCode == bChord && aChord == bCode );
				const bool sameGesture = ( a.controlKind == kControlTouchGesture &&
										   a.gestureKind != kGestureNone && a.gestureKind == b.gestureKind );

				if ( sameSingle || swappedChord || sameGesture ) {
					if ( count < outConflicts.size() ) {
						outConflicts[count] = InputBindingConflict{
							static_cast<uint32_t>( i ),
							static_cast<uint32_t>( j ),
							a.actionId,
							b.actionId,
							aCode,
						};
					}
					++count;
				}
			}
		}
		return count;
	}

	void beginFrame( double nowSec, float dtSec ) noexcept {
		nowSec_ = ahid_detail::sanitizeFiniteDouble( nowSec, 0.0 );
		dtSec_ = std::max( 0.0f, ahid_detail::sanitizeFinite( dtSec, 0.0f ) );
		for ( DigitalKey& k : digitalKeys_ ) {
			k.prevDown = k.down;
		}
		frameGesture_ = kGestureNone;
		frameGestureMagnitude_ = 0.0f;
	}

	void submitDigital( InputDeviceKind device, uint16_t rawCode, bool down ) noexcept {
		if ( DigitalKey* k = findOrCreateDigital( device, rawCode ) ) {
			if ( down && !k->down ) {
				k->lastPressTimeSec = nowSec_;
			}
			k->down = down;
		}
	}

	void submitAnalog1D( InputDeviceKind device, uint16_t rawCode, float value ) noexcept {
		if ( Analog1DChannel* ch = findOrCreateAnalog1D( device, rawCode ) ) {
			ch->rawValue = ahid_detail::sanitizeFinite( value, 0.0f );
		}
	}

	void submitAxis2D( InputDeviceKind device, uint16_t rawCode, UiVec2 axis ) noexcept {
		if ( Axis2DChannel* ch = findOrCreateAxis2D( device, rawCode ) ) {
			ch->rawValue = UiVec2{ ahid_detail::sanitizeFinite( axis.x, 0.0f ),
								   ahid_detail::sanitizeFinite( axis.y, 0.0f ) };
		}
	}

	void submitGyro3D( UiVec3 angularVelocityDegPerSec ) noexcept {
		latestGyroDegPerSec_ = UiVec3{
			ahid_detail::sanitizeFinite( angularVelocityDegPerSec.x, 0.0f ) * cfg_.gyroSensitivityScale,
			ahid_detail::sanitizeFinite( angularVelocityDegPerSec.y, 0.0f ) * cfg_.gyroSensitivityScale,
			ahid_detail::sanitizeFinite( angularVelocityDegPerSec.z, 0.0f ) * cfg_.gyroSensitivityScale,
		};
	}

	void submitTouchGesture( TouchGestureKind gesture, float magnitude = 1.0f ) noexcept {
		frameGesture_ = gesture;
		frameGestureMagnitude_ = ahid_detail::sanitizeFinite( magnitude, 0.0f );
	}

	void submitSteeringWheel( float angleDeg ) noexcept {
		frameWheelAngleDeg_ = ahid_detail::sanitizeFinite( angleDeg, 0.0f );
	}

	void submitHotasThrottle( float throttle01 ) noexcept {
		const float t = ahid_detail::clamp01( throttle01 );
		if ( std::fabs( t - cfg_.hotasThrottleDetentPos ) <= cfg_.hotasThrottleDetentHalfWidth ) {
			frameHotasThrottle01_ = cfg_.hotasThrottleDetentPos;
			frameHotasInDetent_ = true;
		} else {
			frameHotasThrottle01_ = t;
			frameHotasInDetent_ = false;
		}
	}

	void resolveFrame( const AccessibilitySuite& a11y ) noexcept {
		for ( ActionRuntime& rt : actions_ ) {
			rt.state.justTriggered = false;
			rt.state.justReleased = false;
			rt.state.syntheticTapPulses = 0u;

			bool physicalCondition = false;
			bool directEventTriggered = false;
			float bestScalar = 0.0f;
			UiVec2 bestAxis2D{};
			UiVec3 bestGyro{};

			const double holdSec =
				static_cast<double>( rt.spec.holdThresholdMs > 0.0f ? rt.spec.holdThresholdMs
																	: cfg_.inputHoldThresholdMs ) *
				0.001;
			const double dtWinSec =
				static_cast<double>( rt.spec.doubleTapWindowMs > 0.0f ? rt.spec.doubleTapWindowMs
																	  : cfg_.inputDoubleTapWindowMs ) *
				0.001;
			const double chordWinSec =
				static_cast<double>( rt.spec.chordWindowMs > 0.0f ? rt.spec.chordWindowMs
																  : cfg_.inputChordWindowMs ) *
				0.001;
			const double comboWinSec =
				static_cast<double>( rt.spec.comboWindowMs > 0.0f ? rt.spec.comboWindowMs
																  : cfg_.inputComboWindowMs ) *
				0.001;
			const double bufferSec =
				static_cast<double>( rt.spec.combatBufferMs > 0.0f ? rt.spec.combatBufferMs
																   : cfg_.inputCombatBufferMs ) *
				0.001;

			const OneHandedPreset activePreset = a11y.settings().oneHandedPreset;
			auto resolveCode = [activePreset]( InputDeviceKind dev, uint16_t code ) noexcept -> uint16_t {
				return ( dev == kDeviceGamepad ) ? AccessibilitySuite::remapOneHandedCode( code, activePreset )
												 : code;
			};

			for ( const InputBindingSpec& b : bindings_ ) {
				if ( !b.enabled || b.actionId != rt.spec.actionId ) {
					continue;
				}
				const uint16_t effPrimary = resolveCode( b.device, b.primaryCode );
				const uint16_t effSecondary =
					( b.secondaryChordCode != 0u ) ? resolveCode( b.device, b.secondaryChordCode ) : 0u;
				switch ( b.controlKind ) {
					case kControlDigital: {
						if ( rt.spec.triggerKind == kTriggerChord && effSecondary != 0u ) {
							const DigitalKey* ka = findDigital( b.device, effPrimary );
							const DigitalKey* kb = findDigital( b.device, effSecondary );
							if ( ka && kb && ka->down && kb->down ) {
								const double spread = std::fabs( ka->lastPressTimeSec - kb->lastPressTimeSec );
								if ( spread <= chordWinSec ) {
									physicalCondition = true;
									bestScalar = 1.0f;
								}
							}
						} else if ( rt.spec.triggerKind == kTriggerCombo && b.comboLength >= 2u ) {
							const uint16_t len = std::min<uint16_t>( b.comboLength, 4u );
							if ( rt.comboProgress > 0u && ( nowSec_ - rt.comboLastStepSec ) > comboWinSec ) {
								rt.comboProgress = 0u;
							}
							const uint16_t expectedCode =
								resolveCode( b.device, b.comboCodes[rt.comboProgress] );
							const DigitalKey* kExp = findDigital( b.device, expectedCode );
							if ( kExp && kExp->down && !kExp->prevDown ) {
								rt.comboLastStepSec = nowSec_;
								++rt.comboProgress;
								if ( rt.comboProgress >= len ) {
									directEventTriggered = true;
									physicalCondition = true;
									bestScalar = 1.0f;
									rt.comboProgress = 0u;
								}
							}
						} else {
							const DigitalKey* k = findDigital( b.device, effPrimary );
							if ( k && k->down ) {
								physicalCondition = true;
								bestScalar = 1.0f;
							}
						}
						break;
					}
					case kControlAnalog1D: {
						for ( const Analog1DChannel& ch : analog1D_ ) {
							if ( ch.device == static_cast<uint32_t>( b.device ) && ch.code == effPrimary ) {
								const float dz =
									applyDeadzone1D( ch.rawValue, b.innerDeadzone, b.outerDeadzone );
								const float curved =
									( dz < 0.0f ? -1.0f : 1.0f ) *
									applyResponseCurve( std::fabs( dz ), b.curveKind, b.curveParam );
								if ( std::fabs( curved ) > std::fabs( bestScalar ) ) {
									bestScalar = curved;
								}
								if ( std::fabs( curved ) > 0.0f ) {
									physicalCondition = true;
								}
							}
						}
						break;
					}
					case kControlAxis2D: {
						for ( const Axis2DChannel& ch : axis2D_ ) {
							if ( ch.device == static_cast<uint32_t>( b.device ) && ch.code == effPrimary ) {
								const UiVec2 v = applyDeadzone2D( ch.rawValue, b.innerDeadzone, b.outerDeadzone,
																  b.deadzoneMode, b.curveKind, b.curveParam );
								const float mag = std::sqrt( v.x * v.x + v.y * v.y );
								if ( mag >
									 std::sqrt( bestAxis2D.x * bestAxis2D.x + bestAxis2D.y * bestAxis2D.y ) ) {
									bestAxis2D = v;
									bestScalar = std::min( 1.0f, mag );
								}
								if ( mag > 0.0f ) {
									physicalCondition = true;
								}
							}
						}
						break;
					}
					case kControlGyro3D: {
						bestGyro = latestGyroDegPerSec_;
						const float gLen = ahid_detail::length3( bestGyro );
						if ( gLen > b.innerDeadzone ) {
							physicalCondition = true;
							bestScalar = gLen;
						}
						break;
					}
					case kControlTouchGesture: {
						if ( b.gestureKind != kGestureNone && frameGesture_ == b.gestureKind ) {
							physicalCondition = true;
							directEventTriggered = true;
							bestScalar = frameGestureMagnitude_;
						}
						break;
					}
					case kControlWheelAxis: {
						const float halfLock = std::max( 45.0f, 0.5f * cfg_.steeringWheelMaxLockDeg );
						const float normWheel = std::clamp( frameWheelAngleDeg_ / halfLock, -1.0f, 1.0f );
						const float dz = applyDeadzone1D( normWheel, b.innerDeadzone, b.outerDeadzone );
						bestScalar = ( dz < 0.0f ? -1.0f : 1.0f ) *
									 applyResponseCurve( std::fabs( dz ), b.curveKind, b.curveParam );
						if ( std::fabs( bestScalar ) > 0.0f ) {
							physicalCondition = true;
						}
						break;
					}
					case kControlHotasThrottle: {
						bestScalar = applyResponseCurve( frameHotasThrottle01_, b.curveKind, b.curveParam );
						physicalCondition = ( bestScalar > b.innerDeadzone );
						break;
					}
				}
			}

			// Apply motor accessibility transformation (Hold-to-Toggle / Rapid-Tap-to-Hold).
			const MotorAssistOutput assisted =
				a11y.stepMotorAssist( rt.motor, physicalCondition, nowSec_, dtSec_ );
			const bool effectiveDown = assisted.virtualDown;
			const bool risingEdge = assisted.virtualPressedEdge;
			const bool fallingEdge = assisted.virtualReleasedEdge;

			rt.state.scalarValue =
				( rt.spec.motorAssist != kMotorAssistNone && effectiveDown && bestScalar == 0.0f ) ? 1.0f
																								   : bestScalar;
			rt.state.axis2D = bestAxis2D;
			rt.state.gyroDegPerSec = bestGyro;
			rt.state.syntheticTapPulses = assisted.syntheticPulseCount;

			bool fired = directEventTriggered;
			switch ( rt.spec.triggerKind ) {
				case kTriggerPressed:
				case kTriggerChord: {
					rt.state.active = effectiveDown;
					if ( risingEdge ) {
						fired = true;
					}
					rt.state.justReleased = fallingEdge;
					break;
				}
				case kTriggerReleased: {
					rt.state.active = effectiveDown;
					if ( fallingEdge ) {
						fired = true;
					}
					rt.state.justReleased = fallingEdge;
					break;
				}
				case kTriggerHeld: {
					rt.state.active = effectiveDown;
					if ( effectiveDown ) {
						rt.state.holdElapsedSec += dtSec_;
						if ( !rt.holdFired && static_cast<double>( rt.state.holdElapsedSec ) >= holdSec ) {
							rt.holdFired = true;
							fired = true;
						}
					} else {
						rt.state.holdElapsedSec = 0.0f;
						rt.holdFired = false;
						rt.state.justReleased = fallingEdge;
					}
					break;
				}
				case kTriggerDoubleTap: {
					rt.state.active = effectiveDown;
					switch ( rt.dtPhase ) {
						case InputDoubleTapPhase::Idle:
							if ( risingEdge ) {
								rt.dtPhase = InputDoubleTapPhase::FirstDown;
								rt.dtFirstPressSec = nowSec_;
							}
							break;
						case InputDoubleTapPhase::FirstDown:
							if ( fallingEdge ) {
								rt.dtPhase = InputDoubleTapPhase::WaitingSecond;
							} else if ( ( nowSec_ - rt.dtFirstPressSec ) > dtWinSec ) {
								rt.dtPhase = InputDoubleTapPhase::Idle;
							}
							break;
						case InputDoubleTapPhase::WaitingSecond:
							if ( ( nowSec_ - rt.dtFirstPressSec ) > dtWinSec ) {
								rt.dtPhase = InputDoubleTapPhase::Idle;
								if ( risingEdge ) {
									rt.dtPhase = InputDoubleTapPhase::FirstDown;
									rt.dtFirstPressSec = nowSec_;
								}
							} else if ( risingEdge ) {
								fired = true;
								rt.dtPhase = InputDoubleTapPhase::Idle;
							}
							break;
					}
					rt.state.justReleased = fallingEdge;
					break;
				}
				case kTriggerCombo: {
					rt.state.active = fired;
					break;
				}
			}

			if ( fired ) {
				rt.state.justTriggered = true;
				rt.state.lastTriggeredTimeSec = nowSec_;
				rt.state.bufferedUntilSec = nowSec_ + bufferSec;
				++rt.state.triggerCount;
			}
		}
	}

	[[nodiscard]] bool peekBufferedAction( uint32_t actionId, double queryNowSec ) const noexcept {
		const double now = ahid_detail::sanitizeFiniteDouble( queryNowSec, 0.0 );
		for ( const ActionRuntime& rt : actions_ ) {
			if ( rt.spec.actionId == actionId ) {
				return ( now >= rt.state.lastTriggeredTimeSec ) && ( now <= rt.state.bufferedUntilSec );
			}
		}
		return false;
	}

	bool consumeBufferedAction( uint32_t actionId, double queryNowSec ) noexcept {
		const double now = ahid_detail::sanitizeFiniteDouble( queryNowSec, 0.0 );
		for ( ActionRuntime& rt : actions_ ) {
			if ( rt.spec.actionId == actionId ) {
				if ( now >= rt.state.lastTriggeredTimeSec && now <= rt.state.bufferedUntilSec ) {
					rt.state.bufferedUntilSec = -1e9;
					return true;
				}
				return false;
			}
		}
		return false;
	}

	[[nodiscard]] const InputActionState* findActionState( uint32_t actionId ) const noexcept {
		for ( const ActionRuntime& rt : actions_ ) {
			if ( rt.spec.actionId == actionId ) {
				return &rt.state;
			}
		}
		return nullptr;
	}

	[[nodiscard]] bool hotasThrottleInDetent() const noexcept { return frameHotasInDetent_; }
	[[nodiscard]] float hotasThrottleValue() const noexcept { return frameHotasThrottle01_; }
	[[nodiscard]] size_t actionCount() const noexcept { return actions_.size(); }
	[[nodiscard]] size_t bindingCount() const noexcept { return bindings_.size(); }
};

// ----------------------------------------------------------------------------
// 4a. 3D World-Space Diegetic UI Projection & Widget Hit-Testing
// ----------------------------------------------------------------------------

struct DiegeticWidgetRect {
	uint32_t widgetId = kAhidInvalidId;
	UiRect2D boundsPx{};
	int32_t zOrder = 0;
	bool interactive = true;
	bool enabled = true;
};

class DiegeticUiWorld {
	struct PanelEntry {
		DiegeticPanelSpec spec{};
		uint32_t widgetCount = 0u;
	};

	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	std::vector<PanelEntry> panels_{};
	std::vector<DiegeticWidgetRect> widgetPool_{};

	struct OrthonormalBasis {
		UiVec3 center{};
		UiVec3 right{};
		UiVec3 up{};
		UiVec3 normal{};
	};

	[[nodiscard]] static OrthonormalBasis buildBasis( const DiegeticPanelSpec& p ) noexcept {
		const UiVec3 c{ ahid_detail::sanitizeFinite( p.centerX ), ahid_detail::sanitizeFinite( p.centerY ),
						ahid_detail::sanitizeFinite( p.centerZ ) };
		const UiVec3 n = ahid_detail::safeNormalize3( UiVec3{ p.normalX, p.normalY, p.normalZ },
													  UiVec3{ 0.0f, 0.0f, 1.0f } );
		const UiVec3 perpRef =
			( std::fabs( n.x ) < 0.9f ) ? UiVec3{ 1.0f, 0.0f, 0.0f } : UiVec3{ 0.0f, 0.0f, 1.0f };
		const UiVec3 fallbackR = ahid_detail::safeNormalize3(
			ahid_detail::sub3( perpRef, ahid_detail::scale3( n, ahid_detail::dot3( perpRef, n ) ) ),
			UiVec3{ 1.0f, 0.0f, 0.0f } );
		const UiVec3 rawR{ p.rightX, p.rightY, p.rightZ };
		const UiVec3 r = ahid_detail::safeNormalize3(
			ahid_detail::sub3( rawR, ahid_detail::scale3( n, ahid_detail::dot3( rawR, n ) ) ), fallbackR );
		const UiVec3 rawU = ahid_detail::cross3( n, r );
		const UiVec3 preferredU{ p.upX, p.upY, p.upZ };
		const UiVec3 u =
			( ahid_detail::dot3( rawU, preferredU ) < 0.0f )
				? ahid_detail::safeNormalize3( ahid_detail::scale3( rawU, -1.0f ), UiVec3{ 0.0f, 1.0f, 0.0f } )
				: ahid_detail::safeNormalize3( rawU, UiVec3{ 0.0f, 1.0f, 0.0f } );
		return OrthonormalBasis{ c, r, u, n };
	}

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		panels_.clear();
		panels_.reserve( cfg.diegeticMaxPanels );
		const size_t poolSlots = static_cast<size_t>( cfg.diegeticMaxPanels ) *
								 static_cast<size_t>( cfg.diegeticMaxWidgetsPerPanel );
		widgetPool_.assign( poolSlots, DiegeticWidgetRect{} );
	}

	void releaseMemory() noexcept {
		panels_.clear();
		panels_.shrink_to_fit();
		widgetPool_.clear();
		widgetPool_.shrink_to_fit();
	}

	void clearPanels() noexcept { panels_.clear(); }

	[[nodiscard]] uint32_t registerPanel( const DiegeticPanelSpec& spec ) noexcept {
		if ( panels_.size() >= cfg_.diegeticMaxPanels ) {
			return kAhidInvalidId;
		}
		PanelEntry entry{};
		entry.spec = spec;
		entry.spec.panelId = static_cast<uint32_t>( panels_.size() );
		if ( entry.spec.referenceDistanceMeters <= 0.0f ) {
			entry.spec.referenceDistanceMeters = cfg_.diegeticReferenceDistanceM;
		}
		if ( entry.spec.minReadabilityScale <= 0.0f ) {
			entry.spec.minReadabilityScale = cfg_.diegeticMinReadabilityScale;
		}
		if ( entry.spec.maxReadabilityScale <= 0.0f ) {
			entry.spec.maxReadabilityScale = cfg_.diegeticMaxReadabilityScale;
		}
		entry.widgetCount = 0u;
		panels_.push_back( entry );
		return static_cast<uint32_t>( panels_.size() - 1u );
	}

	bool addWidget( uint32_t panelIndex, const DiegeticWidgetRect& widget ) noexcept {
		if ( panelIndex >= panels_.size() ) {
			return false;
		}
		PanelEntry& entry = panels_[panelIndex];
		if ( entry.widgetCount >= cfg_.diegeticMaxWidgetsPerPanel ) {
			return false;
		}
		const size_t slot =
			static_cast<size_t>( panelIndex ) * static_cast<size_t>( cfg_.diegeticMaxWidgetsPerPanel ) +
			static_cast<size_t>( entry.widgetCount );
		if ( slot >= widgetPool_.size() ) {
			return false;
		}
		widgetPool_[slot] = widget;
		++entry.widgetCount;
		return true;
	}

	// Computes world-space point on planar or curved-cylinder panel surface at UV in [0, 1]^2.
	[[nodiscard]] static UiVec3 evaluateSurfacePoint( const DiegeticPanelSpec& panel, float u,
													  float v ) noexcept {
		const OrthonormalBasis b = buildBasis( panel );
		const float uc = ahid_detail::clamp01( u );
		const float vc = ahid_detail::clamp01( v );
		const float h = std::max( 1e-4f, ahid_detail::sanitizeFinite( panel.heightMeters, 1.0f ) );
		const float localY = ( 0.5f - vc ) * h;

		if ( panel.shape == kDiegeticShapeCurvedCylinder && panel.cylinderRadiusMeters > 1e-4f &&
			 panel.arcAngleRad > 1e-4f ) {
			const float radius = ahid_detail::sanitizeFinite( panel.cylinderRadiusMeters, 1.0f );
			const float arc = std::clamp( ahid_detail::sanitizeFinite( panel.arcAngleRad, 1.0f ), 1e-4f,
										  kAhidUiTwoPi - 1e-4f );
			const float theta = ( uc - 0.5f ) * arc;
			const UiVec3 axisCenter = ahid_detail::add3( b.center, ahid_detail::scale3( b.normal, radius ) );
			const UiVec3 radial = ahid_detail::sub3( ahid_detail::scale3( b.right, std::sin( theta ) ),
													 ahid_detail::scale3( b.normal, std::cos( theta ) ) );
			return ahid_detail::add3( ahid_detail::add3( axisCenter, ahid_detail::scale3( radial, radius ) ),
									  ahid_detail::scale3( b.up, localY ) );
		}

		const float w = std::max( 1e-4f, ahid_detail::sanitizeFinite( panel.widthMeters, 1.0f ) );
		const float localX = ( uc - 0.5f ) * w;
		return ahid_detail::add3( ahid_detail::add3( b.center, ahid_detail::scale3( b.right, localX ) ),
								  ahid_detail::scale3( b.up, localY ) );
	}

	// Distance-compensated angular readability scale clamped to [minScale, maxScale].
	[[nodiscard]] static float computeDistanceReadabilityScale( const DiegeticPanelSpec& panel,
																float distanceMeters,
																float accessibilityUiScale = 1.0f ) noexcept {
		const float d = std::max( 0.0f, ahid_detail::sanitizeFinite( distanceMeters, 0.0f ) );
		const float refD =
			std::max( 1e-3f, ahid_detail::sanitizeFinite( panel.referenceDistanceMeters, 1.5f ) );
		const float minS = std::max( 0.1f, ahid_detail::sanitizeFinite( panel.minReadabilityScale, 0.65f ) );
		const float maxS = std::max( minS, ahid_detail::sanitizeFinite( panel.maxReadabilityScale, 2.5f ) );
		const float a11yS = std::max( 0.25f, ahid_detail::sanitizeFinite( accessibilityUiScale, 1.0f ) );
		return std::clamp( ( d / refD ) * a11yS, minS, maxS );
	}

	// Analytical worldRay -> panelUV -> widgetHit projection (0 allocs, 0 NaN/Inf).
	[[nodiscard]] DiegeticRayHit raycastPanel( uint32_t panelIndex, UiVec3 rayOrigin, UiVec3 rayDir,
											   float accessibilityUiScale = 1.0f ) const noexcept {
		DiegeticRayHit result{};
		if ( panelIndex >= panels_.size() ) {
			return result;
		}
		const PanelEntry& entry = panels_[panelIndex];
		const DiegeticPanelSpec& p = entry.spec;
		const UiVec3 origin{ ahid_detail::sanitizeFinite( rayOrigin.x ),
							 ahid_detail::sanitizeFinite( rayOrigin.y ),
							 ahid_detail::sanitizeFinite( rayOrigin.z ) };
		const float dirLenSq = ahid_detail::lengthSq3( rayDir );
		if ( !( dirLenSq > 1e-10f ) || !std::isfinite( dirLenSq ) ) {
			return result;
		}
		const UiVec3 dir = ahid_detail::safeNormalize3( rayDir, UiVec3{ 0.0f, 0.0f, -1.0f } );
		const OrthonormalBasis b = buildBasis( p );
		const float h = std::max( 1e-4f, ahid_detail::sanitizeFinite( p.heightMeters, 1.0f ) );
		const float pixW = std::max( 1.0f, ahid_detail::sanitizeFinite( p.pixelWidth, 1280.0f ) );
		const float pixH = std::max( 1.0f, ahid_detail::sanitizeFinite( p.pixelHeight, 720.0f ) );

		bool validHit = false;
		float hitT = 0.0f;
		float hitU = 0.0f;
		float hitV = 0.0f;
		bool frontFacing = false;

		if ( p.shape == kDiegeticShapeCurvedCylinder && p.cylinderRadiusMeters > 1e-4f &&
			 p.arcAngleRad > 1e-4f ) {
			const float radius = ahid_detail::sanitizeFinite( p.cylinderRadiusMeters, 1.0f );
			const float arc =
				std::clamp( ahid_detail::sanitizeFinite( p.arcAngleRad, 1.0f ), 1e-4f, kAhidUiTwoPi - 1e-4f );
			const UiVec3 axisCenter = ahid_detail::add3( b.center, ahid_detail::scale3( b.normal, radius ) );
			const UiVec3 relO = ahid_detail::sub3( origin, axisCenter );

			const float ox = ahid_detail::dot3( relO, b.right );
			const float oy = ahid_detail::dot3( relO, b.up );
			const float oz = ahid_detail::dot3( relO, b.normal );
			const float dx = ahid_detail::dot3( dir, b.right );
			const float dy = ahid_detail::dot3( dir, b.up );
			const float dz = ahid_detail::dot3( dir, b.normal );

			const float qa = dx * dx + dz * dz;
			const float qb = 2.0f * ( ox * dx + oz * dz );
			const float qc = ox * ox + oz * oz - radius * radius;
			const float disc = qb * qb - 4.0f * qa * qc;
			if ( qa > 1e-10f && disc >= 0.0f ) {
				const float sqrtDisc = std::sqrt( disc );
				const float inv2a = 0.5f / qa;
				const std::array<float, 2> roots{ ( -qb - sqrtDisc ) * inv2a, ( -qb + sqrtDisc ) * inv2a };
				for ( const float t : roots ) {
					if ( t < 0.0f || !std::isfinite( t ) ) {
						continue;
					}
					const float hx = ox + t * dx;
					const float hy = oy + t * dy;
					const float hz = oz + t * dz;
					const float theta = std::atan2( hx, -hz );
					const float u = theta / arc + 0.5f;
					const float v = 0.5f - hy / h;
					if ( u >= -1e-5f && u <= 1.0f + 1e-5f && v >= -1e-5f && v <= 1.0f + 1e-5f ) {
						validHit = true;
						hitT = t;
						hitU = ahid_detail::clamp01( u );
						hitV = ahid_detail::clamp01( v );
						// Concave surface inward normal in local basis is (-hx/R, 0, -hz/R).
						const float ndot = -( dx * hx + dz * hz ) / radius;
						frontFacing = ( ndot < 0.0f );
						break;
					}
				}
			}
		} else {
			const float w = std::max( 1e-4f, ahid_detail::sanitizeFinite( p.widthMeters, 1.0f ) );
			const float denom = ahid_detail::dot3( dir, b.normal );
			if ( std::fabs( denom ) > 1e-6f ) {
				const float t = ahid_detail::dot3( ahid_detail::sub3( b.center, origin ), b.normal ) / denom;
				if ( t >= 0.0f && std::isfinite( t ) ) {
					const UiVec3 worldP = ahid_detail::add3( origin, ahid_detail::scale3( dir, t ) );
					const UiVec3 rel = ahid_detail::sub3( worldP, b.center );
					const float lx = ahid_detail::dot3( rel, b.right );
					const float ly = ahid_detail::dot3( rel, b.up );
					const float u = lx / w + 0.5f;
					const float v = 0.5f - ly / h;
					if ( u >= -1e-5f && u <= 1.0f + 1e-5f && v >= -1e-5f && v <= 1.0f + 1e-5f ) {
						validHit = true;
						hitT = t;
						hitU = ahid_detail::clamp01( u );
						hitV = ahid_detail::clamp01( v );
						frontFacing = ( denom < 0.0f );
					}
				}
			}
		}

		if ( !validHit ) {
			return result;
		}

		const UiVec3 hitWorld = ahid_detail::add3( origin, ahid_detail::scale3( dir, hitT ) );
		result.hit = 1u;
		result.rayT = hitT;
		result.u = hitU;
		result.v = hitV;
		result.pixelX = hitU * pixW;
		result.pixelY = hitV * pixH;
		result.worldX = hitWorld.x;
		result.worldY = hitWorld.y;
		result.worldZ = hitWorld.z;
		result.distanceScale = computeDistanceReadabilityScale( p, hitT, accessibilityUiScale );
		result.frontFacing = frontFacing ? 1u : 0u;

		int32_t bestZ = std::numeric_limits<int32_t>::min();
		const size_t baseSlot =
			static_cast<size_t>( panelIndex ) * static_cast<size_t>( cfg_.diegeticMaxWidgetsPerPanel );
		for ( uint32_t wi = 0u; wi < entry.widgetCount; ++wi ) {
			const size_t slot = baseSlot + static_cast<size_t>( wi );
			if ( slot >= widgetPool_.size() ) {
				break;
			}
			const DiegeticWidgetRect& wgt = widgetPool_[slot];
			if ( !wgt.interactive || !wgt.enabled ) {
				continue;
			}
			if ( ahid_detail::rectContains( wgt.boundsPx, result.pixelX, result.pixelY ) &&
				 wgt.zOrder >= bestZ ) {
				bestZ = wgt.zOrder;
				result.widgetId = wgt.widgetId;
			}
		}
		return result;
	}

	[[nodiscard]] size_t panelCount() const noexcept { return panels_.size(); }
};

// ----------------------------------------------------------------------------
// 4b. Immediate-Mode Docking Layout Splitter (Tabs, Horizontal/Vertical Splits)
// ----------------------------------------------------------------------------

struct DockNode {
	uint32_t id = kAhidInvalidId;
	DockNodeKind kind = kDockLeafTabs;
	uint32_t firstChild = kAhidInvalidId;
	uint32_t secondChild = kAhidInvalidId;
	float splitRatio = 0.5f;
	uint32_t tabCount = 0u;
	uint32_t activeTabIndex = 0u;
	std::array<uint32_t, 8> tabIds{};
	UiRect2D resolvedRect{};
};

class ImmediateDockLayout {
	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	std::vector<DockNode> nodes_{};
	std::vector<uint32_t> leafIds_{};
	std::vector<uint32_t> traversalStack_{};

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		nodes_.clear();
		nodes_.reserve( cfg.dockMaxNodes );
		leafIds_.clear();
		leafIds_.reserve( cfg.dockMaxNodes );
		traversalStack_.clear();
		traversalStack_.reserve( cfg.dockMaxNodes );
	}

	void releaseMemory() noexcept {
		nodes_.clear();
		nodes_.shrink_to_fit();
		leafIds_.clear();
		leafIds_.shrink_to_fit();
		traversalStack_.clear();
		traversalStack_.shrink_to_fit();
	}

	void resetWithRootTab( uint32_t rootTabId ) noexcept {
		nodes_.clear();
		leafIds_.clear();
		if ( cfg_.dockMaxNodes == 0u ) {
			return;
		}
		DockNode root{};
		root.id = 0u;
		root.kind = kDockLeafTabs;
		root.tabCount = 1u;
		root.activeTabIndex = 0u;
		root.tabIds[0] = rootTabId;
		nodes_.push_back( root );
	}

	bool addTabToLeaf( uint32_t leafNodeId, uint32_t tabId, bool makeActive = true ) noexcept {
		if ( leafNodeId >= nodes_.size() ) {
			return false;
		}
		DockNode& leaf = nodes_[leafNodeId];
		if ( leaf.kind != kDockLeafTabs || leaf.tabCount >= leaf.tabIds.size() ) {
			return false;
		}
		leaf.tabIds[leaf.tabCount] = tabId;
		if ( makeActive ) {
			leaf.activeTabIndex = leaf.tabCount;
		}
		++leaf.tabCount;
		return true;
	}

	bool selectTab( uint32_t leafNodeId, uint32_t tabIndex ) noexcept {
		if ( leafNodeId >= nodes_.size() ) {
			return false;
		}
		DockNode& leaf = nodes_[leafNodeId];
		if ( leaf.kind != kDockLeafTabs || tabIndex >= leaf.tabCount ) {
			return false;
		}
		leaf.activeTabIndex = tabIndex;
		return true;
	}

	// Splits an existing leaf node into two child leaves; returns new second-child leaf id.
	[[nodiscard]] uint32_t splitLeaf( uint32_t leafNodeId, DockNodeKind splitKind, float ratio,
									  uint32_t newPaneTabId, uint32_t& outFirstChildId ) noexcept {
		outFirstChildId = kAhidInvalidId;
		if ( splitKind == kDockLeafTabs || leafNodeId >= nodes_.size() ) {
			return kAhidInvalidId;
		}
		if ( nodes_[leafNodeId].kind != kDockLeafTabs || nodes_.size() + 2u > cfg_.dockMaxNodes ) {
			return kAhidInvalidId;
		}
		const uint32_t firstId = static_cast<uint32_t>( nodes_.size() );
		const uint32_t secondId = firstId + 1u;

		DockNode firstLeaf = nodes_[leafNodeId];
		firstLeaf.id = firstId;

		DockNode secondLeaf{};
		secondLeaf.id = secondId;
		secondLeaf.kind = kDockLeafTabs;
		secondLeaf.tabCount = 1u;
		secondLeaf.activeTabIndex = 0u;
		secondLeaf.tabIds[0] = newPaneTabId;

		DockNode& parent = nodes_[leafNodeId];
		parent.kind = splitKind;
		parent.firstChild = firstId;
		parent.secondChild = secondId;
		parent.splitRatio = std::clamp( ahid_detail::sanitizeFinite( ratio, 0.5f ), 0.05f, 0.95f );
		parent.tabCount = 0u;
		parent.activeTabIndex = 0u;

		nodes_.push_back( firstLeaf );
		nodes_.push_back( secondLeaf );
		outFirstChildId = firstId;
		return secondId;
	}

	bool setSplitRatio( uint32_t splitNodeId, float ratio ) noexcept {
		if ( splitNodeId >= nodes_.size() || nodes_[splitNodeId].kind == kDockLeafTabs ) {
			return false;
		}
		nodes_[splitNodeId].splitRatio = std::clamp( ahid_detail::sanitizeFinite( ratio, 0.5f ), 0.05f, 0.95f );
		return true;
	}

	// Iteratively partitions `viewport` across all dock nodes with zero overlap and exact area sum.
	void resolveLayout( UiRect2D viewport ) noexcept {
		leafIds_.clear();
		traversalStack_.clear();
		if ( nodes_.empty() || traversalStack_.capacity() == 0u ) {
			return;
		}
		const UiRect2D cleanVp{
			ahid_detail::sanitizeFinite( viewport.x, 0.0f ),
			ahid_detail::sanitizeFinite( viewport.y, 0.0f ),
			std::max( 0.0f, ahid_detail::sanitizeFinite( viewport.width, 0.0f ) ),
			std::max( 0.0f, ahid_detail::sanitizeFinite( viewport.height, 0.0f ) ),
		};
		nodes_[0].resolvedRect = cleanVp;

		traversalStack_.push_back( 0u );
		const float minPane = std::max( 1.0f, cfg_.dockMinPaneSizePx );

		while ( !traversalStack_.empty() ) {
			const uint32_t id = traversalStack_.back();
			traversalStack_.pop_back();
			const DockNode& node = nodes_[id];
			if ( node.kind == kDockLeafTabs ) {
				if ( leafIds_.size() < leafIds_.capacity() ) {
					leafIds_.push_back( id );
				}
				continue;
			}
			const UiRect2D r = node.resolvedRect;
			const float ratio = std::clamp( node.splitRatio, 0.05f, 0.95f );
			UiRect2D aRect{};
			UiRect2D bRect{};
			if ( node.kind == kDockSplitHorizontal ) {
				float leftW = r.width * ratio;
				if ( r.width >= 2.0f * minPane ) {
					leftW = std::clamp( leftW, minPane, r.width - minPane );
				}
				aRect = UiRect2D{ r.x, r.y, leftW, r.height };
				bRect = UiRect2D{ r.x + leftW, r.y, r.width - leftW, r.height };
			} else {
				float topH = r.height * ratio;
				if ( r.height >= 2.0f * minPane ) {
					topH = std::clamp( topH, minPane, r.height - minPane );
				}
				aRect = UiRect2D{ r.x, r.y, r.width, topH };
				bRect = UiRect2D{ r.x, r.y + topH, r.width, r.height - topH };
			}
			if ( node.firstChild < nodes_.size() ) {
				nodes_[node.firstChild].resolvedRect = aRect;
				if ( traversalStack_.size() < traversalStack_.capacity() ) {
					traversalStack_.push_back( node.firstChild );
				}
			}
			if ( node.secondChild < nodes_.size() ) {
				nodes_[node.secondChild].resolvedRect = bRect;
				if ( traversalStack_.size() < traversalStack_.capacity() ) {
					traversalStack_.push_back( node.secondChild );
				}
			}
		}
	}

	[[nodiscard]] std::span<const uint32_t> leafNodeIds() const noexcept {
		return std::span<const uint32_t>( leafIds_.data(), leafIds_.size() );
	}
	[[nodiscard]] const DockNode& node( uint32_t id ) const noexcept { return nodes_[id]; }
	[[nodiscard]] size_t nodeCount() const noexcept { return nodes_.size(); }
};

// ----------------------------------------------------------------------------
// 4c. Immediate-Mode Property Inspector Widgets (Float / Vec3 / Color / Enum / Curve)
// ----------------------------------------------------------------------------

struct CurveKeyframe {
	float t = 0.0f;
	float value = 0.0f;
};

struct InspectorField {
	uint32_t fieldId = kAhidInvalidId;
	InspectorFieldKind kind = kFieldFloat;
	FixedText<40> label{};
	UiRect2D rowRectPx{};
	float minVal = 0.0f;
	float maxVal = 1.0f;
	float floatValue = 0.0f;
	UiVec3 vec3Value{};
	UiRgba colorValue{ 1.0f, 1.0f, 1.0f, 1.0f };
	uint32_t enumIndex = 0u;
	uint32_t enumCount = 0u;
	std::array<FixedText<24>, 8> enumLabels{};
	uint32_t curveKeyCount = 0u;
	std::array<CurveKeyframe, 8> curveKeys{};
	bool modifiedThisFrame = false;
};

class ImmediatePropertyInspector {
	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	std::vector<InspectorField> fields_{};
	UiRect2D panelRect_{};
	float cursorY_ = 0.0f;
	float rowHeightPx_ = 26.0f;

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		fields_.clear();
		fields_.reserve( cfg.inspectorMaxFields );
	}

	void releaseMemory() noexcept {
		fields_.clear();
		fields_.shrink_to_fit();
	}

	void beginFrame( UiRect2D panelRect, float rowHeightPx = 26.0f ) noexcept {
		fields_.clear();
		panelRect_ = panelRect;
		cursorY_ = ahid_detail::sanitizeFinite( panelRect.y, 0.0f );
		rowHeightPx_ = std::max( 8.0f, ahid_detail::sanitizeFinite( rowHeightPx, 26.0f ) );
	}

	uint32_t addFloatField( uint32_t fieldId, std::string_view label, float& value, float minVal, float maxVal,
							float dragDelta = 0.0f ) noexcept {
		if ( fields_.size() >= cfg_.inspectorMaxFields ) {
			return kAhidInvalidId;
		}
		const float lo = ahid_detail::sanitizeFinite( minVal, 0.0f );
		const float hi = std::max( lo, ahid_detail::sanitizeFinite( maxVal, lo ) );
		const float prev = value;
		value = std::clamp( ahid_detail::sanitizeFinite( value + dragDelta, lo ), lo, hi );

		InspectorField f{};
		f.fieldId = fieldId;
		f.kind = kFieldFloat;
		f.label.assign( label );
		f.rowRectPx = UiRect2D{ panelRect_.x, cursorY_, panelRect_.width, rowHeightPx_ };
		f.minVal = lo;
		f.maxVal = hi;
		f.floatValue = value;
		f.modifiedThisFrame = ( std::fabs( value - prev ) > 1e-7f );
		cursorY_ += rowHeightPx_;
		fields_.push_back( f );
		return static_cast<uint32_t>( fields_.size() - 1u );
	}

	uint32_t addVec3Field( uint32_t fieldId, std::string_view label, UiVec3& value, float minVal, float maxVal,
						   UiVec3 delta = UiVec3{} ) noexcept {
		if ( fields_.size() >= cfg_.inspectorMaxFields ) {
			return kAhidInvalidId;
		}
		const float lo = ahid_detail::sanitizeFinite( minVal, -1e6f );
		const float hi = std::max( lo, ahid_detail::sanitizeFinite( maxVal, 1e6f ) );
		const UiVec3 prev = value;
		value.x = std::clamp( ahid_detail::sanitizeFinite( value.x + delta.x, lo ), lo, hi );
		value.y = std::clamp( ahid_detail::sanitizeFinite( value.y + delta.y, lo ), lo, hi );
		value.z = std::clamp( ahid_detail::sanitizeFinite( value.z + delta.z, lo ), lo, hi );

		InspectorField f{};
		f.fieldId = fieldId;
		f.kind = kFieldVec3;
		f.label.assign( label );
		f.rowRectPx = UiRect2D{ panelRect_.x, cursorY_, panelRect_.width, rowHeightPx_ };
		f.minVal = lo;
		f.maxVal = hi;
		f.vec3Value = value;
		f.modifiedThisFrame = ( std::fabs( value.x - prev.x ) > 1e-7f ) ||
							  ( std::fabs( value.y - prev.y ) > 1e-7f ) ||
							  ( std::fabs( value.z - prev.z ) > 1e-7f );
		cursorY_ += rowHeightPx_;
		fields_.push_back( f );
		return static_cast<uint32_t>( fields_.size() - 1u );
	}

	uint32_t addColorField( uint32_t fieldId, std::string_view label, UiRgba& color ) noexcept {
		if ( fields_.size() >= cfg_.inspectorMaxFields ) {
			return kAhidInvalidId;
		}
		color.r = ahid_detail::clamp01( color.r );
		color.g = ahid_detail::clamp01( color.g );
		color.b = ahid_detail::clamp01( color.b );
		color.a = ahid_detail::clamp01( color.a );

		InspectorField f{};
		f.fieldId = fieldId;
		f.kind = kFieldColorRgba;
		f.label.assign( label );
		f.rowRectPx = UiRect2D{ panelRect_.x, cursorY_, panelRect_.width, rowHeightPx_ };
		f.colorValue = color;
		cursorY_ += rowHeightPx_;
		fields_.push_back( f );
		return static_cast<uint32_t>( fields_.size() - 1u );
	}

	uint32_t addEnumField( uint32_t fieldId, std::string_view label, uint32_t& selectedIndex,
						   std::span<const std::string_view> optionLabels, int32_t cycleDelta = 0 ) noexcept {
		if ( fields_.size() >= cfg_.inspectorMaxFields || optionLabels.empty() ) {
			return kAhidInvalidId;
		}
		const uint32_t count = static_cast<uint32_t>( std::min<size_t>( optionLabels.size(), 8u ) );
		const uint32_t prev = selectedIndex;
		int64_t next = static_cast<int64_t>( selectedIndex % count ) + static_cast<int64_t>( cycleDelta );
		next %= static_cast<int64_t>( count );
		if ( next < 0 ) {
			next += static_cast<int64_t>( count );
		}
		selectedIndex = static_cast<uint32_t>( next );

		InspectorField f{};
		f.fieldId = fieldId;
		f.kind = kFieldEnum;
		f.label.assign( label );
		f.rowRectPx = UiRect2D{ panelRect_.x, cursorY_, panelRect_.width, rowHeightPx_ };
		f.enumCount = count;
		f.enumIndex = selectedIndex;
		for ( uint32_t i = 0u; i < count; ++i ) {
			f.enumLabels[i].assign( optionLabels[i] );
		}
		f.modifiedThisFrame = ( selectedIndex != prev );
		cursorY_ += rowHeightPx_;
		fields_.push_back( f );
		return static_cast<uint32_t>( fields_.size() - 1u );
	}

	uint32_t addCurveField( uint32_t fieldId, std::string_view label,
							std::span<const CurveKeyframe> keys ) noexcept {
		if ( fields_.size() >= cfg_.inspectorMaxFields ) {
			return kAhidInvalidId;
		}
		InspectorField f{};
		f.fieldId = fieldId;
		f.kind = kFieldCurve;
		f.label.assign( label );
		f.rowRectPx = UiRect2D{ panelRect_.x, cursorY_, panelRect_.width, rowHeightPx_ * 2.5f };
		const uint32_t n = static_cast<uint32_t>( std::min<size_t>( keys.size(), 8u ) );
		f.curveKeyCount = n;
		for ( uint32_t i = 0u; i < n; ++i ) {
			f.curveKeys[i] =
				CurveKeyframe{ ahid_detail::clamp01( keys[i].t ), ahid_detail::clamp01( keys[i].value ) };
		}
		for ( uint32_t i = 1u; i < n; ++i ) {
			const CurveKeyframe k = f.curveKeys[i];
			uint32_t j = i;
			while ( j > 0u && f.curveKeys[j - 1u].t > k.t ) {
				f.curveKeys[j] = f.curveKeys[j - 1u];
				--j;
			}
			f.curveKeys[j] = k;
		}
		cursorY_ += f.rowRectPx.height;
		fields_.push_back( f );
		return static_cast<uint32_t>( fields_.size() - 1u );
	}

	[[nodiscard]] float evaluateCurveField( uint32_t fieldIndex, float t01 ) const noexcept {
		if ( fieldIndex >= fields_.size() ) {
			return 0.0f;
		}
		const InspectorField& f = fields_[fieldIndex];
		if ( f.kind != kFieldCurve || f.curveKeyCount == 0u ) {
			return 0.0f;
		}
		const float t = ahid_detail::clamp01( t01 );
		if ( t <= f.curveKeys[0].t || f.curveKeyCount == 1u ) {
			return f.curveKeys[0].value;
		}
		if ( t >= f.curveKeys[f.curveKeyCount - 1u].t ) {
			return f.curveKeys[f.curveKeyCount - 1u].value;
		}
		for ( uint32_t i = 0u; i + 1u < f.curveKeyCount; ++i ) {
			const CurveKeyframe a = f.curveKeys[i];
			const CurveKeyframe b = f.curveKeys[i + 1u];
			if ( t >= a.t && t <= b.t ) {
				const float span = b.t - a.t;
				if ( span <= 1e-6f ) {
					return b.value;
				}
				const float u = ( t - a.t ) / span;
				return a.value + ( b.value - a.value ) * u;
			}
		}
		return f.curveKeys[f.curveKeyCount - 1u].value;
	}

	[[nodiscard]] uint32_t hitTestField( float px, float py ) const noexcept {
		for ( const InspectorField& f : fields_ ) {
			if ( ahid_detail::rectContains( f.rowRectPx, px, py ) ) {
				return f.fieldId;
			}
		}
		return kAhidInvalidId;
	}

	[[nodiscard]] std::span<const InspectorField> fields() const noexcept {
		return std::span<const InspectorField>( fields_.data(), fields_.size() );
	}
};

// ----------------------------------------------------------------------------
// 4d. Interactive Pan/Zoom Node-Graph Canvas Hit-Testing
// ----------------------------------------------------------------------------

struct NodeGraphCanvasNode {
	uint32_t nodeId = kAhidInvalidId;
	UiVec2 canvasPos{};
	UiVec2 canvasSize{ 160.0f, 80.0f };
	uint32_t inputPinCount = 1u;
	uint32_t outputPinCount = 1u;
	int32_t zOrder = 0;
	bool selected = false;
	FixedText<48> title{};
};

struct NodeGraphCanvasEdge {
	uint32_t edgeId = kAhidInvalidId;
	uint32_t fromNodeId = kAhidInvalidId;
	uint32_t fromOutputPin = 0u;
	uint32_t toNodeId = kAhidInvalidId;
	uint32_t toInputPin = 0u;
};

struct NodeGraphHitResult {
	NodeGraphHitKind kind = kGraphHitNone;
	uint32_t id = kAhidInvalidId; // nodeId or edgeId
	uint32_t pinIndex = 0u;
	float edgeParamT = 0.0f;
	float screenDistancePx = 0.0f;
};

class ImmediateNodeGraphCanvas {
	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	std::vector<NodeGraphCanvasNode> nodes_{};
	std::vector<NodeGraphCanvasEdge> edges_{};
	UiRect2D viewport_{ 0.0f, 0.0f, 1280.0f, 720.0f };
	UiVec2 panCanvas_{ 0.0f, 0.0f };
	float zoom_ = 1.0f;

	[[nodiscard]] const NodeGraphCanvasNode* findNodeById( uint32_t nodeId ) const noexcept {
		for ( const NodeGraphCanvasNode& n : nodes_ ) {
			if ( n.nodeId == nodeId ) {
				return &n;
			}
		}
		return nullptr;
	}

	[[nodiscard]] static UiVec2 evalCubicBezier( UiVec2 p0, UiVec2 p1, UiVec2 p2, UiVec2 p3,
												 float t ) noexcept {
		const float u = 1.0f - t;
		const float tt = t * t;
		const float uu = u * u;
		const float uuu = uu * u;
		const float ttt = tt * t;
		return UiVec2{
			uuu * p0.x + 3.0f * uu * t * p1.x + 3.0f * u * tt * p2.x + ttt * p3.x,
			uuu * p0.y + 3.0f * uu * t * p1.y + 3.0f * u * tt * p2.y + ttt * p3.y,
		};
	}

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		nodes_.clear();
		nodes_.reserve( cfg.nodeGraphMaxNodes );
		edges_.clear();
		edges_.reserve( cfg.nodeGraphMaxEdges );
		panCanvas_ = UiVec2{ 0.0f, 0.0f };
		zoom_ = std::clamp( 1.0f, cfg.nodeGraphMinZoom, cfg.nodeGraphMaxZoom );
	}

	void releaseMemory() noexcept {
		nodes_.clear();
		nodes_.shrink_to_fit();
		edges_.clear();
		edges_.shrink_to_fit();
	}

	void clear() noexcept {
		nodes_.clear();
		edges_.clear();
	}

	void setViewport( UiRect2D viewport ) noexcept {
		viewport_ = UiRect2D{
			ahid_detail::sanitizeFinite( viewport.x, 0.0f ),
			ahid_detail::sanitizeFinite( viewport.y, 0.0f ),
			std::max( 1.0f, ahid_detail::sanitizeFinite( viewport.width, 1.0f ) ),
			std::max( 1.0f, ahid_detail::sanitizeFinite( viewport.height, 1.0f ) ),
		};
	}

	void setCamera( UiVec2 panCanvas, float zoom ) noexcept {
		panCanvas_ = UiVec2{ ahid_detail::sanitizeFinite( panCanvas.x, 0.0f ),
							 ahid_detail::sanitizeFinite( panCanvas.y, 0.0f ) };
		zoom_ = std::clamp( ahid_detail::sanitizeFinite( zoom, 1.0f ), cfg_.nodeGraphMinZoom,
							cfg_.nodeGraphMaxZoom );
	}

	void panByScreenDelta( UiVec2 screenDelta ) noexcept {
		const float invZ = 1.0f / std::max( 1e-4f, zoom_ );
		panCanvas_.x += ahid_detail::sanitizeFinite( screenDelta.x, 0.0f ) * invZ;
		panCanvas_.y += ahid_detail::sanitizeFinite( screenDelta.y, 0.0f ) * invZ;
	}

	// Zooms around a screen pivot so the canvas point under the pointer remains stationary.
	void zoomAtScreenPoint( UiVec2 screenPoint, float zoomMultiplier ) noexcept {
		const UiVec2 anchorBefore = screenToCanvas( screenPoint );
		const float mul = std::max( 1e-3f, ahid_detail::sanitizeFinite( zoomMultiplier, 1.0f ) );
		zoom_ = std::clamp( zoom_ * mul, cfg_.nodeGraphMinZoom, cfg_.nodeGraphMaxZoom );
		panCanvas_.x =
			( ahid_detail::sanitizeFinite( screenPoint.x, 0.0f ) - viewport_.x ) / zoom_ - anchorBefore.x;
		panCanvas_.y =
			( ahid_detail::sanitizeFinite( screenPoint.y, 0.0f ) - viewport_.y ) / zoom_ - anchorBefore.y;
	}

	[[nodiscard]] UiVec2 canvasToScreen( UiVec2 canvasPt ) const noexcept {
		return UiVec2{
			viewport_.x + ( ahid_detail::sanitizeFinite( canvasPt.x, 0.0f ) + panCanvas_.x ) * zoom_,
			viewport_.y + ( ahid_detail::sanitizeFinite( canvasPt.y, 0.0f ) + panCanvas_.y ) * zoom_,
		};
	}

	[[nodiscard]] UiVec2 screenToCanvas( UiVec2 screenPt ) const noexcept {
		const float invZ = 1.0f / std::max( 1e-4f, zoom_ );
		return UiVec2{
			( ahid_detail::sanitizeFinite( screenPt.x, 0.0f ) - viewport_.x ) * invZ - panCanvas_.x,
			( ahid_detail::sanitizeFinite( screenPt.y, 0.0f ) - viewport_.y ) * invZ - panCanvas_.y,
		};
	}

	bool addNode( const NodeGraphCanvasNode& node ) noexcept {
		if ( nodes_.size() >= cfg_.nodeGraphMaxNodes ) {
			return false;
		}
		nodes_.push_back( node );
		return true;
	}

	bool addEdge( const NodeGraphCanvasEdge& edge ) noexcept {
		if ( edges_.size() >= cfg_.nodeGraphMaxEdges ) {
			return false;
		}
		edges_.push_back( edge );
		return true;
	}

	[[nodiscard]] static UiVec2 pinCanvasPosition( const NodeGraphCanvasNode& node, bool isOutput,
												   uint32_t pinIndex ) noexcept {
		const uint32_t count = std::max<uint32_t>( 1u, isOutput ? node.outputPinCount : node.inputPinCount );
		const uint32_t idx = std::min<uint32_t>( pinIndex, count - 1u );
		const float frac = ( static_cast<float>( idx ) + 1.0f ) / ( static_cast<float>( count ) + 1.0f );
		const float x = isOutput ? ( node.canvasPos.x + node.canvasSize.x ) : node.canvasPos.x;
		const float y = node.canvasPos.y + node.canvasSize.y * frac;
		return UiVec2{ x, y };
	}

	[[nodiscard]] NodeGraphHitResult hitTestScreen( UiVec2 screenPt ) const noexcept {
		NodeGraphHitResult best{};
		const UiVec2 sp{ ahid_detail::sanitizeFinite( screenPt.x, 0.0f ),
						 ahid_detail::sanitizeFinite( screenPt.y, 0.0f ) };
		const float pinRadius = std::max( 1.0f, cfg_.nodeGraphPinHitRadiusPx );

		// 1. Pins take highest priority (highest zOrder breaks ties).
		int32_t bestPinZ = std::numeric_limits<int32_t>::min();
		float bestPinDist = pinRadius + 1.0f;
		for ( const NodeGraphCanvasNode& n : nodes_ ) {
			for ( uint32_t i = 0u; i < n.inputPinCount; ++i ) {
				const UiVec2 ps = canvasToScreen( pinCanvasPosition( n, false, i ) );
				const float dx = sp.x - ps.x;
				const float dy = sp.y - ps.y;
				const float d = std::sqrt( dx * dx + dy * dy );
				if ( d <= pinRadius &&
					 ( n.zOrder > bestPinZ || ( n.zOrder == bestPinZ && d < bestPinDist ) ) ) {
					bestPinZ = n.zOrder;
					bestPinDist = d;
					best = NodeGraphHitResult{ kGraphHitInputPin, n.nodeId, i, 0.0f, d };
				}
			}
			for ( uint32_t i = 0u; i < n.outputPinCount; ++i ) {
				const UiVec2 ps = canvasToScreen( pinCanvasPosition( n, true, i ) );
				const float dx = sp.x - ps.x;
				const float dy = sp.y - ps.y;
				const float d = std::sqrt( dx * dx + dy * dy );
				if ( d <= pinRadius &&
					 ( n.zOrder > bestPinZ || ( n.zOrder == bestPinZ && d < bestPinDist ) ) ) {
					bestPinZ = n.zOrder;
					bestPinDist = d;
					best = NodeGraphHitResult{ kGraphHitOutputPin, n.nodeId, i, 0.0f, d };
				}
			}
		}
		if ( best.kind != kGraphHitNone ) {
			return best;
		}

		// 2. Node bodies (highest zOrder wins).
		const UiVec2 cp = screenToCanvas( sp );
		int32_t bestBodyZ = std::numeric_limits<int32_t>::min();
		for ( const NodeGraphCanvasNode& n : nodes_ ) {
			const UiRect2D rect{ n.canvasPos.x, n.canvasPos.y, n.canvasSize.x, n.canvasSize.y };
			if ( ahid_detail::rectContains( rect, cp.x, cp.y ) && n.zOrder >= bestBodyZ ) {
				bestBodyZ = n.zOrder;
				best = NodeGraphHitResult{ kGraphHitNodeBody, n.nodeId, 0u, 0.0f, 0.0f };
			}
		}
		if ( best.kind != kGraphHitNone ) {
			return best;
		}

		// 3. Cubic Bezier edges sampled into 16 screen-space segments.
		const float edgeThreshold = std::max( 1.0f, cfg_.nodeGraphEdgeHitThresholdPx );
		float bestEdgeDist = edgeThreshold + 1.0f;
		constexpr uint32_t kSegments = 16u;
		for ( const NodeGraphCanvasEdge& e : edges_ ) {
			const NodeGraphCanvasNode* src = findNodeById( e.fromNodeId );
			const NodeGraphCanvasNode* dst = findNodeById( e.toNodeId );
			if ( !src || !dst ) {
				continue;
			}
			const UiVec2 p0 = canvasToScreen( pinCanvasPosition( *src, true, e.fromOutputPin ) );
			const UiVec2 p3 = canvasToScreen( pinCanvasPosition( *dst, false, e.toInputPin ) );
			const float tangent = std::max( 24.0f * zoom_, 0.45f * std::fabs( p3.x - p0.x ) );
			const UiVec2 p1{ p0.x + tangent, p0.y };
			const UiVec2 p2{ p3.x - tangent, p3.y };

			UiVec2 prev = p0;
			for ( uint32_t s = 1u; s <= kSegments; ++s ) {
				const float t1 = static_cast<float>( s ) / static_cast<float>( kSegments );
				const UiVec2 cur = evalCubicBezier( p0, p1, p2, p3, t1 );
				float segT = 0.0f;
				const float d = ahid_detail::pointToSegmentDistance2D( sp, prev, cur, segT );
				if ( d <= edgeThreshold && d < bestEdgeDist ) {
					bestEdgeDist = d;
					const float t0 = static_cast<float>( s - 1u ) / static_cast<float>( kSegments );
					best = NodeGraphHitResult{ kGraphHitEdge, e.edgeId, 0u, t0 + segT * ( t1 - t0 ), d };
				}
				prev = cur;
			}
		}
		return best;
	}

	[[nodiscard]] UiVec2 panCanvas() const noexcept { return panCanvas_; }
	[[nodiscard]] float zoom() const noexcept { return zoom_; }
	[[nodiscard]] size_t nodeCount() const noexcept { return nodes_.size(); }
	[[nodiscard]] size_t edgeCount() const noexcept { return edges_.size(); }
};

// ----------------------------------------------------------------------------
// 5. Unified Opt-In Zero-Cost Frontier Controller
// ----------------------------------------------------------------------------

class AccessibilityHapticsInputAndDiegeticUiEngine {
	AccessibilityHapticsInputAndDiegeticUiConfig cfg_{};
	bool enabled_ = false;
	AccessibilitySuite accessibility_{};
	HapticsAndTriggerSynth haptics_{};
	MultiModalInputEngine input_{};
	DiegeticUiWorld diegetic_{};
	ImmediateDockLayout dock_{};
	ImmediatePropertyInspector inspector_{};
	ImmediateNodeGraphCanvas nodeGraph_{};

public:
	void configure( const AccessibilityHapticsInputAndDiegeticUiConfig& cfg ) {
		cfg_ = cfg;
		enabled_ = cfg.enabled;
		if ( !enabled_ ) {
			accessibility_.releaseMemory();
			haptics_.releaseMemory();
			input_.releaseMemory();
			diegetic_.releaseMemory();
			dock_.releaseMemory();
			inspector_.releaseMemory();
			nodeGraph_.releaseMemory();
			return;
		}
		accessibility_.configure( cfg );
		haptics_.configure( cfg );
		input_.configure( cfg );
		diegetic_.configure( cfg );
		dock_.configure( cfg );
		inspector_.configure( cfg );
		nodeGraph_.configure( cfg );
	}

	void tick( float dtSec, double nowSec ) noexcept {
		if ( !enabled_ ) {
			return;
		}
		(void)nowSec;
		accessibility_.captionsAndRadar().tick( dtSec );
		input_.resolveFrame( accessibility_ );
	}

	[[nodiscard]] bool isEnabled() const noexcept { return enabled_; }
	[[nodiscard]] const AccessibilityHapticsInputAndDiegeticUiConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] AccessibilitySuite& accessibility() noexcept { return accessibility_; }
	[[nodiscard]] const AccessibilitySuite& accessibility() const noexcept { return accessibility_; }
	[[nodiscard]] HapticsAndTriggerSynth& haptics() noexcept { return haptics_; }
	[[nodiscard]] const HapticsAndTriggerSynth& haptics() const noexcept { return haptics_; }
	[[nodiscard]] MultiModalInputEngine& input() noexcept { return input_; }
	[[nodiscard]] const MultiModalInputEngine& input() const noexcept { return input_; }
	[[nodiscard]] DiegeticUiWorld& diegetic() noexcept { return diegetic_; }
	[[nodiscard]] const DiegeticUiWorld& diegetic() const noexcept { return diegetic_; }
	[[nodiscard]] ImmediateDockLayout& dock() noexcept { return dock_; }
	[[nodiscard]] const ImmediateDockLayout& dock() const noexcept { return dock_; }
	[[nodiscard]] ImmediatePropertyInspector& inspector() noexcept { return inspector_; }
	[[nodiscard]] const ImmediatePropertyInspector& inspector() const noexcept { return inspector_; }
	[[nodiscard]] ImmediateNodeGraphCanvas& nodeGraph() noexcept { return nodeGraph_; }
	[[nodiscard]] const ImmediateNodeGraphCanvas& nodeGraph() const noexcept { return nodeGraph_; }
};

} // namespace engine::ui::frontier
