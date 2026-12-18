#pragma once

// ============================================================================
// OrraMetal Engine-Generic Platform Player Input Hub & Hardware Controller Stack
//
// Unified production input stack covering:
//   - Mouse + Keyboard (full ANSI USB HID keycodes, raw mouse delta, wheel)
//   - Apple Trackpad + Keyboard (two-finger orbit, pinch zoom, rotate, Force Touch,
//     palm rejection & momentum-coast filtering)
//   - Valve Steam Controller & Steam Deck (dual capacitive touchpads, 6-axis IMU,
//     L4/L5/R4/R5 back paddles)
//   - Microsoft Xbox (One / Series X|S / Elite paddles + impulse triggers)
//   - Sony PlayStation (DualSense / DualSense Edge / DualShock 4 touchpad,
//     6-axis IMU, adaptive trigger resistance & HD haptics)
//   - Nintendo Switch Pro (6-axis IMU, physical-to-Nintendo glyph mapping)
//   - Generic MFi / HID Gamepads
//
// Architecture invariants:
//   - Strictly engine-generic: zero game-layer dependencies or references.
//   - 100% lock-free SPSC atomic ring buffer (alignas(64) head/tail, zero mutexes).
//   - Zero steady-state heap allocations on pushEvent() / pump() / update() /
//     pollAndBuildIntent().
//   - Every tunable mirrored 1:1 in `Engine/Config/Input/platform_input_hub_config.json`.
//   - Pure C++20 header; native macOS AppKit + GameController + CoreHaptics
//     `PlatformInputHost` guarded cleanly inside `#ifdef __OBJC__`.
// ============================================================================

#include "Engine/Core/Config.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Character/CharacterTypes.hpp"
#include "Engine/Input/InputActionSystem.hpp"
#include "Engine/Input/Frontier/AdaptiveHapticsAndSubframeInput.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef __OBJC__
#import <AppKit/AppKit.h>
#import <GameController/GameController.h>
#if __has_include( <CoreHaptics/CoreHaptics.h> )
#import <CoreHaptics/CoreHaptics.h>
#define ORRA_PLATFORM_INPUT_HAS_COREHAPTICS 1
#else
#define ORRA_PLATFORM_INPUT_HAS_COREHAPTICS 0
#endif
#endif

namespace engine::input {

using engine::core::V2;
using engine::core::V3;

inline constexpr size_t kPlayerActionCount = static_cast<size_t>( engine::character::PlayerAction::Count );
inline constexpr uint8_t kUnboundMouseButton = 0xFFu;
inline constexpr uint32_t kInvalidGamepadSlot = UINT32_MAX;
inline constexpr uint32_t kStandardGamepadButtonsMask = 0x3FFFu;

// ============================================================================
// Canonical USB HID Usage Page 0x07 Key Indices (matching `KeyCode` 1:1)
// ============================================================================

namespace hid_key {

inline constexpr uint8_t kNone = 0u;
inline constexpr uint8_t kA = 4u;
inline constexpr uint8_t kB = 5u;
inline constexpr uint8_t kC = 6u;
inline constexpr uint8_t kD = 7u;
inline constexpr uint8_t kE = 8u;
inline constexpr uint8_t kF = 9u;
inline constexpr uint8_t kG = 10u;
inline constexpr uint8_t kH = 11u;
inline constexpr uint8_t kI = 12u;
inline constexpr uint8_t kJ = 13u;
inline constexpr uint8_t kK = 14u;
inline constexpr uint8_t kL = 15u;
inline constexpr uint8_t kM = 16u;
inline constexpr uint8_t kN = 17u;
inline constexpr uint8_t kO = 18u;
inline constexpr uint8_t kP = 19u;
inline constexpr uint8_t kQ = 20u;
inline constexpr uint8_t kR = 21u;
inline constexpr uint8_t kS = 22u;
inline constexpr uint8_t kT = 23u;
inline constexpr uint8_t kU = 24u;
inline constexpr uint8_t kV = 25u;
inline constexpr uint8_t kW = 26u;
inline constexpr uint8_t kX = 27u;
inline constexpr uint8_t kY = 28u;
inline constexpr uint8_t kZ = 29u;
inline constexpr uint8_t kDigit1 = 30u;
inline constexpr uint8_t kDigit2 = 31u;
inline constexpr uint8_t kDigit3 = 32u;
inline constexpr uint8_t kDigit4 = 33u;
inline constexpr uint8_t kDigit5 = 34u;
inline constexpr uint8_t kDigit6 = 35u;
inline constexpr uint8_t kDigit7 = 36u;
inline constexpr uint8_t kDigit8 = 37u;
inline constexpr uint8_t kDigit9 = 38u;
inline constexpr uint8_t kDigit0 = 39u;
inline constexpr uint8_t kEnter = 40u;
inline constexpr uint8_t kEscape = 41u;
inline constexpr uint8_t kBackspace = 42u;
inline constexpr uint8_t kTab = 43u;
inline constexpr uint8_t kSpace = 44u;
inline constexpr uint8_t kMinus = 45u;
inline constexpr uint8_t kEqual = 46u;
inline constexpr uint8_t kLeftBracket = 47u;
inline constexpr uint8_t kRightBracket = 48u;
inline constexpr uint8_t kBackslash = 49u;
inline constexpr uint8_t kSemicolon = 51u;
inline constexpr uint8_t kApostrophe = 52u;
inline constexpr uint8_t kGrave = 53u;
inline constexpr uint8_t kComma = 54u;
inline constexpr uint8_t kPeriod = 55u;
inline constexpr uint8_t kSlash = 56u;
inline constexpr uint8_t kCapsLock = 57u;
inline constexpr uint8_t kF1 = 58u;
inline constexpr uint8_t kF2 = 59u;
inline constexpr uint8_t kF3 = 60u;
inline constexpr uint8_t kF4 = 61u;
inline constexpr uint8_t kF5 = 62u;
inline constexpr uint8_t kF6 = 63u;
inline constexpr uint8_t kF7 = 64u;
inline constexpr uint8_t kF8 = 65u;
inline constexpr uint8_t kF9 = 66u;
inline constexpr uint8_t kF10 = 67u;
inline constexpr uint8_t kF11 = 68u;
inline constexpr uint8_t kF12 = 69u;
inline constexpr uint8_t kHome = 74u;
inline constexpr uint8_t kPageUp = 75u;
inline constexpr uint8_t kForwardDelete = 76u;
inline constexpr uint8_t kEnd = 77u;
inline constexpr uint8_t kPageDown = 78u;
inline constexpr uint8_t kRight = 79u;
inline constexpr uint8_t kLeft = 80u;
inline constexpr uint8_t kDown = 81u;
inline constexpr uint8_t kUp = 82u;
inline constexpr uint8_t kKeypadDivide = 84u;
inline constexpr uint8_t kKeypadMultiply = 85u;
inline constexpr uint8_t kKeypadMinus = 86u;
inline constexpr uint8_t kKeypadPlus = 87u;
inline constexpr uint8_t kKeypadEnter = 88u;
inline constexpr uint8_t kKeypad1 = 89u;
inline constexpr uint8_t kKeypad2 = 90u;
inline constexpr uint8_t kKeypad3 = 91u;
inline constexpr uint8_t kKeypad4 = 92u;
inline constexpr uint8_t kKeypad5 = 93u;
inline constexpr uint8_t kKeypad6 = 94u;
inline constexpr uint8_t kKeypad7 = 95u;
inline constexpr uint8_t kKeypad8 = 96u;
inline constexpr uint8_t kKeypad9 = 97u;
inline constexpr uint8_t kKeypad0 = 98u;
inline constexpr uint8_t kKeypadDecimal = 99u;
inline constexpr uint8_t kLeftCtrl = 224u;
inline constexpr uint8_t kLeftShift = 225u;
inline constexpr uint8_t kLeftAlt = 226u;
inline constexpr uint8_t kLeftGui = 227u;
inline constexpr uint8_t kRightCtrl = 228u;
inline constexpr uint8_t kRightShift = 229u;
inline constexpr uint8_t kRightAlt = 230u;
inline constexpr uint8_t kRightGui = 231u;

} // namespace hid_key

// ============================================================================
// Internal Helpers (`platform_input_detail` avoids `detail` ambiguity)
// ============================================================================

namespace platform_input_detail {

[[nodiscard]] inline float clamp01( float x ) noexcept {
	if ( !std::isfinite( x ) ) {
		return 0.0f;
	}
	return std::clamp( x, 0.0f, 1.0f );
}

[[nodiscard]] inline float finiteOrZero( float x ) noexcept {
	return std::isfinite( x ) ? x : 0.0f;
}

[[nodiscard]] inline V2 finiteV2( V2 v ) noexcept {
	return V2{ finiteOrZero( v.x ), finiteOrZero( v.y ) };
}

[[nodiscard]] inline V3 finiteV3( V3 v ) noexcept {
	return V3{ finiteOrZero( v.x ), finiteOrZero( v.y ), finiteOrZero( v.z ) };
}

[[nodiscard]] inline bool containsAsciiCaseInsensitive( std::string_view haystack,
														std::string_view needle ) noexcept {
	if ( needle.empty() || needle.size() > haystack.size() ) {
		return false;
	}
	for ( size_t i = 0u; i + needle.size() <= haystack.size(); ++i ) {
		bool matched = true;
		for ( size_t j = 0u; j < needle.size(); ++j ) {
			const unsigned char a = static_cast<unsigned char>( haystack[i + j] );
			const unsigned char b = static_cast<unsigned char>( needle[j] );
			const unsigned char la =
				( a >= 'A' && a <= 'Z' ) ? static_cast<unsigned char>( a + ( 'a' - 'A' ) ) : a;
			const unsigned char lb =
				( b >= 'A' && b <= 'Z' ) ? static_cast<unsigned char>( b + ( 'a' - 'A' ) ) : b;
			if ( la != lb ) {
				matched = false;
				break;
			}
		}
		if ( matched ) {
			return true;
		}
	}
	return false;
}

[[nodiscard]] inline uint32_t nextPowerOfTwoAtLeast( uint32_t v, uint32_t minPow2 ) noexcept {
	uint32_t p = ( minPow2 > 1u ) ? minPow2 : 2u;
	while ( p < v && p < ( 1u << 30u ) ) {
		p <<= 1u;
	}
	return p;
}

template <size_t N> inline void copyFixedString( std::array<char, N>& dst, std::string_view src ) noexcept {
	dst.fill( '\0' );
	if constexpr ( N > 1u ) {
		const size_t n = std::min<size_t>( src.size(), N - 1u );
		if ( n > 0u ) {
			std::memcpy( dst.data(), src.data(), n );
		}
		dst[n] = '\0';
	}
}

template <size_t N> [[nodiscard]] inline std::string_view viewFixedString( const std::array<char, N>& src ) noexcept {
	size_t len = 0u;
	while ( len < N && src[len] != '\0' ) {
		++len;
	}
	return std::string_view( src.data(), len );
}

[[nodiscard]] inline bool bitDown256( const std::array<uint64_t, 4>& bits, uint8_t code ) noexcept {
	return ( ( bits[code >> 6u] >> ( code & 63u ) ) & 1ull ) != 0ull;
}

inline void setBit256( std::array<uint64_t, 4>& bits, uint8_t code, bool down ) noexcept {
	const uint64_t mask = uint64_t( 1ull ) << ( code & 63u );
	if ( down ) {
		bits[code >> 6u] |= mask;
	} else {
		bits[code >> 6u] &= ~mask;
	}
}

} // namespace platform_input_detail

// ============================================================================
// 1. Strict Mirrored Configuration (`platform_input_hub_config.json`)
// ============================================================================

struct PlatformInputHubConfig {
	uint32_t eventRingCapacity = 1024u;
	uint32_t maxSimultaneousGamepads = 4u;

	float mouseLookSensitivityRadPerPx = 0.0045f;
	bool mouseInvertY = false;
	float mouseWheelZoomScale = 0.08f;

	float trackpadLookSensitivityRadPerPx = 0.0055f;
	bool trackpadInvertY = false;
	float trackpadPinchZoomScale = 1.2f;
	float trackpadPalmRejectionMs = 180.0f;
	bool trackpadFilterMomentumCoast = true;
	bool trackpadTwoFingerOrbitEnabled = true;

	float gamepadLookRateRadPerSec = 2.85f;
	bool gamepadInvertY = false;
	float gamepadSprintStickThreshold = 0.88f;

	float steamTouchpadLookSensitivityRad = 3.2f;
	float steamTouchpadClickThreshold = 0.55f;

	bool gyroAimEnabled = false;
	float gyroAimSensitivity = 1.15f;
	float gyroDeadzoneRadPerSec = 0.025f;

	float actionBufferWindowSec = 0.16f;
	float doubleTapWindowSec = 0.26f;
	float holdThresholdSec = 0.28f;

	float deviceSwitchStickThreshold = 0.22f;
	float deviceSwitchMousePxThreshold = 4.0f;

	StickConfig defaultMoveStick{
		DeadZoneMode::ScaledRadial,
		ResponseCurve::Quadratic,
		0.14f,
		0.96f,
		1.8f,
		1.0f,
	};
	StickConfig defaultLookStick{
		DeadZoneMode::ScaledRadial,
		ResponseCurve::Cubic,
		0.14f,
		0.96f,
		2.2f,
		1.0f,
	};

	float triggerInnerDeadZone = 0.05f;
	float triggerOuterDeadZone = 0.96f;
	float triggerDigitalThreshold = 0.42f;

	bool enableHaptics = true;
	float hapticMasterGain = 1.0f;

	[[nodiscard]] bool operator==( const PlatformInputHubConfig& ) const noexcept = default;

	[[nodiscard]] static engine::core::ConfigResult<PlatformInputHubConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );

		PlatformInputHubConfig cfg{};
		cfg.eventRingCapacity = r.requirePowerOfTwoUint( "event_ring_capacity", 64u );
		cfg.maxSimultaneousGamepads = r.requireUintAtLeast( "max_simultaneous_gamepads", 1u );

		cfg.mouseLookSensitivityRadPerPx =
			r.requireFloat( "mouse_look_sensitivity_rad_per_px", 0.0001f, 0.25f );
		cfg.mouseInvertY = r.requireBool( "mouse_invert_y" );
		cfg.mouseWheelZoomScale = r.requireFloat( "mouse_wheel_zoom_scale", 0.0f, 5.0f );

		cfg.trackpadLookSensitivityRadPerPx =
			r.requireFloat( "trackpad_look_sensitivity_rad_per_px", 0.0001f, 0.25f );
		cfg.trackpadInvertY = r.requireBool( "trackpad_invert_y" );
		cfg.trackpadPinchZoomScale = r.requireFloat( "trackpad_pinch_zoom_scale", 0.0f, 10.0f );
		cfg.trackpadPalmRejectionMs = r.requireFloat( "trackpad_palm_rejection_ms", 0.0f, 2000.0f );
		cfg.trackpadFilterMomentumCoast = r.requireBool( "trackpad_filter_momentum_coast" );
		cfg.trackpadTwoFingerOrbitEnabled = r.requireBool( "trackpad_two_finger_orbit_enabled" );

		cfg.gamepadLookRateRadPerSec = r.requireFloat( "gamepad_look_rate_rad_per_sec", 0.1f, 20.0f );
		cfg.gamepadInvertY = r.requireBool( "gamepad_invert_y" );
		cfg.gamepadSprintStickThreshold = r.requireFloat( "gamepad_sprint_stick_threshold", 0.2f, 1.0f );

		cfg.steamTouchpadLookSensitivityRad =
			r.requireFloat( "steam_touchpad_look_sensitivity_rad", 0.05f, 25.0f );
		cfg.steamTouchpadClickThreshold = r.requireFloat( "steam_touchpad_click_threshold", 0.05f, 1.0f );

		cfg.gyroAimEnabled = r.requireBool( "gyro_aim_enabled" );
		cfg.gyroAimSensitivity = r.requireFloat( "gyro_aim_sensitivity", 0.0f, 10.0f );
		cfg.gyroDeadzoneRadPerSec = r.requireFloat( "gyro_deadzone_rad_per_sec", 0.0f, 1.0f );

		cfg.actionBufferWindowSec = r.requireFloat( "action_buffer_window_sec", 0.0f, 1.0f );
		cfg.doubleTapWindowSec = r.requireFloat( "double_tap_window_sec", 0.05f, 1.0f );
		cfg.holdThresholdSec = r.requireFloat( "hold_threshold_sec", 0.05f, 2.0f );

		cfg.deviceSwitchStickThreshold = r.requireFloat( "device_switch_stick_threshold", 0.05f, 0.95f );
		cfg.deviceSwitchMousePxThreshold = r.requireFloat( "device_switch_mouse_px_threshold", 0.5f, 100.0f );

		r.requireObject( "default_move_stick", [&]( engine::core::ConfigReader& s ) {
			const std::string dz = s.requireString( "dead_zone_mode" );
			if ( dz == "axial" ) {
				cfg.defaultMoveStick.deadZone = DeadZoneMode::Axial;
			} else if ( dz == "radial" ) {
				cfg.defaultMoveStick.deadZone = DeadZoneMode::Radial;
			} else if ( dz == "scaled_radial" ) {
				cfg.defaultMoveStick.deadZone = DeadZoneMode::ScaledRadial;
			} else if ( s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "dead_zone_mode",
						"expected one of: axial, radial, scaled_radial" );
			}
			const std::string cv = s.requireString( "response_curve" );
			if ( cv == "linear" ) {
				cfg.defaultMoveStick.curve = ResponseCurve::Linear;
			} else if ( cv == "quadratic" ) {
				cfg.defaultMoveStick.curve = ResponseCurve::Quadratic;
			} else if ( cv == "cubic" ) {
				cfg.defaultMoveStick.curve = ResponseCurve::Cubic;
			} else if ( cv == "exponential" ) {
				cfg.defaultMoveStick.curve = ResponseCurve::Exponential;
			} else if ( s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "response_curve",
						"expected one of: linear, quadratic, cubic, exponential" );
			}
			cfg.defaultMoveStick.innerDeadZone = s.requireFloat( "inner_dead_zone", 0.0f, 0.9f );
			cfg.defaultMoveStick.outerDeadZone = s.requireFloat( "outer_dead_zone", 0.1f, 1.0f );
			cfg.defaultMoveStick.exponent = s.requireFloat( "exponent", 0.1f, 8.0f );
			cfg.defaultMoveStick.sensitivity = s.requireFloat( "sensitivity", 0.05f, 10.0f );
			if ( s.ok() && cfg.defaultMoveStick.outerDeadZone <= cfg.defaultMoveStick.innerDeadZone ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "outer_dead_zone",
						"outer_dead_zone must be strictly greater than inner_dead_zone" );
			}
		} );

		r.requireObject( "default_look_stick", [&]( engine::core::ConfigReader& s ) {
			const std::string dz = s.requireString( "dead_zone_mode" );
			if ( dz == "axial" ) {
				cfg.defaultLookStick.deadZone = DeadZoneMode::Axial;
			} else if ( dz == "radial" ) {
				cfg.defaultLookStick.deadZone = DeadZoneMode::Radial;
			} else if ( dz == "scaled_radial" ) {
				cfg.defaultLookStick.deadZone = DeadZoneMode::ScaledRadial;
			} else if ( s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "dead_zone_mode",
						"expected one of: axial, radial, scaled_radial" );
			}
			const std::string cv = s.requireString( "response_curve" );
			if ( cv == "linear" ) {
				cfg.defaultLookStick.curve = ResponseCurve::Linear;
			} else if ( cv == "quadratic" ) {
				cfg.defaultLookStick.curve = ResponseCurve::Quadratic;
			} else if ( cv == "cubic" ) {
				cfg.defaultLookStick.curve = ResponseCurve::Cubic;
			} else if ( cv == "exponential" ) {
				cfg.defaultLookStick.curve = ResponseCurve::Exponential;
			} else if ( s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "response_curve",
						"expected one of: linear, quadratic, cubic, exponential" );
			}
			cfg.defaultLookStick.innerDeadZone = s.requireFloat( "inner_dead_zone", 0.0f, 0.9f );
			cfg.defaultLookStick.outerDeadZone = s.requireFloat( "outer_dead_zone", 0.1f, 1.0f );
			cfg.defaultLookStick.exponent = s.requireFloat( "exponent", 0.1f, 8.0f );
			cfg.defaultLookStick.sensitivity = s.requireFloat( "sensitivity", 0.05f, 10.0f );
			if ( s.ok() && cfg.defaultLookStick.outerDeadZone <= cfg.defaultLookStick.innerDeadZone ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "outer_dead_zone",
						"outer_dead_zone must be strictly greater than inner_dead_zone" );
			}
		} );

		cfg.triggerInnerDeadZone = r.requireFloat( "trigger_inner_dead_zone", 0.0f, 0.9f );
		cfg.triggerOuterDeadZone = r.requireFloat( "trigger_outer_dead_zone", 0.1f, 1.0f );
		cfg.triggerDigitalThreshold = r.requireFloat( "trigger_digital_threshold", 0.05f, 0.99f );

		cfg.enableHaptics = r.requireBool( "enable_haptics" );
		cfg.hapticMasterGain = r.requireFloat( "haptic_master_gain", 0.0f, 2.0f );

		if ( r.ok() && cfg.triggerOuterDeadZone <= cfg.triggerInnerDeadZone ) {
			r.fail( engine::core::ConfigErrorCode::RangeViolation, "trigger_outer_dead_zone",
					"trigger_outer_dead_zone must be strictly greater than trigger_inner_dead_zone" );
		}

		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<PlatformInputHubConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<PlatformInputHubConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const PlatformInputHubConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<PlatformInputHubConfig>( "Input/PlatformInputHub" );
	}
};

// ============================================================================
// 2. Extended Gamepad Buttons, Controller Identification & Keycode Translation
// ============================================================================

