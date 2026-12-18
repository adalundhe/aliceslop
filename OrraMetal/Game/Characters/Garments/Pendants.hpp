#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Engine/Physics/Rigid/Gravity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Runtime/Shared.h"
#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <string_view>

namespace game::orra::characters::garments {

struct PendantsConfig {
	float effectiveLengthCm = 1.7f;
	float attenuationRatio = 0.23f;
	::engine::core::ConfigVec3 pinOffsetCm{ 0.6f, 7.1f, 149.1f };
	::engine::core::ConfigVec3 gemOffsetCm{ 0.96f, 7.2f, 147.7f };
	float maxAnchorSpeedCmps = 1150.f;
	float maxAnchorAccelCmps2 = 2380.f;
	float driveFilterAlpha = 0.36f;
	float maxAngularRateRadps = 13.2f;
	float hingeStopCos = 0.51f;
	float laceContactRadiusCm = 1.13f;
	float laceContactDamping = 0.065f;
	float laceMaxDeflectRad = 0.022f;

	[[nodiscard]] static constexpr PendantsConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<PendantsConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		PendantsConfig cfg{};
		cfg.effectiveLengthCm = r.requireFloat( "effective_length_cm", 0.1f, 50.f );
		cfg.attenuationRatio = r.requireFloat( "attenuation_ratio", 0.f, 10.f );
		cfg.pinOffsetCm = r.requireVec3( "pin_offset_cm", -500.f, 500.f );
		cfg.gemOffsetCm = r.requireVec3( "gem_offset_cm", -500.f, 500.f );
		cfg.maxAnchorSpeedCmps = r.requireFloat( "max_anchor_speed_cmps", 1.f, 1.e5f );
		cfg.maxAnchorAccelCmps2 = r.requireFloat( "max_anchor_accel_cmps2", 1.f, 1.e6f );
		cfg.driveFilterAlpha = r.requireFloat( "drive_filter_alpha", 0.f, 1.f );
		cfg.maxAngularRateRadps = r.requireFloat( "max_angular_rate_radps", 0.1f, 200.f );
		cfg.hingeStopCos = r.requireFloat( "hinge_stop_cos", -1.f, 1.f );
		cfg.laceContactRadiusCm = r.requireFloat( "lace_contact_radius_cm", 0.05f, 20.f );
		cfg.laceContactDamping = r.requireFloat( "lace_contact_damping", 0.f, 1.f );
		cfg.laceMaxDeflectRad = r.requireFloat( "lace_max_deflect_rad", 0.001f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<PendantsConfig>( std::move( status ).error() );
		return ::engine::core::configOk<PendantsConfig>( cfg );
	}
};

} // namespace game::orra::characters::garments

namespace orra {
// The independent drop.L/R hinges in Art/nell_load.py are 2.7 cm
// below the posed skull pivot, before the common actor transform.
// Positions here are actor cm. Velocities and accelerations use seconds.
struct Pendants {
	struct Hinge {
		V3 previous{}, speed{}, drive{};
		V3 line{ 0, 0, -1 }, rate{};
	};
	Hinge hinges[2]{};
	V3 last{};
	bool ready = false;
	static V3 limit( V3 v, float maximum ) {
		float sq = simd_length_squared( v );
		return sq > maximum * maximum ? v * ( maximum / std::sqrt( sq ) ) : v;
	}
	static V3 across( V3 d, V3 n ) { return d - simd_dot( d, n ) * n; }
	// Closest sliding contact against the moving upper edge of the
	// fitted lace. The earring has one rigid hinge, never a squash.
	// Anything remaining after the joint stops displaces the cloth in
	// laceUnderStone. The same edge is sampled with and without lights.
	static V3 deflect( Hinge& h, V3 line, V3 at, float sign, const M4& head, const M4& facing,
					   std::span<const V3> lip ) {
		if ( lip.empty() )
			return line;
		const V3 axis = -head.columns[2].xyz;
		const V3 localDelta = { .36f, .1f * sign, -1.4f };
		const auto upright = simd_mul( head, simd_make_float4( localDelta, 0.f ) ).xyz;
		const auto arm = simd_act( simd_quaternion( axis, line ), upright );
		const auto centre = at + arm;
		auto live = [&]( V3 p ) { return simd_mul( facing, simd_make_float4( p, 1.f ) ).xyz; };
		auto a = live( lip.back() );
		float best = 1.13f * 1.13f;
		V3 out{};
		for ( V3 corner : lip ) {
			auto b = live( corner );
			auto side = b - a;
			auto t = std::clamp(
				simd_dot( centre - a, side ) / std::max( .000001f, simd_length_squared( side ) ), 0.f, 1.f );
			auto d = centre - ( a + t * side );
			auto d2 = simd_length_squared( d );
			if ( d2 < best ) {
				best = d2;
				out = d;
			}
			a = b;
		}
		float d = std::sqrt( best );
		if ( d >= 1.13f || d < .0001f )
			return line;
		auto n = out / d;
		auto turn = simd_cross( arm, n );
		float reach = simd_length( turn );
		if ( reach < .02f )
			return line;
		auto shift = simd_cross( turn / reach, line );
		auto along = simd_length_squared( shift );
		if ( along < .0001f )
			return line;
		const float contact = std::clamp( ( 1.13f - d ) * 6.f, 0.f, 1.f );
		h.rate -= contact * std::min( 0.f, simd_dot( h.rate, shift ) / along ) * shift;
		h.rate *= 1.f - contact * .065f;
		const float angle = std::min( .022f, .23f * ( 1.13f - d ) / reach );
		return simd_normalize( line + angle * shift );
	}

