#pragma once

#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Scene.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace engine::input {

using engine::core::V2;

// ============================================================================
// OrraMetal Rebindable Context-Stacked Input, Triggers, Action Buffer & Haptics
//
// - Device-agnostic raw input snapshot (keyboard 256-bit, mouse, dual-analog
//   gamepad) with Axial / Radial / ScaledRadial dead-zones and Linear /
//   Quadratic / Cubic / Exponential response curves.
// - Runtime rebindable InputBindingProfile + Priority Context Stack
//   (Gameplay, CombatLockOn, Climb, Dialogue, Menu, custom) with explicit
//   BlockAllLower / ConsumeBoundInputs / Passthrough conflict resolution.
// - Responsive Triggers: Pressed, Released, Down, Hold, Tap, DoubleTap, Chord
//   (with chord-first conflict suppression) + AAA Combat Input Action Buffering
//   (e.g. 150 ms parry/dodge/attack window firing on exact first legal frame!).
// - Procedural Haptics Synthesizer converting Combat/Destruction impulses into
//   dual-motor (low-freq/high-freq) + adaptive trigger resistance waveforms.
// - ZERO per-frame heap allocations on steady-state update()!
// ============================================================================

inline constexpr uint32_t kMaxActions = 64;
inline constexpr uint32_t kMaxAxes2D = 8;
inline constexpr uint32_t kMaxContexts = 16;
inline constexpr uint32_t kMaxBindingsPerContext = 48;
inline constexpr uint32_t kMaxHapticChannels = 16;
inline constexpr uint32_t kMaxConfiguredHapticChannels = 64;
inline constexpr float kInputTwoPi = 6.28318530717958647692f;

using ActionId = uint16_t;
using Axis2DId = uint16_t;
using ContextId = uint16_t;

inline constexpr ActionId kInvalidAction = UINT16_MAX;

enum class StandardContext : ContextId {
	Gameplay = 0,
	CombatLockOn = 1,
	Climb = 2,
	Dialogue = 3,
	Menu = 4,
};

enum class KeyCode : uint8_t {
	None = 0,
	A = 4,
	B = 5,
	C = 6,
	D = 7,
	E = 8,
	F = 9,
	G = 10,
	Q = 20,
	R = 21,
	S = 22,
	W = 26,
	Digit1 = 30,
	Digit2 = 31,
	Digit3 = 32,
	Digit4 = 33,
	Enter = 40,
	Escape = 41,
	Tab = 43,
	Space = 44,
	Right = 79,
	Left = 80,
	Down = 81,
	Up = 82,
	LeftCtrl = 224,
	LeftShift = 225,
	LeftAlt = 226,
};

enum class MouseButton : uint8_t {
	Left = 0,
	Right = 1,
	Middle = 2,
	X1 = 3,
	X2 = 4,
};

enum class GamepadButton : uint8_t {
	South = 0, // Cross / A
	East = 1,  // Circle / B
	West = 2,  // Square / X
	North = 3, // Triangle / Y
	LeftBumper = 4,
	RightBumper = 5,
	LeftStickClick = 6,
	RightStickClick = 7,
	DPadUp = 8,
	DPadDown = 9,
	DPadLeft = 10,
	DPadRight = 11,
	Start = 12,
	Select = 13,
};

enum class DeadZoneMode : uint8_t {
	Axial = 0,
	Radial = 1,
	ScaledRadial = 2,
};

enum class ResponseCurve : uint8_t {
	Linear = 0,
	Quadratic = 1,
	Cubic = 2,
	Exponential = 3,
};

struct StickConfig {
	DeadZoneMode deadZone = DeadZoneMode::ScaledRadial;
	ResponseCurve curve = ResponseCurve::Cubic;
	float innerDeadZone = 0.14f;
	float outerDeadZone = 0.96f;
	float exponent = 2.2f; // Used when curve == Exponential
	float sensitivity = 1.0f;

	[[nodiscard]] bool operator==( const StickConfig& ) const noexcept = default;
};

struct InputActionSystemConfig {
	StickConfig defaultStick{};
	float triggerInnerDeadZone = 0.05f;
	float triggerOuterDeadZone = 0.98f;
	float defaultAnalogThreshold = 0.45f;
	float combatEnergyNormJ = 180.0f;
	float destructionEnergyNormJ = 900.0f;
	float hapticSoftMixGain = 1.35f;
	uint32_t maxHapticChannels = kMaxHapticChannels;

	[[nodiscard]] static engine::core::ConfigResult<InputActionSystemConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		InputActionSystemConfig cfg{};
		r.requireObject( "default_stick", [&]( engine::core::ConfigReader& s ) {
			const std::string dz = s.requireString( "dead_zone_mode" );
			if ( dz == "axial" ) {
				cfg.defaultStick.deadZone = DeadZoneMode::Axial;
			} else if ( dz == "radial" ) {
				cfg.defaultStick.deadZone = DeadZoneMode::Radial;
			} else if ( dz == "scaled_radial" ) {
				cfg.defaultStick.deadZone = DeadZoneMode::ScaledRadial;
			} else if ( s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "dead_zone_mode",
						"expected one of: axial, radial, scaled_radial" );
			}
			const std::string cv = s.requireString( "response_curve" );
			if ( cv == "linear" ) {
				cfg.defaultStick.curve = ResponseCurve::Linear;
			} else if ( cv == "quadratic" ) {
				cfg.defaultStick.curve = ResponseCurve::Quadratic;
			} else if ( cv == "cubic" ) {
				cfg.defaultStick.curve = ResponseCurve::Cubic;
			} else if ( cv == "exponential" ) {
				cfg.defaultStick.curve = ResponseCurve::Exponential;
			} else if ( s.ok() ) {
				s.fail( engine::core::ConfigErrorCode::RangeViolation, "response_curve",
						"expected one of: linear, quadratic, cubic, exponential" );
			}
			cfg.defaultStick.innerDeadZone = s.requireFloat( "inner_dead_zone", 0.0f, 0.9f );
			cfg.defaultStick.outerDeadZone = s.requireFloat( "outer_dead_zone", 0.1f, 1.0f );
			cfg.defaultStick.exponent = s.requireFloat( "exponent", 0.1f, 8.0f );
			cfg.defaultStick.sensitivity = s.requireFloat( "sensitivity", 0.05f, 10.0f );
		} );
		cfg.triggerInnerDeadZone = r.requireFloat( "trigger_inner_dead_zone", 0.0f, 0.9f );
		cfg.triggerOuterDeadZone = r.requireFloat( "trigger_outer_dead_zone", 0.1f, 1.0f );
		cfg.defaultAnalogThreshold = r.requireFloat( "default_analog_threshold", 0.05f, 0.99f );
		cfg.combatEnergyNormJ = r.requireFloat( "combat_energy_norm_j", 1.0f, 100000.0f );
		cfg.destructionEnergyNormJ = r.requireFloat( "destruction_energy_norm_j", 1.0f, 1000000.0f );
		cfg.hapticSoftMixGain = r.requireFloat( "haptic_soft_mix_gain", 0.1f, 10.0f );
		cfg.maxHapticChannels = r.requireUint( "max_haptic_channels", 1u, 64u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<InputActionSystemConfig>( std::move( st ).error() );
		return engine::core::configOk<InputActionSystemConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const InputActionSystemConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<InputActionSystemConfig>( "Input/InputActionSystem" );
	}
};