enum class ExtendedGamepadButton : uint32_t {
	None = 0u,
	// Standard 14 buttons (bit indices 0..13 align 1:1 with GamepadButton in InputActionSystem.hpp)
	South = 1u << 0u,           // Xbox/Steam A | PlayStation Cross | Switch physical south (B)
	East = 1u << 1u,            // Xbox/Steam B | PlayStation Circle | Switch physical east (A)
	West = 1u << 2u,            // Xbox/Steam X | PlayStation Square | Switch physical west (Y)
	North = 1u << 3u,           // Xbox/Steam Y | PlayStation Triangle | Switch physical north (X)
	LeftBumper = 1u << 4u,      // LB / L1 / L
	RightBumper = 1u << 5u,     // RB / R1 / R
	LeftStickClick = 1u << 6u,  // LS / L3
	RightStickClick = 1u << 7u, // RS / R3
	DPadUp = 1u << 8u,
	DPadDown = 1u << 9u,
	DPadLeft = 1u << 10u,
	DPadRight = 1u << 11u,
	Start = 1u << 12u,          // Menu / Options / Plus
	Select = 1u << 13u,         // View / Create / Minus
	// Extended hardware buttons
	Home = 1u << 14u,               // Guide / PS / Steam / Home
	ShareOrCapture = 1u << 15u,     // Xbox Share / PS Create / Switch Capture / Steam Quick-Access
	TouchpadClick = 1u << 16u,      // DualSense / DS4 center touchpad click
	LeftTouchpadClick = 1u << 17u,  // Steam Controller / Steam Deck left trackpad click
	RightTouchpadClick = 1u << 18u, // Steam Controller / Steam Deck right trackpad click
	LeftTouchpadTouch = 1u << 19u,  // Capacitive touch on left pad
	RightTouchpadTouch = 1u << 20u, // Capacitive touch on right pad
	PaddleL1 = 1u << 21u,           // Back paddle L4 / Xbox Elite P3
	PaddleL2 = 1u << 22u,           // Back paddle L5 / Xbox Elite P4
	PaddleR1 = 1u << 23u,           // Back paddle R4 / Xbox Elite P1
	PaddleR2 = 1u << 24u,           // Back paddle R5 / Xbox Elite P2
	// Virtual digital trigger bindings derived from processed LT/RT thresholds
	LeftTriggerDigital = 1u << 25u,
	RightTriggerDigital = 1u << 26u,
};

[[nodiscard]] constexpr uint32_t extendedGamepadBit( ExtendedGamepadButton b ) noexcept {
	return static_cast<uint32_t>( b );
}

[[nodiscard]] constexpr ExtendedGamepadButton operator|( ExtendedGamepadButton a,
														 ExtendedGamepadButton b ) noexcept {
	return static_cast<ExtendedGamepadButton>( static_cast<uint32_t>( a ) | static_cast<uint32_t>( b ) );
}

[[nodiscard]] constexpr ExtendedGamepadButton operator&( ExtendedGamepadButton a,
														 ExtendedGamepadButton b ) noexcept {
	return static_cast<ExtendedGamepadButton>( static_cast<uint32_t>( a ) & static_cast<uint32_t>( b ) );
}

[[nodiscard]] constexpr ExtendedGamepadButton operator^( ExtendedGamepadButton a,
														 ExtendedGamepadButton b ) noexcept {
	return static_cast<ExtendedGamepadButton>( static_cast<uint32_t>( a ) ^ static_cast<uint32_t>( b ) );
}

[[nodiscard]] constexpr ExtendedGamepadButton operator~( ExtendedGamepadButton a ) noexcept {
	return static_cast<ExtendedGamepadButton>( ~static_cast<uint32_t>( a ) );
}

constexpr ExtendedGamepadButton& operator|=( ExtendedGamepadButton& a, ExtendedGamepadButton b ) noexcept {
	a = a | b;
	return a;
}

constexpr ExtendedGamepadButton& operator&=( ExtendedGamepadButton& a, ExtendedGamepadButton b ) noexcept {
	a = a & b;
	return a;
}

[[nodiscard]] constexpr bool hasExtendedGamepadButton( uint32_t mask, ExtendedGamepadButton b ) noexcept {
	const uint32_t bit = static_cast<uint32_t>( b );
	return bit != 0u && ( mask & bit ) == bit;
}

[[nodiscard]] constexpr ExtendedGamepadButton fromStandardGamepadButton( GamepadButton b ) noexcept {
	const uint8_t idx = static_cast<uint8_t>( b );
	return ( idx <= 13u ) ? static_cast<ExtendedGamepadButton>( uint32_t( 1u ) << idx )
						  : ExtendedGamepadButton::None;
}

// Identifies physical controller family from USB VID/PID and OS product/vendor descriptors.
[[nodiscard]] inline engine::character::ControllerFamily
classifyControllerFamily( uint16_t vendorId, uint16_t productId, std::string_view productCategory,
						  std::string_view vendorName ) noexcept {
	using engine::character::ControllerFamily;
	using platform_input_detail::containsAsciiCaseInsensitive;

	// 1. Valve Steam Controller / Steam Deck (Neptune) / Steam Input Virtual Gamepad
	const bool isValvePid =
		( productId == 0x1102u || productId == 0x1142u || productId == 0x1205u || productId == 0x11FCu );
	if ( vendorId == 0x28DEu || ( vendorId == 0u && isValvePid ) ||
		 containsAsciiCaseInsensitive( productCategory, "Steam" ) ||
		 containsAsciiCaseInsensitive( vendorName, "Steam" ) ||
		 containsAsciiCaseInsensitive( productCategory, "Valve" ) ||
		 containsAsciiCaseInsensitive( vendorName, "Valve" ) ||
		 containsAsciiCaseInsensitive( productCategory, "Neptune" ) ||
		 containsAsciiCaseInsensitive( vendorName, "Neptune" ) ) {
		return ControllerFamily::Steam;
	}

	// 2. Microsoft Xbox (One / Series X|S / Elite)
	if ( vendorId == 0x045Eu || containsAsciiCaseInsensitive( productCategory, "Xbox" ) ||
		 containsAsciiCaseInsensitive( vendorName, "Xbox" ) ) {
		return ControllerFamily::Xbox;
	}

	// 3. Sony PlayStation (DualSense / DualSense Edge / DualShock 4)
	if ( vendorId == 0x054Cu || containsAsciiCaseInsensitive( productCategory, "DualSense" ) ||
		 containsAsciiCaseInsensitive( vendorName, "DualSense" ) ||
		 containsAsciiCaseInsensitive( productCategory, "DualShock" ) ||
		 containsAsciiCaseInsensitive( vendorName, "DualShock" ) ||
		 containsAsciiCaseInsensitive( productCategory, "PlayStation" ) ||
		 containsAsciiCaseInsensitive( vendorName, "PlayStation" ) ) {
		return ControllerFamily::PlayStation;
	}

	// 4. Nintendo Switch Pro / Joy-Con
	if ( vendorId == 0x057Eu || containsAsciiCaseInsensitive( productCategory, "Switch" ) ||
		 containsAsciiCaseInsensitive( vendorName, "Switch" ) ||
		 containsAsciiCaseInsensitive( productCategory, "Pro Controller" ) ||
		 containsAsciiCaseInsensitive( vendorName, "Pro Controller" ) ||
		 containsAsciiCaseInsensitive( productCategory, "Joy-Con" ) ||
		 containsAsciiCaseInsensitive( vendorName, "Joy-Con" ) ) {
		return ControllerFamily::SwitchPro;
	}

	return ControllerFamily::GenericGamepad;
}

[[nodiscard]] constexpr std::string_view
controllerFamilyName( engine::character::ControllerFamily family ) noexcept {
	using engine::character::ControllerFamily;
	switch ( family ) {
		case ControllerFamily::KeyboardMouse:
			return "KeyboardMouse";
		case ControllerFamily::TrackpadKeyboard:
			return "TrackpadKeyboard";
		case ControllerFamily::Xbox:
			return "Xbox";
		case ControllerFamily::Steam:
			return "Steam";
		case ControllerFamily::PlayStation:
			return "PlayStation";
		case ControllerFamily::SwitchPro:
			return "SwitchPro";
		case ControllerFamily::GenericGamepad:
			return "GenericGamepad";
	}
	return "GenericGamepad";
}

// Translates full ANSI macOS virtual keycodes (HIToolbox kVK_*) into canonical
// USB HID Usage Page 0x07 key indices (0..255) matching `KeyCode` in InputActionSystem.hpp.
[[nodiscard]] constexpr uint8_t translateMacVirtualKey( uint16_t macKeyCode ) noexcept {
	switch ( macKeyCode ) {
		// Letters A-Z
		case 0x00u:
			return hid_key::kA;
		case 0x0Bu:
			return hid_key::kB;
		case 0x08u:
			return hid_key::kC;
		case 0x02u:
			return hid_key::kD;
		case 0x0Eu:
			return hid_key::kE;
		case 0x03u:
			return hid_key::kF;
		case 0x05u:
			return hid_key::kG;
		case 0x04u:
			return hid_key::kH;
		case 0x22u:
			return hid_key::kI;
		case 0x26u:
			return hid_key::kJ;
		case 0x28u:
			return hid_key::kK;
		case 0x25u:
			return hid_key::kL;
		case 0x2Eu:
			return hid_key::kM;
		case 0x2Du:
			return hid_key::kN;
		case 0x1Fu:
			return hid_key::kO;
		case 0x23u:
			return hid_key::kP;
		case 0x0Cu:
			return hid_key::kQ;
		case 0x0Fu:
			return hid_key::kR;
		case 0x01u:
			return hid_key::kS;
		case 0x11u:
			return hid_key::kT;
		case 0x20u:
			return hid_key::kU;
		case 0x09u:
			return hid_key::kV;
		case 0x0Du:
			return hid_key::kW;
		case 0x07u:
			return hid_key::kX;
		case 0x10u:
			return hid_key::kY;
		case 0x06u:
			return hid_key::kZ;

		// Top-row digits 1-9, 0
		case 0x12u:
			return hid_key::kDigit1;
		case 0x13u:
			return hid_key::kDigit2;
		case 0x14u:
			return hid_key::kDigit3;
		case 0x15u:
			return hid_key::kDigit4;
		case 0x17u:
			return hid_key::kDigit5;
		case 0x16u:
			return hid_key::kDigit6;
		case 0x1Au:
			return hid_key::kDigit7;
		case 0x1Cu:
			return hid_key::kDigit8;
		case 0x19u:
			return hid_key::kDigit9;
		case 0x1Du:
			return hid_key::kDigit0;

		// Control, whitespace, editing & punctuation
		case 0x24u:
			return hid_key::kEnter;
		case 0x35u:
			return hid_key::kEscape;
		case 0x33u:
			return hid_key::kBackspace;
		case 0x30u:
			return hid_key::kTab;
		case 0x31u:
			return hid_key::kSpace;
		case 0x1Bu:
			return hid_key::kMinus;
		case 0x18u:
			return hid_key::kEqual;
		case 0x21u:
			return hid_key::kLeftBracket;
		case 0x1Eu:
			return hid_key::kRightBracket;
		case 0x2Au:
			return hid_key::kBackslash;
		case 0x29u:
			return hid_key::kSemicolon;
		case 0x27u:
			return hid_key::kApostrophe;
		case 0x32u:
			return hid_key::kGrave;
		case 0x2Bu:
			return hid_key::kComma;
		case 0x2Fu:
			return hid_key::kPeriod;
		case 0x2Cu:
			return hid_key::kSlash;
		case 0x39u:
			return hid_key::kCapsLock;

		// Function keys F1-F12
		case 0x7Au:
			return hid_key::kF1;
		case 0x78u:
			return hid_key::kF2;
		case 0x63u:
			return hid_key::kF3;
		case 0x76u:
			return hid_key::kF4;
		case 0x60u:
			return hid_key::kF5;
		case 0x61u:
			return hid_key::kF6;
		case 0x62u:
			return hid_key::kF7;
		case 0x64u:
			return hid_key::kF8;
		case 0x65u:
			return hid_key::kF9;
		case 0x6Du:
			return hid_key::kF10;
		case 0x67u:
			return hid_key::kF11;
		case 0x6Fu:
			return hid_key::kF12;

		// Navigation & Arrow keys
		case 0x73u:
			return hid_key::kHome;
		case 0x74u:
			return hid_key::kPageUp;
		case 0x75u:
			return hid_key::kForwardDelete;
		case 0x77u:
			return hid_key::kEnd;
		case 0x79u:
			return hid_key::kPageDown;
		case 0x7Cu:
			return hid_key::kRight;
		case 0x7Bu:
			return hid_key::kLeft;
		case 0x7Du:
			return hid_key::kDown;
		case 0x7Eu:
			return hid_key::kUp;

		// Modifiers (Left & Right)
		case 0x3Bu:
			return hid_key::kLeftCtrl;
		case 0x38u:
			return hid_key::kLeftShift;
		case 0x3Au:
			return hid_key::kLeftAlt;
		case 0x37u:
			return hid_key::kLeftGui;
		case 0x3Eu:
			return hid_key::kRightCtrl;
		case 0x3Cu:
			return hid_key::kRightShift;
		case 0x3Du:
			return hid_key::kRightAlt;
		case 0x36u:
			return hid_key::kRightGui;

		// Keypad
		case 0x4Bu:
			return hid_key::kKeypadDivide;
		case 0x43u:
			return hid_key::kKeypadMultiply;
		case 0x4Eu:
			return hid_key::kKeypadMinus;
		case 0x45u:
			return hid_key::kKeypadPlus;
		case 0x4Cu:
			return hid_key::kKeypadEnter;
		case 0x53u:
			return hid_key::kKeypad1;
		case 0x54u:
			return hid_key::kKeypad2;
		case 0x55u:
			return hid_key::kKeypad3;
		case 0x56u:
			return hid_key::kKeypad4;
		case 0x57u:
			return hid_key::kKeypad5;
		case 0x58u:
			return hid_key::kKeypad6;
		case 0x59u:
			return hid_key::kKeypad7;
		case 0x5Bu:
			return hid_key::kKeypad8;
		case 0x5Cu:
			return hid_key::kKeypad9;
		case 0x52u:
			return hid_key::kKeypad0;
		case 0x41u:
			return hid_key::kKeypadDecimal;

		default:
			return hid_key::kNone;
	}
}

[[nodiscard]] constexpr std::string_view hidKeyLabel( uint8_t hidCode ) noexcept {
	switch ( hidCode ) {
		case hid_key::kA:
			return "A";
		case hid_key::kB:
			return "B";
		case hid_key::kC:
			return "C";
		case hid_key::kD:
			return "D";
		case hid_key::kE:
			return "E";
		case hid_key::kF:
			return "F";
		case hid_key::kG:
			return "G";
		case hid_key::kH:
			return "H";
		case hid_key::kI:
			return "I";
		case hid_key::kJ:
			return "J";
		case hid_key::kK:
			return "K";
		case hid_key::kL:
			return "L";
		case hid_key::kM:
			return "M";
		case hid_key::kN:
			return "N";
		case hid_key::kO:
			return "O";
		case hid_key::kP:
			return "P";
		case hid_key::kQ:
			return "Q";
		case hid_key::kR:
			return "R";
		case hid_key::kS:
			return "S";
		case hid_key::kT:
			return "T";
		case hid_key::kU:
			return "U";
		case hid_key::kV:
			return "V";
		case hid_key::kW:
			return "W";
		case hid_key::kX:
			return "X";
		case hid_key::kY:
			return "Y";
		case hid_key::kZ:
			return "Z";
		case hid_key::kDigit1:
			return "1";
		case hid_key::kDigit2:
			return "2";
		case hid_key::kDigit3:
			return "3";
		case hid_key::kDigit4:
			return "4";
		case hid_key::kDigit5:
			return "5";
		case hid_key::kDigit6:
			return "6";
		case hid_key::kDigit7:
			return "7";
		case hid_key::kDigit8:
			return "8";
		case hid_key::kDigit9:
			return "9";
		case hid_key::kDigit0:
			return "0";
		case hid_key::kEnter:
		case hid_key::kKeypadEnter:
			return "Enter";
		case hid_key::kEscape:
			return "Esc";
		case hid_key::kBackspace:
			return "Backspace";
		case hid_key::kTab:
			return "Tab";
		case hid_key::kSpace:
			return "Space";
		case hid_key::kMinus:
			return "-";
		case hid_key::kEqual:
			return "=";
		case hid_key::kLeftBracket:
			return "[";
		case hid_key::kRightBracket:
			return "]";
		case hid_key::kBackslash:
			return "\\";
		case hid_key::kSemicolon:
			return ";";
		case hid_key::kApostrophe:
			return "'";
		case hid_key::kGrave:
			return "`";
		case hid_key::kComma:
			return ",";
		case hid_key::kPeriod:
			return ".";
		case hid_key::kSlash:
			return "/";
		case hid_key::kCapsLock:
			return "CapsLock";
		case hid_key::kF1:
			return "F1";
		case hid_key::kF2:
			return "F2";
		case hid_key::kF3:
			return "F3";
		case hid_key::kF4:
			return "F4";
		case hid_key::kF5:
			return "F5";
		case hid_key::kF6:
			return "F6";
		case hid_key::kF7:
			return "F7";
		case hid_key::kF8:
			return "F8";
		case hid_key::kF9:
			return "F9";
		case hid_key::kF10:
			return "F10";
		case hid_key::kF11:
			return "F11";
		case hid_key::kF12:
			return "F12";
		case hid_key::kHome:
			return "Home";
		case hid_key::kPageUp:
			return "PgUp";
		case hid_key::kForwardDelete:
			return "Del";
		case hid_key::kEnd:
			return "End";
		case hid_key::kPageDown:
			return "PgDn";
		case hid_key::kRight:
			return "Right";
		case hid_key::kLeft:
			return "Left";
		case hid_key::kDown:
			return "Down";
		case hid_key::kUp:
			return "Up";
		case hid_key::kLeftCtrl:
			return "Ctrl";
		case hid_key::kRightCtrl:
			return "R-Ctrl";
		case hid_key::kLeftShift:
			return "Shift";
		case hid_key::kRightShift:
			return "R-Shift";
		case hid_key::kLeftAlt:
			return "Alt";
		case hid_key::kRightAlt:
			return "R-Alt";
		case hid_key::kLeftGui:
			return "Cmd";
		case hid_key::kRightGui:
			return "R-Cmd";
		default:
			return "Unbound";
	}
}

[[nodiscard]] constexpr std::string_view mouseButtonLabel( MouseButton btn ) noexcept {
	switch ( btn ) {
		case MouseButton::Left:
			return "LMB";
		case MouseButton::Right:
			return "RMB";
		case MouseButton::Middle:
			return "MMB";
		case MouseButton::X1:
			return "Mouse 4";
		case MouseButton::X2:
			return "Mouse 5";
	}
	return "Mouse";
}

[[nodiscard]] constexpr std::string_view
gamepadButtonLabel( ExtendedGamepadButton btn, engine::character::ControllerFamily family ) noexcept {
	using engine::character::ControllerFamily;
	const uint32_t raw = static_cast<uint32_t>( btn );
	if ( raw == 0u ) {
		return "Unbound";
	}
	// Isolate lowest set bit if caller passes a composite bitmask.
	const ExtendedGamepadButton single =
		static_cast<ExtendedGamepadButton>( raw & ( uint32_t( 0u ) - raw ) );

	switch ( single ) {
		case ExtendedGamepadButton::South:
			switch ( family ) {
				case ControllerFamily::PlayStation:
					return "Cross";
				case ControllerFamily::SwitchPro:
					return "B";
				case ControllerFamily::Xbox:
				case ControllerFamily::Steam:
					return "A";
				case ControllerFamily::KeyboardMouse:
				case ControllerFamily::TrackpadKeyboard:
				case ControllerFamily::GenericGamepad:
					return "South";
			}
			return "A";
		case ExtendedGamepadButton::East:
			switch ( family ) {
				case ControllerFamily::PlayStation:
					return "Circle";
				case ControllerFamily::SwitchPro:
					return "A";
				case ControllerFamily::Xbox:
				case ControllerFamily::Steam:
					return "B";
				case ControllerFamily::KeyboardMouse:
				case ControllerFamily::TrackpadKeyboard:
				case ControllerFamily::GenericGamepad:
					return "East";
			}
			return "B";
		case ExtendedGamepadButton::West:
			switch ( family ) {
				case ControllerFamily::PlayStation:
					return "Square";
				case ControllerFamily::SwitchPro:
					return "Y";
				case ControllerFamily::Xbox:
				case ControllerFamily::Steam:
					return "X";
				case ControllerFamily::KeyboardMouse:
				case ControllerFamily::TrackpadKeyboard:
				case ControllerFamily::GenericGamepad:
					return "West";
			}
			return "X";
		case ExtendedGamepadButton::North:
			switch ( family ) {
				case ControllerFamily::PlayStation:
					return "Triangle";
				case ControllerFamily::SwitchPro:
					return "X";
				case ControllerFamily::Xbox:
				case ControllerFamily::Steam:
					return "Y";
				case ControllerFamily::KeyboardMouse:
				case ControllerFamily::TrackpadKeyboard:
				case ControllerFamily::GenericGamepad:
					return "North";
			}
			return "Y";
		case ExtendedGamepadButton::LeftBumper:
			if ( family == ControllerFamily::Xbox ) {
				return "LB";
			}
			if ( family == ControllerFamily::SwitchPro ) {
				return "L";
			}
			return "L1";
		case ExtendedGamepadButton::RightBumper:
			if ( family == ControllerFamily::Xbox ) {
				return "RB";
			}
			if ( family == ControllerFamily::SwitchPro ) {
				return "R";
			}
			return "R1";
		case ExtendedGamepadButton::LeftTriggerDigital:
			if ( family == ControllerFamily::Xbox ) {
				return "LT";
			}
			if ( family == ControllerFamily::SwitchPro ) {
				return "ZL";
			}
			return "L2";
		case ExtendedGamepadButton::RightTriggerDigital:
			if ( family == ControllerFamily::Xbox ) {
				return "RT";
			}
			if ( family == ControllerFamily::SwitchPro ) {
				return "ZR";
			}
			return "R2";
		case ExtendedGamepadButton::LeftStickClick:
			return ( family == ControllerFamily::Xbox || family == ControllerFamily::SwitchPro ) ? "LS" : "L3";
		case ExtendedGamepadButton::RightStickClick:
			return ( family == ControllerFamily::Xbox || family == ControllerFamily::SwitchPro ) ? "RS" : "R3";
		case ExtendedGamepadButton::DPadUp:
			return "D-Up";
		case ExtendedGamepadButton::DPadDown:
			return "D-Down";
		case ExtendedGamepadButton::DPadLeft:
			return "D-Left";
		case ExtendedGamepadButton::DPadRight:
			return "D-Right";
		case ExtendedGamepadButton::Start:
			if ( family == ControllerFamily::PlayStation ) {
				return "Options";
			}
			if ( family == ControllerFamily::SwitchPro ) {
				return "+";
			}
			if ( family == ControllerFamily::Xbox || family == ControllerFamily::Steam ) {
				return "Menu";
			}
			return "Start";
		case ExtendedGamepadButton::Select:
			if ( family == ControllerFamily::PlayStation ) {
				return "Create";
			}
			if ( family == ControllerFamily::SwitchPro ) {
				return "-";
			}
			if ( family == ControllerFamily::Xbox || family == ControllerFamily::Steam ) {
				return "View";
			}
			return "Select";
		case ExtendedGamepadButton::Home:
			if ( family == ControllerFamily::PlayStation ) {
				return "PS";
			}
			if ( family == ControllerFamily::Steam ) {
				return "Steam";
			}
			if ( family == ControllerFamily::Xbox ) {
				return "Xbox";
			}
			return "Home";
		case ExtendedGamepadButton::ShareOrCapture:
			if ( family == ControllerFamily::PlayStation ) {
				return "Create";
			}
			if ( family == ControllerFamily::SwitchPro ) {
				return "Capture";
			}
			if ( family == ControllerFamily::Steam ) {
				return "...";
			}
			return "Share";
		case ExtendedGamepadButton::TouchpadClick:
			return "Touchpad";
		case ExtendedGamepadButton::LeftTouchpadClick:
			return "L-Pad";
		case ExtendedGamepadButton::RightTouchpadClick:
			return "R-Pad";
		case ExtendedGamepadButton::LeftTouchpadTouch:
			return "L-Touch";
		case ExtendedGamepadButton::RightTouchpadTouch:
			return "R-Touch";
		case ExtendedGamepadButton::PaddleL1:
			return ( family == ControllerFamily::Xbox ) ? "P3" : "L4";
		case ExtendedGamepadButton::PaddleL2:
			return ( family == ControllerFamily::Xbox ) ? "P4" : "L5";
		case ExtendedGamepadButton::PaddleR1:
			return ( family == ControllerFamily::Xbox ) ? "P1" : "R4";
		case ExtendedGamepadButton::PaddleR2:
			return ( family == ControllerFamily::Xbox ) ? "P2" : "R5";
		case ExtendedGamepadButton::None:
			return "Unbound";
	}
	return "Button";
}

