#pragma once
#include "Game/Combat/Injuries.hpp"

namespace orra::impact {
// One publisher owns each body. Consumers see the result of the same
// commit in serial order. A frame, a sound or a pose sample cannot replay
// a hit. There are no per-subscriber queues or callbacks into the solver.
struct Event {
	Hit hit;
	Response response;
	bool disabled;
	bool separated;
	Medium surface = Medium::Count;
	bool turned() const { return hit.shape.action == Action::Deflect; }
	Reply reply() const {
		Reply r;
		if ( hit.source == nell && ( turned() || hit.stroke ) && hit.valid() && response.effective() &&
			 response.transfer.moving() && response.outcome.lost <= combat::Vitality::full ) {
			r.sequence = hit.serial;
			r.action = hit.stroke;
			r.opponent = hit.recipient;
			r.taken = response.outcome.lost;
			r.turned = turned();
		}
		return r;
	}
};

class Events {
public:
	void clear() {
		count = 0;
		ready = 0;
		support = {};
		payment = {};
	}
	void begin( Injuries& state, float dt ) {
		clear();
		if ( !state.awake() )
			return;
		const unsigned before = state.disabled();
		state.advance( dt );
		ready = before & ~state.disabled();
	}
	// One typed credit per owner publication. A repeated read or rejected
	// retry cannot overwrite an earlier receipt or create a physical load.
	bool confirm( Injuries& state, const Reply& reply ) {
		if ( payment.serial )
			return false;
		payment = state.redeem( reply );
		return payment.serial != 0;
	}
	Redemption redemption() const { return payment; }
	// Return the change that was actually committed. Repeated samples,
	// a receding pair or a hit on a missing part produce no event.
	const Event* apply( Injuries& state, const Hit& h, const Part& profile ) {
		if ( count >= values.size() )
			throw std::length_error( "Anatomy event budget" );
		return commit( state, h, profile, evaluate( h, profile ) );
	}

private:
	friend class ContactWrite;
	const Event* commit( Injuries& state, const Hit& h, const Part& profile, const Response& response ) {
		const auto before = state.part( h.site.part );
		const auto r = state.commit( h, profile, response );
		if ( !r.effective() )
			return nullptr;
		const auto& current = state.part( h.site.part );
		auto& published = values[count++];
		published = { h, r, current.disabled && !before.disabled, current.detached && !before.detached,
					  profile.surface };
		return &published;
	}

public:
	const Event* begin() const { return values.data(); }
	const Event* end() const { return begin() + count; }
	bool loaded() const { return count || support.active(); }
	bool empty() const { return !loaded() && !ready && !payment.serial; }
	const WorldLoad& load() const { return support; }
	bool carry( const WorldLoad& value ) {
		if ( !value.active() || !value.valid() ||
			 ( support.active() && support.recipient != value.recipient ) || value.serial <= support.serial )
			return false;
		support = value;
		return true;
	}
	uint32_t recovered() const { return ready; }
	size_t size() const { return count; }
	// The simulation digest already records the accepted serial and
	// resulting vitality in Injuries. Keep this projection off the tape.
	uint64_t digest() const {
		uint64_t key = ( uint64_t( ready ) << 32 | count ) ^ std::rotl( support.digest(), 17 );
		for ( const auto& e : *this )
			key = std::rotl( key, 9 ) ^ e.hit.digest() ^ ( uint64_t( e.disabled ) << 3 ) ^
				  ( uint64_t( e.separated ) << 6 ) ^ ( uint64_t( e.response.outcome.lost ) << 8 ) ^
				  ( uint64_t( e.response.outcome.guard ) << 32 ) ^
				  ( uint64_t( e.response.outcome.applied ) << 40 );
		return key;
	}

private:
	std::array<Event, Batch::capacity> values{};
	size_t count = 0;
	uint32_t ready = 0;
	WorldLoad support{};
	Redemption payment{};
};
} // namespace orra::impact