namespace detail {

inline float clamp01( float x ) noexcept {
	return std::min( 1.f, std::max( 0.f, x ) );
}

inline float applyCurve( float mag01, ResponseCurve curve, float expVal ) noexcept {
	const float m = clamp01( mag01 );
	switch ( curve ) {
		case ResponseCurve::Linear:
			return m;
		case ResponseCurve::Quadratic:
			return m * m;
		case ResponseCurve::Cubic:
			return m * m * m;
		case ResponseCurve::Exponential:
			return std::pow( m, std::max( 0.1f, expVal ) );
	}
	return m;
}

} // namespace detail

// Process raw dual-axis analog stick through dead-zone and response curve.
inline V2 processStick2D( V2 raw, const StickConfig& cfg ) noexcept {
	const float inner = detail::clamp01( cfg.innerDeadZone );
	const float outer = std::max( inner + 1.e-3f, detail::clamp01( cfg.outerDeadZone ) );
	const float spanInv = 1.f / ( outer - inner );

	if ( cfg.deadZone == DeadZoneMode::Axial ) {
		auto mapAxis = [&]( float v ) noexcept {
			const float a = std::fabs( v );
			if ( a <= inner )
				return 0.f;
			const float norm = detail::clamp01( ( a - inner ) * spanInv );
			const float shaped = detail::applyCurve( norm, cfg.curve, cfg.exponent );
			return ( v >= 0.f ) ? shaped : -shaped;
		};
		V2 out{ mapAxis( raw.x ), mapAxis( raw.y ) };
		const float l = simd_length( out );
		if ( l > 1.f )
			out *= ( 1.f / l );
		return out * cfg.sensitivity;
	}

	const float mag = simd_length( raw );
	if ( mag <= inner || !std::isfinite( mag ) )
		return V2{ 0.f, 0.f };

	const V2 dir = raw * ( 1.f / mag );
	const float normMag = ( cfg.deadZone == DeadZoneMode::ScaledRadial )
							  ? detail::clamp01( ( mag - inner ) * spanInv )
							  : detail::clamp01( mag );
	const float shaped = detail::applyCurve( normMag, cfg.curve, cfg.exponent );
	return dir * ( shaped * cfg.sensitivity );
}

inline float processTrigger1D( float raw01, float innerDeadZone = 0.05f,
							   float outerDeadZone = 0.98f ) noexcept {
	const float inner = detail::clamp01( innerDeadZone );
	const float outer = std::max( inner + 1.e-3f, detail::clamp01( outerDeadZone ) );
	if ( raw01 <= inner )
		return 0.f;
	return detail::clamp01( ( raw01 - inner ) / ( outer - inner ) );
}

// ============================================================================
// Normalized Device-Agnostic Raw Input Snapshot
// ============================================================================

struct RawInputSnapshot {
	std::array<uint64_t, 4> keyBits{};
	uint8_t mouseButtons = 0;
	uint16_t gamepadButtons = 0;
	V2 mousePosPx{};
	V2 mouseDeltaPx{};
	float mouseWheel = 0.f;
	V2 leftStickRaw{};
	V2 rightStickRaw{};
	float leftTriggerRaw = 0.f;
	float rightTriggerRaw = 0.f;

	void clear() noexcept { *this = RawInputSnapshot{}; }

	void setKey( KeyCode k, bool down ) noexcept {
		const uint8_t code = static_cast<uint8_t>( k );
		const uint64_t bit = uint64_t( 1 ) << ( code & 63u );
		if ( down )
			keyBits[code >> 6] |= bit;
		else
			keyBits[code >> 6] &= ~bit;
	}
	bool keyDown( KeyCode k ) const noexcept {
		const uint8_t code = static_cast<uint8_t>( k );
		return ( ( keyBits[code >> 6] >> ( code & 63u ) ) & 1u ) != 0u;
	}

	void setMouseButton( MouseButton b, bool down ) noexcept {
		const uint8_t bit = uint8_t( 1u << static_cast<uint8_t>( b ) );
		if ( down )
			mouseButtons |= bit;
		else
			mouseButtons &= uint8_t( ~bit );
	}
	bool mouseDown( MouseButton b ) const noexcept {
		return ( mouseButtons & uint8_t( 1u << static_cast<uint8_t>( b ) ) ) != 0u;
	}

	void setGamepadButton( GamepadButton b, bool down ) noexcept {
		const uint16_t bit = uint16_t( 1u << static_cast<uint8_t>( b ) );
		if ( down )
			gamepadButtons |= bit;
		else
			gamepadButtons &= uint16_t( ~bit );
	}
	bool gamepadDown( GamepadButton b ) const noexcept {
		return ( gamepadButtons & uint16_t( 1u << static_cast<uint8_t>( b ) ) ) != 0u;
	}
};