// ============================================================================
// Hardware State Snapshots (Trackpad, Gamepad Slot, Extended State, Haptics)
// ============================================================================

enum GamepadCapabilityFlag : uint8_t {
	kGamepadCapNone = 0u,
	kGamepadCapGyro = 1u << 0u,
	kGamepadCapAdaptiveTriggers = 1u << 1u,
	kGamepadCapImpulseTriggers = 1u << 2u,
	kGamepadCapDualTouchpads = 1u << 3u,
	kGamepadCapBackPaddles = 1u << 4u,
};

struct TrackpadState {
	V2 twoFingerDeltaPx{};
	bool isMomentumPhase = false;
	bool hasPreciseDeltas = false;
	float pinchMagnificationDelta = 0.0f;
	float rotationDeltaRad = 0.0f;
	float pressure01 = 0.0f;
	uint8_t pressureStage = 0u;
	double lastKeyboardTimestampSec = -10.0;
	double lastGestureTimestampSec = -10.0;
	bool palmRejectedThisTick = false;

	void clearFrameDeltas() noexcept {
		twoFingerDeltaPx = V2{ 0.0f, 0.0f };
		pinchMagnificationDelta = 0.0f;
		rotationDeltaRad = 0.0f;
		palmRejectedThisTick = false;
	}
};

struct GamepadHardwareState {
	uint32_t deviceId = 0u;
	bool connected = false;
	engine::character::ControllerFamily family = engine::character::ControllerFamily::GenericGamepad;
	uint16_t vendorId = 0u;
	uint16_t productId = 0u;
	std::array<char, 64> displayName{};

	uint32_t buttonsMask = 0u; // ExtendedGamepadButton bitmask
	V2 leftStickRaw{};
	V2 rightStickRaw{};
	float leftTriggerRaw = 0.0f;
	float rightTriggerRaw = 0.0f;

	V2 leftTouchpadPos{};
	V2 leftTouchpadDelta{};
	V2 rightTouchpadPos{};
	V2 rightTouchpadDelta{};

	// 6-axis IMU convention: gyroRadPerSec = { pitch, yaw, roll }, accelG = { x, y, z }
	V3 gyroRadPerSec{};
	V3 accelG{};

	bool hasGyro = false;
	bool hasAdaptiveTriggers = false;
	bool hasImpulseTriggers = false;
	bool hasDualTouchpads = false;
	bool hasBackPaddles = false;

	double lastActiveTimestampSec = -10.0;

	void setDisplayName( std::string_view name ) noexcept {
		platform_input_detail::copyFixedString( displayName, name );
	}

	[[nodiscard]] std::string_view displayNameView() const noexcept {
		return platform_input_detail::viewFixedString( displayName );
	}

	[[nodiscard]] bool buttonDown( ExtendedGamepadButton b ) const noexcept {
		return hasExtendedGamepadButton( buttonsMask, b );
	}

	void setButton( ExtendedGamepadButton b, bool down ) noexcept {
		const uint32_t bit = extendedGamepadBit( b );
		if ( down ) {
			buttonsMask |= bit;
		} else {
			buttonsMask &= ~bit;
		}
	}

	void clearDynamicInputs() noexcept {
		buttonsMask = 0u;
		leftStickRaw = V2{ 0.0f, 0.0f };
		rightStickRaw = V2{ 0.0f, 0.0f };
		leftTriggerRaw = 0.0f;
		rightTriggerRaw = 0.0f;
		leftTouchpadDelta = V2{ 0.0f, 0.0f };
		rightTouchpadDelta = V2{ 0.0f, 0.0f };
		gyroRadPerSec = V3{ 0.0f, 0.0f, 0.0f };
	}
};

struct ExtendedHardwareInputState {
	std::array<uint64_t, 4> keyBits{};
	uint8_t mouseButtons = 0u;
	V2 mousePosPx{};
	V2 mouseDeltaPx{};
	float mouseWheelDelta = 0.0f;
	TrackpadState trackpad{};
	GamepadHardwareState primaryGamepad{};
	uint32_t connectedGamepadCount = 0u;
	engine::character::ControllerFamily activeFamily = engine::character::ControllerFamily::KeyboardMouse;
	bool windowFocused = true;

	[[nodiscard]] bool keyDown( uint8_t hidCode ) const noexcept {
		return platform_input_detail::bitDown256( keyBits, hidCode );
	}

	[[nodiscard]] bool keyDown( KeyCode k ) const noexcept {
		return keyDown( static_cast<uint8_t>( k ) );
	}

	void setKey( uint8_t hidCode, bool down ) noexcept {
		platform_input_detail::setBit256( keyBits, hidCode, down );
	}

	[[nodiscard]] bool mouseDown( MouseButton b ) const noexcept {
		return ( mouseButtons & uint8_t( 1u << static_cast<uint8_t>( b ) ) ) != 0u;
	}

	void setMouseButton( MouseButton b, bool down ) noexcept {
		const uint8_t bit = uint8_t( 1u << static_cast<uint8_t>( b ) );
		if ( down ) {
			mouseButtons |= bit;
		} else {
			mouseButtons &= static_cast<uint8_t>( ~bit );
		}
	}

	[[nodiscard]] bool gamepadDown( ExtendedGamepadButton b ) const noexcept {
		return primaryGamepad.connected && primaryGamepad.buttonDown( b );
	}

	[[nodiscard]] RawInputSnapshot toRawInputSnapshot() const noexcept {
		RawInputSnapshot snap{};
		snap.keyBits = keyBits;
		snap.mouseButtons = mouseButtons;
		snap.mousePosPx = mousePosPx;
		snap.mouseDeltaPx = mouseDeltaPx;
		snap.mouseWheel = mouseWheelDelta;
		if ( primaryGamepad.connected ) {
			snap.gamepadButtons = static_cast<uint16_t>( primaryGamepad.buttonsMask & kStandardGamepadButtonsMask );
			snap.leftStickRaw = primaryGamepad.leftStickRaw;
			snap.rightStickRaw = primaryGamepad.rightStickRaw;
			snap.leftTriggerRaw = primaryGamepad.leftTriggerRaw;
			snap.rightTriggerRaw = primaryGamepad.rightTriggerRaw;
		}
		return snap;
	}
};

struct ControllerHapticOutput {
	uint32_t targetDeviceId = 0u; // 0 = active/primary connected gamepad
	float lowFreqMotor01 = 0.0f;
	float highFreqMotor01 = 0.0f;
	float leftTriggerMotor01 = 0.0f;  // Xbox impulse trigger motor
	float rightTriggerMotor01 = 0.0f; // Xbox impulse trigger motor
	float durationSec = 0.0f;
	// DualSense adaptive trigger resistance profile
	float leftTriggerResistance01 = 0.0f;
	float rightTriggerResistance01 = 0.0f;
	float leftTriggerStartPos01 = 0.0f;
	float rightTriggerStartPos01 = 0.0f;

	[[nodiscard]] static ControllerHapticOutput fromHapticOutput( const HapticOutput& h,
																  float durationSecIn = 0.06f,
																  uint32_t deviceId = 0u ) noexcept {
		ControllerHapticOutput out{};
		out.targetDeviceId = deviceId;
		out.lowFreqMotor01 = platform_input_detail::clamp01( h.lowFreqMotor );
		out.highFreqMotor01 = platform_input_detail::clamp01( h.highFreqMotor );
		out.leftTriggerMotor01 = platform_input_detail::clamp01( h.leftTriggerResistance * 0.65f );
		out.rightTriggerMotor01 = platform_input_detail::clamp01( h.rightTriggerResistance * 0.65f );
		out.durationSec = std::max( 0.0f, platform_input_detail::finiteOrZero( durationSecIn ) );
		out.leftTriggerResistance01 = platform_input_detail::clamp01( h.leftTriggerResistance );
		out.rightTriggerResistance01 = platform_input_detail::clamp01( h.rightTriggerResistance );
		out.leftTriggerStartPos01 = platform_input_detail::clamp01( h.leftTriggerStartPos );
		out.rightTriggerStartPos01 = platform_input_detail::clamp01( h.rightTriggerStartPos );
		return out;
	}
};

// ============================================================================
// 3. Lock-Free SPSC Hardware Event Ring (`HardwareInputEvent` + `LockFreeInputRing`)
// ============================================================================

enum class HardwareInputEventKind : uint8_t {
	Key = 0,
	MouseMove = 1,
	MouseButton = 2,
	MouseWheel = 3,
	TrackpadScroll = 4,
	TrackpadPinch = 5,
	TrackpadRotate = 6,
	TrackpadPressure = 7,
	GamepadConnected = 8,
	GamepadDisconnected = 9,
	GamepadStateUpdate = 10,
	WindowFocusLost = 11,
};

struct HardwareInputEvent {
	HardwareInputEventKind kind = HardwareInputEventKind::Key;
	double timestampSec = -1.0; // < 0 stamps using consumer tick nowSec
	uint32_t deviceId = 0u;

	// Key / MouseButton fields
	uint8_t keyCode = 0u;
	MouseButton mouseButton = MouseButton::Left;
	bool pressed = false;
	bool isRepeat = false;

	// Pointer / Wheel / Trackpad fields
	float posX = 0.0f;
	float posY = 0.0f;
	float deltaX = 0.0f;
	float deltaY = 0.0f;
	float scalarValue = 0.0f;
	uint8_t pressureStage = 0u;
	bool isMomentumPhase = false;
	bool hasPreciseDeltas = false;

	// Gamepad connect metadata
	engine::character::ControllerFamily controllerFamily = engine::character::ControllerFamily::GenericGamepad;
	uint16_t vendorId = 0u;
	uint16_t productId = 0u;
	uint8_t capabilityFlags = 0u;
	std::array<char, 64> deviceName{};

	// Gamepad live state payload
	uint32_t buttonsMask = 0u;
	float leftStickX = 0.0f;
	float leftStickY = 0.0f;
	float rightStickX = 0.0f;
	float rightStickY = 0.0f;
	float leftTrigger = 0.0f;
	float rightTrigger = 0.0f;
	float leftTouchpadX = 0.0f;
	float leftTouchpadY = 0.0f;
	float leftTouchpadDeltaX = 0.0f;
	float leftTouchpadDeltaY = 0.0f;
	float rightTouchpadX = 0.0f;
	float rightTouchpadY = 0.0f;
	float rightTouchpadDeltaX = 0.0f;
	float rightTouchpadDeltaY = 0.0f;
	float gyroX = 0.0f;
	float gyroY = 0.0f;
	float gyroZ = 0.0f;
	float accelX = 0.0f;
	float accelY = 0.0f;
	float accelZ = 0.0f;

