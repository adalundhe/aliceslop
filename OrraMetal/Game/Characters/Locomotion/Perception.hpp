#pragma once
#include "Game/Characters/Nell/NellParts.hpp"
#include "Game/Combat/ContactEvents.hpp"
#include <cmath>
namespace orra {
// A sample of a completed encounter tick, in world centimetres.
// Only confirmed bodily contact is allowed to carry an impulse.
struct Perception {
	// Strongest-contact motion and guard interruption answer different
	// questions. Any unblocked moving contact in the batch breaks a hold.
	class Blocks {
		uint32_t source = 0;
		uint8_t sides = 0;
		bool exposed = false, mixed = false;

	public:
		void include( const impact::Event& event ) {
			if ( event.hit.recipient != impact::nell || !event.response.transfer.moving() )
				return;
			const unsigned site = event.hit.site.part;
			if ( event.response.outcome.guard != combat::Guard::Blocked || !event.hit.guarded ||
				 !anatomy::carried( site ) ) {
				exposed = true;
				return;
			}
			mixed |= source && source != event.hit.source;
			source = event.hit.source;
			sides |= uint8_t( 1u << anatomy::armSide( site ) );
		}
		bool retained( uint8_t previous ) const { return !exposed && sides && ( sides & previous ) == sides; }
		bool empty() const { return !sides && !exposed; }
		uint32_t owner() const { return mixed || exposed ? 0u : source; }
	};
	V3 markCm{};
	V2 impulse{};
	V2 travel{}; // external horizontal recovery, never a heading

	// A seen, advancing shape. Breadth and height are normalized
	// framing cues. Crossing is signed about Nell's facing direction.
	float warning = 0, overhead = 0;
	float breadth = 0, crossing = 0;
	bool fixed = false;
	float interest = 0, loom = 0, contact = 0, press = 0;
	uint32_t target = 0;
	uint32_t challenger = 0; // only a visible, selected Last Applause
	float arrival = 0;		 // signed incoming side in the caller's frame
	uint8_t serial = 0;
	impact::Batch damage{};
	impact::Reply reply{};
	// Set only by the receiving owner, after the generation and
	// serial have passed. Never replay it from a perception sample.
	combat::GuardImpact guardImpact{};
	uint32_t landedStroke = 0, travelSource = 0;
	Blocks blocks{};
	// Contact and a visible subject can have different owners. Authored
	// single-source cues use target until a second owner actually appears.
	uint32_t seenTarget = 0;
	uint32_t visualTarget() const { return interest > 0.f ? ( seenTarget ? seenTarget : target ) : 0u; }
	// The latest directed response owns this tick's credit. Sampling
	// twice for focus must not pay twice or advance the encounter.
	void confirm( const impact::Event& e ) {
		auto result = e.reply();
		if ( result.serial() > reply.serial() ) {
			reply = result;
			landedStroke = reply.stroke();
		}
	}
	// The same committed body response sets the support delay and
	// presentation class. Sound never grants either physical contact or recovery.
	static bool heavy( const impact::Response& r ) { return r.body > .61f; }
	// Project the strongest actual contact into the common reaction
	// controls. A source behind the player never acquires visual focus.
	void react( const impact::Hit& hit, const impact::Response& r ) {
		if ( !r.effective() || !r.transfer.moving() )
			return;
		const float strength = impact::unit( .23f * r.local + .94f * r.body );
		if ( strength < contact )
			return;
		if ( challenger && target != hit.source ) {
			challenger = 0;
			arrival = 0;
		}
		seenTarget = visualTarget();
		target = hit.source;
		const auto j = r.transfer.impulseNs.xy;
		impulse = simd_length_squared( j ) > .0001f ? simd_normalize( j ) : V2{};
		contact = strength;
		if ( !serial || ( serial & 0xf0 ) == 64 )
			serial = uint8_t( ( heavy( r ) ? 32 : 16 ) | ( hit.serial & 15 ) );
	}
	bool valid() const {
		auto unit = []( float x ) { return x >= 0 && x <= 1; };
		if ( ( seenTarget && !( interest > 0.f ) ) || !damage.valid() || landedStroke != reply.stroke() ||
			 ( travelSource && !simd_length_squared( travel ) ) )
			return false;
		for ( const auto& hit : damage )
			if ( hit.recipient != impact::nell || hit.site.part >= anatomy::Count )
				return false;
		return std::isfinite( simd_length_squared( markCm ) ) && arrival >= -1.f && arrival <= 1.f &&
			   ( !arrival || challenger ) && ( !challenger || challenger == target ) &&
			   simd_length_squared( impulse ) <= 1.001f && simd_length_squared( travel ) <= 1.001f &&
			   crossing >= -1.f && crossing <= 1.f && unit( breadth ) && unit( warning ) && unit( overhead ) &&
			   unit( interest ) && unit( loom ) && unit( contact ) && unit( press ) &&
			   ( target || !( fixed || breadth || crossing || interest || loom || contact || press || warning ||
							  overhead || simd_length_squared( travel ) > 0 ) ) &&
			   ( !press || simd_length_squared( travel ) == 0 ) &&
			   ( !( simd_length_squared( travel ) > 0 ) || ( serial & 0xf0 ) == 16 ||
				 ( serial & 0xf0 ) == 32 ) &&
			   ( !contact || ( ( serial & 0xf0 ) == 16 || ( serial & 0xf0 ) == 32 ) );
	}
};
} // namespace orra