// ============================================================================
// Rebindable Logical Input Sources, Triggers & Priority Context Stack
// ============================================================================

enum class SourceKind : uint8_t {
	None = 0,
	Key = 1,
	MouseBtn = 2,
	GamepadBtn = 3,
	LeftTrigger = 4,
	RightTrigger = 5,
};

struct InputSource {
	SourceKind kind = SourceKind::None;
	uint8_t code = 0;
	float analogThreshold = -1.0f; // < 0 uses InputActionSystemConfig::defaultAnalogThreshold

	static constexpr InputSource key( KeyCode k ) noexcept {
		return { SourceKind::Key, static_cast<uint8_t>( k ), 0.5f };
	}
	static constexpr InputSource mouse( MouseButton b ) noexcept {
		return { SourceKind::MouseBtn, static_cast<uint8_t>( b ), 0.5f };
	}
	static constexpr InputSource gamepad( GamepadButton b ) noexcept {
		return { SourceKind::GamepadBtn, static_cast<uint8_t>( b ), 0.5f };
	}
	static constexpr InputSource leftTrigger( float thresh = -1.0f ) noexcept {
		return { SourceKind::LeftTrigger, 0u, thresh };
	}
	static constexpr InputSource rightTrigger( float thresh = -1.0f ) noexcept {
		return { SourceKind::RightTrigger, 0u, thresh };
	}

	bool valid() const noexcept { return kind != SourceKind::None; }
};

struct ConsumedInputMask {
	std::array<uint64_t, 4> keys{};
	uint8_t mouseButtons = 0;
	uint16_t gamepadButtons = 0;
	bool leftTrigger = false;
	bool rightTrigger = false;
	bool leftStick = false;
	bool rightStick = false;

	void clear() noexcept { *this = ConsumedInputMask{}; }

	void consumeAll() noexcept {
		keys.fill( ~uint64_t( 0 ) );
		mouseButtons = 0xFFu;
		gamepadButtons = 0xFFFFu;
		leftTrigger = true;
		rightTrigger = true;
		leftStick = true;
		rightStick = true;
	}

	bool isConsumed( const InputSource& s ) const noexcept {
		switch ( s.kind ) {
			case SourceKind::None:
				return false;
			case SourceKind::Key:
				return ( ( keys[s.code >> 6] >> ( s.code & 63u ) ) & 1u ) != 0u;
			case SourceKind::MouseBtn:
				return ( mouseButtons & uint8_t( 1u << ( s.code & 7u ) ) ) != 0u;
			case SourceKind::GamepadBtn:
				return ( gamepadButtons & uint16_t( 1u << ( s.code & 15u ) ) ) != 0u;
			case SourceKind::LeftTrigger:
				return leftTrigger;
			case SourceKind::RightTrigger:
				return rightTrigger;
		}
		return false;
	}

	void markConsumed( const InputSource& s ) noexcept {
		switch ( s.kind ) {
			case SourceKind::None:
				break;
			case SourceKind::Key:
				keys[s.code >> 6] |= ( uint64_t( 1 ) << ( s.code & 63u ) );
				break;
			case SourceKind::MouseBtn:
				mouseButtons |= uint8_t( 1u << ( s.code & 7u ) );
				break;
			case SourceKind::GamepadBtn:
				gamepadButtons |= uint16_t( 1u << ( s.code & 15u ) );
				break;
			case SourceKind::LeftTrigger:
				leftTrigger = true;
				break;
			case SourceKind::RightTrigger:
				rightTrigger = true;
				break;
		}
	}
};

enum class TriggerKind : uint8_t {
	Pressed = 0,
	Released = 1,
	Down = 2,
	Hold = 3,
	Tap = 4,
	DoubleTap = 5,
	Chord = 6,
};

enum class ContextPolicy : uint8_t {
	Passthrough = 0,		// Evaluates actions without consuming underlying physical inputs
	ConsumeBoundInputs = 1, // Consumes only inputs bound in this context; unbound inputs fall through
	BlockAllLower = 2,		// Swallows ALL inputs from lower-priority contexts (e.g. Pause/Menu)
};

struct ActionBinding {
	ActionId actionId = kInvalidAction;
	TriggerKind trigger = TriggerKind::Pressed;
	InputSource primary{};
	InputSource secondary{}; // Used when trigger == Chord
	float paramSec = 0.f;	 // Hold duration / Tap max / DoubleTap window
	float bufferWindowSec = 0.f;
	uint8_t bufferPriority = 1;
	bool active = false;
};

struct Axis2DBinding {
	Axis2DId axisId = 0;
	bool useLeftStick = true;
	bool useRightStick = false;
	KeyCode keyPosX = KeyCode::None;
	KeyCode keyNegX = KeyCode::None;
	KeyCode keyPosY = KeyCode::None;
	KeyCode keyNegY = KeyCode::None;
	StickConfig stickConfig{};
	bool active = false;
	bool useDefaultStick = false;
};

struct InputContext {
	ContextId id = 0;
	int32_t priority = 100;
	ContextPolicy policy = ContextPolicy::ConsumeBoundInputs;
	bool enabled = false;
	uint32_t stackOrder = 0;
	uint32_t bindingCount = 0;
	uint32_t axisBindingCount = 0;
	std::array<ActionBinding, kMaxBindingsPerContext> bindings{};
	std::array<Axis2DBinding, kMaxAxes2D> axisBindings{};

	bool addBinding( const ActionBinding& b ) noexcept {
		if ( bindingCount >= kMaxBindingsPerContext || b.actionId >= kMaxActions )
			return false;
		bindings[bindingCount] = b;
		bindings[bindingCount].active = true;
		++bindingCount;
		return true;
	}

	bool rebindAction( ActionId actionId, InputSource newPrimary, InputSource newSecondary = {} ) noexcept {
		for ( uint32_t i = 0; i < bindingCount; ++i ) {
			if ( bindings[i].active && bindings[i].actionId == actionId ) {
				bindings[i].primary = newPrimary;
				bindings[i].secondary = newSecondary;
				return true;
			}
		}
		return false;
	}

