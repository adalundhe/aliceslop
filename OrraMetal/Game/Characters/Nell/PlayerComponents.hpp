#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Graphs/Generated/FollowHeight.hpp"
#include "Resources/Generated/Adaptation.hpp"
#include "Resources/Generated/Follow.hpp"
#include "Game/Characters/Nell/PlayerIntent.hpp"
#include "Game/Runtime/Framing.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <algorithm>
#include <cmath>
#include <bit>

namespace orra::player {
enum class Fault : uint8_t { BadCommand, BadHeight, BadIlluminance };
struct Command {
	V2 wish{};
	bool sprint = false, jump = false, dash = false, parry = false, focus = false;
	PlayerIntent intent{};
	bool same( const Command& other ) const {
		return simd_equal( wish, other.wish ) && sprint == other.sprint && jump == other.jump &&
			   dash == other.dash && parry == other.parry && focus == other.focus && intent == other.intent;
	}
	bool impulse() const { return jump || dash || parry || intent.pressed; }
};
struct Locomotion;
struct Interaction;
struct Control {
	using Receivers = Components<Locomotion, Interaction>;
	static constexpr bool requireAll = true;
	using Services = fx::Unit;
	using Error = Fault;
	using Reply = Command;
	Command command;
	Reply initial() const { return {}; }
};

struct Locomotion {
	auto receive( const Control& c, const Command& prior ) const {
		return fx::defer<Command, Fault, fx::Unit>( [prior, cmd = c.command]( const fx::Unit& ) {
			using Result = fx::Result<Command, Fault>;
			auto next = prior;
			float v = simd_length( cmd.wish );
			if ( !std::isfinite( v ) )
				return Result::failure( Fault::BadCommand );
			next.wish = v > 1.f ? simd_normalize( cmd.wish ) : cmd.wish;
			next.sprint = cmd.sprint;
			next.jump = cmd.jump;
			next.dash = cmd.dash;
			return Result::success( next );
		} );
	}
};
struct Interaction {
	auto receive( const Control& c, const Command& prior ) const {
		return fx::defer<Command, Fault, fx::Unit>( [prior, cmd = c.command]( const fx::Unit& ) {
			using Result = fx::Result<Command, Fault>;
			if ( !cmd.intent.valid() )
				return Result::failure( Fault::BadCommand );
			auto next = prior;
			next.focus = cmd.focus;
			next.parry = cmd.parry;
			next.intent = cmd.intent;
			return Result::success( next );
		} );
	}
};

struct Support {
	float feet = 0, surface = 0, body = 0;
	bool aloft = false;
	bool operator==( const Support& ) const = default;
};
struct CameraMount;
struct Follow {
	using Receivers = Components<CameraMount>;
	using Services = fx::Unit;
	using Error = Fault;
	using Reply = graph::FollowHeight::Outputs;
	Support sample;
	float seconds;
	Reply initial() const { return {}; }
};
struct CameraMount {
	Instance<resources::Follow::Data, float> level{ &resources::Follow::Dancer };
	auto receive( const Follow& f, const Follow::Reply& ) const {
		return fx::defer<Follow::Reply, Fault, fx::Unit>( [state = level, f]( const fx::Unit& ) {
			using Result = fx::Result<Follow::Reply, Fault>;
			const auto& v = f.sample;
			const auto& p = state.base->data;
			if ( !std::isfinite( v.feet + v.surface + v.body + f.seconds + state.state ) || f.seconds <= 0 )
				return Result::failure( Fault::BadHeight );
			return Result::success(
				graph::FollowHeight::evaluate( { state.state, v.feet, v.surface, v.body, v.aloft, p.ascent,
												 p.responsePerSecond, f.seconds, p.stopCm } ) );
		} );
	}
};

// Relative scene-linear daylight and local fixtures. Camera exposure and
// display white are deliberately absent. The eye sees an extended field.
struct Incident {
	float local = 0, sky = 0, day = 0, cosine = 0;
	bool sheltered = false;
	float directPulse = 0, diffusePulse = 0;
};
struct Eye;
struct Illuminate {
	using Receivers = Components<Eye>;
	using Services = fx::Unit;
	using Error = Fault;
	using Reply = float;
	Incident light;
	float initial() const { return 0; }
};

struct Iris {
	struct Pending {
		uint64_t due;
		float value;
	};
	static constexpr size_t capacity =
		2 + size_t( resources::Adaptation::Hazel.data.delaySeconds * SimulationHz + .5f );
	std::array<Pending, capacity> arrivals{};
	unsigned first = 0, count = 0;
	float value = 1, target = 1, previous = 1;
	void prime( float start ) {
		first = count = 0;
		value = target = previous = start;
	}
	bool expose( uint64_t now, float next, const resources::Adaptation::Data& p, bool boundary = false ) {
		// The dim tail of a short pulse may be smaller than one
		// ordinary update. Preserve its exact return to the steady field.
		if ( next == previous || ( !boundary && std::abs( next - previous ) < p.minimumDelta ) )
			return false;
		if ( count == capacity )
			throw std::length_error( "pupil history exhausted" );
		const auto delay = uint64_t( std::lround( p.delaySeconds * SimulationHz ) );
		arrivals[( first + count ) % capacity] = { now + delay, next };
		++count;
		previous = next;
		return true;
	}
	// Return a local deadline only while a stimulus or residual motion exists.
	uint64_t next( uint64_t now ) const {
		if ( value != target )
			return now + 1;
		return count ? arrivals[first].due : UINT64_MAX;
	}
	void advance( uint64_t now, const resources::Adaptation::Data& p ) {
		while ( count && arrivals[first].due <= now ) {
			target = arrivals[first].value;
			first = ( first + 1 ) % capacity;
			--count;
		}
		if ( value == target )
			return;
		const float rate = target < value ? p.constrictPerSecond : p.dilatePerSecond;
		const float k = 1.f - std::exp( -rate * SimulationTick );
		const auto step = value + ( target - value ) * k;
		value = std::abs( step - target ) < .00004f || step == value ? target : step;
	}
};

struct Eye {
	Instance<resources::Adaptation::Data, Iris> iris{ &resources::Adaptation::Hazel };
	auto receive( const Illuminate& request, float ) const {
		return fx::defer<float, Fault, fx::Unit>( [s = request.light, profile = iris.base]( const fx::Unit& ) {
			using Result = fx::Result<float, Fault>;
			if ( !std::isfinite( s.local + s.sky + s.day + s.cosine + s.directPulse + s.diffusePulse ) ||
				 s.local < 0 || s.sky < 0 || s.directPulse < 0 || s.diffusePulse < 0 || s.day < 0 ||
				 s.day > 1 || std::abs( s.cosine ) > 1.0001f )
				return Result::failure( Fault::BadIlluminance );
			const auto& p = profile->data;
			const float skyGain = p.moonGain + s.day * ( p.daylightGain - p.moonGain );
			const float field =
				s.sheltered ? p.shaded : p.diffuse + ( 1 - p.diffuse ) * std::max( 0.f, s.cosine );
			const float pulse = s.sheltered ? p.shaded * s.diffusePulse : s.directPulse + s.diffusePulse;
			const float flux = s.local + skyGain * field * s.sky + p.daylightGain * pulse;
			return Result::success( std::clamp( p.maxScale - p.localGain * flux, p.minScale, p.maxScale ) );
		} );
	}
};
static_assert( resources::Adaptation::Hazel.data.delaySeconds >= 0 &&
			   resources::Follow::Dancer.data.sampleSeconds >= SimulationTick &&
			   resources::Adaptation::Hazel.data.delaySeconds <
				   ( Iris::capacity - 1 ) * resources::Follow::Dancer.data.sampleSeconds &&
			   resources::Follow::Dancer.data.responsePerSecond > 0 &&
			   resources::Adaptation::Hazel.data.constrictPerSecond > 0 &&
			   resources::Adaptation::Hazel.data.dilatePerSecond > 0 );

inline void compose( Registry& world, Entity player, Entity view ) {
	if ( !world.attach( player, Locomotion{} ) || !world.attach( player, Interaction{} ) ||
		 !world.attach( player, Eye{} ) || !world.attach( view, CameraMount{} ) ||
		 !world.attach( view, Viewfinder{} ) )
		throw std::logic_error( "Duplicate or stale player composition" );
}
} // namespace orra::player
