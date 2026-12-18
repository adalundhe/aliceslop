#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Enemies/AshAnatomy.hpp"
#include <bit>
#include <cstdint>

namespace orra {
// A common disturbance opens the flight. The individual thorax cycles,
// bank, haltere response and limb folds come from separate per-fly phases
// in AshRig and AshSkin. Only this clock can accept or release a strike.
class AshDrive {
	V3 sighted{}, committed{};
	V4 injury{}, weather{};
	float shockScale = 0.f;
	bool landed = false;
	float beat = 0.f, lastPhase = 0.f, effortReserve = 1.f;
	// Two representative bodies bound the actual size distribution. For
	// geometrically similar adults of uniform density the mass ratio is
	// s^3 and the inertia ratio is s^5. Servo coefficients are authored.
	struct Roll {
		float angle = 0.f, rate = 0.f, haltere = 0.f;
		void step( float s, float dt, float target, float output ) {
			const float area = s * s, mass = area * s, inertia = mass * area;
			haltere = ::engine::graph::expDecay( haltere, rate, 82.f, dt );
			// Active steering uses a delayed angular velocity measurement.
			// Opposed wing drag always acts against the current rotation.
			const float steer = mass * s * output * ( 1660.f * ( target - angle ) - 34.f * haltere );
			const float drag = area * area * 31.f * rate;
			rate += dt * ( steer - drag ) / inertia;
			angle += dt * rate;
		}
	} light, heavy;
	float muscle = 0.f, flex = 0.f, recoil = 0.f, contactScale = 1.f;
	float previousTurn = 0.f, impulseAge = 2.f;
	bool locked = false, spent = false, alternate = false, second = false, withdrawing = false;

	// Keep release and reacquisition continuous even when a call is
	// interrupted on the fastest part of its ascent.
	float engaged() const { return carrion::window( lastPhase, 0.f, .085f, .908f, 1.f ); }

public:
	void bind( const impact::Injuries& state, const weather::Coating& coating, float yaw ) {
		injury = carrion::impairment( state );
		weather = carrion::weatherLoad( coating, yaw );
	}
	void sight( V3 p, float seconds, bool alternatePass = false ) {
		if ( !std::isfinite( simd_length_squared( p ) ) || !( seconds >= 0.f && seconds <= 8.f ) )
			throw std::invalid_argument( "Invalid Ashmouth sight" );
		sighted = p;
		beat = seconds;
		alternate = alternatePass;
	}
	void step( float dt, float t, float effort, bool retreat ) {
		if ( !( dt >= 0.f && dt <= 1.f / 120.f && t >= 0.f && t <= 1.f && effort >= 0.f && effort <= 1.f ) )
			throw std::invalid_argument( "Invalid Ashmouth step" );
		if ( dt == 0.f )
			return;
		if ( !retreat && t < lastPhase ) {
			locked = spent = landed = false;
			impulseAge = 2.f;
		}
		withdrawing = retreat;
		lastPhase = t;
		if ( !retreat && !locked ) {
			if ( t < .10f )
				second = alternate;
			committed = sighted;
			if ( t >= carrion::commit )
				locked = true;
		}
		impulseAge = std::min( 2.f, impulseAge + dt );
		const float live = retreat ? 0.f : carrion::window( t, .011f, .122f, .806f, .956f );
		auto track = [dt]( float x, float next, float rate ) {
			return ::engine::graph::expDecay( x, next, rate, dt );
		};
		const float deploy = carrion::window( t, .085f, .222f, .269f, .365f );
		const float fly = carrion::window( t, .231f, .392f, .503f, .726f );
		const float goHome = carrion::window( t, .651f, .723f, .772f, .93f );
		const float turn = fly - .91f * goHome - .512f * deploy;
		const float acceleration = std::clamp( ( turn - previousTurn ) / dt, -6.f, 6.f );
		previousTurn = turn;
		const float target = live * ( .166f + .24f * deploy + .653f * fly + .493f * goHome + .089f * effort );
		// Longitudinal recruitment saturates and recovers. Feed forward
		// the change of course, then correct observed angular velocity.
		effortReserve = std::clamp(
			effortReserve + dt * ( .58f * ( 1.f - effortReserve ) - .23f * muscle * muscle ), .42f, 1.f );
		muscle = track( muscle, target * ( .68f + .32f * effortReserve ), muscle < target ? 28.f : 13.f );
		const float bank = live * ( .079f * acceleration + .33f * turn );
		const float output = .76f + .24f * effortReserve;
		light.step( .53f, dt, bank, output );
		heavy.step( 2.14f, dt, bank, output );
		// A small striker yields sooner, then settles more quickly.
		const float area = contactScale * contactScale, mass = area * contactScale;
		const float shock = shockScale * carrion::window( impulseAge, .0f, .061f, .137f, .482f );
		const float force = area * ( 611.f * ( shock - flex ) - 31.f * recoil );
		recoil += dt * force / mass;
		flex += dt * recoil;
	}
	V4 pressure() const {
		float f = engaged() * std::clamp( flex, 0.f, 1.f );
		return simd_make_float4( committed, second ? -1.f - f : f );
	}
	V4 strain() const {
		const auto fall = engaged();
		return { muscle * fall, light.angle * fall, heavy.angle * fall, beat };
	}
	BodyLoad deformation() const { return { pressure(), strain(), injury, weather }; }
	bool inFlight() const { return locked; }
	bool available() const { return locked && !spent && !withdrawing; }
	void receive( float scale, float normalNs, bool turned ) {
		if ( !available() || !( scale > 0.f && scale <= 2.14f && normalNs > 0.f && std::isfinite( normalNs ) ) )
			throw std::logic_error( "Invalid Ashmouth crossing" );
		contactScale = scale;
		shockScale = impact::rise( 1.73f * normalNs / ( scale * scale ) );
		spent = true;
		landed = !turned;
		impulseAge = 0.f;
	}
	bool touching() const { return !withdrawing && landed && impulseAge < .082f; }
	uint64_t digest() const {
		uint64_t h = uint64_t( locked ) + 2ull * spent + 4ull * alternate + 8ull * second +
					 16ull * withdrawing + 32ull * landed;
		for ( float x : { sighted.x,	 sighted.y,	  sighted.z,	 committed.x,	committed.y, committed.z,
						  beat,			 lastPhase,	  effortReserve, muscle,		light.angle, light.rate,
						  light.haltere, heavy.angle, heavy.rate,	 heavy.haltere, flex,		 recoil,
						  previousTurn,	 impulseAge,  contactScale,	 shockScale,	injury.x,	 injury.y,
						  injury.z,		 injury.w,	  weather.x,	 weather.y,		weather.z,	 weather.w } )
			h = ( h ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull;
		return h;
	}
};
} // namespace orra

namespace game::orra::enemies {

struct AshDriveConfig {
	float haltereRatePerSec = 82.f;
	float muscleRiseRatePerSec = 28.f;
	float muscleFallRatePerSec = 13.f;
	float rollSteerGain = 1660.f;
	float rollHaltereDamping = 34.f;
	float rollWingDrag = 31.f;
	float lightBodyScale = 0.53f;
	float heavyBodyScale = 2.14f;
	float effortRecoveryRate = 0.58f;
	float effortBurnRate = 0.23f;
	float effortReserveFloor = 0.42f;
	float recoilStiffness = 611.f;
	float recoilDamping = 31.f;
	float touchWindowSeconds = 0.082f;