	bool addAxisBinding( const Axis2DBinding& ab ) noexcept {
		if ( axisBindingCount >= kMaxAxes2D || ab.axisId >= kMaxAxes2D )
			return false;
		axisBindings[axisBindingCount] = ab;
		axisBindings[axisBindingCount].active = true;
		++axisBindingCount;
		return true;
	}
};

struct InputBindingProfile {
	std::array<InputContext, kMaxContexts> contexts{};
	uint32_t contextCount = 0;

	InputContext* addContext( ContextId id, int32_t priority, ContextPolicy policy ) noexcept {
		for ( uint32_t i = 0; i < contextCount; ++i ) {
			if ( contexts[i].id == id ) {
				contexts[i].priority = priority;
				contexts[i].policy = policy;
				return &contexts[i];
			}
		}
		if ( contextCount >= kMaxContexts )
			return nullptr;
		auto& ctx = contexts[contextCount++];
		ctx = InputContext{};
		ctx.id = id;
		ctx.priority = priority;
		ctx.policy = policy;
		return &ctx;
	}

	InputContext* findContext( ContextId id ) noexcept {
		for ( uint32_t i = 0; i < contextCount; ++i )
			if ( contexts[i].id == id )
				return &contexts[i];
		return nullptr;
	}

	bool rebind( ContextId ctxId, ActionId actionId, InputSource newPrimary,
				 InputSource newSecondary = {} ) noexcept {
		if ( auto* ctx = findContext( ctxId ) )
			return ctx->rebindAction( actionId, newPrimary, newSecondary );
		return false;
	}
};

struct ActionOutput {
	bool triggered = false;
	bool isDown = false;
	float holdProgress01 = 0.f;
	float value = 0.f;
};

class InputActionSystem {
	struct TriggerState {
		bool prevActive = false;
		bool holdFired = false;
		bool armedDoubleTap = false;
		float heldSec = 0.f;
		float sinceTapSec = 999.f;
	};

	struct BufferedSlot {
		bool active = false;
		ActionId actionId = kInvalidAction;
		uint8_t priority = 0;
		double triggeredAtSec = 0.0;
		double expiresAtSec = 0.0;
	};

	InputActionSystemConfig cfg_{};
	InputBindingProfile profile{};
	std::array<std::array<TriggerState, kMaxBindingsPerContext>, kMaxContexts> triggerStates{};
	std::array<ActionOutput, kMaxActions> actions{};
	std::array<V2, kMaxAxes2D> axes2D{};
	std::array<BufferedSlot, kMaxActions> actionBuffer{};
	RawInputSnapshot prevRaw_{};
	bool hasPrevRaw_ = false;
	double clockSec = 0.0;
	uint32_t nextStackSerial = 1u;

	float evalRawSource( const RawInputSnapshot& raw, const InputSource& src ) const noexcept {
		if ( !src.valid() )
			return 0.f;
		const float trigThresh =
			( src.analogThreshold >= 0.f ) ? src.analogThreshold : cfg_.defaultAnalogThreshold;
		switch ( src.kind ) {
			case SourceKind::None:
				return 0.f;
			case SourceKind::Key:
				return raw.keyDown( static_cast<KeyCode>( src.code ) ) ? 1.f : 0.f;
			case SourceKind::MouseBtn:
				return raw.mouseDown( static_cast<MouseButton>( src.code ) ) ? 1.f : 0.f;
			case SourceKind::GamepadBtn:
				return raw.gamepadDown( static_cast<GamepadButton>( src.code ) ) ? 1.f : 0.f;
			case SourceKind::LeftTrigger: {
				const float proc = processTrigger1D( raw.leftTriggerRaw, cfg_.triggerInnerDeadZone,
													 cfg_.triggerOuterDeadZone );
				return ( proc >= trigThresh ) ? proc : 0.f;
			}
			case SourceKind::RightTrigger: {
				const float proc = processTrigger1D( raw.rightTriggerRaw, cfg_.triggerInnerDeadZone,
													 cfg_.triggerOuterDeadZone );
				return ( proc >= trigThresh ) ? proc : 0.f;
			}
		}
		return 0.f;
	}

	float evalSource( const RawInputSnapshot& raw, const InputSource& src,
					  const ConsumedInputMask& consumed ) const noexcept {
		if ( !src.valid() || consumed.isConsumed( src ) )
			return 0.f;
		return evalRawSource( raw, src );
	}

	uint32_t findContextIndex( ContextId id ) const noexcept {
		for ( uint32_t i = 0; i < profile.contextCount; ++i ) {
			if ( profile.contexts[i].id == id )
				return i;
		}
		return UINT32_MAX;
	}

	void resetContextTriggerState( uint32_t ci, bool seedFromPrevRaw ) noexcept {
		if ( ci >= kMaxContexts )
			return;
		const auto& ctx = profile.contexts[ci];
		for ( uint32_t bi = 0; bi < kMaxBindingsPerContext; ++bi ) {
			triggerStates[ci][bi] = TriggerState{};
			if ( seedFromPrevRaw && hasPrevRaw_ && bi < ctx.bindingCount && ctx.bindings[bi].active ) {
				const auto& b = ctx.bindings[bi];
				const bool isChord = ( b.trigger == TriggerKind::Chord );
				const float pv1 = evalRawSource( prevRaw_, b.primary );
				const float pv2 = isChord ? evalRawSource( prevRaw_, b.secondary ) : 1.f;
				triggerStates[ci][bi].prevActive = isChord ? ( pv1 > 0.f && pv2 > 0.f ) : ( pv1 > 0.f );
			}
		}
	}

	void stampBuffer( ActionId actionId, float windowSec, uint8_t priority ) noexcept {
		if ( actionId >= kMaxActions || windowSec <= 0.f )
			return;
		auto& slot = actionBuffer[actionId];
		slot.active = true;
		slot.actionId = actionId;
		slot.priority = priority;
		slot.triggeredAtSec = clockSec;
		slot.expiresAtSec = clockSec + double( windowSec );
	}

public:
	InputActionSystem() = default;
	explicit InputActionSystem( const InputActionSystemConfig& cfg ) noexcept : cfg_( cfg ) {}

