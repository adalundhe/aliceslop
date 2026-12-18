#pragma once
#include "Game/Physics/Driven.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>

namespace orra::physics::passage {
// A station observes one logical domain in this set. Adjacent physical
// providers may hand off a continuous interval without two transitions.
struct Witness {
	Site site;
	float begin{}, end{};
	bool startsInside{}, endsInside{}, continuous{};
};

template <unsigned Capacity> class Set {
	struct Resident {
		Site site;
		Entity owner;
	};
	struct Plan {
		Entity owner;
		Listener next;
	};
	std::array<Resident, Capacity> occupied{};
	std::array<Witness, Capacity> received{};
	std::array<Change, 2 * Capacity> published{};
	unsigned size{}, pending{};
	Totals total{};
	Fault error{};
	uint64_t history{};
	Fault reject( Fault why ) {
		size = pending = 0;
		++total.rejected;
		total.fault = why;
		error = Fault::None;
		return why;
	}
	void remember( const Change& e ) {
		const auto absorb = [&]( uint64_t value ) { history = ( history ^ value ) * 1099511628211ull; };
		absorb( e.site.station );
		absorb( e.site.reach );
		absorb( ( uint64_t( e.site.instance ) << 24 ) | ( uint64_t( e.site.part ) << 16 ) |
				( uint64_t( e.edge ) << 8 ) | uint64_t( e.reason ) );
		absorb( ( uint64_t( std::bit_cast<uint32_t>( e.begin ) ) << 32 ) | std::bit_cast<uint32_t>( e.end ) );
	}

public:
	static_assert( Capacity > 0 );
	std::span<const Change> changes() const { return { published.data(), size }; }
	const Totals& totals() const { return total; }
	uint64_t digest() const {
		uint64_t key = history ^ std::rotl( total.rejected, 7 ) ^ std::rotl( uint64_t( total.fault ), 21 );
		for ( unsigned i = 0; i < total.occupied; ++i )
			key =
				( key ^ occupied[i].site.station ^ std::rotl( occupied[i].site.reach, 13 ) ) * 1099511628211ull;
		return key;
	}
	bool contains( uint64_t station ) const {
		const auto last = occupied.begin() + total.occupied;
		const auto it =
			std::lower_bound( occupied.begin(), last, station,
							  []( const Resident& x, uint64_t key ) { return x.site.station < key; } );
		return it != last && it->site.station == station;
	}
	void fail( Fault reason ) {
		if ( error == Fault::None )
			error = reason;
	}
	void offer( Witness w ) {
		if ( !w.site.station || !w.site.reach || !w.site.instance ||
			 !( 0.f <= w.begin && w.begin < w.end && w.end <= 1.f ) || ( w.startsInside && w.begin != 0 ) ||
			 ( w.endsInside && w.end != 1 ) || ( !w.continuous && !( w.startsInside && w.endsInside ) ) )
			return fail( Fault::Invalid );
		if ( pending == Capacity )
			return fail( Fault::Capacity );
		received[pending++] = w;
	}

	// A world reset may preserve its player entity. Retire confirmed
	// memberships on the old chart before replacing the ledger. Discard
	// any uncommitted input, including faults from an abandoned batch.
	[[nodiscard]] Fault retire( Registry& entities ) {
		pending = 0;
		error = Fault::None;
		return commit( entities, []( uint64_t ) { return false; } );
	}

	// Publications are atomic with respect to the observer. A missing or
	// rejected physical witness is never turned into a made-up dry exit.
	[[nodiscard]] Fault commit( Registry& entities, const auto& stillBound ) {
		if ( error != Fault::None )
			return reject( error );
		if ( !pending && !total.occupied ) {
			size = 0;
			total.fault = Fault::None;
			return Fault::None;
		}
		std::sort( received.begin(), received.begin() + pending,
				   []( const Witness& a, const Witness& b ) { return a.site.station < b.site.station; } );
		std::array<Notice, 2 * Capacity> notices;
		std::array<Resident, Capacity> next;
		unsigned count = 0, kept = 0, cursor = 0;
		const auto emit = [&]( const Resident& who, Edge edge, Reason reason, float begin, float end ) {
			notices[count++] = { who.owner, { who.site, begin, end, edge, reason } };
		};
		const auto lost = [&]( const Resident& old ) {
			const auto why = entities.alive( old.owner ) && stillBound( old.site.station ) ? Reason::Interrupted
																						   : Reason::Retired;
			emit( old, Edge::Exit, why, 0, 0 );
		};
		for ( unsigned i = 0; i < pending; ++i ) {
			const auto& w = received[i];
			if ( i && received[i - 1].site.station == w.site.station )
				return reject( Fault::Duplicate );
			const Resident now{ w.site, entities.resolve( w.site.instance ) };
			const auto* source = entities.get<Driven>( now.owner );
			const auto* observer = entities.get<PassageObserver>( now.owner );
			if ( !now.owner || !source || !observer || !source->shape.base || !observer->policy.base ||
				 !source->shape.state.observePassage || !observer->policy.base->data.water )
				return reject( Fault::Unbound );
			const auto& address = source->shape.state;
			if ( address.instance != w.site.instance || address.root != ( w.site.station & ~0xffffull ) ||
				 !( w.site.station & 0xffffu ) || observer->policy.state.root != address.root ||
				 observer->policy.state.instance != address.instance ||
				 observer->policy.base->data.contactPattern != source->shape.base->uuid )
				return reject( Fault::Mismatched );
			while ( cursor < total.occupied && occupied[cursor].site.station < w.site.station )
				lost( occupied[cursor++] );
			bool inside = false;
			if ( cursor < total.occupied && occupied[cursor].site.station == w.site.station ) {
				const auto& old = occupied[cursor++];
				inside = old.owner == now.owner && w.continuous && w.startsInside;
				if ( !inside )
					lost( old );
			}
			if ( w.endsInside ) {
				next[kept++] = now;
				if ( !inside ) {
					const auto t = w.continuous ? w.begin : 1.f;
					emit( now, Edge::Enter, w.continuous ? Reason::Travel : Reason::Placement, t, t );
				}
			} else if ( inside )
				emit( now, Edge::Exit, Reason::Travel, w.end, w.end );
			else
				emit( now, Edge::Cross, Reason::Travel, w.begin, w.end );
		}
		while ( cursor < total.occupied )
			lost( occupied[cursor++] );

		if ( count == 0 ) {
			std::copy_n( next.begin(), kept, occupied.begin() );
			total.fault = Fault::None;
			size = pending = 0;
			return Fault::None;
		}
		// Each prior member can leave once, each receipt can produce
		// at most one new edge. One observer receives its ordered subset.
		std::sort( notices.begin(), notices.begin() + count, []( const Notice& a, const Notice& b ) {
			const auto& x = a.event;
			const auto& y = b.event;
			if ( x.begin != y.begin )
				return x.begin < y.begin;
			if ( x.edge != y.edge )
				return x.edge < y.edge;
			return x.site.station < y.site.station;
		} );
		Totals aggregate = total;
		aggregate.fault = Fault::None;
		std::array<Plan, 2 * Capacity> commits;
		unsigned plans = 0;
		const std::span<const Notice> rows{ notices.data(), count };
		for ( const auto& row : rows ) {
			if ( !aggregate.accept( row.event.edge ) )
				return reject( Fault::Mismatched );
			if ( row.event.reason == Reason::Retired && !entities.alive( row.owner ) )
				continue;
			if ( std::any_of( commits.begin(), commits.begin() + plans,
							  [&]( const Plan& p ) { return p.owner == row.owner; } ) )
				continue;
			const auto request = row.owner.send( Observe{ row.owner } );
			const auto result = request.run( Context<Observe::Services>{ entities, rows } );
			if ( !result )
				return reject( std::holds_alternative<Fault>( result.error() )
								   ? std::get<Fault>( result.error() )
								   : Fault::Unbound );
			commits[plans++] = { row.owner, result.value() };
		}
		if ( aggregate.occupied != kept )
			return reject( Fault::Mismatched );
		for ( unsigned i = 0; i < plans; ++i ) {
			const auto& c = commits[i];
			auto destination = *entities.get<PassageObserver>( c.owner );
			destination.policy.state = c.next;
			if ( !entities.replace( c.owner, destination ) )
				throw std::logic_error( "Changed passage binding during publication" );
		}
		for ( unsigned i = 0; i < count; ++i ) {
			published[i] = notices[i].event;
			remember( published[i] );
		}
		std::copy_n( next.begin(), kept, occupied.begin() );
		size = count;
		total = aggregate;
		pending = 0;
		return Fault::None;
	}
};
} // namespace orra::physics::passage
