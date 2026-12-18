#pragma once
#include "Game/Runtime/Controls.hpp"
#include "Game/Runtime/StartMark.hpp"
#include <string_view>

namespace orra {
// Scripted controls, no authored transforms or gameplay bypasses. Both
// live and offline tests supply the same samples to the timestamp queue.
struct PlayerRoute {
	enum class Move {
		Promenade,
		Analog,
		Turns,
		Footwork,
		Roll,
		Reverse,
		SideRoll,
		Low,
		Dress,
		Reach,
		Return,
		Guards,
		Vault,
		VaultFree,
		Traverse,
		Mantle,
		Climb,
		Down,
		Drop,
		ApplauseNone,
		ApplauseJ,
		ApplauseK,
		Towpath,
		Staith,
		ApplauseRecall,
		ApplauseRest,
		ApplauseOther,
		Wharf,
		ApplauseRelease,
		LowPace,
		OpenPace,
		Kerb
	};
	struct Plan {
		std::string_view name;
		Move test;
		StartMark mark;
		unsigned seconds;
	};
	static constexpr Plan cases[] = { { "wharf", Move::Wharf, StartMark::Staith, 8 },
									  { "staith", Move::Staith, StartMark::Staith, 11 },
									  { "towpath", Move::Towpath, StartMark::Quay, 6 },
									  { "kerb", Move::Kerb, StartMark::Quay, 6 },
									  { "promenade", Move::Promenade, StartMark::Street, 24 },
									  { "analog", Move::Analog, StartMark::ClearLane, 9 },
									  { "turns", Move::Turns, StartMark::ClearLane, 8 },
									  { "footwork", Move::Footwork, StartMark::Street, 7 },
									  { "roll", Move::Roll, StartMark::ClearLane, 5 },
									  { "retreat", Move::Reverse, StartMark::Street, 5 },
									  { "lateral", Move::SideRoll, StartMark::Street, 6 },
									  { "crouch", Move::Low, StartMark::Street, 8 },
									  { "crouch-pace", Move::LowPace, StartMark::Street, 14 },
									  { "standing-pace", Move::OpenPace, StartMark::ClearLane, 11 },
									  { "stow", Move::Dress, StartMark::Street, 6 },
									  { "phrasing", Move::Reach, StartMark::ClearLane, 10 },
									  { "guards", Move::Guards, StartMark::Street, 7 },
									  { "return", Move::Return, StartMark::Applause, 6 },
									  { "vault", Move::Vault, StartMark::Pew, 4 },
									  { "vault-free", Move::VaultFree, StartMark::Pew, 5 },
									  { "hang", Move::Traverse, StartMark::Press, 7 },
									  { "pull-up", Move::Mantle, StartMark::UpperPress, 5 },
									  { "climb", Move::Climb, StartMark::Ladder, 8 },
									  { "descend", Move::Down, StartMark::LadderTop, 9 },
									  { "lower", Move::Drop, StartMark::GalleryEdge, 6 },
									  { "applause-none", Move::ApplauseNone, StartMark::Applause, 6 },
									  { "applause-j", Move::ApplauseJ, StartMark::Applause, 6 },
									  { "applause-k", Move::ApplauseK, StartMark::Applause, 6 },
									  { "applause-recall", Move::ApplauseRecall, StartMark::Applause, 3 },
									  { "applause-rest", Move::ApplauseRest, StartMark::Applause, 3 },
									  { "applause-other", Move::ApplauseOther, StartMark::Applause, 3 },
									  { "applause-release", Move::ApplauseRelease, StartMark::Applause, 3 } };
	Plan plan;
	explicit PlayerRoute( std::string_view name ) {
		for ( auto item : cases )
			if ( item.name == name ) {
				plan = item;
				return;
			}
		throw std::invalid_argument( "Unknown Nell input route" );
	}
	int frames() const { return int( 60 * plan.seconds ); }
	void enqueue( Controls& controls ) const {
		controls.start( 0, 0 );
		auto at = []( unsigned i ) { return ( i + .5 ) / 120.; };
		auto key = [&]( unsigned down, unsigned up, uint16_t k ) {
			controls.key( at( down ), k, true );
			controls.key( at( up ), k, false );
		};
		auto act = [&]( unsigned i, ActionKey action, unsigned duration = 2 ) {
			key( i, i + duration, controls.profile.actionBindings[unsigned( action )] );
		};
		constexpr uint16_t W = 13, S = 1, D = 2, A = 0, Q = 12, Space = 49, G = 5;
		using enum ActionKey;
		switch ( plan.test ) {
			case Move::Wharf:
				// Cross the main pound, accelerate off the landing and slow
				// on the street. Mouse input turns towards the working lane
				// and looks back at the crossing after releasing movement.
				key( 34, 732, A );
				controls.shift( at( 84 ), true );
				controls.shift( at( 499 ), false );
				for ( unsigned j = 0; j < 131; j++ )
					controls.drag( at( 7 + j ), -2, j < 46 ? -1 : 0 );
				for ( unsigned j = 0; j < 152; j++ )
					controls.drag( at( 746 + j ), 3, j < 32 ? -1 : 0 );
				break;
			case Move::Staith:
				// Approach the open handrail on the footbridge. Look down
				// while crossing past the landing, then release both controls.
				key( 24, 118, W );
				key( 96, 1040, A );
				for ( unsigned j = 0; j < 70; ++j )
					controls.drag( at( 35 + j ), 0, 1 );
				break;
			case Move::Kerb:
				// Approach the bank from the bridge, then release both keys.
				// The ordinary mouse pitch includes the joint under the feet.
				key( 30, 175, S );
				key( 144, 588, D );
				for ( unsigned j = 0; j < 84; ++j )
					controls.drag( at( 8 + j ), 0, 1 );
				break;
			case Move::Towpath:
				// Approach the coping, turn along the edge and release.
				// Every sample goes through the ordinary input queue.
				key( 30, 145, W );
				key( 116, 554, D );
				break;
			case Move::Promenade:
				// Approach the street from its south lane. Release shift
				// before W so deceleration and the stop remain playable.
				key( 30, 225, A );
				key( 194, 2676, W );
				controls.shift( at( 300 ), true );
				controls.shift( at( 2496 ), false );
				break;
			case Move::Analog:
				for ( unsigned t = 35; t < 725; t += 3 ) {
					const float f = ( t - 35 ) / 690.f;
					const float fraction = std::sin( f * 3.14159265f );
					controls.stick( at( t ), .22f * std::sin( 2.f * f * 3.14159265f ) * fraction,
									.945f * fraction );
				}
				controls.shift( at( 304 ), true );
				controls.shift( at( 550 ), false );
				controls.stick( at( 725 ), 0, 0 );
				break;
			case Move::Turns:
				key( 42, 280, W );
				key( 233, 395, D );
				key( 386, 580, S );
				key( 538, 684, A );
				break;
			case Move::Footwork:
				key( 62, 64, A );
				act( 62, Step );
				key( 237, 239, D );
				act( 237, Step );
				act( 424, Step );
				key( 598, 600, W );
				key( 598, 600, A );
				act( 598, Step );
				break;
			case Move::Roll:
				key( 40, 190, W );
				act( 122, Roll );
				break;
			case Move::Reverse:
				key( 74, 76, S );
				act( 74, Roll );
				break;
			case Move::SideRoll:
				key( 68, 70, A );
				act( 68, Roll );
				key( 363, 365, D );
				act( 363, Roll );
				break;
			case Move::OpenPace:
				// The same forward key through walk, run and walk.
				// A single independent dash edge while walking.
				// Leave space to complete the burst and settle before
				// reaching the occupied end of Bell Street.
				key( 72, 900, W );
				controls.shift( at( 300 ), true );
				controls.shift( at( 475 ), false );
				key( 681, 683, G );
				break;
			case Move::LowPace:
				// Hold the direction through both changes of pace. Only the
				// run button changes between the two careful approaches.
				act( 54, Crouch, 1336 );
				key( 185, 1280, W );
				controls.shift( at( 498 ), true );
				controls.shift( at( 918 ), false );
				break;
			case Move::Low:
				act( 54, Crouch, 599 );
				key( 202, 390, W );
				key( 326, 532, D );
				key( 496, 565, S );
				break;
			case Move::Dress:
				act( 61, Stow );
				act( 354, Stow );
				break;
			case Move::Reach:
				act( 72, Cut );
				act( 270, BackCut );
				act( 478, Sweep );
				act( 722, Lunge );
				act( 949, Point );
				break;
			case Move::Guards:
				act( 68, GuardLeft, 172 );
				act( 318, GuardRight, 147 );
				act( 562, GuardLeft, 3 );
				break;
			case Move::Return:
				key( 27, 630, Q );
				act( 87, GuardLeft );
				act( 210, GuardRight );
				act( 424, GuardRight );
				act( 539, GuardLeft );
				break;
			case Move::Vault:
				act( 150, Traverse );
				break;
			case Move::VaultFree:
				act( 5, Stow );
				act( 180, Traverse );
				break;
			case Move::Traverse:
				act( 4, Stow );
				act( 150, Traverse );
				key( 260, 320, D );
				key( 350, 410, A );
				key( 445, 447, Space );
				break;
			case Move::Mantle:
				act( 4, Stow );
				act( 150, Traverse, 180 );
				key( 150, 330, W );
				break;
			case Move::Climb:
				act( 4, Stow );
				act( 150, Traverse, 600 );
				key( 150, 750, W );
				break;
			case Move::Down:
				act( 4, Stow );
				act( 150, Traverse, 635 );
				key( 150, 785, W );
				break;
			case Move::Drop:
				act( 4, Stow );
				act( 150, Traverse );
				act( 390, Crouch );
				break;
			case Move::ApplauseRecall:
			case Move::ApplauseRelease:
			case Move::ApplauseRest:
			case Move::ApplauseOther:
				// Identical early F. No response, clock or result is consulted.
				key( 87, 89, 3 );
				if ( plan.test == Move::ApplauseRecall )
					act( 187, Cut );
				else if ( plan.test == Move::ApplauseRelease )
					act( 189, Cut );
				else if ( plan.test == Move::ApplauseOther )
					act( 194, BackCut );
				break;
			case Move::ApplauseNone:
				break;
			case Move::ApplauseJ:
			case Move::ApplauseK:
				act( 72, plan.test == Move::ApplauseJ ? Cut : BackCut );
				break;
		}
	}
};
} // namespace orra