	void configure( const InputActionSystemConfig& cfg ) noexcept { cfg_ = cfg; }
	[[nodiscard]] const InputActionSystemConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] V2 processDefaultStick( V2 raw ) const noexcept {
		return processStick2D( raw, cfg_.defaultStick );
	}
	[[nodiscard]] float processDefaultTrigger( float raw01 ) const noexcept {
		return processTrigger1D( raw01, cfg_.triggerInnerDeadZone, cfg_.triggerOuterDeadZone );
	}

	InputBindingProfile& bindingProfile() noexcept { return profile; }
	const InputBindingProfile& bindingProfile() const noexcept { return profile; }

	void setProfile( const InputBindingProfile& p ) noexcept {
		profile = p;
		for ( auto& ctxArr : triggerStates )
			for ( auto& st : ctxArr )
				st = TriggerState{};
		for ( auto& slot : actionBuffer )
			slot = BufferedSlot{};
	}

	bool pushContext( ContextId id ) noexcept {
		const uint32_t ci = findContextIndex( id );
		if ( ci == UINT32_MAX )
			return false;
		auto& ctx = profile.contexts[ci];
		const bool wasEnabled = ctx.enabled;
		ctx.enabled = true;
		ctx.stackOrder = nextStackSerial++;
		if ( !wasEnabled ) {
			resetContextTriggerState( ci, true );
		}
		return true;
	}

	bool popContext( ContextId id ) noexcept {
		const uint32_t ci = findContextIndex( id );
		if ( ci == UINT32_MAX )
			return false;
		auto& ctx = profile.contexts[ci];
		ctx.enabled = false;
		resetContextTriggerState( ci, false );
		return true;
	}

	bool isContextActive( ContextId id ) noexcept {
		if ( const auto* ctx = profile.findContext( id ) )
			return ctx->enabled;
		return false;
	}

	double nowSec() const noexcept { return clockSec; }

	// Zero-allocation per-frame evaluation across priority context stack!
	void update( const RawInputSnapshot& raw, float dtSec ) noexcept {
		const float dt = std::max( 0.f, dtSec );
		clockSec += double( dt );

		for ( auto& a : actions )
			a = ActionOutput{};
		for ( auto& ax : axes2D )
			ax = V2{ 0.f, 0.f };

		// Expire stale buffered actions cleanly.
		for ( auto& slot : actionBuffer ) {
			if ( slot.active && clockSec > slot.expiresAtSec + 1.e-6 )
				slot.active = false;
		}

		// Sort enabled contexts descending by (priority, stackOrder) into fixed stack array.
		std::array<uint32_t, kMaxContexts> order{};
		uint32_t enabledCount = 0;
		for ( uint32_t i = 0; i < profile.contextCount; ++i ) {
			if ( profile.contexts[i].enabled )
				order[enabledCount++] = i;
		}
		for ( uint32_t i = 1; i < enabledCount; ++i ) {
			const uint32_t key = order[i];
			const auto& kc = profile.contexts[key];
			uint32_t j = i;
			while ( j > 0 ) {
				const auto& pc = profile.contexts[order[j - 1u]];
				const bool higher = ( kc.priority > pc.priority ) ||
									( kc.priority == pc.priority && kc.stackOrder > pc.stackOrder );
				if ( !higher )
					break;
				order[j] = order[j - 1u];
				--j;
			}
			order[j] = key;
		}

		ConsumedInputMask consumed{};

		for ( uint32_t oi = 0; oi < enabledCount; ++oi ) {
			const uint32_t ci = order[oi];
			const auto& ctx = profile.contexts[ci];

			// Two-pass evaluation inside each context:
			// Pass 0 evaluates Chords first so active chords suppress standalone button triggers!
			// Pass 1 evaluates all non-chord action bindings.
			ConsumedInputMask ctxLocalConsumed{};

			for ( int pass = 0; pass < 2; ++pass ) {
				for ( uint32_t bi = 0; bi < ctx.bindingCount; ++bi ) {
					const auto& b = ctx.bindings[bi];
					if ( !b.active || b.actionId >= kMaxActions )
						continue;
					const bool isChord = ( b.trigger == TriggerKind::Chord );
					if ( ( pass == 0 ) != isChord )
						continue;

					auto& st = triggerStates[ci][bi];
					st.sinceTapSec = std::min( 100.f, st.sinceTapSec + dt );

					ConsumedInputMask combined = consumed;
					if ( pass == 1 ) {
						// Respect inputs already consumed by an active chord in Pass 0!
						for ( size_t w = 0; w < 4; ++w )
							combined.keys[w] |= ctxLocalConsumed.keys[w];
						combined.mouseButtons |= ctxLocalConsumed.mouseButtons;
						combined.gamepadButtons |= ctxLocalConsumed.gamepadButtons;
						combined.leftTrigger = combined.leftTrigger || ctxLocalConsumed.leftTrigger;
						combined.rightTrigger = combined.rightTrigger || ctxLocalConsumed.rightTrigger;
					}

					const bool blockedByHigher =
						( b.primary.valid() && consumed.isConsumed( b.primary ) ) ||
						( isChord && b.secondary.valid() && consumed.isConsumed( b.secondary ) );
					if ( blockedByHigher ) {
						const float rv1 = evalRawSource( raw, b.primary );
						const float rv2 = isChord ? evalRawSource( raw, b.secondary ) : 1.f;
						const bool rawCurr = isChord ? ( rv1 > 0.f && rv2 > 0.f ) : ( rv1 > 0.f );
						// Keep prevActive synced with the physical button while masked by a higher
						// modal/consuming context so neither opening nor dismissing fires phantom edges.
						st.prevActive = rawCurr;
						if ( !rawCurr ) {
							st.heldSec = 0.f;
							st.holdFired = false;
						}
						continue;
					}

					const float v1 = evalSource( raw, b.primary, combined );
					const float v2 = isChord ? evalSource( raw, b.secondary, combined ) : 1.f;
					const bool curr = isChord ? ( v1 > 0.f && v2 > 0.f ) : ( v1 > 0.f );
					const bool rising = curr && !st.prevActive;
					const bool falling = !curr && st.prevActive;

					bool fired = false;
					float holdProg = 0.f;

					switch ( b.trigger ) {
						case TriggerKind::Pressed:
							fired = rising;
							break;
						case TriggerKind::Released:
							fired = falling;
							break;
						case TriggerKind::Down:
							fired = curr;
							break;
						case TriggerKind::Hold: {
							const float req = std::max( 1.e-3f, b.paramSec );
							if ( rising ) {
								st.heldSec = dt;
								st.holdFired = false;
							} else if ( curr ) {
								st.heldSec += dt;
							} else {
								st.heldSec = 0.f;
								st.holdFired = false;
							}
							holdProg = detail::clamp01( st.heldSec / req );
							if ( curr && !st.holdFired && st.heldSec + 1.e-5f >= req ) {
								fired = true;
								st.holdFired = true;
							}
							break;
						}
						case TriggerKind::Tap: {
							const float maxTap = std::max( 1.e-3f, b.paramSec );
							if ( rising )
								st.heldSec = dt;
							else if ( curr )
								st.heldSec += dt;
							if ( falling && st.heldSec <= maxTap + 1.e-5f )
								fired = true;
							if ( !curr )
								st.heldSec = 0.f;
							break;
						}
						case TriggerKind::DoubleTap: {
							const float win = std::max( 1.e-3f, b.paramSec );
							if ( st.armedDoubleTap && st.sinceTapSec > win + 1.e-5f )
								st.armedDoubleTap = false;
							if ( rising ) {
								if ( st.armedDoubleTap && st.sinceTapSec <= win + 1.e-5f ) {
									fired = true;
									st.armedDoubleTap = false;
									st.sinceTapSec = 999.f;
								} else {
									st.armedDoubleTap = true;
									st.sinceTapSec = 0.f;
								}
							}
							break;
						}
						case TriggerKind::Chord:
							fired = rising;
							if ( curr ) {
								ctxLocalConsumed.markConsumed( b.primary );
								ctxLocalConsumed.markConsumed( b.secondary );
							}
							break;
					}

					st.prevActive = curr;

					auto& out = actions[b.actionId];
					out.triggered = out.triggered || fired;
					out.isDown = out.isDown || curr;
					out.holdProgress01 = std::max( out.holdProgress01, holdProg );
					out.value = std::max( out.value, curr ? v1 : 0.f );

					if ( fired && b.bufferWindowSec > 0.f )
						stampBuffer( b.actionId, b.bufferWindowSec, b.bufferPriority );
				}
			}

			// Evaluate 2D axes belonging to this context.
			for ( uint32_t ai = 0; ai < ctx.axisBindingCount; ++ai ) {
				const auto& ab = ctx.axisBindings[ai];
				if ( !ab.active || ab.axisId >= kMaxAxes2D )
					continue;
				const StickConfig& effStick = ( ab.useDefaultStick || ab.stickConfig == StickConfig{} )
												  ? cfg_.defaultStick
												  : ab.stickConfig;
				V2 combinedAxis{ 0.f, 0.f };
				if ( ab.useLeftStick && !consumed.leftStick )
					combinedAxis += processStick2D( raw.leftStickRaw, effStick );
				if ( ab.useRightStick && !consumed.rightStick )
					combinedAxis += processStick2D( raw.rightStickRaw, effStick );

				auto keyVal = [&]( KeyCode k ) noexcept {
					if ( k == KeyCode::None )
						return 0.f;
					const InputSource s = InputSource::key( k );
					return evalSource( raw, s, consumed );
				};
				const float kx = keyVal( ab.keyPosX ) - keyVal( ab.keyNegX );
				const float ky = keyVal( ab.keyPosY ) - keyVal( ab.keyNegY );
				if ( kx != 0.f || ky != 0.f ) {
					V2 kv{ kx, ky };
					const float kl = simd_length( kv );
					if ( kl > 1.f )
						kv *= ( 1.f / kl );
					combinedAxis += kv;
				}
				const float cl = simd_length( combinedAxis );
				if ( cl > 1.f )
					combinedAxis *= ( 1.f / cl );
				if ( simd_length_squared( combinedAxis ) > simd_length_squared( axes2D[ab.axisId] ) )
					axes2D[ab.axisId] = combinedAxis;
			}

			// Apply context consumption policy for all lower-priority contexts.
			if ( ctx.policy == ContextPolicy::BlockAllLower ) {
				consumed.consumeAll();
			} else if ( ctx.policy == ContextPolicy::ConsumeBoundInputs ) {
				for ( uint32_t bi = 0; bi < ctx.bindingCount; ++bi ) {
					const auto& b = ctx.bindings[bi];
					if ( !b.active )
						continue;
					consumed.markConsumed( b.primary );
					if ( b.trigger == TriggerKind::Chord )
						consumed.markConsumed( b.secondary );
				}
				for ( uint32_t ai = 0; ai < ctx.axisBindingCount; ++ai ) {
					const auto& ab = ctx.axisBindings[ai];
					if ( !ab.active )
						continue;
					if ( ab.useLeftStick )
						consumed.leftStick = true;
					if ( ab.useRightStick )
						consumed.rightStick = true;
					if ( ab.keyPosX != KeyCode::None )
						consumed.markConsumed( InputSource::key( ab.keyPosX ) );
					if ( ab.keyNegX != KeyCode::None )
						consumed.markConsumed( InputSource::key( ab.keyNegX ) );
					if ( ab.keyPosY != KeyCode::None )
						consumed.markConsumed( InputSource::key( ab.keyPosY ) );
					if ( ab.keyNegY != KeyCode::None )
						consumed.markConsumed( InputSource::key( ab.keyNegY ) );
				}
			}
		}

		prevRaw_ = raw;
		hasPrevRaw_ = true;
	}

	const ActionOutput& action( ActionId id ) const noexcept {
		static constexpr ActionOutput kEmpty{};
		return ( id < kMaxActions ) ? actions[id] : kEmpty;
	}

	V2 axis2D( Axis2DId id ) const noexcept { return ( id < kMaxAxes2D ) ? axes2D[id] : V2{ 0.f, 0.f }; }

	// Combat Input Action Buffer: returns true on the EXACT first legal frame before expiry!
	bool tryConsumeBuffered( ActionId id, bool canExecuteNow ) noexcept {
		if ( id >= kMaxActions )
			return false;
		auto& slot = actionBuffer[id];
		if ( !slot.active )
			return false;
		if ( clockSec > slot.expiresAtSec + 1.e-6 ) {
			slot.active = false;
			return false;
		}
		if ( !canExecuteNow )
			return false;
		slot.active = false;
		return true;
	}

	bool hasBuffered( ActionId id ) const noexcept {
		if ( id >= kMaxActions )
			return false;
		const auto& slot = actionBuffer[id];
		return slot.active && clockSec <= slot.expiresAtSec + 1.e-6;
	}

	// Consume the highest-priority buffered action permitted by `legalActionMask` (bit per ActionId).
	ActionId consumeHighestPriorityBuffered( uint64_t legalActionMask ) noexcept {
		ActionId best = kInvalidAction;
		uint8_t bestPrio = 0;
		double bestTime = -1.0;

		for ( uint32_t i = 0; i < kMaxActions; ++i ) {
			auto& slot = actionBuffer[i];
			if ( !slot.active )
				continue;
			if ( clockSec > slot.expiresAtSec + 1.e-6 ) {
				slot.active = false;
				continue;
			}
			if ( ( ( legalActionMask >> i ) & 1ull ) == 0ull )
				continue;
			if ( best == kInvalidAction || slot.priority > bestPrio ||
				 ( slot.priority == bestPrio && slot.triggeredAtSec > bestTime ) ) {
				best = ActionId( i );
				bestPrio = slot.priority;
				bestTime = slot.triggeredAtSec;
			}
		}
		if ( best != kInvalidAction )
			actionBuffer[best].active = false;
		return best;
	}
};