	[[nodiscard]] static HardwareInputEvent makeKey( uint8_t hidCode, bool isPressed, double tsSec = -1.0,
													 bool repeat = false ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::Key;
		ev.timestampSec = tsSec;
		ev.keyCode = hidCode;
		ev.pressed = isPressed;
		ev.isRepeat = repeat;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeKey( KeyCode key, bool isPressed, double tsSec = -1.0,
													 bool repeat = false ) noexcept {
		return makeKey( static_cast<uint8_t>( key ), isPressed, tsSec, repeat );
	}

	[[nodiscard]] static HardwareInputEvent makeMouseMove( float px, float py, float dx, float dy,
														   double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::MouseMove;
		ev.timestampSec = tsSec;
		ev.posX = px;
		ev.posY = py;
		ev.deltaX = dx;
		ev.deltaY = dy;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeMouseButton( MouseButton btn, bool isPressed,
															 double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::MouseButton;
		ev.timestampSec = tsSec;
		ev.mouseButton = btn;
		ev.pressed = isPressed;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeMouseWheel( float wheelDeltaY, double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::MouseWheel;
		ev.timestampSec = tsSec;
		ev.deltaY = wheelDeltaY;
		ev.scalarValue = wheelDeltaY;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeTrackpadScroll( float dx, float dy, bool momentum,
																bool precise = true,
																double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::TrackpadScroll;
		ev.timestampSec = tsSec;
		ev.deltaX = dx;
		ev.deltaY = dy;
		ev.isMomentumPhase = momentum;
		ev.hasPreciseDeltas = precise;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeTrackpadPinch( float magnificationDelta,
															   double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::TrackpadPinch;
		ev.timestampSec = tsSec;
		ev.scalarValue = magnificationDelta;
		ev.hasPreciseDeltas = true;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeTrackpadRotate( float rotationRadDelta,
																double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::TrackpadRotate;
		ev.timestampSec = tsSec;
		ev.scalarValue = rotationRadDelta;
		ev.hasPreciseDeltas = true;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeTrackpadPressure( float pressure01In, uint8_t stage,
																  double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::TrackpadPressure;
		ev.timestampSec = tsSec;
		ev.scalarValue = platform_input_detail::clamp01( pressure01In );
		ev.pressureStage = stage;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent
	makeGamepadConnected( uint32_t devId, uint16_t vid, uint16_t pid, std::string_view productCategory,
						  std::string_view vendorName, uint8_t capFlags = 0u,
						  double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::GamepadConnected;
		ev.timestampSec = tsSec;
		ev.deviceId = devId;
		ev.vendorId = vid;
		ev.productId = pid;
		ev.controllerFamily = classifyControllerFamily( vid, pid, productCategory, vendorName );
		ev.capabilityFlags = capFlags;
		const std::string_view label = !vendorName.empty() ? vendorName : productCategory;
		platform_input_detail::copyFixedString( ev.deviceName, label );
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeGamepadDisconnected( uint32_t devId,
																	 double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::GamepadDisconnected;
		ev.timestampSec = tsSec;
		ev.deviceId = devId;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeGamepadStateUpdate( const GamepadHardwareState& gp,
																	double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::GamepadStateUpdate;
		ev.timestampSec = tsSec;
		ev.deviceId = gp.deviceId;
		ev.buttonsMask = gp.buttonsMask;
		ev.leftStickX = gp.leftStickRaw.x;
		ev.leftStickY = gp.leftStickRaw.y;
		ev.rightStickX = gp.rightStickRaw.x;
		ev.rightStickY = gp.rightStickRaw.y;
		ev.leftTrigger = gp.leftTriggerRaw;
		ev.rightTrigger = gp.rightTriggerRaw;
		ev.leftTouchpadX = gp.leftTouchpadPos.x;
		ev.leftTouchpadY = gp.leftTouchpadPos.y;
		ev.leftTouchpadDeltaX = gp.leftTouchpadDelta.x;
		ev.leftTouchpadDeltaY = gp.leftTouchpadDelta.y;
		ev.rightTouchpadX = gp.rightTouchpadPos.x;
		ev.rightTouchpadY = gp.rightTouchpadPos.y;
		ev.rightTouchpadDeltaX = gp.rightTouchpadDelta.x;
		ev.rightTouchpadDeltaY = gp.rightTouchpadDelta.y;
		ev.gyroX = gp.gyroRadPerSec.x;
		ev.gyroY = gp.gyroRadPerSec.y;
		ev.gyroZ = gp.gyroRadPerSec.z;
		ev.accelX = gp.accelG.x;
		ev.accelY = gp.accelG.y;
		ev.accelZ = gp.accelG.z;
		return ev;
	}

	[[nodiscard]] static HardwareInputEvent makeWindowFocusLost( double tsSec = -1.0 ) noexcept {
		HardwareInputEvent ev{};
		ev.kind = HardwareInputEventKind::WindowFocusLost;
		ev.timestampSec = tsSec;
		return ev;
	}
};

static_assert( std::is_trivially_copyable_v<HardwareInputEvent>,
			   "HardwareInputEvent must be trivially copyable for lock-free ring transport" );

// Single-producer, single-consumer wait-free atomic ring buffer (zero locks, zero hot-path allocs).
class LockFreeInputRing {
	std::vector<HardwareInputEvent> storage_{};
	uint32_t mask_ = 0u;
	alignas( 64 ) std::atomic<uint32_t> head_{ 0u };
	alignas( 64 ) std::atomic<uint32_t> tail_{ 0u };
	alignas( 64 ) std::atomic<uint64_t> droppedCount_{ 0u };

public:
	explicit LockFreeInputRing( uint32_t capacityPow2 = 1024u ) { reset( capacityPow2 ); }

	LockFreeInputRing( const LockFreeInputRing& ) = delete;
	LockFreeInputRing& operator=( const LockFreeInputRing& ) = delete;

	void reset( uint32_t capacityPow2 ) {
		const uint32_t cap = platform_input_detail::nextPowerOfTwoAtLeast( capacityPow2, 64u );
		storage_.assign( cap, HardwareInputEvent{} );
		mask_ = cap - 1u;
		head_.store( 0u, std::memory_order_relaxed );
		tail_.store( 0u, std::memory_order_relaxed );
		droppedCount_.store( 0u, std::memory_order_relaxed );
	}

	void clear() noexcept {
		head_.store( 0u, std::memory_order_relaxed );
		tail_.store( 0u, std::memory_order_relaxed );
	}

	// Producer-side wait-free push. Returns false and increments droppedCount when full.
	[[nodiscard]] bool push( const HardwareInputEvent& ev ) noexcept {
		const uint32_t cap = static_cast<uint32_t>( storage_.size() );
		if ( cap == 0u ) {
			droppedCount_.fetch_add( 1ull, std::memory_order_relaxed );
			return false;
		}
		const uint32_t tail = tail_.load( std::memory_order_relaxed );
		const uint32_t head = head_.load( std::memory_order_acquire );
		if ( static_cast<uint32_t>( tail - head ) >= cap ) {
			droppedCount_.fetch_add( 1ull, std::memory_order_relaxed );
			return false;
		}
		storage_[tail & mask_] = ev;
		tail_.store( tail + 1u, std::memory_order_release );
		return true;
	}

	// Consumer-side wait-free pop. Returns false when empty.
	[[nodiscard]] bool pop( HardwareInputEvent& out ) noexcept {
		const uint32_t head = head_.load( std::memory_order_relaxed );
		const uint32_t tail = tail_.load( std::memory_order_acquire );
		if ( head == tail ) {
			return false;
		}
		out = storage_[head & mask_];
		head_.store( head + 1u, std::memory_order_release );
		return true;
	}

	[[nodiscard]] uint32_t capacity() const noexcept { return static_cast<uint32_t>( storage_.size() ); }

	[[nodiscard]] uint32_t size() const noexcept {
		const uint32_t tail = tail_.load( std::memory_order_acquire );
		const uint32_t head = head_.load( std::memory_order_acquire );
		return static_cast<uint32_t>( tail - head );
	}

	[[nodiscard]] bool empty() const noexcept { return size() == 0u; }

	[[nodiscard]] uint64_t droppedCount() const noexcept {
		return droppedCount_.load( std::memory_order_relaxed );
	}
};

// ============================================================================
// 4. Runtime-Rebindable Control Profile (`PlayerControlBindings`)
// ============================================================================

enum class ControlLayoutPreset : uint8_t {
	ActionStyle = 0,         // Face-button combat (X/Square Primary, Y/Triangle Heavy, B/Circle Dodge, A/Cross Jump)
	ShoulderCombatStyle = 1, // Shoulder combat (RB/R1 Primary, RT/R2 Heavy, LB/L1 Parry, Y/Triangle Interact)
};

struct ActionControlSlot {
	uint8_t primaryKey = hid_key::kNone;
	uint8_t secondaryKey = hid_key::kNone;
	uint8_t mouseButton = kUnboundMouseButton;
	uint8_t altMouseButton = kUnboundMouseButton;
	uint32_t gamepadMask = 0u;
	uint32_t altGamepadMask = 0u;
	bool chordShiftMouse = false; // e.g., Shift + LMB chord for HeavyAttack
};

struct PlayerControlBindings {
	ControlLayoutPreset preset = ControlLayoutPreset::ActionStyle;
	uint8_t moveForwardKey = hid_key::kW;
	uint8_t moveBackwardKey = hid_key::kS;
	uint8_t moveLeftKey = hid_key::kA;
	uint8_t moveRightKey = hid_key::kD;
	uint8_t altMoveForwardKey = hid_key::kUp;
	uint8_t altMoveBackwardKey = hid_key::kDown;
	uint8_t altMoveLeftKey = hid_key::kLeft;
	uint8_t altMoveRightKey = hid_key::kRight;
	std::array<ActionControlSlot, kPlayerActionCount> actions{};

	PlayerControlBindings() noexcept { applyPreset( ControlLayoutPreset::ActionStyle ); }

	[[nodiscard]] static constexpr size_t actionIndex( engine::character::PlayerAction a ) noexcept {
		return static_cast<size_t>( a );
	}

	void applyPreset( ControlLayoutPreset p ) noexcept {
		using engine::character::PlayerAction;
		using EGB = ExtendedGamepadButton;

		preset = p;
		actions = {};

		// Shared Keyboard + Mouse + Trackpad AAA defaults across all 17 actions:
		auto setSlot = [&]( PlayerAction a, ActionControlSlot slot ) noexcept {
			actions[actionIndex( a )] = slot;
		};

		// 0. Sprint
		setSlot( PlayerAction::Sprint, ActionControlSlot{
										   hid_key::kLeftShift,
										   hid_key::kNone,
										   kUnboundMouseButton,
										   kUnboundMouseButton,
										   extendedGamepadBit( EGB::LeftStickClick ),
										   extendedGamepadBit( EGB::PaddleL2 ),
										   false,
									   } );

		// 1. Dash (also fires on double-tap Sprint!)
		setSlot( PlayerAction::Dash, ActionControlSlot{
										 hid_key::kTab,
										 hid_key::kNone,
										 kUnboundMouseButton,
										 kUnboundMouseButton,
										 extendedGamepadBit( EGB::PaddleR2 ),
										 0u,
										 false,
									 } );

		// 2. Crouch
		setSlot( PlayerAction::Crouch, ActionControlSlot{
										   hid_key::kC,
										   hid_key::kLeftCtrl,
										   kUnboundMouseButton,
										   kUnboundMouseButton,
										   extendedGamepadBit( EGB::DPadDown ),
										   extendedGamepadBit( EGB::LeftTouchpadClick ),
										   false,
									   } );

		// 3. Jump
		setSlot( PlayerAction::Jump, ActionControlSlot{
										 hid_key::kSpace,
										 hid_key::kNone,
										 kUnboundMouseButton,
										 kUnboundMouseButton,
										 extendedGamepadBit( EGB::South ),
										 extendedGamepadBit( EGB::PaddleR1 ),
										 false,
									 } );

		// 4. VaultOrClimb
		setSlot( PlayerAction::VaultOrClimb, ActionControlSlot{
												 hid_key::kSpace,
												 hid_key::kF,
												 kUnboundMouseButton,
												 kUnboundMouseButton,
												 extendedGamepadBit( EGB::South ),
												 extendedGamepadBit( EGB::PaddleR1 ),
												 false,
											 } );

		// 5. DropOrRelease
		setSlot( PlayerAction::DropOrRelease, ActionControlSlot{
												  hid_key::kLeftAlt,
												  hid_key::kNone,
												  kUnboundMouseButton,
												  kUnboundMouseButton,
												  extendedGamepadBit( EGB::East ),
												  extendedGamepadBit( EGB::DPadDown ),
												  false,
											  } );

		// 6. Dodge (V / RightShift / Side Mouse X1; East / Back Paddle L1)
		setSlot( PlayerAction::Dodge, ActionControlSlot{
										  hid_key::kV,
										  hid_key::kRightShift,
										  static_cast<uint8_t>( MouseButton::X1 ),
										  kUnboundMouseButton,
										  extendedGamepadBit( EGB::East ),
										  extendedGamepadBit( EGB::PaddleL1 ),
										  false,
									  } );

		// 7..10. Combat attacks (preset-differentiated on gamepad!)
		if ( p == ControlLayoutPreset::ActionStyle ) {
			setSlot( PlayerAction::PrimaryAttack, ActionControlSlot{
													  hid_key::kNone,
													  hid_key::kNone,
													  static_cast<uint8_t>( MouseButton::Left ),
													  kUnboundMouseButton,
													  extendedGamepadBit( EGB::West ),
													  0u,
													  false,
												  } );
			setSlot( PlayerAction::HeavyAttack, ActionControlSlot{
													hid_key::kR,
													hid_key::kNone,
													static_cast<uint8_t>( MouseButton::Left ),
													static_cast<uint8_t>( MouseButton::X2 ),
													extendedGamepadBit( EGB::North ),
													0u,
													true, // Shift + LMB chord
												} );
			setSlot( PlayerAction::SweepOrSpecial, ActionControlSlot{
													   hid_key::kDigit1,
													   hid_key::kNone,
													   kUnboundMouseButton,
													   kUnboundMouseButton,
													   extendedGamepadBit( EGB::RightBumper ),
													   0u,
													   false,
												   } );
			setSlot( PlayerAction::LungeOrStab, ActionControlSlot{
													hid_key::kDigit2,
													hid_key::kNone,
													kUnboundMouseButton,
													kUnboundMouseButton,
													extendedGamepadBit( EGB::RightTriggerDigital ),
													0u,
													false,
												} );
			setSlot( PlayerAction::Interact, ActionControlSlot{
												 hid_key::kE,
												 hid_key::kNone,
												 kUnboundMouseButton,
												 kUnboundMouseButton,
												 extendedGamepadBit( EGB::DPadUp ),
												 extendedGamepadBit( EGB::TouchpadClick | EGB::RightTouchpadClick ),
												 false,
											 } );
		} else {
			// ShoulderCombatStyle (Souls-like RB/R1 light, RT/R2 heavy, Y/Triangle interact)
			setSlot( PlayerAction::PrimaryAttack, ActionControlSlot{
													  hid_key::kNone,
													  hid_key::kNone,
													  static_cast<uint8_t>( MouseButton::Left ),
													  kUnboundMouseButton,
													  extendedGamepadBit( EGB::RightBumper ),
													  0u,
													  false,
												  } );
			setSlot( PlayerAction::HeavyAttack, ActionControlSlot{
													hid_key::kR,
													hid_key::kNone,
													static_cast<uint8_t>( MouseButton::Left ),
													static_cast<uint8_t>( MouseButton::X2 ),
													extendedGamepadBit( EGB::RightTriggerDigital ),
													0u,
													true, // Shift + LMB chord
												} );
			setSlot( PlayerAction::SweepOrSpecial, ActionControlSlot{
													   hid_key::kDigit1,
													   hid_key::kNone,
													   kUnboundMouseButton,
													   kUnboundMouseButton,
													   extendedGamepadBit( EGB::West ),
													   0u,
													   false,
												   } );
			setSlot( PlayerAction::LungeOrStab, ActionControlSlot{
													hid_key::kDigit2,
													hid_key::kNone,
													kUnboundMouseButton,
													kUnboundMouseButton,
													extendedGamepadBit( EGB::DPadUp ),
													0u,
													false,
												} );
			setSlot( PlayerAction::Interact, ActionControlSlot{
												 hid_key::kE,
												 hid_key::kNone,
												 kUnboundMouseButton,
												 kUnboundMouseButton,
												 extendedGamepadBit( EGB::North ),
												 extendedGamepadBit( EGB::TouchpadClick | EGB::RightTouchpadClick ),
												 false,
											 } );
		}

		// 11. ParryOrBlock
		setSlot( PlayerAction::ParryOrBlock, ActionControlSlot{
												 hid_key::kF,
												 hid_key::kNone,
												 static_cast<uint8_t>( MouseButton::Right ),
												 kUnboundMouseButton,
												 extendedGamepadBit( EGB::LeftBumper ),
												 extendedGamepadBit( EGB::LeftTriggerDigital ),
												 false,
											 } );

		// 12. LockOn
		setSlot( PlayerAction::LockOn, ActionControlSlot{
										   hid_key::kQ,
										   hid_key::kNone,
										   static_cast<uint8_t>( MouseButton::Middle ),
										   kUnboundMouseButton,
										   extendedGamepadBit( EGB::RightStickClick ),
										   0u,
										   false,
									   } );

		// 13. SwitchTargetLeft (plus Wheel / Right-Stick flick when locked on)
		setSlot( PlayerAction::SwitchTargetLeft, ActionControlSlot{
													 hid_key::kZ,
													 hid_key::kNone,
													 kUnboundMouseButton,
													 kUnboundMouseButton,
													 extendedGamepadBit( EGB::DPadLeft ),
													 0u,
													 false,
												 } );

		// 14. SwitchTargetRight (plus Wheel / Right-Stick flick when locked on)
		setSlot( PlayerAction::SwitchTargetRight, ActionControlSlot{
													  hid_key::kX,
													  hid_key::kNone,
													  kUnboundMouseButton,
													  kUnboundMouseButton,
													  extendedGamepadBit( EGB::DPadRight ),
													  0u,
													  false,
												  } );

		// 16. Pause
		setSlot( PlayerAction::Pause, ActionControlSlot{
										  hid_key::kEscape,
										  hid_key::kNone,
										  kUnboundMouseButton,
										  kUnboundMouseButton,
										  extendedGamepadBit( EGB::Start ),
										  0u,
										  false,
									  } );
	}

	[[nodiscard]] ControlLayoutPreset activePreset() const noexcept { return preset; }

	bool rebindKey( engine::character::PlayerAction action, uint8_t hidKeyCode,
					bool secondary = false ) noexcept {
		const size_t idx = actionIndex( action );
		if ( idx >= kPlayerActionCount ) {
			return false;
		}
		if ( secondary ) {
			actions[idx].secondaryKey = hidKeyCode;
		} else {
			actions[idx].primaryKey = hidKeyCode;
		}
		return true;
	}

	bool rebindKey( engine::character::PlayerAction action, KeyCode key, bool secondary = false ) noexcept {
		return rebindKey( action, static_cast<uint8_t>( key ), secondary );
	}

	bool rebindMouseButton( engine::character::PlayerAction action, MouseButton button,
							bool secondary = false ) noexcept {
		const size_t idx = actionIndex( action );
		if ( idx >= kPlayerActionCount ) {
			return false;
		}
		if ( secondary ) {
			actions[idx].altMouseButton = static_cast<uint8_t>( button );
		} else {
			actions[idx].mouseButton = static_cast<uint8_t>( button );
			actions[idx].chordShiftMouse = false;
		}
		return true;
	}

	bool rebindGamepadButton( engine::character::PlayerAction action, ExtendedGamepadButton buttons,
							  bool secondary = false ) noexcept {
		const size_t idx = actionIndex( action );
		if ( idx >= kPlayerActionCount ) {
			return false;
		}
		if ( secondary ) {
			actions[idx].altGamepadMask = extendedGamepadBit( buttons );
		} else {
			actions[idx].gamepadMask = extendedGamepadBit( buttons );
		}
		return true;
	}

	bool rebindGamepadButton( engine::character::PlayerAction action, GamepadButton button,
							  bool secondary = false ) noexcept {
		return rebindGamepadButton( action, fromStandardGamepadButton( button ), secondary );
	}

	bool clearBinding( engine::character::PlayerAction action ) noexcept {
		const size_t idx = actionIndex( action );
		if ( idx >= kPlayerActionCount ) {
			return false;
		}
		actions[idx] = ActionControlSlot{};
		return true;
	}

	[[nodiscard]] const ActionControlSlot& binding( engine::character::PlayerAction action ) const noexcept {
		static constexpr ActionControlSlot kEmpty{};
		const size_t idx = actionIndex( action );
		return ( idx < kPlayerActionCount ) ? actions[idx] : kEmpty;
	}

	[[nodiscard]] std::string_view glyphLabelForAction( engine::character::PlayerAction action,
														engine::character::ControllerFamily family ) const noexcept {
		using engine::character::ControllerFamily;
		using engine::character::PlayerAction;
		const size_t idx = actionIndex( action );
		if ( idx >= kPlayerActionCount ) {
			return "Unbound";
		}
		const ActionControlSlot& slot = actions[idx];

		if ( family == ControllerFamily::KeyboardMouse ) {
			if ( slot.mouseButton != kUnboundMouseButton ) {
				if ( slot.chordShiftMouse && slot.mouseButton == static_cast<uint8_t>( MouseButton::Left ) ) {
					return "Shift+LMB";
				}
				return mouseButtonLabel( static_cast<MouseButton>( slot.mouseButton ) );
			}
			if ( slot.primaryKey != hid_key::kNone ) {
				return hidKeyLabel( slot.primaryKey );
			}
			if ( slot.secondaryKey != hid_key::kNone ) {
				return hidKeyLabel( slot.secondaryKey );
			}
			return "Unbound";
		}

		if ( family == ControllerFamily::TrackpadKeyboard ) {
			if ( action == PlayerAction::HeavyAttack && slot.chordShiftMouse ) {
				return "Force Click";
			}
			if ( slot.mouseButton == static_cast<uint8_t>( MouseButton::Left ) ) {
				return "Trackpad Click";
			}
			if ( slot.mouseButton == static_cast<uint8_t>( MouseButton::Right ) ) {
				return "Two-Finger Click";
			}
			if ( slot.primaryKey != hid_key::kNone ) {
				return hidKeyLabel( slot.primaryKey );
			}
			if ( slot.secondaryKey != hid_key::kNone ) {
				return hidKeyLabel( slot.secondaryKey );
			}
			return "Unbound";
		}

		const uint32_t mask = ( slot.gamepadMask != 0u ) ? slot.gamepadMask : slot.altGamepadMask;
		if ( mask == 0u ) {
			return "Unbound";
		}
		return gamepadButtonLabel( static_cast<ExtendedGamepadButton>( mask ), family );
	}

	[[nodiscard]] std::string_view glyphLabelForAxis( engine::character::PlayerAxis2D axis,
													  engine::character::ControllerFamily family ) const noexcept {
		using engine::character::ControllerFamily;
		using engine::character::PlayerAxis2D;
		if ( axis == PlayerAxis2D::Move ) {
			if ( family == ControllerFamily::KeyboardMouse || family == ControllerFamily::TrackpadKeyboard ) {
				return "WASD";
			}
			return "Left Stick";
		}
		if ( axis == PlayerAxis2D::Look ) {
			if ( family == ControllerFamily::KeyboardMouse ) {
				return "Mouse";
			}
			if ( family == ControllerFamily::TrackpadKeyboard ) {
				return "Two-Finger Drag";
			}
			if ( family == ControllerFamily::Steam ) {
				return "Right Stick / R-Pad";
			}
			return "Right Stick";
		}
		return "Axis";
	}
};

// ============================================================================
// 5. `PlatformInputHub`: Lock-Free Hardware Hub -> `CharacterIntent` + `RawInputSnapshot`
// ============================================================================

struct ExtendedPlayerControlSignals {
	float braceLeft01 = 0.0f;
	float braceRight01 = 0.0f;
	bool parkourUpHeld = false;
	bool parkourDownHeld = false;
	bool proneTogglePressed = false;
	bool slidePressed = false;
	bool quickTurn180Pressed = false;
	bool grapplePressed = false;
	bool grappleHeld = false;
	bool boostHeld = false;
	bool quickBoostPressed = false;
	bool assaultBoostHeld = false;
	bool glideHeld = false;
	float verticalAxis = 0.0f; // [-1, +1] swim / flight up-down
};

class PlatformInputHub {
	struct ActionRuntimeState {
		bool down = false;
		bool prevDown = false;
		bool pressedThisTick = false;
		bool releasedThisTick = false;
		bool heldPastThreshold = false;
		bool doubleTappedThisTick = false;
		float heldSec = 0.0f;
		double lastPressTimestampSec = -10.0;
		bool buffered = false;
		double bufferExpiresAtSec = -10.0;
	};

	PlatformInputHubConfig cfg_{};
	LockFreeInputRing eventRing_{ 1024u };
	PlayerControlBindings bindings_{};
	std::vector<GamepadHardwareState> gamepads_{};
	uint32_t activeGamepadIndex_ = kInvalidGamepadSlot;

	ExtendedHardwareInputState state_{};
	RawInputSnapshot rawSnapshot_{};
	engine::character::CharacterIntent lastIntent_{};
	ExtendedPlayerControlSignals lastExtendedSignals_{};
	std::array<ActionRuntimeState, kPlayerActionCount> actionStates_{};

	// Engine Frontier CWNA damped Kalman 3-axis gyro filter (pitch X, yaw Y, roll Z)
	frontier::DampedKalmanAxis1D gyroKalmanX_{};
	frontier::DampedKalmanAxis1D gyroKalmanY_{};
	frontier::DampedKalmanAxis1D gyroKalmanZ_{};
	V3 filteredGyroRadPerSec_{};

	// Engine Frontier DualSense-class adaptive trigger & dual-LRA voice-coil haptics synthesizers
	frontier::AdaptiveTriggerSynthesizer triggerSynth_{};
	frontier::HdVoiceCoilHapticsSynth voiceCoilSynth_{};

	// Sub-frame transient press latches so fast press+release within one frame never drops!
	std::array<uint64_t, 4> framePressedKeys_{};
	uint8_t framePressedMouseButtons_ = 0u;
	uint32_t framePressedGamepadButtons_ = 0u;
	bool deltasConsumed_ = false;

	// Controller UX & extended signal edge latches
	bool gamepadSprintLatched_ = false;
	int8_t rightStickFlickLatch_ = 0;
	double lastTickNowSec_ = 0.0;
	bool prevCrouchHeldPastThreshold_ = false;
	bool prevProneKeyDown_ = false;
	bool prevQuickTurnDown_ = false;
	bool prevGrappleDown_ = false;

	// Pending gain-scaled haptic output ready for platform host delivery
	ControllerHapticOutput pendingHaptics_{};
	ControllerHapticOutput lastSubmittedHaptics_{};
	bool hasPendingHaptics_ = false;
	bool hasPendingTriggerProfile_ = false;

	void resetGyroKalmanFilters() noexcept {
		gyroKalmanX_.reset();
		gyroKalmanY_.reset();
		gyroKalmanZ_.reset();
		filteredGyroRadPerSec_ = V3{ 0.0f, 0.0f, 0.0f };
	}

	void clearFrameDeltas() noexcept {
		state_.mouseDeltaPx = V2{ 0.0f, 0.0f };
		state_.mouseWheelDelta = 0.0f;
		state_.trackpad.clearFrameDeltas();
		framePressedKeys_.fill( 0ull );
		framePressedMouseButtons_ = 0u;
		framePressedGamepadButtons_ = 0u;
		for ( auto& gp : gamepads_ ) {
			gp.leftTouchpadDelta = V2{ 0.0f, 0.0f };
			gp.rightTouchpadDelta = V2{ 0.0f, 0.0f };
		}
		deltasConsumed_ = false;
	}

	static void applyDefaultCapabilities( GamepadHardwareState& gp, uint8_t explicitFlags ) noexcept {
		using engine::character::ControllerFamily;
		using platform_input_detail::containsAsciiCaseInsensitive;

		gp.hasGyro = ( explicitFlags & kGamepadCapGyro ) != 0u;
		gp.hasAdaptiveTriggers = ( explicitFlags & kGamepadCapAdaptiveTriggers ) != 0u;
		gp.hasImpulseTriggers = ( explicitFlags & kGamepadCapImpulseTriggers ) != 0u;
		gp.hasDualTouchpads = ( explicitFlags & kGamepadCapDualTouchpads ) != 0u;
		gp.hasBackPaddles = ( explicitFlags & kGamepadCapBackPaddles ) != 0u;

		const std::string_view name = gp.displayNameView();
		switch ( gp.family ) {
			case ControllerFamily::Steam:
				gp.hasGyro = true;
				gp.hasDualTouchpads = true;
				gp.hasBackPaddles = true;
				break;
			case ControllerFamily::PlayStation:
				gp.hasGyro = true;
				if ( gp.productId == 0x0CE6u || gp.productId == 0x0DF2u ||
					 containsAsciiCaseInsensitive( name, "DualSense" ) ) {
					gp.hasAdaptiveTriggers = true;
				}
				if ( gp.productId == 0x0DF2u || containsAsciiCaseInsensitive( name, "Edge" ) ) {
					gp.hasBackPaddles = true;
				}
				break;
			case ControllerFamily::Xbox:
				gp.hasImpulseTriggers = true;
				if ( gp.productId == 0x02E3u || gp.productId == 0x0B00u || gp.productId == 0x0B05u ||
					 gp.productId == 0x0B22u || containsAsciiCaseInsensitive( name, "Elite" ) ) {
					gp.hasBackPaddles = true;
				}
				break;
			case ControllerFamily::SwitchPro:
				gp.hasGyro = true;
				break;
			case ControllerFamily::KeyboardMouse:
			case ControllerFamily::TrackpadKeyboard:
			case ControllerFamily::GenericGamepad:
				break;
		}
	}

	void refreshConnectedGamepadSummary() noexcept {
		uint32_t count = 0u;
		uint32_t firstConnected = kInvalidGamepadSlot;
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( gamepads_.size() ); ++i ) {
			if ( gamepads_[i].connected ) {
				++count;
				if ( firstConnected == kInvalidGamepadSlot ) {
					firstConnected = i;
				}
			}
		}
		state_.connectedGamepadCount = count;
		if ( activeGamepadIndex_ >= static_cast<uint32_t>( gamepads_.size() ) ||
			 !gamepads_[activeGamepadIndex_].connected ) {
			activeGamepadIndex_ = firstConnected;
			if ( activeGamepadIndex_ != kInvalidGamepadSlot ) {
				state_.primaryGamepad = gamepads_[activeGamepadIndex_];
				if ( state_.activeFamily != engine::character::ControllerFamily::KeyboardMouse &&
					 state_.activeFamily != engine::character::ControllerFamily::TrackpadKeyboard ) {
					state_.activeFamily = gamepads_[activeGamepadIndex_].family;
				}
			} else {
				state_.primaryGamepad = GamepadHardwareState{};
				if ( state_.activeFamily != engine::character::ControllerFamily::KeyboardMouse &&
					 state_.activeFamily != engine::character::ControllerFamily::TrackpadKeyboard ) {
					state_.activeFamily = engine::character::ControllerFamily::KeyboardMouse;
				}
			}
		} else {
			state_.primaryGamepad = gamepads_[activeGamepadIndex_];
		}
	}

	uint32_t findGamepadSlotByDeviceId( uint32_t devId ) const noexcept {
		for ( uint32_t i = 0u; i < static_cast<uint32_t>( gamepads_.size() ); ++i ) {
			if ( gamepads_[i].connected && gamepads_[i].deviceId == devId ) {
				return i;
			}
		}
		return kInvalidGamepadSlot;
	}

	void applySingleEvent( const HardwareInputEvent& ev, double nowSec ) noexcept {
		using engine::character::ControllerFamily;
		const double evTime = ( ev.timestampSec >= 0.0 ) ? ev.timestampSec : nowSec;
		const double palmSec = static_cast<double>( cfg_.trackpadPalmRejectionMs ) * 1e-3;

		switch ( ev.kind ) {
			case HardwareInputEventKind::Key: {
				state_.windowFocused = true;
				state_.setKey( ev.keyCode, ev.pressed );
				if ( ev.pressed && !ev.isRepeat ) {
					platform_input_detail::setBit256( framePressedKeys_, ev.keyCode, true );
					state_.trackpad.lastKeyboardTimestampSec = evTime;
					if ( state_.activeFamily != ControllerFamily::TrackpadKeyboard ) {
						state_.activeFamily = ControllerFamily::KeyboardMouse;
					}
				}
				break;
			}
			case HardwareInputEventKind::MouseMove: {
				state_.windowFocused = true;
				const float dx = platform_input_detail::finiteOrZero( ev.deltaX );
				const float dy = platform_input_detail::finiteOrZero( ev.deltaY );
				state_.mousePosPx = V2{ platform_input_detail::finiteOrZero( ev.posX ),
										platform_input_detail::finiteOrZero( ev.posY ) };
				state_.mouseDeltaPx += V2{ dx, dy };
				const float distPx = std::hypot( dx, dy );
				if ( distPx >= cfg_.deviceSwitchMousePxThreshold ) {
					state_.activeFamily = ControllerFamily::KeyboardMouse;
				}
				break;
			}
			case HardwareInputEventKind::MouseButton: {
				state_.windowFocused = true;
				state_.setMouseButton( ev.mouseButton, ev.pressed );
				if ( ev.pressed ) {
					framePressedMouseButtons_ |= uint8_t( 1u << static_cast<uint8_t>( ev.mouseButton ) );
					const bool trackpadTapCandidate =
						( ev.mouseButton == MouseButton::Left || ev.mouseButton == MouseButton::Right );
					// Keep TrackpadKeyboard active for trackpad clicks right after a gesture; otherwise switch to KB+M.
					if ( !trackpadTapCandidate || state_.activeFamily != ControllerFamily::TrackpadKeyboard ||
						 ( evTime - state_.trackpad.lastGestureTimestampSec ) > 1.5 ) {
						state_.activeFamily = ControllerFamily::KeyboardMouse;
					}
				}
				break;
			}
			case HardwareInputEventKind::MouseWheel: {
				state_.windowFocused = true;
				const float w = platform_input_detail::finiteOrZero(
					( ev.scalarValue != 0.0f ) ? ev.scalarValue : ev.deltaY );
				state_.mouseWheelDelta += w;
				if ( std::fabs( w ) > 1e-4f ) {
					state_.activeFamily = ControllerFamily::KeyboardMouse;
				}
				break;
			}
			case HardwareInputEventKind::TrackpadScroll: {
				state_.windowFocused = true;
				state_.trackpad.isMomentumPhase = ev.isMomentumPhase;
				state_.trackpad.hasPreciseDeltas = ev.hasPreciseDeltas;
				if ( cfg_.trackpadFilterMomentumCoast && ev.isMomentumPhase ) {
					break;
				}
				const bool palmRejected =
					( palmSec > 0.0 ) && ( ( evTime - state_.trackpad.lastKeyboardTimestampSec ) < palmSec );
				if ( palmRejected ) {
					state_.trackpad.palmRejectedThisTick = true;
					break;
				}
				const float dx = platform_input_detail::finiteOrZero( ev.deltaX );
				const float dy = platform_input_detail::finiteOrZero( ev.deltaY );
				state_.trackpad.twoFingerDeltaPx += V2{ dx, dy };
				state_.trackpad.lastGestureTimestampSec = evTime;
				if ( std::hypot( dx, dy ) >= cfg_.deviceSwitchMousePxThreshold ) {
					state_.activeFamily = ControllerFamily::TrackpadKeyboard;
				}
				break;
			}
			case HardwareInputEventKind::TrackpadPinch: {
				state_.windowFocused = true;
				const bool palmRejected =
					( palmSec > 0.0 ) && ( ( evTime - state_.trackpad.lastKeyboardTimestampSec ) < palmSec );
				if ( palmRejected ) {
					state_.trackpad.palmRejectedThisTick = true;
					break;
				}
				const float mag = platform_input_detail::finiteOrZero( ev.scalarValue );
				state_.trackpad.pinchMagnificationDelta += mag;
				state_.trackpad.lastGestureTimestampSec = evTime;
				if ( std::fabs( mag ) > 0.005f ) {
					state_.activeFamily = ControllerFamily::TrackpadKeyboard;
				}
				break;
			}
			case HardwareInputEventKind::TrackpadRotate: {
				state_.windowFocused = true;
				const bool palmRejected =
					( palmSec > 0.0 ) && ( ( evTime - state_.trackpad.lastKeyboardTimestampSec ) < palmSec );
				if ( palmRejected ) {
					state_.trackpad.palmRejectedThisTick = true;
					break;
				}
				const float rot = platform_input_detail::finiteOrZero( ev.scalarValue );
				state_.trackpad.rotationDeltaRad += rot;
				state_.trackpad.lastGestureTimestampSec = evTime;
				if ( std::fabs( rot ) > 0.005f ) {
					state_.activeFamily = ControllerFamily::TrackpadKeyboard;
				}
				break;
			}
			case HardwareInputEventKind::TrackpadPressure: {
				state_.windowFocused = true;
				state_.trackpad.pressure01 = platform_input_detail::clamp01( ev.scalarValue );
				state_.trackpad.pressureStage = ev.pressureStage;
				if ( ev.pressureStage > 0u || state_.trackpad.pressure01 >= cfg_.steamTouchpadClickThreshold ) {
					state_.trackpad.lastGestureTimestampSec = evTime;
					state_.activeFamily = ControllerFamily::TrackpadKeyboard;
				}
				break;
			}
			case HardwareInputEventKind::GamepadConnected: {
				uint32_t slotIdx = findGamepadSlotByDeviceId( ev.deviceId );
				if ( slotIdx == kInvalidGamepadSlot ) {
					for ( uint32_t i = 0u; i < static_cast<uint32_t>( gamepads_.size() ); ++i ) {
						if ( !gamepads_[i].connected ) {
							slotIdx = i;
							break;
						}
					}
				}
				if ( slotIdx == kInvalidGamepadSlot ) {
					break; // Respects configured maxSimultaneousGamepads
				}
				GamepadHardwareState& gp = gamepads_[slotIdx];
				gp = GamepadHardwareState{};
				gp.deviceId = ev.deviceId;
				gp.connected = true;
				gp.vendorId = ev.vendorId;
				gp.productId = ev.productId;
				gp.family = ev.controllerFamily;
				gp.displayName = ev.deviceName;
				applyDefaultCapabilities( gp, ev.capabilityFlags );
				gp.lastActiveTimestampSec = evTime;
				if ( activeGamepadIndex_ == kInvalidGamepadSlot ) {
					activeGamepadIndex_ = slotIdx;
				}
				refreshConnectedGamepadSummary();
				break;
			}
			case HardwareInputEventKind::GamepadDisconnected: {
				const uint32_t slotIdx = findGamepadSlotByDeviceId( ev.deviceId );
				if ( slotIdx != kInvalidGamepadSlot ) {
					gamepads_[slotIdx] = GamepadHardwareState{};
					if ( activeGamepadIndex_ == slotIdx ) {
						activeGamepadIndex_ = kInvalidGamepadSlot;
						gamepadSprintLatched_ = false;
						resetGyroKalmanFilters();
					}
					refreshConnectedGamepadSummary();
				}
				break;
			}
			case HardwareInputEventKind::GamepadStateUpdate: {
				uint32_t slotIdx = findGamepadSlotByDeviceId( ev.deviceId );
				if ( slotIdx == kInvalidGamepadSlot && ev.deviceId == 0u &&
					 activeGamepadIndex_ < static_cast<uint32_t>( gamepads_.size() ) &&
					 gamepads_[activeGamepadIndex_].connected ) {
					slotIdx = activeGamepadIndex_;
				}
				if ( slotIdx == kInvalidGamepadSlot ) {
					break;
				}
				state_.windowFocused = true;
				GamepadHardwareState& gp = gamepads_[slotIdx];
				const uint32_t prevButtons = gp.buttonsMask;
				gp.buttonsMask = ev.buttonsMask;
				gp.leftStickRaw = V2{ std::clamp( platform_input_detail::finiteOrZero( ev.leftStickX ), -1.0f, 1.0f ),
									  std::clamp( platform_input_detail::finiteOrZero( ev.leftStickY ), -1.0f, 1.0f ) };
				gp.rightStickRaw =
					V2{ std::clamp( platform_input_detail::finiteOrZero( ev.rightStickX ), -1.0f, 1.0f ),
						std::clamp( platform_input_detail::finiteOrZero( ev.rightStickY ), -1.0f, 1.0f ) };
				gp.leftTriggerRaw = platform_input_detail::clamp01( ev.leftTrigger );
				gp.rightTriggerRaw = platform_input_detail::clamp01( ev.rightTrigger );
				gp.leftTouchpadPos = V2{ platform_input_detail::finiteOrZero( ev.leftTouchpadX ),
										 platform_input_detail::finiteOrZero( ev.leftTouchpadY ) };
				gp.leftTouchpadDelta += V2{ platform_input_detail::finiteOrZero( ev.leftTouchpadDeltaX ),
											platform_input_detail::finiteOrZero( ev.leftTouchpadDeltaY ) };
				gp.rightTouchpadPos = V2{ platform_input_detail::finiteOrZero( ev.rightTouchpadX ),
										  platform_input_detail::finiteOrZero( ev.rightTouchpadY ) };
				gp.rightTouchpadDelta += V2{ platform_input_detail::finiteOrZero( ev.rightTouchpadDeltaX ),
											 platform_input_detail::finiteOrZero( ev.rightTouchpadDeltaY ) };
				gp.gyroRadPerSec = V3{ platform_input_detail::finiteOrZero( ev.gyroX ),
									   platform_input_detail::finiteOrZero( ev.gyroY ),
									   platform_input_detail::finiteOrZero( ev.gyroZ ) };
				gp.accelG = V3{ platform_input_detail::finiteOrZero( ev.accelX ),
								platform_input_detail::finiteOrZero( ev.accelY ),
								platform_input_detail::finiteOrZero( ev.accelZ ) };

				const float lsMag = simd_length( gp.leftStickRaw );
				const float rsMag = simd_length( gp.rightStickRaw );
				const float padDelta = std::max( simd_length( gp.leftTouchpadDelta ),
												 simd_length( gp.rightTouchpadDelta ) );
				const bool activeSignal = ( gp.buttonsMask != 0u ) ||
										  ( lsMag >= cfg_.deviceSwitchStickThreshold ) ||
										  ( rsMag >= cfg_.deviceSwitchStickThreshold ) ||
										  ( gp.leftTriggerRaw >= cfg_.triggerDigitalThreshold ) ||
										  ( gp.rightTriggerRaw >= cfg_.triggerDigitalThreshold ) ||
										  ( padDelta > 0.02f );
				if ( activeSignal ) {
					if ( activeGamepadIndex_ != slotIdx ) {
						resetGyroKalmanFilters();
					}
					activeGamepadIndex_ = slotIdx;
					state_.activeFamily = gp.family;
					gp.lastActiveTimestampSec = evTime;
				}
				if ( activeGamepadIndex_ == slotIdx ) {
					framePressedGamepadButtons_ |= ( gp.buttonsMask & ~prevButtons );
					state_.primaryGamepad = gp;
				}
				break;
			}
			case HardwareInputEventKind::WindowFocusLost: {
				state_.windowFocused = false;
				state_.keyBits.fill( 0ull );
				state_.mouseButtons = 0u;
				state_.mouseDeltaPx = V2{ 0.0f, 0.0f };
				state_.mouseWheelDelta = 0.0f;
				state_.trackpad.clearFrameDeltas();
				state_.trackpad.pressure01 = 0.0f;
				state_.trackpad.pressureStage = 0u;
				framePressedKeys_.fill( 0ull );
				framePressedMouseButtons_ = 0u;
				framePressedGamepadButtons_ = 0u;
				gamepadSprintLatched_ = false;
				rightStickFlickLatch_ = 0;
				resetGyroKalmanFilters();
				for ( auto& gp : gamepads_ ) {
					if ( gp.connected ) {
						gp.clearDynamicInputs();
					}
				}
				refreshConnectedGamepadSummary();
				break;
			}
		}
	}

	[[nodiscard]] bool evalActionPhysical( const ActionControlSlot& slot, uint32_t effectiveGamepadMask,
										   bool shiftDown, bool suppressUnchordedLmb,
										   bool forceTouchHeavy ) const noexcept {
		if ( slot.primaryKey != hid_key::kNone && state_.keyDown( slot.primaryKey ) ) {
			return true;
		}
		if ( slot.secondaryKey != hid_key::kNone && state_.keyDown( slot.secondaryKey ) ) {
			return true;
		}
		if ( slot.mouseButton != kUnboundMouseButton ) {
			const bool mDown = state_.mouseDown( static_cast<MouseButton>( slot.mouseButton ) );
			if ( slot.chordShiftMouse ) {
				if ( mDown && shiftDown ) {
					return true;
				}
			} else if ( mDown ) {
				const bool isLmb = ( slot.mouseButton == static_cast<uint8_t>( MouseButton::Left ) );
				if ( !( isLmb && suppressUnchordedLmb ) ) {
					return true;
				}
			}
		}
		if ( slot.altMouseButton != kUnboundMouseButton &&
			 state_.mouseDown( static_cast<MouseButton>( slot.altMouseButton ) ) ) {
			return true;
		}
		if ( forceTouchHeavy ) {
			return true;
		}
		if ( slot.gamepadMask != 0u && ( effectiveGamepadMask & slot.gamepadMask ) != 0u ) {
			return true;
		}
		if ( slot.altGamepadMask != 0u && ( effectiveGamepadMask & slot.altGamepadMask ) != 0u ) {
			return true;
		}
		return false;
	}

	[[nodiscard]] bool evalActionTransientPress( const ActionControlSlot& slot, bool shiftDown,
												 bool suppressUnchordedLmb ) const noexcept {
		if ( slot.primaryKey != hid_key::kNone &&
			 platform_input_detail::bitDown256( framePressedKeys_, slot.primaryKey ) ) {
			return true;
		}
		if ( slot.secondaryKey != hid_key::kNone &&
			 platform_input_detail::bitDown256( framePressedKeys_, slot.secondaryKey ) ) {
			return true;
		}
		if ( slot.mouseButton != kUnboundMouseButton ) {
			const bool mPressed = ( framePressedMouseButtons_ & uint8_t( 1u << slot.mouseButton ) ) != 0u;
			if ( slot.chordShiftMouse ) {
				if ( mPressed && shiftDown ) {
					return true;
				}
			} else if ( mPressed ) {
				const bool isLmb = ( slot.mouseButton == static_cast<uint8_t>( MouseButton::Left ) );
				if ( !( isLmb && suppressUnchordedLmb ) ) {
					return true;
				}
			}
		}
		if ( slot.altMouseButton != kUnboundMouseButton &&
			 ( framePressedMouseButtons_ & uint8_t( 1u << slot.altMouseButton ) ) != 0u ) {
			return true;
		}
		if ( slot.gamepadMask != 0u && ( framePressedGamepadButtons_ & slot.gamepadMask ) != 0u ) {
			return true;
		}
		if ( slot.altGamepadMask != 0u && ( framePressedGamepadButtons_ & slot.altGamepadMask ) != 0u ) {
			return true;
		}
		return false;
	}

public:
	PlatformInputHub() { configure( PlatformInputHubConfig{} ); }
	explicit PlatformInputHub( const PlatformInputHubConfig& cfg ) { configure( cfg ); }

	PlatformInputHub( const PlatformInputHub& ) = delete;
	PlatformInputHub& operator=( const PlatformInputHub& ) = delete;

	void configure( const PlatformInputHubConfig& cfg ) {
		cfg_ = cfg;
		eventRing_.reset( cfg_.eventRingCapacity );
		const uint32_t padSlots = std::max<uint32_t>( 1u, cfg_.maxSimultaneousGamepads );
		gamepads_.assign( padSlots, GamepadHardwareState{} );
		activeGamepadIndex_ = kInvalidGamepadSlot;
		state_ = ExtendedHardwareInputState{};
		rawSnapshot_.clear();
		lastIntent_ = engine::character::CharacterIntent{};
		lastExtendedSignals_ = ExtendedPlayerControlSignals{};
		actionStates_ = {};

		// Initialize Engine Frontier CWNA gyro Kalman filters, adaptive trigger synth, and dual-LRA synth
		const frontier::AdaptiveHapticsAndSubframeInputConfig frontierCfg{};
		gyroKalmanX_.configure( frontierCfg.gyroKalmanProcessNoise, frontierCfg.gyroKalmanMeasurementNoise,
								frontierCfg.gyroAngularDamping );
		gyroKalmanY_.configure( frontierCfg.gyroKalmanProcessNoise, frontierCfg.gyroKalmanMeasurementNoise,
								frontierCfg.gyroAngularDamping );
		gyroKalmanZ_.configure( frontierCfg.gyroKalmanProcessNoise, frontierCfg.gyroKalmanMeasurementNoise,
								frontierCfg.gyroAngularDamping );
		resetGyroKalmanFilters();

		triggerSynth_.configure( frontierCfg );
		triggerSynth_.setProfile( frontier::TriggerSide::Left, frontier::AdaptiveTriggerProfile{} );
		triggerSynth_.setProfile( frontier::TriggerSide::Right, frontier::AdaptiveTriggerProfile{} );

		voiceCoilSynth_.configure( frontierCfg );
		voiceCoilSynth_.setContinuousCarrier( 0.0f, frontierCfg.hapticLraResonantHz, 0.0f,
											  frontierCfg.hapticLraResonantHz );

		framePressedKeys_.fill( 0ull );
		framePressedMouseButtons_ = 0u;
		framePressedGamepadButtons_ = 0u;
		deltasConsumed_ = false;
		gamepadSprintLatched_ = false;
		rightStickFlickLatch_ = 0;
		lastTickNowSec_ = 0.0;
		prevCrouchHeldPastThreshold_ = false;
		prevProneKeyDown_ = false;
		prevQuickTurnDown_ = false;
		prevGrappleDown_ = false;
		pendingHaptics_ = ControllerHapticOutput{};
		lastSubmittedHaptics_ = ControllerHapticOutput{};
		hasPendingHaptics_ = false;
		hasPendingTriggerProfile_ = false;
	}

	[[nodiscard]] const PlatformInputHubConfig& config() const noexcept { return cfg_; }

	// Wait-free SPSC hardware callback / test harness ingestion (zero locks, zero allocs).
	[[nodiscard]] bool pushEvent( const HardwareInputEvent& ev ) noexcept { return eventRing_.push( ev ); }

	// Drains queued lock-free hardware events into live state (zero allocs).
	uint32_t pump( double nowSec ) noexcept {
		if ( deltasConsumed_ ) {
			clearFrameDeltas();
		}
		uint32_t drained = 0u;
		HardwareInputEvent ev{};
		while ( eventRing_.pop( ev ) ) {
			applySingleEvent( ev, nowSec );
			++drained;
		}
		refreshConnectedGamepadSummary();
		return drained;
	}

	// Main per-tick update: drains ring, runs deadzones/curves, evaluates edges/holds/
	// double-taps/buffers, builds camera-relative CharacterIntent and RawInputSnapshot.
	// Strictly ZERO steady-state heap allocations!
	[[nodiscard]] engine::character::CharacterIntent
	update( double nowSec, float dtSec, float cameraYawRad,
			engine::character::HandAvailability handAvail = engine::character::HandAvailability::BothFree,
			bool lockOnCurrentlyActive = false ) noexcept {
		using engine::character::CharacterIntent;
		using engine::character::CombatRequestKind;
		using engine::character::DodgeKind;
		using engine::character::PlayerAction;

		const float dt = std::max( 0.0f, platform_input_detail::finiteOrZero( dtSec ) );
		const float safeYaw = platform_input_detail::finiteOrZero( cameraYawRad );
		lastTickNowSec_ = nowSec;

		(void)pump( nowSec );

		// 1. Process primary gamepad sticks & triggers through shared InputActionSystem filters.
		V2 moveStick{ 0.0f, 0.0f };
		V2 lookStick{ 0.0f, 0.0f };
		float procLT = 0.0f;
		float procRT = 0.0f;
		uint32_t effectiveGamepadMask = 0u;
		const GamepadHardwareState* gp = activeGamepad();
		if ( gp != nullptr ) {
			moveStick = processStick2D( gp->leftStickRaw, cfg_.defaultMoveStick );
			lookStick = processStick2D( gp->rightStickRaw, cfg_.defaultLookStick );
			procLT = processTrigger1D( gp->leftTriggerRaw, cfg_.triggerInnerDeadZone, cfg_.triggerOuterDeadZone );
			procRT = processTrigger1D( gp->rightTriggerRaw, cfg_.triggerInnerDeadZone, cfg_.triggerOuterDeadZone );
			effectiveGamepadMask = gp->buttonsMask;
			if ( procLT >= cfg_.triggerDigitalThreshold ) {
				effectiveGamepadMask |= extendedGamepadBit( ExtendedGamepadButton::LeftTriggerDigital );
			}
			if ( procRT >= cfg_.triggerDigitalThreshold ) {
				effectiveGamepadMask |= extendedGamepadBit( ExtendedGamepadButton::RightTriggerDigital );
			}
		}

		// 2. Evaluate all 17 PlayerAction states (edges, holds, double-taps, action buffer).
		const bool shiftDown = state_.keyDown( hid_key::kLeftShift ) || state_.keyDown( hid_key::kRightShift );
		const auto& heavySlot = bindings_.binding( PlayerAction::HeavyAttack );
		const bool heavyChordActive = heavySlot.chordShiftMouse && shiftDown &&
									  heavySlot.mouseButton == static_cast<uint8_t>( MouseButton::Left ) &&
									  ( state_.mouseDown( MouseButton::Left ) ||
										( framePressedMouseButtons_ &
										  uint8_t( 1u << static_cast<uint8_t>( MouseButton::Left ) ) ) != 0u );
		const bool forceTouchHeavy = ( state_.trackpad.pressureStage >= 2u );

		for ( size_t i = 0u; i < kPlayerActionCount; ++i ) {
			const PlayerAction act = static_cast<PlayerAction>( i );
			const ActionControlSlot& slot = bindings_.actions[i];
			ActionRuntimeState& st = actionStates_[i];

			const bool isHeavy = ( act == PlayerAction::HeavyAttack );
			const bool currDown =
				evalActionPhysical( slot, effectiveGamepadMask, shiftDown, heavyChordActive,
									isHeavy && forceTouchHeavy );
			const bool transientPress = evalActionTransientPress( slot, shiftDown, heavyChordActive );

			const bool rising = ( currDown && !st.prevDown ) || ( !st.prevDown && transientPress );
			const bool falling = !currDown && st.prevDown;

			st.down = currDown;
			st.pressedThisTick = rising;
			st.releasedThisTick = falling;
			st.doubleTappedThisTick = false;

			if ( rising ) {
				if ( st.lastPressTimestampSec >= 0.0 &&
					 ( nowSec - st.lastPressTimestampSec ) <=
						 static_cast<double>( cfg_.doubleTapWindowSec ) + 1e-6 ) {
					st.doubleTappedThisTick = true;
					st.lastPressTimestampSec = -10.0;
				} else {
					st.lastPressTimestampSec = nowSec;
				}
				if ( cfg_.actionBufferWindowSec > 0.0f ) {
					st.buffered = true;
					st.bufferExpiresAtSec = nowSec + static_cast<double>( cfg_.actionBufferWindowSec );
				}
			}

			if ( currDown ) {
				st.heldSec += dt;
				st.heldPastThreshold = ( st.heldSec >= cfg_.holdThresholdSec );
			} else {
				st.heldSec = 0.0f;
				st.heldPastThreshold = false;
			}

			if ( st.buffered && nowSec > st.bufferExpiresAtSec + 1e-6 ) {
				st.buffered = false;
			}

			st.prevDown = currDown;
		}

		// 3. Combine keyboard WASD/Arrows + analog left stick into local [right, forward] axis.
		const float kbForward =
			( ( state_.keyDown( bindings_.moveForwardKey ) || state_.keyDown( bindings_.altMoveForwardKey ) )
				  ? 1.0f
				  : 0.0f ) -
			( ( state_.keyDown( bindings_.moveBackwardKey ) || state_.keyDown( bindings_.altMoveBackwardKey ) )
				  ? 1.0f
				  : 0.0f );
		const float kbRight =
			( ( state_.keyDown( bindings_.moveRightKey ) || state_.keyDown( bindings_.altMoveRightKey ) )
				  ? 1.0f
				  : 0.0f ) -
			( ( state_.keyDown( bindings_.moveLeftKey ) || state_.keyDown( bindings_.altMoveLeftKey ) )
				  ? 1.0f
				  : 0.0f );

		V2 moveLocal{ kbRight, kbForward };
		const float kbLen = simd_length( moveLocal );
		if ( kbLen > 1.0f ) {
			moveLocal *= ( 1.0f / kbLen );
		}
		if ( simd_length_squared( moveStick ) > simd_length_squared( moveLocal ) ) {
			moveLocal = moveStick;
		}
		const float moveLocalMag = std::min( 1.0f, simd_length( moveLocal ) );
		if ( simd_length( moveLocal ) > 1.0f ) {
			moveLocal *= ( 1.0f / simd_length( moveLocal ) );
		}

		// Project local (right, forward) into right-handed Z-up world XY (+X forward at yaw = 0).
		const float cy = std::cos( safeYaw );
		const float sy = std::sin( safeYaw );
		const V2 camForward{ cy, sy };
		const V2 camRight{ sy, -cy };
		V2 moveWorldXY = camForward * moveLocal.y + camRight * moveLocal.x;
		const float worldMag = simd_length( moveWorldXY );
		if ( worldMag > 1.0f ) {
			moveWorldXY *= ( 1.0f / worldMag );
		}

		// 4. Gamepad sprint latch (L3 press latches sprint while left stick exceeds sprint threshold).
		const float stickMag = simd_length( moveStick );
		if ( gp != nullptr ) {
			if ( wasActionPressed( PlayerAction::Sprint ) && stickMag >= cfg_.gamepadSprintStickThreshold ) {
				gamepadSprintLatched_ = true;
			}
			if ( stickMag < cfg_.gamepadSprintStickThreshold * 0.6f ) {
				gamepadSprintLatched_ = false;
			}
		} else {
			gamepadSprintLatched_ = false;
		}

		// 5. Combine all camera/look sources into smooth `lookDeltaRad` = { yawDelta, pitchDelta }.
		float lookYawRad = 0.0f;
		float lookPitchRad = 0.0f;

		// 5a. Mouse raw delta
		lookYawRad += state_.mouseDeltaPx.x * cfg_.mouseLookSensitivityRadPerPx;
		lookPitchRad +=
			( cfg_.mouseInvertY ? -state_.mouseDeltaPx.y : state_.mouseDeltaPx.y ) *
			cfg_.mouseLookSensitivityRadPerPx;

		// 5b. Apple Trackpad two-finger orbit
		if ( cfg_.trackpadTwoFingerOrbitEnabled ) {
			lookYawRad += state_.trackpad.twoFingerDeltaPx.x * cfg_.trackpadLookSensitivityRadPerPx;
			lookPitchRad += ( cfg_.trackpadInvertY ? -state_.trackpad.twoFingerDeltaPx.y
												   : state_.trackpad.twoFingerDeltaPx.y ) *
							cfg_.trackpadLookSensitivityRadPerPx;
		}

		// 5c. Gamepad right stick
		lookYawRad += lookStick.x * cfg_.gamepadLookRateRadPerSec * dt;
		lookPitchRad += ( cfg_.gamepadInvertY ? -lookStick.y : lookStick.y ) * cfg_.gamepadLookRateRadPerSec * dt;

		// 5d. Steam Controller / Steam Deck right capacitive touchpad (and DualSense touchpad delta)
		if ( gp != nullptr ) {
			lookYawRad += gp->rightTouchpadDelta.x * cfg_.steamTouchpadLookSensitivityRad;
			lookPitchRad += ( cfg_.gamepadInvertY ? -gp->rightTouchpadDelta.y : gp->rightTouchpadDelta.y ) *
							cfg_.steamTouchpadLookSensitivityRad;

			// 5e. 6-axis IMU gyro aim filtered through Engine Frontier CWNA DampedKalmanAxis1D
			if ( gp->hasGyro ) {
				if ( dt > 0.0f || !gyroKalmanX_.initialized() ) {
					const double gyroDt = ( dt > 1e-6f ) ? static_cast<double>( dt ) : ( 1.0 / 60.0 );
					gyroKalmanX_.update( static_cast<double>( gp->gyroRadPerSec.x ), gyroDt );
					gyroKalmanY_.update( static_cast<double>( gp->gyroRadPerSec.y ), gyroDt );
					gyroKalmanZ_.update( static_cast<double>( gp->gyroRadPerSec.z ), gyroDt );
				}
				filteredGyroRadPerSec_ = V3{
					platform_input_detail::finiteOrZero( static_cast<float>( gyroKalmanX_.position() ) ),
					platform_input_detail::finiteOrZero( static_cast<float>( gyroKalmanY_.position() ) ),
					platform_input_detail::finiteOrZero( static_cast<float>( gyroKalmanZ_.position() ) ),
				};

				if ( cfg_.gyroAimEnabled ) {
					const float gyroMag = simd_length( filteredGyroRadPerSec_ );
					if ( gyroMag > cfg_.gyroDeadzoneRadPerSec && std::isfinite( gyroMag ) ) {
						const float effScale =
							( ( gyroMag - cfg_.gyroDeadzoneRadPerSec ) / gyroMag ) * cfg_.gyroAimSensitivity * dt;
						lookYawRad += filteredGyroRadPerSec_.y * effScale;
						lookPitchRad +=
							( cfg_.gamepadInvertY ? -filteredGyroRadPerSec_.x : filteredGyroRadPerSec_.x ) *
							effScale;
					}
				}
			} else {
				if ( gyroKalmanX_.initialized() ) {
					resetGyroKalmanFilters();
				}
				filteredGyroRadPerSec_ = V3{ 0.0f, 0.0f, 0.0f };
			}
		} else {
			if ( gyroKalmanX_.initialized() ) {
				resetGyroKalmanFilters();
			}
			filteredGyroRadPerSec_ = V3{ 0.0f, 0.0f, 0.0f };
		}

		// 6. Target switch & zoom delta
		int8_t switchTargetDir = 0;
		if ( wasActionPressed( PlayerAction::SwitchTargetLeft ) ) {
			switchTargetDir = -1;
		} else if ( wasActionPressed( PlayerAction::SwitchTargetRight ) ) {
			switchTargetDir = 1;
		}

		float zoomDelta = state_.trackpad.pinchMagnificationDelta * cfg_.trackpadPinchZoomScale;
		if ( lockOnCurrentlyActive ) {
			if ( switchTargetDir == 0 && std::fabs( state_.mouseWheelDelta ) > 0.05f ) {
				switchTargetDir = ( state_.mouseWheelDelta > 0.0f ) ? 1 : -1;
			}
			// Right-stick horizontal flick switches lock-on target once per flick.
			if ( lookStick.x >= 0.65f ) {
				if ( rightStickFlickLatch_ <= 0 ) {
					switchTargetDir = 1;
					rightStickFlickLatch_ = 1;
				}
			} else if ( lookStick.x <= -0.65f ) {
				if ( rightStickFlickLatch_ >= 0 ) {
					switchTargetDir = -1;
					rightStickFlickLatch_ = -1;
				}
			} else if ( std::fabs( lookStick.x ) < 0.25f ) {
				rightStickFlickLatch_ = 0;
			}
		} else {
			rightStickFlickLatch_ = 0;
			zoomDelta += state_.mouseWheelDelta * cfg_.mouseWheelZoomScale;
		}

		// 7. Build normalized CharacterIntent
		CharacterIntent intent{};
		intent.moveWorldXY = moveWorldXY;
		intent.moveMagnitude01 = moveLocalMag;
		if ( lockOnCurrentlyActive ) {
			intent.desiredFacingYawRad = safeYaw;
			intent.hasExplicitFacing = true;
		} else if ( moveLocalMag > 1e-4f ) {
			intent.desiredFacingYawRad = std::atan2( moveWorldXY.y, moveWorldXY.x );
			intent.hasExplicitFacing = false;
		} else {
			intent.desiredFacingYawRad = safeYaw;
			intent.hasExplicitFacing = false;
		}

		intent.lookDeltaRad = V2{ platform_input_detail::finiteOrZero( lookYawRad ),
								  platform_input_detail::finiteOrZero( lookPitchRad ) };
		intent.zoomDelta = platform_input_detail::finiteOrZero( zoomDelta );

		intent.sprintHeld =
			isActionDown( PlayerAction::Sprint ) ||
			( gamepadSprintLatched_ && stickMag >= cfg_.gamepadSprintStickThreshold );
		intent.dashPressed =
			wasActionPressed( PlayerAction::Dash ) || wasActionDoubleTapped( PlayerAction::Sprint );
		intent.crouchHeld = isActionDown( PlayerAction::Crouch );
		intent.crouchTogglePressed = wasActionPressed( PlayerAction::Crouch );

		intent.jumpPressed = wasActionPressed( PlayerAction::Jump );
		intent.jumpHeld = isActionDown( PlayerAction::Jump );
		intent.traversalPressed = wasActionPressed( PlayerAction::VaultOrClimb );
		intent.dropOrReleasePressed = wasActionPressed( PlayerAction::DropOrRelease );
		intent.climbVerticalAxis = std::clamp( moveLocal.y, -1.0f, 1.0f );
		intent.shimmyLateralAxis = std::clamp( moveLocal.x, -1.0f, 1.0f );

		intent.dodgePressed = wasActionPressed( PlayerAction::Dodge );
		if ( intent.dodgePressed && lockOnCurrentlyActive ) {
			if ( moveLocal.y < -0.35f && std::fabs( moveLocal.x ) <= 0.45f ) {
				intent.explicitDodgeKind = DodgeKind::Backstep;
			} else if ( moveLocal.x < -0.35f ) {
				intent.explicitDodgeKind = DodgeKind::SidestepLeft;
			} else if ( moveLocal.x > 0.35f ) {
				intent.explicitDodgeKind = DodgeKind::SidestepRight;
			} else if ( moveLocalMag < 0.15f ) {
				intent.explicitDodgeKind = DodgeKind::Backstep;
			} else {
				intent.explicitDodgeKind = DodgeKind::Roll;
			}
		} else {
			intent.explicitDodgeKind = DodgeKind::None;
		}

		intent.blockHeld = isActionDown( PlayerAction::ParryOrBlock );
		if ( wasActionPressed( PlayerAction::ParryOrBlock ) ) {
			intent.combatRequest = CombatRequestKind::Parry;
		} else if ( wasActionPressed( PlayerAction::LungeOrStab ) ) {
			intent.combatRequest = ( lockOnCurrentlyActive && moveLocalMag < 0.25f )
									   ? CombatRequestKind::PrecisionStab
									   : CombatRequestKind::Lunge;
		} else if ( wasActionPressed( PlayerAction::SweepOrSpecial ) ) {
			intent.combatRequest = CombatRequestKind::Sweep;
		} else if ( wasActionPressed( PlayerAction::HeavyAttack ) ) {
			intent.combatRequest = CombatRequestKind::HeavyCut;
		} else if ( wasActionPressed( PlayerAction::PrimaryAttack ) ) {
			intent.combatRequest = CombatRequestKind::PrimaryCut;
		} else if ( intent.blockHeld ) {
			intent.combatRequest = CombatRequestKind::BlockHold;
		} else {
			intent.combatRequest = CombatRequestKind::None;
		}

		intent.interactPressed = wasActionPressed( PlayerAction::Interact );
		intent.lockOnTogglePressed = wasActionPressed( PlayerAction::LockOn );
		intent.switchTargetDir = switchTargetDir;
		intent.handAvailability = handAvail;

		// 8. Populate ExtendedPlayerControlSignals for zero-boilerplate CharacterTickContext feeding.
		ExtendedPlayerControlSignals ext{};

		// Load / strap bracing from processed Left/Right Triggers or Q/E holds
		const float kbBraceLeft = state_.keyDown( hid_key::kQ ) ? 1.0f : 0.0f;
		const float kbBraceRight = state_.keyDown( hid_key::kE ) ? 1.0f : 0.0f;
		ext.braceLeft01 = platform_input_detail::clamp01( std::max( procLT, kbBraceLeft ) );
		ext.braceRight01 = platform_input_detail::clamp01( std::max( procRT, kbBraceRight ) );

		// Directional parkour intent (Jump = Parkour Up; Crouch / DropOrRelease = Parkour Down)
		ext.parkourUpHeld = isActionDown( PlayerAction::Jump );
		ext.parkourDownHeld =
			isActionDown( PlayerAction::DropOrRelease ) || isActionDown( PlayerAction::Crouch );

		// Prone toggle: dedicated Z key (when not locked on) or crossing Crouch holdThresholdSec
		const bool proneKeyDown = !lockOnCurrentlyActive && state_.keyDown( hid_key::kZ );
		const bool proneKeyTransient =
			!lockOnCurrentlyActive && platform_input_detail::bitDown256( framePressedKeys_, hid_key::kZ );
		const bool proneKeyRising =
			( proneKeyDown && !prevProneKeyDown_ ) || ( !prevProneKeyDown_ && proneKeyTransient );
		prevProneKeyDown_ = proneKeyDown;
		const bool crouchHeldPast = isActionHeldPastThreshold( PlayerAction::Crouch );
		const bool crouchHoldProneRising = crouchHeldPast && !prevCrouchHeldPastThreshold_;
		prevCrouchHeldPastThreshold_ = crouchHeldPast;
		ext.proneTogglePressed = proneKeyRising || crouchHoldProneRising;

		// Slide: pressing Crouch while sprinting or moving briskly
		ext.slidePressed =
			wasActionPressed( PlayerAction::Crouch ) && ( intent.sprintHeld || moveLocalMag >= 0.65f );

		// Quick-Turn 180: dedicated B key, X key (when not locked on), or gamepad Back + R3 click
		const bool r3Down = ( effectiveGamepadMask &
							  extendedGamepadBit( ExtendedGamepadButton::RightStickClick ) ) != 0u;
		const bool r3Transient = ( framePressedGamepadButtons_ &
								   extendedGamepadBit( ExtendedGamepadButton::RightStickClick ) ) != 0u;
		const bool kbQuickTurnDown =
			state_.keyDown( hid_key::kB ) || ( !lockOnCurrentlyActive && state_.keyDown( hid_key::kX ) );
		const bool kbQuickTurnTransient =
			platform_input_detail::bitDown256( framePressedKeys_, hid_key::kB ) ||
			( !lockOnCurrentlyActive && platform_input_detail::bitDown256( framePressedKeys_, hid_key::kX ) );
		const bool gpQuickTurnDown = !lockOnCurrentlyActive && ( moveLocal.y < -0.55f ) && r3Down;
		const bool gpQuickTurnTransient = !lockOnCurrentlyActive && ( moveLocal.y < -0.55f ) && r3Transient;
		const bool quickTurnDown = kbQuickTurnDown || gpQuickTurnDown;
		ext.quickTurn180Pressed =
			( quickTurnDown && !prevQuickTurnDown_ ) ||
			( !prevQuickTurnDown_ && ( kbQuickTurnTransient || gpQuickTurnTransient ) );
		prevQuickTurnDown_ = quickTurnDown;

		// Grapple: dedicated G key or gamepad LB+RB (L1+R1) chord
		const bool kbGrappleDown = state_.keyDown( hid_key::kG );
		const bool kbGrappleTransient = platform_input_detail::bitDown256( framePressedKeys_, hid_key::kG );
		const uint32_t lbRbMask =
			extendedGamepadBit( ExtendedGamepadButton::LeftBumper ) |
			extendedGamepadBit( ExtendedGamepadButton::RightBumper );
		const bool gpGrappleDown = ( effectiveGamepadMask & lbRbMask ) == lbRbMask;
		const bool gpGrappleTransient = ( framePressedGamepadButtons_ & lbRbMask ) == lbRbMask;
		const bool grappleDown = kbGrappleDown || gpGrappleDown;
		ext.grappleHeld = grappleDown;
		ext.grapplePressed =
			( grappleDown && !prevGrappleDown_ ) ||
			( !prevGrappleDown_ && ( kbGrappleTransient || gpGrappleTransient ) );
		prevGrappleDown_ = grappleDown;

		// Boost flight, Quick Boost, Assault Boost & Glide
		ext.glideHeld = isActionDown( PlayerAction::Jump );
		ext.boostHeld = intent.sprintHeld || isActionHeldPastThreshold( PlayerAction::Jump );
		ext.quickBoostPressed = intent.dashPressed || intent.dodgePressed;
		ext.assaultBoostHeld = isActionDown( PlayerAction::Dash ) || state_.keyDown( hid_key::kT );

		// 3D Swim / Boosted Flight vertical axis [-1, +1]
		const float vertUp =
			( isActionDown( PlayerAction::Jump ) || state_.keyDown( hid_key::kPageUp ) ) ? 1.0f : 0.0f;
		const float vertDown =
			( isActionDown( PlayerAction::Crouch ) || isActionDown( PlayerAction::DropOrRelease ) ||
			  state_.keyDown( hid_key::kPageDown ) )
				? 1.0f
				: 0.0f;
		ext.verticalAxis = std::clamp( vertUp - vertDown, -1.0f, 1.0f );

		lastExtendedSignals_ = ext;

		// 9. Refresh RawInputSnapshot for direct InputActionSystem interoperability.
		rawSnapshot_ = state_.toRawInputSnapshot();
		lastIntent_ = intent;
		deltasConsumed_ = true;
		return intent;
	}

	// Alias matching callers expecting `pollAndBuildIntent(...)`.
	[[nodiscard]] engine::character::CharacterIntent
	pollAndBuildIntent( double nowSec, float dtSec, float cameraYawRad,
						engine::character::HandAvailability handAvail =
							engine::character::HandAvailability::BothFree,
						bool lockOnCurrentlyActive = false ) noexcept {
		return update( nowSec, dtSec, cameraYawRad, handAvail, lockOnCurrentlyActive );
	}

	// ---- Device & Snapshot Queries ----

	[[nodiscard]] engine::character::ControllerFamily activeFamily() const noexcept {
		return state_.activeFamily;
	}

	[[nodiscard]] const GamepadHardwareState* activeGamepad() const noexcept {
		if ( activeGamepadIndex_ < static_cast<uint32_t>( gamepads_.size() ) &&
			 gamepads_[activeGamepadIndex_].connected ) {
			return &gamepads_[activeGamepadIndex_];
		}
		return nullptr;
	}

	[[nodiscard]] const GamepadHardwareState* gamepadSlot( uint32_t index ) const noexcept {
		if ( index < static_cast<uint32_t>( gamepads_.size() ) && gamepads_[index].connected ) {
			return &gamepads_[index];
		}
		return nullptr;
	}

	[[nodiscard]] const GamepadHardwareState* findGamepadByDeviceId( uint32_t deviceId ) const noexcept {
		const uint32_t idx = findGamepadSlotByDeviceId( deviceId );
		return ( idx != kInvalidGamepadSlot ) ? &gamepads_[idx] : nullptr;
	}

	[[nodiscard]] uint32_t connectedGamepadCount() const noexcept { return state_.connectedGamepadCount; }
	[[nodiscard]] uint32_t maxGamepadSlots() const noexcept {
		return static_cast<uint32_t>( gamepads_.size() );
	}
	[[nodiscard]] uint32_t eventRingCapacity() const noexcept { return eventRing_.capacity(); }
	[[nodiscard]] uint64_t droppedEventCount() const noexcept { return eventRing_.droppedCount(); }

	[[nodiscard]] const ExtendedHardwareInputState& hardwareState() const noexcept { return state_; }
	[[nodiscard]] const RawInputSnapshot& rawSnapshot() const noexcept { return rawSnapshot_; }
	[[nodiscard]] const engine::character::CharacterIntent& lastIntent() const noexcept { return lastIntent_; }
	[[nodiscard]] const ExtendedPlayerControlSignals& extendedControlSignals() const noexcept {
		return lastExtendedSignals_;
	}
	[[nodiscard]] ExtendedPlayerControlSignals buildExtendedControlSignals() const noexcept {
		return lastExtendedSignals_;
	}
	[[nodiscard]] V3 filteredGyroRadPerSec() const noexcept { return filteredGyroRadPerSec_; }
	[[nodiscard]] const TrackpadState& trackpadState() const noexcept { return state_.trackpad; }
	[[nodiscard]] bool isWindowFocused() const noexcept { return state_.windowFocused; }

	// ---- Action & Buffer Queries ----

	[[nodiscard]] bool isActionDown( engine::character::PlayerAction action ) const noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		return idx < kPlayerActionCount && actionStates_[idx].down;
	}

	[[nodiscard]] bool wasActionPressed( engine::character::PlayerAction action ) const noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		return idx < kPlayerActionCount && actionStates_[idx].pressedThisTick;
	}

	[[nodiscard]] bool wasActionReleased( engine::character::PlayerAction action ) const noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		return idx < kPlayerActionCount && actionStates_[idx].releasedThisTick;
	}

	[[nodiscard]] bool isActionHeldPastThreshold( engine::character::PlayerAction action ) const noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		return idx < kPlayerActionCount && actionStates_[idx].heldPastThreshold;
	}

	[[nodiscard]] bool wasActionDoubleTapped( engine::character::PlayerAction action ) const noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		return idx < kPlayerActionCount && actionStates_[idx].doubleTappedThisTick;
	}

	[[nodiscard]] float actionHeldSeconds( engine::character::PlayerAction action ) const noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		return ( idx < kPlayerActionCount ) ? actionStates_[idx].heldSec : 0.0f;
	}

	[[nodiscard]] bool hasBufferedAction( engine::character::PlayerAction action ) const noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		if ( idx >= kPlayerActionCount ) {
			return false;
		}
		const auto& st = actionStates_[idx];
		return st.buffered && lastTickNowSec_ <= st.bufferExpiresAtSec + 1e-6;
	}

	[[nodiscard]] bool consumeBufferedAction( engine::character::PlayerAction action ) noexcept {
		const size_t idx = PlayerControlBindings::actionIndex( action );
		if ( idx >= kPlayerActionCount ) {
			return false;
		}
		auto& st = actionStates_[idx];
		if ( !st.buffered ) {
			return false;
		}
		if ( lastTickNowSec_ > st.bufferExpiresAtSec + 1e-6 ) {
			st.buffered = false;
			return false;
		}
		st.buffered = false;
		return true;
	}

	// ---- Rebinding, Presets & UI Glyph Labels ----

	PlayerControlBindings& bindings() noexcept { return bindings_; }
	const PlayerControlBindings& bindings() const noexcept { return bindings_; }

	void applyPreset( ControlLayoutPreset preset ) noexcept { bindings_.applyPreset( preset ); }

	bool rebindKey( engine::character::PlayerAction action, uint8_t hidKeyCode,
					bool secondary = false ) noexcept {
		return bindings_.rebindKey( action, hidKeyCode, secondary );
	}

	bool rebindKey( engine::character::PlayerAction action, KeyCode key, bool secondary = false ) noexcept {
		return bindings_.rebindKey( action, key, secondary );
	}

	bool rebindMouseButton( engine::character::PlayerAction action, MouseButton button,
							bool secondary = false ) noexcept {
		return bindings_.rebindMouseButton( action, button, secondary );
	}

	bool rebindGamepadButton( engine::character::PlayerAction action, ExtendedGamepadButton buttons,
							  bool secondary = false ) noexcept {
		return bindings_.rebindGamepadButton( action, buttons, secondary );
	}

	bool rebindGamepadButton( engine::character::PlayerAction action, GamepadButton button,
							  bool secondary = false ) noexcept {
		return bindings_.rebindGamepadButton( action, button, secondary );
	}

	[[nodiscard]] std::string_view
	glyphLabelForAction( engine::character::PlayerAction action,
						 engine::character::ControllerFamily family ) const noexcept {
		return bindings_.glyphLabelForAction( action, family );
	}

	[[nodiscard]] std::string_view glyphLabelForAction( engine::character::PlayerAction action ) const noexcept {
		return bindings_.glyphLabelForAction( action, state_.activeFamily );
	}

	[[nodiscard]] std::string_view glyphLabelForAxis( engine::character::PlayerAxis2D axis,
													  engine::character::ControllerFamily family ) const noexcept {
		return bindings_.glyphLabelForAxis( axis, family );
	}

	// ---- Haptic Output Queue, Adaptive Trigger Synth & HD Voice-Coil LRA Synth (Lock-Free, 0 RT Allocs) ----

	void submitHaptics( const ControllerHapticOutput& cmd ) noexcept {
		ControllerHapticOutput scaled{};
		scaled.targetDeviceId = cmd.targetDeviceId;
		if ( cfg_.enableHaptics && cfg_.hapticMasterGain > 0.0f ) {
			const float gain = cfg_.hapticMasterGain;
			scaled.lowFreqMotor01 = platform_input_detail::clamp01( cmd.lowFreqMotor01 * gain );
			scaled.highFreqMotor01 = platform_input_detail::clamp01( cmd.highFreqMotor01 * gain );
			scaled.leftTriggerMotor01 = platform_input_detail::clamp01( cmd.leftTriggerMotor01 * gain );
			scaled.rightTriggerMotor01 = platform_input_detail::clamp01( cmd.rightTriggerMotor01 * gain );
			scaled.durationSec = std::max( 0.0f, platform_input_detail::finiteOrZero( cmd.durationSec ) );
			scaled.leftTriggerResistance01 =
				platform_input_detail::clamp01( cmd.leftTriggerResistance01 * gain );
			scaled.rightTriggerResistance01 =
				platform_input_detail::clamp01( cmd.rightTriggerResistance01 * gain );
			scaled.leftTriggerStartPos01 = platform_input_detail::clamp01( cmd.leftTriggerStartPos01 );
			scaled.rightTriggerStartPos01 = platform_input_detail::clamp01( cmd.rightTriggerStartPos01 );
		}

		// Drive Engine Frontier AdaptiveTriggerSynthesizer (DualSense-class LUT & analytical resistance)
		auto updateTriggerFromHaptics = [&]( frontier::TriggerSide side, float resistance01,
											 float startPos01 ) noexcept {
			frontier::AdaptiveTriggerProfile prof{};
			if ( resistance01 > 0.01f ) {
				prof.mode = frontier::AdaptiveTriggerMode::ContinuousResistance;
				prof.startPosition01 = std::clamp( startPos01, 0.0f, 0.95f );
				prof.endPosition01 = 1.0f;
				prof.baseForce01 = resistance01;
				prof.peakForce01 = resistance01;
			} else {
				prof.mode = frontier::AdaptiveTriggerMode::Off;
			}
			triggerSynth_.setProfile( side, prof );
		};
		updateTriggerFromHaptics( frontier::TriggerSide::Left, scaled.leftTriggerResistance01,
								  scaled.leftTriggerStartPos01 );
		updateTriggerFromHaptics( frontier::TriggerSide::Right, scaled.rightTriggerResistance01,
								  scaled.rightTriggerStartPos01 );

		// Drive Engine Frontier HdVoiceCoilHapticsSynth (dual-LRA resonant impulses, 0 RT allocs)
		if ( cfg_.enableHaptics && cfg_.hapticMasterGain > 0.0f ) {
			const float impulseDur = ( scaled.durationSec > 1e-4f )
										 ? std::clamp( scaled.durationSec, 0.005f, 2.0f )
										 : 0.06f;
			const float decayRate = std::clamp( 3.0f / impulseDur, 2.0f, 60.0f );

			if ( scaled.lowFreqMotor01 > 1e-3f ) {
				frontier::HapticImpulseDesc lowDesc{};
				lowDesc.amplitude01 = scaled.lowFreqMotor01;
				lowDesc.startFreqHz = 135.0f;
				lowDesc.endFreqHz = 85.0f;
				lowDesc.durationSec = impulseDur;
				lowDesc.decayRate = decayRate;
				lowDesc.panLR = -0.35f; // Emphasize left grip LRA with stereo body coupling
				voiceCoilSynth_.triggerImpulse( lowDesc );
			}
			if ( scaled.highFreqMotor01 > 1e-3f ) {
				frontier::HapticImpulseDesc highDesc{};
				highDesc.amplitude01 = scaled.highFreqMotor01;
				highDesc.startFreqHz = 280.0f;
				highDesc.endFreqHz = 175.0f;
				highDesc.durationSec = impulseDur;
				highDesc.decayRate = decayRate;
				highDesc.panLR = 0.35f; // Emphasize right grip LRA crisp transient
				voiceCoilSynth_.triggerImpulse( highDesc );
			}
			if ( scaled.leftTriggerMotor01 > 1e-3f ) {
				frontier::HapticImpulseDesc ltDesc{};
				ltDesc.amplitude01 = scaled.leftTriggerMotor01;
				ltDesc.startFreqHz = 240.0f;
				ltDesc.endFreqHz = 155.0f;
				ltDesc.durationSec = impulseDur;
				ltDesc.decayRate = decayRate;
				ltDesc.panLR = -1.0f; // Isolated left LRA channel
				voiceCoilSynth_.triggerImpulse( ltDesc );
			}
			if ( scaled.rightTriggerMotor01 > 1e-3f ) {
				frontier::HapticImpulseDesc rtDesc{};
				rtDesc.amplitude01 = scaled.rightTriggerMotor01;
				rtDesc.startFreqHz = 240.0f;
				rtDesc.endFreqHz = 155.0f;
				rtDesc.durationSec = impulseDur;
				rtDesc.decayRate = decayRate;
				rtDesc.panLR = 1.0f; // Isolated right LRA channel
				voiceCoilSynth_.triggerImpulse( rtDesc );
			}
		} else {
			voiceCoilSynth_.setContinuousCarrier( 0.0f, 165.0f, 0.0f, 165.0f );
		}

		lastSubmittedHaptics_ = scaled;
		pendingHaptics_ = scaled;
		hasPendingHaptics_ = true;
		hasPendingTriggerProfile_ = false;
	}

	void setAdaptiveTriggerProfile( frontier::TriggerSide side,
									const frontier::AdaptiveTriggerProfile& profile ) noexcept {
		if ( !cfg_.enableHaptics || cfg_.hapticMasterGain <= 0.0f ) {
			frontier::AdaptiveTriggerProfile off{};
			off.mode = frontier::AdaptiveTriggerMode::Off;
			triggerSynth_.setProfile( side, off );
		} else if ( std::fabs( cfg_.hapticMasterGain - 1.0f ) <= 1e-6f ) {
			triggerSynth_.setProfile( side, profile );
		} else {
			frontier::AdaptiveTriggerProfile scaled = profile;
			const float gain = cfg_.hapticMasterGain;
			scaled.baseForce01 = platform_input_detail::clamp01( profile.baseForce01 * gain );
			scaled.peakForce01 = platform_input_detail::clamp01( profile.peakForce01 * gain );
			scaled.postBreakForce01 = platform_input_detail::clamp01( profile.postBreakForce01 * gain );
			scaled.vibrationAmp01 = platform_input_detail::clamp01( profile.vibrationAmp01 * gain );
			scaled.materialStiffness = platform_input_detail::clamp01( profile.materialStiffness * gain );
			scaled.materialViscousDamping =
				platform_input_detail::clamp01( profile.materialViscousDamping * gain );
			scaled.materialFriction = platform_input_detail::clamp01( profile.materialFriction * gain );
			scaled.materialChatterAmp = platform_input_detail::clamp01( profile.materialChatterAmp * gain );
			triggerSynth_.setProfile( side, scaled );
		}
		hasPendingTriggerProfile_ = true;
	}

	[[nodiscard]] const frontier::AdaptiveTriggerSynthesizer& adaptiveTriggerSynthesizer() const noexcept {
		return triggerSynth_;
	}

	void renderHapticAudioBlock( std::span<float> outLeft, std::span<float> outRight,
								 std::span<const float> audioInL = {},
								 std::span<const float> audioInR = {} ) noexcept {
		if ( !cfg_.enableHaptics || cfg_.hapticMasterGain <= 0.0f ) {
			const size_t n = std::min( outLeft.size(), outRight.size() );
			for ( size_t i = 0u; i < n; ++i ) {
				outLeft[i] = 0.0f;
				outRight[i] = 0.0f;
			}
			return;
		}
		voiceCoilSynth_.renderStereoBlock( outLeft, outRight, audioInL, audioInR );
	}

	[[nodiscard]] const frontier::HdVoiceCoilHapticsSynth& voiceCoilHaptics() const noexcept {
		return voiceCoilSynth_;
	}

	[[nodiscard]] bool consumePendingHaptics( ControllerHapticOutput& out ) noexcept {
		if ( !hasPendingHaptics_ ) {
			return false;
		}
		out = pendingHaptics_;
		hasPendingHaptics_ = false;
		return true;
	}

	[[nodiscard]] bool consumePendingTriggerProfileUpdate() noexcept {
		if ( !hasPendingTriggerProfile_ ) {
			return false;
		}
		hasPendingTriggerProfile_ = false;
		return true;
	}

	[[nodiscard]] const ControllerHapticOutput& lastSubmittedHaptics() const noexcept {
		return lastSubmittedHaptics_;
	}
};

// ============================================================================
// 6. Native macOS `PlatformInputHost` (AppKit + GameController + CoreHaptics)
//    Strictly isolated inside `#ifdef __OBJC__` for pure C++20 portability.
// ============================================================================

#ifdef __OBJC__

class PlatformInputHost {
	struct HostGamepadSlot {
		uint32_t deviceId = 0u;
		bool active = false;
		GCController* controller = nil;
		bool prevPrimaryTouchActive = false;
		V2 prevPrimaryTouchPos{};
		bool prevSecondaryTouchActive = false;
		V2 prevSecondaryTouchPos{};
#if ORRA_PLATFORM_INPUT_HAS_COREHAPTICS
		CHHapticEngine* defaultHapticEngine = nil;
		CHHapticEngine* leftTriggerHapticEngine = nil;
		CHHapticEngine* rightTriggerHapticEngine = nil;
		bool defaultEngineStarted = false;
		bool leftTriggerEngineStarted = false;
		bool rightTriggerEngineStarted = false;
#endif
	};

	PlatformInputHub* hub_ = nullptr;
	std::vector<HostGamepadSlot> slots_{};
	uint32_t nextDeviceId_ = 1u;
	NSEventModifierFlags lastModifierFlags_ = 0;
	id<NSObject> connectObserver_ = nil;
	id<NSObject> disconnectObserver_ = nil;
	std::shared_ptr<std::atomic<bool>> alive_{};

	static std::string_view nsStringView( NSString* s ) noexcept {
		if ( s == nil ) {
			return {};
		}
		const char* utf8 = [s UTF8String];
		return ( utf8 != nullptr ) ? std::string_view( utf8 ) : std::string_view{};
	}

	static uint8_t detectCapabilities( GCController* controller ) noexcept {
		uint8_t caps = kGamepadCapNone;
		if ( controller == nil ) {
			return caps;
		}
		if ( controller.motion != nil ) {
			caps |= kGamepadCapGyro;
		}
		GCExtendedGamepad* gp = controller.extendedGamepad;
		if ( gp != nil ) {
			if ( @available( macOS 11.0, * ) ) {
				if ( [gp isKindOfClass:[GCXboxGamepad class]] ) {
					GCXboxGamepad* xbox = static_cast<GCXboxGamepad*>( gp );
					caps |= kGamepadCapImpulseTriggers;
					if ( xbox.paddleButton1 != nil || xbox.paddleButton2 != nil ||
						 xbox.paddleButton3 != nil || xbox.paddleButton4 != nil ) {
						caps |= kGamepadCapBackPaddles;
					}
				}
			}
			if ( @available( macOS 11.3, * ) ) {
				if ( [gp isKindOfClass:[GCDualSenseGamepad class]] ) {
					caps |= kGamepadCapAdaptiveTriggers;
					caps |= kGamepadCapGyro;
				}
			}
		}
		return caps;
	}

	void registerController( GCController* controller ) {
		if ( controller == nil || hub_ == nullptr ) {
			return;
		}
		// Skip duplicates if already tracked.
		for ( const auto& slot : slots_ ) {
			if ( slot.active && slot.controller == controller ) {
				return;
			}
		}
		HostGamepadSlot* dst = nullptr;
		for ( auto& slot : slots_ ) {
			if ( !slot.active ) {
				dst = &slot;
				break;
			}
		}
		if ( dst == nullptr ) {
			return; // Respects hub_->config().maxSimultaneousGamepads
		}

		*dst = HostGamepadSlot{};
		dst->deviceId = nextDeviceId_++;
		dst->active = true;
		dst->controller = controller;

		if ( @available( macOS 11.0, * ) ) {
			if ( controller.motion != nil && controller.motion.sensorsRequireManualActivation ) {
				controller.motion.sensorsActive = YES;
			}
#if ORRA_PLATFORM_INPUT_HAS_COREHAPTICS
			if ( controller.haptics != nil ) {
				dst->defaultHapticEngine =
					[controller.haptics createEngineWithLocality:GCHapticsLocalityDefault];
				NSSet<GCHapticsLocality>* locs = controller.haptics.supportedLocalities;
				if ( locs != nil && [locs containsObject:GCHapticsLocalityLeftTrigger] ) {
					dst->leftTriggerHapticEngine =
						[controller.haptics createEngineWithLocality:GCHapticsLocalityLeftTrigger];
				}
				if ( locs != nil && [locs containsObject:GCHapticsLocalityRightTrigger] ) {
					dst->rightTriggerHapticEngine =
						[controller.haptics createEngineWithLocality:GCHapticsLocalityRightTrigger];
				}
			}
#endif
		}

		const std::string_view cat = nsStringView( controller.productCategory );
		const std::string_view vend = nsStringView( controller.vendorName );
		const uint8_t caps = detectCapabilities( controller );
		HardwareInputEvent ev = HardwareInputEvent::makeGamepadConnected( dst->deviceId, 0u, 0u, cat, vend, caps );
		if ( ev.controllerFamily == engine::character::ControllerFamily::GenericGamepad &&
			 controller.extendedGamepad != nil ) {
			if ( @available( macOS 11.0, * ) ) {
				if ( [controller.extendedGamepad isKindOfClass:[GCXboxGamepad class]] ) {
					ev.controllerFamily = engine::character::ControllerFamily::Xbox;
				} else if ( [controller.extendedGamepad isKindOfClass:[GCDualShockGamepad class]] ) {
					ev.controllerFamily = engine::character::ControllerFamily::PlayStation;
				}
			}
			if ( @available( macOS 11.3, * ) ) {
				if ( [controller.extendedGamepad isKindOfClass:[GCDualSenseGamepad class]] ) {
					ev.controllerFamily = engine::character::ControllerFamily::PlayStation;
				}
			}
		}
		(void)hub_->pushEvent( ev );
	}

	void unregisterController( GCController* controller ) {
		if ( controller == nil ) {
			return;
		}
		for ( auto& slot : slots_ ) {
			if ( slot.active && slot.controller == controller ) {
				const uint32_t devId = slot.deviceId;
#if ORRA_PLATFORM_INPUT_HAS_COREHAPTICS
				if ( @available( macOS 11.0, * ) ) {
					if ( slot.defaultHapticEngine != nil ) {
						[slot.defaultHapticEngine stopWithCompletionHandler:nil];
					}
					if ( slot.leftTriggerHapticEngine != nil ) {
						[slot.leftTriggerHapticEngine stopWithCompletionHandler:nil];
					}
					if ( slot.rightTriggerHapticEngine != nil ) {
						[slot.rightTriggerHapticEngine stopWithCompletionHandler:nil];
					}
				}
#endif
				slot = HostGamepadSlot{};
				if ( hub_ != nullptr ) {
					(void)hub_->pushEvent( HardwareInputEvent::makeGamepadDisconnected( devId ) );
				}
				return;
			}
		}
	}

#if ORRA_PLATFORM_INPUT_HAS_COREHAPTICS
	static void playContinuousHaptic( CHHapticEngine* engine, bool& started, float intensity01,
									  float sharpness01, float durationSec ) {
		if ( engine == nil ) {
			return;
		}
		if ( @available( macOS 11.0, * ) ) {
			NSError* err = nil;
			if ( !started ) {
				started = ( [engine startAndReturnError:&err] == YES );
				if ( !started || err != nil ) {
					return;
				}
			}
			const float intensity = platform_input_detail::clamp01( intensity01 );
			const float sharpness = platform_input_detail::clamp01( sharpness01 );
			const double dur =
				static_cast<double>( std::clamp( platform_input_detail::finiteOrZero( durationSec ), 0.015f, 2.0f ) );
			if ( intensity <= 1e-3f ) {
				return;
			}
			CHHapticEventParameter* pInt = [[CHHapticEventParameter alloc]
				initWithParameterID:CHHapticEventParameterIDHapticIntensity
							  value:intensity];
			CHHapticEventParameter* pSharp = [[CHHapticEventParameter alloc]
				initWithParameterID:CHHapticEventParameterIDHapticSharpness
							  value:sharpness];
			CHHapticEvent* ev = [[CHHapticEvent alloc]
				initWithEventType:CHHapticEventTypeHapticContinuous
					   parameters:@[ pInt, pSharp ]
					 relativeTime:0.0
						 duration:dur];
			CHHapticPattern* pattern = [[CHHapticPattern alloc] initWithEvents:@[ ev ]
																	parameters:@[]
																		 error:&err];
			if ( pattern == nil || err != nil ) {
				return;
			}
			id<CHHapticPatternPlayer> player = [engine createPlayerWithPattern:pattern error:&err];
			if ( player == nil || err != nil ) {
				started = false;
				return;
			}
			if ( ![player startAtTime:CHHapticTimeImmediate error:&err] || err != nil ) {
				started = false;
			}
		}
	}
#endif

public:
	PlatformInputHost() = default;
	~PlatformInputHost() { detach(); }

	PlatformInputHost( const PlatformInputHost& ) = delete;
	PlatformInputHost& operator=( const PlatformInputHost& ) = delete;

	bool attach( PlatformInputHub& hub ) {
		detach();
		hub_ = &hub;
		slots_.assign( std::max<uint32_t>( 1u, hub.config().maxSimultaneousGamepads ), HostGamepadSlot{} );
		lastModifierFlags_ = 0;
		alive_ = std::make_shared<std::atomic<bool>>( true );

		NSNotificationCenter* nc = [NSNotificationCenter defaultCenter];
		std::shared_ptr<std::atomic<bool>> aliveToken = alive_;
		PlatformInputHost* self = this;

		connectObserver_ = [nc addObserverForName:GCControllerDidConnectNotification
										   object:nil
											queue:[NSOperationQueue mainQueue]
									   usingBlock:^( NSNotification* note ) {
										   if ( !aliveToken->load( std::memory_order_acquire ) ) {
											   return;
										   }
										   if ( [note.object isKindOfClass:[GCController class]] ) {
											   GCController* ctrl = static_cast<GCController*>( note.object );
											   self->registerController( ctrl );
										   }
									   }];

		disconnectObserver_ = [nc addObserverForName:GCControllerDidDisconnectNotification
											  object:nil
											   queue:[NSOperationQueue mainQueue]
										  usingBlock:^( NSNotification* note ) {
											  if ( !aliveToken->load( std::memory_order_acquire ) ) {
												  return;
											  }
											  if ( [note.object isKindOfClass:[GCController class]] ) {
												  GCController* ctrl = static_cast<GCController*>( note.object );
												  self->unregisterController( ctrl );
											  }
										  }];

		for ( GCController* existing in [GCController controllers] ) {
			registerController( existing );
		}
		return true;
	}

	void detach() {
		if ( alive_ ) {
			alive_->store( false, std::memory_order_release );
		}
		NSNotificationCenter* nc = [NSNotificationCenter defaultCenter];
		if ( connectObserver_ != nil ) {
			[nc removeObserver:connectObserver_];
			connectObserver_ = nil;
		}
		if ( disconnectObserver_ != nil ) {
			[nc removeObserver:disconnectObserver_];
			disconnectObserver_ = nil;
		}
#if ORRA_PLATFORM_INPUT_HAS_COREHAPTICS
		if ( @available( macOS 11.0, * ) ) {
			for ( auto& slot : slots_ ) {
				if ( slot.defaultHapticEngine != nil ) {
					[slot.defaultHapticEngine stopWithCompletionHandler:nil];
				}
				if ( slot.leftTriggerHapticEngine != nil ) {
					[slot.leftTriggerHapticEngine stopWithCompletionHandler:nil];
				}
				if ( slot.rightTriggerHapticEngine != nil ) {
					[slot.rightTriggerHapticEngine stopWithCompletionHandler:nil];
				}
			}
		}
#endif
		slots_.clear();
		hub_ = nullptr;
		lastModifierFlags_ = 0;
	}

	[[nodiscard]] bool isAttached() const noexcept { return hub_ != nullptr; }

	// ---- AppKit NSEvent* Ingestion (Zero-Lock Push Into PlatformInputHub) ----

	void handleKeyEvent( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr ) {
			return;
		}
		const NSEventType type = event.type;
		const bool pressed = ( type == NSEventTypeKeyDown );
		const bool released = ( type == NSEventTypeKeyUp );
		if ( !pressed && !released ) {
			return;
		}
		const uint8_t hid = translateMacVirtualKey( event.keyCode );
		if ( hid == hid_key::kNone ) {
			return;
		}
		const bool repeat = pressed && ( [event isARepeat] == YES );
		(void)hub_->pushEvent(
			HardwareInputEvent::makeKey( hid, pressed, static_cast<double>( event.timestamp ), repeat ) );
	}

	void handleFlagsChanged( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr ) {
			return;
		}
		const NSEventModifierFlags flags = event.modifierFlags;
		const uint16_t vk = event.keyCode;
		const double ts = static_cast<double>( event.timestamp );
		const uint8_t hid = translateMacVirtualKey( vk );

		auto emitMod = [&]( uint8_t code, bool down ) noexcept {
			if ( code != hid_key::kNone ) {
				(void)hub_->pushEvent( HardwareInputEvent::makeKey( code, down, ts, false ) );
			}
		};

		if ( vk == 0x38u || vk == 0x3Cu ) {
			const bool down = ( flags & NSEventModifierFlagShift ) != 0;
			emitMod( hid, down );
			if ( !down ) {
				emitMod( hid_key::kLeftShift, false );
				emitMod( hid_key::kRightShift, false );
			}
		} else if ( vk == 0x3Bu || vk == 0x3Eu ) {
			const bool down = ( flags & NSEventModifierFlagControl ) != 0;
			emitMod( hid, down );
			if ( !down ) {
				emitMod( hid_key::kLeftCtrl, false );
				emitMod( hid_key::kRightCtrl, false );
			}
		} else if ( vk == 0x3Au || vk == 0x3Du ) {
			const bool down = ( flags & NSEventModifierFlagOption ) != 0;
			emitMod( hid, down );
			if ( !down ) {
				emitMod( hid_key::kLeftAlt, false );
				emitMod( hid_key::kRightAlt, false );
			}
		} else if ( vk == 0x37u || vk == 0x36u ) {
			const bool down = ( flags & NSEventModifierFlagCommand ) != 0;
			emitMod( hid, down );
			if ( !down ) {
				emitMod( hid_key::kLeftGui, false );
				emitMod( hid_key::kRightGui, false );
			}
		} else if ( vk == 0x39u ) {
			emitMod( hid_key::kCapsLock, ( flags & NSEventModifierFlagCapsLock ) != 0 );
		} else {
			// Fallback diff on modifier mask if keyCode was synthetic.
			const NSEventModifierFlags diff = flags ^ lastModifierFlags_;
			if ( ( diff & NSEventModifierFlagShift ) != 0 ) {
				emitMod( hid_key::kLeftShift, ( flags & NSEventModifierFlagShift ) != 0 );
			}
			if ( ( diff & NSEventModifierFlagControl ) != 0 ) {
				emitMod( hid_key::kLeftCtrl, ( flags & NSEventModifierFlagControl ) != 0 );
			}
			if ( ( diff & NSEventModifierFlagOption ) != 0 ) {
				emitMod( hid_key::kLeftAlt, ( flags & NSEventModifierFlagOption ) != 0 );
			}
			if ( ( diff & NSEventModifierFlagCommand ) != 0 ) {
				emitMod( hid_key::kLeftGui, ( flags & NSEventModifierFlagCommand ) != 0 );
			}
		}
		lastModifierFlags_ = flags;
	}