	[[nodiscard]] static ::engine::core::ConfigResult<AshDriveConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		AshDriveConfig cfg{};
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		cfg.haltereRatePerSec = r.requireFloat( "haltere_rate_per_sec", 1.f, 500.f );
		cfg.muscleRiseRatePerSec = r.requireFloat( "muscle_rise_rate_per_sec", 1.f, 200.f );
		cfg.muscleFallRatePerSec = r.requireFloat( "muscle_fall_rate_per_sec", 1.f, 200.f );
		cfg.rollSteerGain = r.requireFloat( "roll_steer_gain", 10.f, 10000.f );
		cfg.rollHaltereDamping = r.requireFloat( "roll_haltere_damping", 0.f, 500.f );
		cfg.rollWingDrag = r.requireFloat( "roll_wing_drag", 0.f, 500.f );
		cfg.lightBodyScale = r.requireFloat( "light_body_scale", 0.1f, 5.f );
		cfg.heavyBodyScale = r.requireFloat( "heavy_body_scale", 0.5f, 10.f );
		cfg.effortRecoveryRate = r.requireFloat( "effort_recovery_rate", 0.01f, 10.f );
		cfg.effortBurnRate = r.requireFloat( "effort_burn_rate", 0.f, 10.f );
		cfg.effortReserveFloor = r.requireFloat( "effort_reserve_floor", 0.f, 1.f );
		cfg.recoilStiffness = r.requireFloat( "recoil_stiffness", 10.f, 5000.f );
		cfg.recoilDamping = r.requireFloat( "recoil_damping", 0.f, 500.f );
		cfg.touchWindowSeconds = r.requireFloat( "touch_window_seconds", 0.005f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<AshDriveConfig>( std::move( status ).error() );
		return ::engine::core::configOk<AshDriveConfig>( cfg );
	}

	[[nodiscard]] static ::engine::core::ConfigResult<const AshDriveConfig*>
	loadDefaultConfig( ::engine::core::ConfigRegistry& registry ) {
		return registry.loadGame<AshDriveConfig>( "Enemies/AshDrive" );
	}
};

} // namespace game::orra::enemies