// ============================================================================
// Procedural Haptics Synthesizer (Dual-Motor + Adaptive Trigger Envelopes)
// ============================================================================

struct HapticImpulseDesc {
	float lowFreqPeak = 0.f;		   // Heavy rumble motor [0..1]
	float highFreqPeak = 0.f;		   // Sharp transient/metallic motor [0..1]
	float attackSec = 0.008f;		   // Fast rise time
	float holdSec = 0.020f;			   // Plateau hold
	float decaySec = 0.140f;		   // Exponential decay time constant
	float rippleHz = 0.f;			   // Optional harmonic vibration ripple
	float rippleDepth = 0.f;		   // [0..1] modulation depth
	float leftTriggerResistance = 0.f; // [0..1] adaptive L2 trigger resistance
	float rightTriggerResistance = 0.f;
	float triggerStartPos = 0.25f;
	float priority = 1.0f;
};

struct HapticOutput {
	float lowFreqMotor = 0.f;
	float highFreqMotor = 0.f;
	float leftTriggerResistance = 0.f;
	float leftTriggerStartPos = 0.f;
	float rightTriggerResistance = 0.f;
	float rightTriggerStartPos = 0.f;
};

inline HapticImpulseDesc hapticsFromCombatImpact( const events::CombatImpactEvent& ev,
												  const InputActionSystemConfig& cfg = {} ) noexcept {
	HapticImpulseDesc d{};
	const float energyNorm = detail::clamp01( ev.energyJ / std::max( 1.f, cfg.combatEnergyNormJ ) );
	if ( ev.parried ) {
		// Crisp steel parry ring: razor-sharp high-freq transient + taut guard trigger feedback!
		d.lowFreqPeak = 0.28f + 0.30f * energyNorm;
		d.highFreqPeak = 0.72f + 0.28f * energyNorm;
		d.attackSec = 0.004f;
		d.holdSec = 0.018f;
		d.decaySec = 0.110f;
		d.rippleHz = 140.f;
		d.rippleDepth = 0.35f;
		d.leftTriggerResistance = 0.65f + 0.30f * energyNorm;
		d.rightTriggerResistance = 0.45f;
		d.triggerStartPos = 0.15f;
		d.priority = 3.0f;
	} else {
		// Heavy kinetic strike: strong low-freq body thump + moderate surface bite.
		d.lowFreqPeak = 0.45f + 0.55f * energyNorm;
		d.highFreqPeak = 0.25f + 0.45f * energyNorm;
		d.attackSec = 0.010f;
		d.holdSec = 0.030f;
		d.decaySec = 0.180f;
		d.rippleHz = 38.f;
		d.rippleDepth = 0.20f;
		d.rightTriggerResistance = 0.35f + 0.50f * energyNorm;
		d.triggerStartPos = 0.25f;
		d.priority = 2.0f;
	}
	return d;
}