	void handleMouseMoved( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr ) {
			return;
		}
		const NSPoint loc = event.locationInWindow;
		(void)hub_->pushEvent( HardwareInputEvent::makeMouseMove(
			static_cast<float>( loc.x ), static_cast<float>( loc.y ), static_cast<float>( event.deltaX ),
			static_cast<float>( event.deltaY ), static_cast<double>( event.timestamp ) ) );
	}

	void handleMouseButton( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr ) {
			return;
		}
		MouseButton btn = MouseButton::Left;
		bool pressed = false;
		switch ( event.type ) {
			case NSEventTypeLeftMouseDown:
				btn = MouseButton::Left;
				pressed = true;
				break;
			case NSEventTypeLeftMouseUp:
				btn = MouseButton::Left;
				pressed = false;
				break;
			case NSEventTypeRightMouseDown:
				btn = MouseButton::Right;
				pressed = true;
				break;
			case NSEventTypeRightMouseUp:
				btn = MouseButton::Right;
				pressed = false;
				break;
			case NSEventTypeOtherMouseDown:
			case NSEventTypeOtherMouseUp: {
				pressed = ( event.type == NSEventTypeOtherMouseDown );
				const NSInteger num = event.buttonNumber;
				if ( num == 2 ) {
					btn = MouseButton::Middle;
				} else if ( num == 3 ) {
					btn = MouseButton::X1;
				} else if ( num == 4 ) {
					btn = MouseButton::X2;
				} else {
					return;
				}
				break;
			}
			default:
				return;
		}
		(void)hub_->pushEvent(
			HardwareInputEvent::makeMouseButton( btn, pressed, static_cast<double>( event.timestamp ) ) );
	}

	void handleScrollWheel( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr ) {
			return;
		}
		const bool precise = ( event.hasPreciseScrollingDevices == YES );
		const bool momentum = ( event.momentumPhase != NSEventPhaseNone );
		const float dx = static_cast<float>( event.scrollingDeltaX );
		const float dy = static_cast<float>( event.scrollingDeltaY );
		const double ts = static_cast<double>( event.timestamp );
		if ( precise ) {
			(void)hub_->pushEvent( HardwareInputEvent::makeTrackpadScroll( dx, dy, momentum, true, ts ) );
		} else {
			(void)hub_->pushEvent( HardwareInputEvent::makeMouseWheel( dy, ts ) );
		}
	}

	void handleMagnify( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr || event.type != NSEventTypeMagnify ) {
			return;
		}
		(void)hub_->pushEvent( HardwareInputEvent::makeTrackpadPinch(
			static_cast<float>( event.magnification ), static_cast<double>( event.timestamp ) ) );
	}

	void handleRotate( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr || event.type != NSEventTypeRotate ) {
			return;
		}
		constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
		(void)hub_->pushEvent( HardwareInputEvent::makeTrackpadRotate(
			static_cast<float>( event.rotation ) * kDegToRad, static_cast<double>( event.timestamp ) ) );
	}

	void handlePressure( NSEvent* event ) noexcept {
		if ( event == nil || hub_ == nullptr || event.type != NSEventTypePressure ) {
			return;
		}
		const float p01 = platform_input_detail::clamp01( static_cast<float>( event.pressure ) );
		const uint8_t stage = static_cast<uint8_t>( std::clamp<NSInteger>( event.stage, 0, 255 ) );
		(void)hub_->pushEvent(
			HardwareInputEvent::makeTrackpadPressure( p01, stage, static_cast<double>( event.timestamp ) ) );
	}

	void handleFocusLost( double nowSec = -1.0 ) noexcept {
		lastModifierFlags_ = 0;
		if ( hub_ != nullptr ) {
			(void)hub_->pushEvent( HardwareInputEvent::makeWindowFocusLost( nowSec ) );
		}
	}

	void handleNSEvent( NSEvent* event ) noexcept {
		if ( event == nil ) {
			return;
		}
		switch ( event.type ) {
			case NSEventTypeKeyDown:
			case NSEventTypeKeyUp:
				handleKeyEvent( event );
				break;
			case NSEventTypeFlagsChanged:
				handleFlagsChanged( event );
				break;
			case NSEventTypeMouseMoved:
			case NSEventTypeLeftMouseDragged:
			case NSEventTypeRightMouseDragged:
			case NSEventTypeOtherMouseDragged:
				handleMouseMoved( event );
				break;
			case NSEventTypeLeftMouseDown:
			case NSEventTypeLeftMouseUp:
			case NSEventTypeRightMouseDown:
			case NSEventTypeRightMouseUp:
			case NSEventTypeOtherMouseDown:
			case NSEventTypeOtherMouseUp:
				handleMouseButton( event );
				break;
			case NSEventTypeScrollWheel:
				handleScrollWheel( event );
				break;
			case NSEventTypeMagnify:
				handleMagnify( event );
				break;
			case NSEventTypeRotate:
				handleRotate( event );
				break;
			case NSEventTypePressure:
				handlePressure( event );
				break;
			default:
				break;
		}
	}

	// ---- GameController.framework Polling & CoreHaptics Delivery ----

	void pollGamepads( double nowSec ) {
		if ( hub_ == nullptr ) {
			return;
		}
		using EGB = ExtendedGamepadButton;
		const float padClickThresh = hub_->config().steamTouchpadClickThreshold;

		for ( auto& slot : slots_ ) {
			if ( !slot.active || slot.controller == nil ) {
				continue;
			}
			GCExtendedGamepad* gp = slot.controller.extendedGamepad;
			if ( gp == nil ) {
				continue;
			}

			GamepadHardwareState st{};
			st.deviceId = slot.deviceId;
			st.connected = true;

			uint32_t mask = 0u;
			if ( gp.buttonA.isPressed ) {
				mask |= extendedGamepadBit( EGB::South );
			}
			if ( gp.buttonB.isPressed ) {
				mask |= extendedGamepadBit( EGB::East );
			}
			if ( gp.buttonX.isPressed ) {
				mask |= extendedGamepadBit( EGB::West );
			}
			if ( gp.buttonY.isPressed ) {
				mask |= extendedGamepadBit( EGB::North );
			}
			if ( gp.leftShoulder.isPressed ) {
				mask |= extendedGamepadBit( EGB::LeftBumper );
			}
			if ( gp.rightShoulder.isPressed ) {
				mask |= extendedGamepadBit( EGB::RightBumper );
			}
			if ( gp.leftThumbstickButton != nil && gp.leftThumbstickButton.isPressed ) {
				mask |= extendedGamepadBit( EGB::LeftStickClick );
			}
			if ( gp.rightThumbstickButton != nil && gp.rightThumbstickButton.isPressed ) {
				mask |= extendedGamepadBit( EGB::RightStickClick );
			}
			if ( gp.dpad.up.isPressed ) {
				mask |= extendedGamepadBit( EGB::DPadUp );
			}
			if ( gp.dpad.down.isPressed ) {
				mask |= extendedGamepadBit( EGB::DPadDown );
			}
			if ( gp.dpad.left.isPressed ) {
				mask |= extendedGamepadBit( EGB::DPadLeft );
			}
			if ( gp.dpad.right.isPressed ) {
				mask |= extendedGamepadBit( EGB::DPadRight );
			}
			if ( gp.buttonMenu.isPressed ) {
				mask |= extendedGamepadBit( EGB::Start );
			}
			if ( gp.buttonOptions != nil && gp.buttonOptions.isPressed ) {
				mask |= extendedGamepadBit( EGB::Select );
			}

			if ( @available( macOS 11.0, * ) ) {
				if ( gp.buttonHome != nil && gp.buttonHome.isPressed ) {
					mask |= extendedGamepadBit( EGB::Home );
				}
				if ( [gp isKindOfClass:[GCXboxGamepad class]] ) {
					GCXboxGamepad* xbox = static_cast<GCXboxGamepad*>( gp );
					if ( xbox.paddleButton1 != nil && xbox.paddleButton1.isPressed ) {
						mask |= extendedGamepadBit( EGB::PaddleR1 );
					}
					if ( xbox.paddleButton2 != nil && xbox.paddleButton2.isPressed ) {
						mask |= extendedGamepadBit( EGB::PaddleR2 );
					}
					if ( xbox.paddleButton3 != nil && xbox.paddleButton3.isPressed ) {
						mask |= extendedGamepadBit( EGB::PaddleL1 );
					}
					if ( xbox.paddleButton4 != nil && xbox.paddleButton4.isPressed ) {
						mask |= extendedGamepadBit( EGB::PaddleL2 );
					}
					if ( @available( macOS 12.0, * ) ) {
						if ( xbox.buttonShare != nil && xbox.buttonShare.isPressed ) {
							mask |= extendedGamepadBit( EGB::ShareOrCapture );
						}
					}
				}
			}

			// DualSense & DualShock 4 capacitive touchpad tracking
			GCControllerButtonInput* touchpadBtn = nil;
			GCControllerDirectionPad* padPrimary = nil;
			GCControllerDirectionPad* padSecondary = nil;
			if ( @available( macOS 11.3, * ) ) {
				if ( [gp isKindOfClass:[GCDualSenseGamepad class]] ) {
					GCDualSenseGamepad* ds = static_cast<GCDualSenseGamepad*>( gp );
					touchpadBtn = ds.touchpadButton;
					padPrimary = ds.touchpadPrimary;
					padSecondary = ds.touchpadSecondary;
				}
			}
			if ( touchpadBtn == nil ) {
				if ( @available( macOS 11.0, * ) ) {
					if ( [gp isKindOfClass:[GCDualShockGamepad class]] ) {
						GCDualShockGamepad* ds4 = static_cast<GCDualShockGamepad*>( gp );
						touchpadBtn = ds4.touchpadButton;
						padPrimary = ds4.touchpadPrimary;
						padSecondary = ds4.touchpadSecondary;
					}
				}
			}
			if ( touchpadBtn != nil && ( touchpadBtn.isPressed || touchpadBtn.value >= padClickThresh ) ) {
				mask |= extendedGamepadBit( EGB::TouchpadClick );
			}
			if ( padPrimary != nil ) {
				const V2 cur{ padPrimary.xAxis.value, padPrimary.yAxis.value };
				const bool touching = ( std::fabs( cur.x ) > 1e-4f || std::fabs( cur.y ) > 1e-4f );
				st.rightTouchpadPos = cur;
				if ( touching ) {
					mask |= extendedGamepadBit( EGB::RightTouchpadTouch );
					if ( slot.prevPrimaryTouchActive ) {
						st.rightTouchpadDelta = cur - slot.prevPrimaryTouchPos;
					}
				}
				slot.prevPrimaryTouchActive = touching;
				slot.prevPrimaryTouchPos = cur;
			}
			if ( padSecondary != nil ) {
				const V2 cur{ padSecondary.xAxis.value, padSecondary.yAxis.value };
				const bool touching = ( std::fabs( cur.x ) > 1e-4f || std::fabs( cur.y ) > 1e-4f );
				st.leftTouchpadPos = cur;
				if ( touching ) {
					mask |= extendedGamepadBit( EGB::LeftTouchpadTouch );
					if ( slot.prevSecondaryTouchActive ) {
						st.leftTouchpadDelta = cur - slot.prevSecondaryTouchPos;
					}
				}
				slot.prevSecondaryTouchActive = touching;
				slot.prevSecondaryTouchPos = cur;
			}

			st.buttonsMask = mask;
			st.leftStickRaw = V2{ gp.leftThumbstick.xAxis.value, gp.leftThumbstick.yAxis.value };
			st.rightStickRaw = V2{ gp.rightThumbstick.xAxis.value, gp.rightThumbstick.yAxis.value };
			st.leftTriggerRaw = gp.leftTrigger.value;
			st.rightTriggerRaw = gp.rightTrigger.value;

			// 6-axis IMU (DualSense / DualShock 4 / Switch Pro / Steam)
			GCMotion* motion = slot.controller.motion;
			if ( motion != nil ) {
				bool hasRot = true;
				if ( @available( macOS 11.0, * ) ) {
					hasRot = ( motion.hasRotationRate == YES );
				}
				if ( hasRot ) {
					const GCRotationRate rr = motion.rotationRate;
					st.gyroRadPerSec = V3{ static_cast<float>( rr.x ), static_cast<float>( rr.y ),
										   static_cast<float>( rr.z ) };
				}
				const GCAcceleration uacc = motion.userAcceleration;
				const GCAcceleration grav = motion.gravity;
				st.accelG = V3{ static_cast<float>( uacc.x + grav.x ), static_cast<float>( uacc.y + grav.y ),
								static_cast<float>( uacc.z + grav.z ) };
			}

			(void)hub_->pushEvent( HardwareInputEvent::makeGamepadStateUpdate( st, nowSec ) );
		}

		// Deliver any pending haptics or adaptive trigger profile updates queued in the hub to live hardware.
		ControllerHapticOutput hapticCmd{};
		if ( hub_->consumePendingHaptics( hapticCmd ) ) {
			applyHaptics( hapticCmd );
		} else if ( hub_->consumePendingTriggerProfileUpdate() ) {
			ControllerHapticOutput triggerOnlyCmd{};
			applyHaptics( triggerOnlyCmd );
		}
	}

	void poll( double nowSec ) { pollGamepads( nowSec ); }

	void applyHaptics( const ControllerHapticOutput& cmd ) {
		if ( hub_ == nullptr ) {
			return;
		}
		uint32_t targetId = cmd.targetDeviceId;
		if ( targetId == 0u ) {
			if ( const GamepadHardwareState* active = hub_->activeGamepad() ) {
				targetId = active->deviceId;
			}
		}

		for ( auto& slot : slots_ ) {
			if ( !slot.active || slot.controller == nil ) {
				continue;
			}
			if ( targetId != 0u && slot.deviceId != targetId ) {
				continue;
			}

#if ORRA_PLATFORM_INPUT_HAS_COREHAPTICS
			const float totalMotor = std::max( cmd.lowFreqMotor01, cmd.highFreqMotor01 );
			const float sumMotor = cmd.lowFreqMotor01 + cmd.highFreqMotor01;
			const float sharpness = ( sumMotor > 1e-4f ) ? ( cmd.highFreqMotor01 / sumMotor ) : 0.5f;
			if ( totalMotor > 1e-3f && cmd.durationSec > 0.0f ) {
				playContinuousHaptic( slot.defaultHapticEngine, slot.defaultEngineStarted, totalMotor,
									  sharpness, cmd.durationSec );
			}
			if ( cmd.leftTriggerMotor01 > 1e-3f && cmd.durationSec > 0.0f ) {
				playContinuousHaptic( slot.leftTriggerHapticEngine, slot.leftTriggerEngineStarted,
									  cmd.leftTriggerMotor01, 0.7f, cmd.durationSec );
			}
			if ( cmd.rightTriggerMotor01 > 1e-3f && cmd.durationSec > 0.0f ) {
				playContinuousHaptic( slot.rightTriggerHapticEngine, slot.rightTriggerEngineStarted,
									  cmd.rightTriggerMotor01, 0.7f, cmd.durationSec );
			}
#endif

			// DualSense adaptive trigger resistance driven by Engine Frontier AdaptiveTriggerSynthesizer (macOS 11.3+)
			if ( @available( macOS 11.3, * ) ) {
				GCExtendedGamepad* gp = slot.controller.extendedGamepad;
				if ( gp != nil && [gp isKindOfClass:[GCDualSenseGamepad class]] ) {
					GCDualSenseGamepad* ds = static_cast<GCDualSenseGamepad*>( gp );
					const auto& synth = hub_->adaptiveTriggerSynthesizer();
					for ( int sideIdx = 0; sideIdx < 2; ++sideIdx ) {
						const bool isLeft = ( sideIdx == 0 );
						GCDualSenseAdaptiveTrigger* trig = isLeft ? ds.leftTrigger : ds.rightTrigger;
						if ( trig == nil ) {
							continue;
						}
						const frontier::TriggerSide side =
							isLeft ? frontier::TriggerSide::Left : frontier::TriggerSide::Right;
						const float fbRes = platform_input_detail::clamp01(
							isLeft ? cmd.leftTriggerResistance01 : cmd.rightTriggerResistance01 );
						const float fbStart = platform_input_detail::clamp01(
							isLeft ? cmd.leftTriggerStartPos01 : cmd.rightTriggerStartPos01 );
						const frontier::AdaptiveTriggerProfile& prof = synth.profile( side );
						if ( prof.mode == frontier::AdaptiveTriggerMode::Off ) {
							if ( fbRes > 0.01f ) {
								[trig setModeFeedbackWithStartPosition:fbStart resistiveStrength:fbRes];
							} else {
								[trig setModeOff];
							}
							continue;
						}
						if ( prof.mode == frontier::AdaptiveTriggerMode::TriggerVibration ) {
							const float amp = platform_input_detail::clamp01(
								std::max( prof.vibrationAmp01, prof.peakForce01 ) );
							const float freqNorm =
								platform_input_detail::clamp01( prof.vibrationFreqHz / 60.0f );
							if ( amp > 0.01f ) {
								[trig setModeVibrationWithStartPosition:platform_input_detail::clamp01(
																			prof.startPosition01 )
															  amplitude:amp
															  frequency:std::max( 0.05f, freqNorm )];
							} else {
								[trig setModeOff];
							}
							continue;
						}
#if defined( __MAC_12_3 ) && __MAC_OS_X_VERSION_MAX_ALLOWED >= __MAC_12_3
						if ( @available( macOS 12.3, * ) ) {
							GCDualSenseAdaptiveTriggerPositionalResistiveStrengths lut{};
							constexpr size_t kPosCount =
								static_cast<size_t>( GCDualSenseAdaptiveTriggerDiscretePositionCount );
							(void)synth.sampleForceCurveLut( side, std::span<float>( lut.values, kPosCount ) );
							float peakRes = 0.0f;
							for ( size_t i = 0u; i < kPosCount; ++i ) {
								lut.values[i] = platform_input_detail::clamp01( lut.values[i] );
								peakRes = std::max( peakRes, lut.values[i] );
							}
							if ( peakRes > 0.01f ) {
								[trig setModeFeedbackWithResistiveStrengths:lut];
							} else {
								[trig setModeOff];
							}
							continue;
						}
#endif
						std::array<float, 16> lut{};
						(void)synth.sampleForceCurveLut( side, std::span<float>( lut ) );
						float peakRes = 0.0f;
						for ( float v : lut ) {
							peakRes = std::max( peakRes, platform_input_detail::clamp01( v ) );
						}
						if ( peakRes > 0.01f ) {
							[trig setModeFeedbackWithStartPosition:platform_input_detail::clamp01(
																	   prof.startPosition01 )
												 resistiveStrength:peakRes];
						} else {
							[trig setModeOff];
						}
					}
				}
			}

			if ( targetId != 0u ) {
				break;
			}
		}
	}

	[[nodiscard]] uint32_t connectedHostGamepadCount() const noexcept {
		uint32_t n = 0u;
		for ( const auto& s : slots_ ) {
			if ( s.active ) {
				++n;
			}
		}
		return n;
	}
};

#endif // __OBJC__

} // namespace engine::input