	// World-space tangential acceleration with finite arm length.
	// A cut resets both attachment samples. A view change never does.
	void step( const M4& head, V3 position, float yaw, bool cut, CollarPose& cloth,
			   std::span<const V3> lip = {} ) {
		constexpr float dt = 1.f / 120.f, length = 1.7f; // Blender effective length
		constexpr float attenuation = .23f;
		const V3 gravity = { 0, 0, -physics::gravityCmS2 };
		float c = std::cos( yaw ), s = std::sin( yaw );
		M4 facing = simd_matrix( V4{ c, s, 0, 0 }, V4{ -s, c, 0, 0 }, V4{ 0, 0, 1, 0 }, V4{ 0, 0, 0, 1 } );
		const auto world = simd_mul( facing, head );
		for ( int i = 0; i < 2; ++i ) {
			const float sign = i ? 1.f : -1.f;
			const V3 pin = { .6f, 7.1f * sign, 149.1f };
			const auto at = simd_mul( world, simd_make_float4( pin, 1.f ) ).xyz;
			auto& h = hinges[i];
			if ( !ready || cut )
				h = {};
			else {
				// Translation is kept out of the attachment before the
				// subtraction, including in districts far from Bell Street.
				V3 speed = limit( ( ( position - last ) + ( at - h.previous ) ) / dt, 1150.f );
				V3 drive = limit( ( speed - h.speed ) / dt, 2380.f );
				h.speed = speed;
				h.drive += .36f * ( drive - h.drive );
				auto acceleration = across( gravity - h.drive, h.line ) / length;
				const float damping = ::engine::graph::expAttenuate(
					1.f, 2.f * attenuation * std::sqrt( physics::gravityCmS2 / length ), dt );
				h.rate = ( h.rate + acceleration * dt ) * damping;
				h.rate = limit( h.rate, 13.2f );
				V3 next = simd_normalize( h.line + dt * h.rate );
				next = deflect( h, next, at, sign, world, facing, lip );
				// Limit the small joint at the bottom of the hoop. The
				// local stop moves with each ear, including a deep fold.
				const V3 axis = -world.columns[2].xyz;
				const float cosine = simd_dot( axis, next );
				if ( cosine < .51f ) {
					auto sideways = across( next, axis );
					V3 tangent = simd_length_squared( sideways ) > .000001f ? simd_normalize( sideways )
																			: sign * world.columns[1].xyz;
					next = .51f * axis + std::sqrt( 1.f - .51f * .51f ) * tangent;
					// Only remove velocity that is pushing into the stop.
					V3 contact = simd_normalize( across( axis, next ) );
					h.rate -= std::min( 0.f, simd_dot( h.rate, contact ) ) * contact;
				}
				h.line = next;
				h.rate = across( h.rate, h.line );
			}
			h.previous = at;
			auto local = simd_mul( simd_transpose( world ), simd_make_float4( h.line, 0 ) ).xyz;
			V3 from = { 0, 0, -1 };
			V4 swing =
				simd_normalize( simd_make_float4( simd_cross( from, local ), 1.f + simd_dot( from, local ) ) );
			if ( !std::isfinite( simd_length_squared( swing ) ) )
				throw std::runtime_error( "Invalid pendant attachment" );
			cloth.swing[i] = swing;
			V3 delta = V3{ .96f, 7.2f * sign, 147.7f } - pin;
			V3 gem =
				pin + delta + 2.f * simd_cross( swing.xyz, simd_cross( swing.xyz, delta ) + swing.w * delta );
			cloth.stone[i] = simd_mul( head, simd_make_float4( gem, 1.f ) );
		}
		ready = true;
		last = position;
	}
	void visit( const auto& add ) const {
		auto include = [&]( V3 v ) {
			add( float( v.x ) );
			add( float( v.y ) );
			add( float( v.z ) );
		};
		add( ready );
		include( last );
		for ( auto& h : hinges ) {
			include( h.previous );
			include( h.speed );
			include( h.drive );
			include( h.line );
			include( h.rate );
		}
	}
};
} // namespace orra