inline HapticImpulseDesc hapticsFromDestruction( float fractureWorkJ, float distanceM,
												 const InputActionSystemConfig& cfg = {} ) noexcept {
	const float distAtten = 1.f / ( 1.f + 0.12f * std::max( 0.f, distanceM ) * std::max( 0.f, distanceM ) );
	const float energyNorm =
		detail::clamp01( fractureWorkJ / std::max( 1.f, cfg.destructionEnergyNormJ ) ) * distAtten;
	HapticImpulseDesc d{};
	d.lowFreqPeak = std::min( 1.f, 0.25f + 0.85f * energyNorm ) * distAtten;
	d.highFreqPeak = std::min( 1.f, 0.15f + 0.65f * energyNorm ) * distAtten;
	d.attackSec = 0.018f;
	d.holdSec = 0.055f;
	d.decaySec = 0.320f;
	d.rippleHz = 24.f;
	d.rippleDepth = 0.35f;
	d.priority = 2.5f * distAtten;
	return d;
}

class HapticsSynthesizer {
	struct Channel {
		bool active = false;
		HapticImpulseDesc desc{};
		float elapsedSec = 0.f;
	};

	InputActionSystemConfig cfg_{};
	std::array<Channel, kMaxConfiguredHapticChannels> channels{};
	HapticOutput lastOutput{};

