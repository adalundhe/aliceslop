#pragma once
#include "Engine/Core/Effect.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Locomotion/Perception.hpp"
#include "Resources/Generated/VisualResponse.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace orra::attention {
using Profile = resources::VisualResponse::Data;

// Seconds before a visual signal can recruit the existing gaze and support
// drives. These are authored decisions for the avatar, separate from the
// player's commands, actual contact and any eligibility window.
constexpr bool valid( const Profile& p ) {
	return p.orientUrgentSec >= .08f && p.orientUrgentSec <= p.orientQuietSec &&
		   p.orientQuietSec <= p.prepareQuietSec && p.orientUrgentSec <= p.prepareUrgentSec &&
		   p.prepareUrgentSec <= p.prepareQuietSec && p.prepareQuietSec <= .60f && p.changeUrgentSec >= .04f &&
		   p.changeUrgentSec <= p.changeQuietSec && p.changeQuietSec <= p.orientUrgentSec &&
		   p.memorySec > 0.f && p.memorySec <= .36f;
}
static_assert( valid( resources::VisualResponse::Nell.data ) );

// A visual sample carries no authority to move the root or acknowledge a
// receipt. A short gap preserves recognition but cannot initiate a response.
struct Notice {
	uint32_t subject = 0;
	float interest = 0, loom = 0, warning = 0, overhead = 0;
	uint32_t remembered = 0;
};
struct Recognition {
	uint32_t subject = 0;
	float orient = 0, prepare = 0, change = 0, hiddenSec = 0;
	bool operator==( const Recognition& ) const = default;
	void visit( const auto& add ) const {
		add( subject );
		add( orient );
		add( prepare );
		add( change );
		add( hiddenSec );
	}
};
using Observer = Instance<Profile, Recognition>;

struct Exposure {
	uint32_t subject;
	float salience;
	bool warning;
	static Exposure read( const Perception& cue ) {
		const float approaching = std::max( cue.loom, cue.warning * cue.breadth );
		return { cue.visualTarget(), std::max( approaching, .5f * cue.interest ),
				 cue.warning > 0.f || cue.overhead > 0.f };
	}
};
enum class Fault { InvalidInterval, InvalidProfile };
inline auto recognize( Exposure sample, float dt ) {
	return fx::defer<Recognition, Fault, Observer>( [=]( const Observer& eye ) {
		using Result = fx::Result<Recognition, Fault>;
		const auto& p = eye.base->data;
		if ( !( dt > 0.f && dt <= 1.f ) )
			return Result::failure( Fault::InvalidInterval );
		if ( !valid( p ) )
			return Result::failure( Fault::InvalidProfile );
		auto next = eye.state;
		if ( !sample.subject ) {
			next.hiddenSec += dt;
			if ( next.orient < 1.f || next.hiddenSec >= p.memorySec )
				next = {};
		} else if ( sample.subject != next.subject ) {
			// A new sample has zero elapsed observation time.
			next = { sample.subject };
		} else {
			const float elapsed = next.hiddenSec > 0.f ? 0.f : dt;
			next.hiddenSec = 0;
			const auto evidence = [&]( float value, float quiet, float urgent ) {
				return std::min( 1.f, value + elapsed / std::lerp( quiet, urgent, sample.salience ) );
			};
			next.orient = evidence( next.orient, p.orientQuietSec, p.orientUrgentSec );
			next.prepare = evidence( next.prepare, p.prepareQuietSec, p.prepareUrgentSec );
			next.change = sample.warning ? evidence( next.change, p.changeQuietSec, p.changeUrgentSec ) : 0.f;
		}
		return Result::success( next );
	} );
}

class Response {
	Observer eye;

public:
	explicit Response( const Resource<Profile>& profile ) : eye( &profile ) {
		if ( !valid( profile.data ) )
			resources::invalid( "Invalid visual response profile" );
	}
	Response( Resource<Profile>&& ) = delete;
	void visit( const auto& add ) const { eye.state.visit( add ); }
	Notice observe( const Perception& cue, float dt ) {
		const auto sample = Exposure::read( cue );
		const auto& state = eye.state;
		// No polling an empty queue. Stable observations and true idle need no
		// integration. The established mark itself still follows its owner.
		if ( !sample.subject && !state.subject )
			return {};
		if ( !sample.subject || sample.subject != state.subject || state.hiddenSec || state.prepare < 1.f ||
			 state.change != ( sample.warning ? 1.f : 0.f ) ) {
			auto result = recognize( sample, dt ).run( eye );
			if ( !result )
				resources::invalid( "Invalid visual response interval or profile" );
			eye.state = result.value();
		}
		const bool looking = sample.subject && ( cue.fixed || state.orient >= 1.f );
		if ( !looking )
			return { 0, 0, 0, 0, 0, state.subject };
		const bool respond = state.prepare >= 1.f && state.change >= 1.f;
		return { sample.subject,
				 cue.interest,
				 cue.loom,
				 respond ? cue.warning : 0.f,
				 respond ? cue.overhead : 0.f,
				 0 };
	}
};
} // namespace orra::attention