	uint32_t channelCapacity() const noexcept {
		return std::clamp( cfg_.maxHapticChannels, 1u, kMaxConfiguredHapticChannels );
	}

	static float evalEnvelope( const HapticImpulseDesc& d, float t ) noexcept {
		if ( t < 0.f )
			return 0.f;
		const float atk = std::max( 1.e-4f, d.attackSec );
		const float hold = std::max( 0.f, d.holdSec );
		const float dec = std::max( 1.e-3f, d.decaySec );
		float env = 0.f;
		if ( t < atk ) {
			env = t / atk;
		} else if ( t < atk + hold ) {
			env = 1.f;
		} else {
			env = std::exp( -( t - atk - hold ) / dec );
		}
		if ( d.rippleHz > 0.f && d.rippleDepth > 0.f ) {
			const float mod = 0.5f + 0.5f * std::sin( kInputTwoPi * d.rippleHz * t );
			env *= ( 1.f - detail::clamp01( d.rippleDepth ) * ( 1.f - mod ) );
		}
		return detail::clamp01( env );
	}

public:
	HapticsSynthesizer() = default;
	explicit HapticsSynthesizer( const InputActionSystemConfig& cfg ) noexcept : cfg_( cfg ) {}

	void configure( const InputActionSystemConfig& cfg ) noexcept {
		cfg_ = cfg;
		const uint32_t cap = channelCapacity();
		for ( uint32_t i = cap; i < kMaxConfiguredHapticChannels; ++i )
			channels[i].active = false;
	}
	[[nodiscard]] const InputActionSystemConfig& config() const noexcept { return cfg_; }

	void clear() noexcept {
		for ( auto& c : channels )
			c.active = false;
		lastOutput = HapticOutput{};
	}

	uint32_t activeChannelCount() const noexcept {
		uint32_t n = 0;
		const uint32_t cap = channelCapacity();
		for ( uint32_t i = 0; i < cap; ++i )
			if ( channels[i].active )
				++n;
		return n;
	}

	// Trigger a procedural haptic waveform (steals lowest-priority channel if full; 0 allocs!).
	void trigger( const HapticImpulseDesc& desc ) noexcept {
		Channel* slot = nullptr;
		float lowestPrio = desc.priority;
		const uint32_t cap = channelCapacity();
		for ( uint32_t i = 0; i < cap; ++i ) {
			auto& c = channels[i];
			if ( !c.active ) {
				slot = &c;
				break;
			}
			if ( c.desc.priority < lowestPrio ) {
				lowestPrio = c.desc.priority;
				slot = &c;
			}
		}
		if ( !slot )
			return;
		slot->active = true;
		slot->desc = desc;
		slot->elapsedSec = 0.f;
	}

	void triggerCombatImpact( const events::CombatImpactEvent& ev ) noexcept {
		trigger( hapticsFromCombatImpact( ev, cfg_ ) );
	}

	void triggerDestruction( float fractureWorkJ, float distanceM ) noexcept {
		trigger( hapticsFromDestruction( fractureWorkJ, distanceM, cfg_ ) );
	}

	// Advance all active envelopes by dtSec and compute priority-mixed dual-motor + trigger output.
	HapticOutput update( float dtSec ) noexcept {
		const float dt = std::max( 0.f, dtSec );
		float lowSum = 0.f;
		float highSum = 0.f;
		float lTrigBest = 0.f;
		float rTrigBest = 0.f;
		float lTrigStart = 0.f;
		float rTrigStart = 0.f;
		const uint32_t cap = channelCapacity();

		for ( uint32_t i = 0; i < cap; ++i ) {
			auto& c = channels[i];
			if ( !c.active )
				continue;
			c.elapsedSec += dt;
			const float env = evalEnvelope( c.desc, c.elapsedSec );
			const float minEnd = c.desc.attackSec + c.desc.holdSec + c.desc.decaySec * 5.5f;
			if ( c.elapsedSec >= minEnd && env < 5.e-3f ) {
				c.active = false;
				continue;
			}
			const float prioW = std::clamp( c.desc.priority, 0.25f, 4.0f );
			lowSum += c.desc.lowFreqPeak * env * ( 0.65f + 0.35f * ( prioW / 4.f ) );
			highSum += c.desc.highFreqPeak * env * ( 0.65f + 0.35f * ( prioW / 4.f ) );

			const float lt = c.desc.leftTriggerResistance * env;
			if ( lt > lTrigBest ) {
				lTrigBest = lt;
				lTrigStart = detail::clamp01( c.desc.triggerStartPos );
			}
			const float rt = c.desc.rightTriggerResistance * env;
			if ( rt > rTrigBest ) {
				rTrigBest = rt;
				rTrigStart = detail::clamp01( c.desc.triggerStartPos );
			}
		}

		// Smooth perceptual soft-saturation [0..1] prevents harsh motor clipping on layered hits.
		const float mixGain = std::max( 0.1f, cfg_.hapticSoftMixGain );
		auto softMix = [mixGain]( float s ) noexcept {
			return ( s <= 0.f ) ? 0.f : ( 1.f - std::exp( -mixGain * s ) );
		};

		HapticOutput out{};
		out.lowFreqMotor = detail::clamp01( softMix( lowSum ) );
		out.highFreqMotor = detail::clamp01( softMix( highSum ) );
		out.leftTriggerResistance = detail::clamp01( lTrigBest );
		out.leftTriggerStartPos = lTrigStart;
		out.rightTriggerResistance = detail::clamp01( rTrigBest );
		out.rightTriggerStartPos = rTrigStart;
		lastOutput = out;
		return out;
	}

	const HapticOutput& output() const noexcept { return lastOutput; }
};

} // namespace engine::input
