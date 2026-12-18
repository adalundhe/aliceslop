#pragma once
#include "Game/Combat/Recoil.hpp"
#include "Game/Combat/MarkExpiry.hpp"
#include "Game/Combat/ResidentRest.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Engine/Core/Jobs.hpp"
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <memory>
#include <vector>
#include <utility>

namespace orra::impact {
// Receipt bandwidth and lifetime are independent. Each damaged encounter
// keeps one address until recovery or explicit dismissal. Only rows with
// unsettled motion, local clocks or a live rest decision are integrated.
class Cases {
	static constexpr uint32_t kNotHot = UINT32_MAX;
	struct Case {
		ContactState body{};
		combat::AnchorResponse root{};
		ResidentRest rest{};
		MarkExpiry::Alarm until{};
		size_t index = 0;
		uint32_t hotIndex = kNotHot;
		uint32_t returnTick = 0;
		bool running = false;
	};
	using SlotMap = core::FlatMap<uint32_t, uint32_t>;
	// Contiguous slot pool + flat sorted actor->slot map eliminates all
	// std::map RB-tree per-node heap allocations while preserving O(1) slot
	// reuse, trivial copy semantics, and bit-exact journal ordering.
	std::unique_ptr<double> markTime;
	std::vector<Case> pool;
	std::vector<uint32_t> freeSlots;
	SlotMap slotByActor;
	MarkExpiry expiry;
	std::vector<uint32_t> order;
	// Active pool slot indices; stable across growth and owner moves.
	std::vector<uint32_t> hot;
	bool reorder = false;
	uint64_t parked = 0;
	size_t withdrawn = 0;
	std::pair<uint64_t, uint64_t> observed{};
	uint32_t returnTick = 0;
	bool live = false;
	// Only the first 32 positions existed in old receipts. Beyond
	// those, fold both position and owner into the word before rotating.
	// Rotation alone repeats every 64 positions and loses a wear swap.
	static uint64_t wordAt( uint64_t word, size_t i ) {
		if ( i < 32 )
			return word;
		auto key = word + 0x9e3779b97f4a7c15ULL * ( uint64_t( i ) + 1 );
		key = ( key ^ ( key >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
		key = ( key ^ ( key >> 27 ) ) * 0x94d049bb133111ebULL;
		return key ^ ( key >> 31 );
	}
	static int rotation( size_t i ) { return int( ( i * 7u ) & 63 ); }
	// Factor each term of the original rolling digest back to row zero.
	// The final rotation keeps the journal order, even when a retired
	// row is replaced by the last. No rescan of permanent scars.
	static uint64_t term( uint32_t actor, const Case& c ) {
		const auto& w = c.body.wounds;
		const auto base = c.until.armed() ? w.digestAt( 0. ) : w.digest();
		auto word = base ^ actor ^ std::rotl( c.root.digest(), 31 );
		if ( c.until.armed() )
			word ^= wordAt( std::bit_cast<uint64_t>( w.markOffset() ), size_t( actor ) + 32 );
		return std::rotr( wordAt( word, c.index ), rotation( c.index ) );
	}
	// A row has at most one deadline. The parked term stores its epoch
	// once. Rendering and replay read age at the same owner instant.
	void arm( uint32_t id, Case& c, double due ) {
		if ( !expiry.arm( c.until, id, due ) )
			throw std::logic_error( "Missing reserved mark deadline" );
	}
	void unschedule( Case& c ) {
		if ( !c.until.armed() )
			return;
		if ( !expiry.cancel( c.until ) )
			throw std::logic_error( "Detached mark deadline" );
		c.body.wounds.resumeMarks();
		if ( expiry.empty() )
			*markTime = 0.;
	}
	void advanceMarks( double elapsed ) {
		if ( expiry.empty() )
			return;
		*markTime += elapsed;
		while ( const auto id = expiry.due( *markTime ) ) {
			auto& c = pool[slotByActor.at( id )];
			parked ^= term( id, c );
			unschedule( c );
			parked ^= term( id, c );
		}
	}
	void running( uint32_t id, uint32_t slot ) {
		auto& c = pool[slot];
		if ( c.running )
			return;
		parked ^= term( id, c );
		unschedule( c );
		if ( c.body.wounds.needsRecovery() )
			--withdrawn;
		c.running = true;
		c.hotIndex = uint32_t( hot.size() );
		reorder |= !hot.empty() && pool[hot.back()].index > c.index;
		hot.push_back( slot );
	}
	void resumeReturn( uint32_t id ) {
		if ( !id )
			return;
		if ( auto it = slotByActor.find( id ); it != slotByActor.end() ) {
			const uint32_t slot = it->second;
			running( id, slot );
			pool[slot].returnTick = returnTick;
		}
	}
	void rebound( const Registry* world ) {
		// Remember the world even if the first withdrawal happens later
		// in this call. A loaded snapshot can restore an earlier token.
		if ( !withdrawn && hot.empty() )
			return;
		if ( !world ) {
			// A standalone snapshot owns its contact endpoints.
			if ( live && withdrawn )
				for ( auto id : order ) {
					const uint32_t slot = slotByActor.at( id );
					auto& c = pool[slot];
					if ( !c.running && c.body.wounds.needsRecovery() )
						running( id, slot );
				}
			live = false;
			return;
		}
		const auto revision = world->routing<ContactBody>();
		if ( live && observed == revision )
			return;
		live = true;
		observed = revision;
		if ( !withdrawn )
			return;
		// Scan the newly published residents only on a routing transition.
		// An attached component without its binding is not authorization.
		world->each<ContactBody>( [&]( Entity e, const ContactBody& body ) {
			const auto id = body.instance;
			if ( !id || id == nell || world->resolve( id ) != e )
				return;
			auto it = slotByActor.find( id );
			if ( it != slotByActor.end() ) {
				const uint32_t slot = it->second;
				if ( !pool[slot].running && pool[slot].body.wounds.needsRecovery() )
					running( id, slot );
			}
		} );
	}
	void recycle( uint32_t actor, uint32_t slot ) {
		auto& c = pool[slot];
		if ( !c.running ) {
			parked ^= term( actor, c );
			unschedule( c );
			if ( c.body.wounds.needsRecovery() )
				--withdrawn;
		}
		if ( c.index + 1 != order.size() ) {
			auto last = order.back();
			auto& tail = pool[slotByActor.at( last )];
			if ( !tail.running )
				parked ^= term( last, tail );
			order[c.index] = last;
			tail.index = c.index;
			if ( !tail.running )
				parked ^= term( last, tail );
		}
		order.pop_back();
		slotByActor.erase( actor );
		c = {};
		freeSlots.push_back( slot );
	}
	void growPool( size_t amount ) {
		if ( pool.capacity() >= amount )
			return;
		std::vector<Case> grown;
		grown.reserve( amount );
		for ( size_t i = 0; i < pool.size(); ++i ) {
			grown.emplace_back( std::move( pool[i] ) );
			if ( markTime )
				grown[i].body.wounds.rebindMarks( *markTime, pool[i].body.wounds );
		}
		pool.swap( grown );
	}
	void reserveSlot() {
		if ( !markTime )
			markTime = std::make_unique<double>( 0. );
		const size_t minSlots = std::max( order.size(), pool.size() );
		if ( order.size() == order.capacity() || hot.capacity() <= order.size() ||
			 expiry.capacity() <= order.size() || slotByActor.capacity() <= order.size() ||
			 freeSlots.capacity() <= order.size() || pool.capacity() <= minSlots ) {
			const auto room = std::min( { order.max_size(), hot.max_size(), size_t( UINT32_MAX ) - 1 } );
			if ( order.size() >= room || pool.size() >= room )
				throw std::length_error( "No remaining injury addresses" );
			const auto amount = std::min( room, std::max<size_t>( { 8, 2 * order.size(), pool.size() + 1 } ) );
			order.reserve( amount );
			hot.reserve( amount );
			expiry.reserve( amount );
			slotByActor.reserve( amount );
			growPool( amount );
			freeSlots.reserve( amount );
		}
		if ( freeSlots.empty() ) {
			const uint32_t slot = uint32_t( pool.size() );
			pool.emplace_back();
			freeSlots.push_back( slot );
		}
	}
	void swap( Cases& other ) noexcept {
		pool.swap( other.pool );
		freeSlots.swap( other.freeSlots );
		std::swap( slotByActor, other.slotByActor );
		markTime.swap( other.markTime );
		expiry.swap( other.expiry );
		order.swap( other.order );
		hot.swap( other.hot );
		std::swap( reorder, other.reorder );
		std::swap( parked, other.parked );
		std::swap( withdrawn, other.withdrawn );
		std::swap( observed, other.observed );
		std::swap( returnTick, other.returnTick );
		std::swap( live, other.live );
	}

public:
	Cases() = default;
	Cases( Cases&& src ) noexcept { swap( src ); }
	Cases& operator=( Cases src ) noexcept {
		swap( src );
		return *this;
	}
	Cases( const Cases& src )
		: pool( src.pool ), freeSlots( src.freeSlots ), slotByActor( src.slotByActor ),
		  order( storage::snapshot( src.order ) ), hot( storage::snapshot( src.hot ) ), reorder( src.reorder ),
		  parked( src.parked ), withdrawn( src.withdrawn ), observed( src.observed ),
		  returnTick( src.returnTick ), live( src.live ) {
		if ( src.markTime )
			markTime = std::make_unique<double>( *src.markTime );
		expiry.reserve( src.expiry.capacity() );
		if ( !src.expiry.empty() )
			for ( const auto& [id, slot] : slotByActor ) {
				auto& c = pool[slot];
				if ( !src.pool[slot].until.armed() )
					continue;
				c.body.wounds.rebindMarks( *markTime, src.pool[slot].body.wounds );
				arm( id, c, c.until.due );
			}
	}
	void prepare( uint32_t id ) {
		if ( id && id != nell && !slotByActor.contains( id ) )
			reserveSlot();
	}
	bool room( uint32_t id ) const {
		return id && id != nell && ( slotByActor.contains( id ) || !freeSlots.empty() );
	}
	const Injuries& get( uint32_t actor ) const {
		static const Injuries intact{};
		if ( !actor || order.empty() )
			return intact;
		const auto it = slotByActor.find( actor );
		return it == slotByActor.end() ? intact : pool[it->second].body.wounds;
	}
	ContactState& open( uint32_t actor, Entity owner ) {
		if ( !actor || actor == nell )
			throw std::invalid_argument( "Missing injured actor" );
		auto it = slotByActor.find( actor );
		uint32_t slot = 0;
		if ( it == slotByActor.end() ) {
			if ( freeSlots.empty() )
				reserveSlot();
			slot = freeSlots.back();
			freeSlots.pop_back();
			pool[slot] = {};
			slotByActor.emplace( actor, slot );
			pool[slot].index = order.size();
			pool[slot].hotIndex = uint32_t( hot.size() );
			pool[slot].running = true;
			order.push_back( actor );
			hot.push_back( slot );
		} else {
			slot = it->second;
			running( actor, slot );
		}
		pool[slot].body.owner = owner;
		return pool[slot].body;
	}
	V2 offset( uint32_t actor ) const {
		const auto it = slotByActor.find( actor );
		return it == slotByActor.end() ? V2{} : pool[it->second].root.offsetCm();
	}
	void advance( float dt, const auto& respond, ContactBook& book, const Registry* entities,
				  const ResidentActivity& activity, const Batch& arrivals, const Events& returns ) {
		if ( order.empty() || dt == 0 )
			return;
		if ( !( dt > 0 && std::isfinite( dt ) ) )
			throw std::invalid_argument( "Invalid recipient interval" );
		rebound( entities );
		const bool hasReturns = returns.loaded();
		if ( hasReturns ) {
			if ( ++returnTick == 0u ) {
				for ( auto& c : pool )
					c.returnTick = 0u;
				returnTick = 1u;
			}
			for ( const auto& h : returns )
				resumeReturn( h.hit.recipient );
			if ( returns.load().active() )
				resumeReturn( returns.load().recipient );
		}
		advanceMarks( dt );
		if ( hot.empty() )
			return;
		// Component density is an implementation detail. A returning
		// group settles in original journal order on every machine.
		if ( reorder ) {
			std::sort( hot.begin(), hot.end(),
					   [&]( uint32_t a, uint32_t b ) { return pool[a].index < pool[b].index; } );
			for ( size_t k = 0; k < hot.size(); ++k )
				pool[hot[k]].hotIndex = uint32_t( k );
			reorder = false;
		}
		size_t work = 0;
		for ( uint32_t slot : hot ) {
			auto& c = pool[slot];
			const auto actor = order[c.index];
			auto& wounds = c.body.wounds;
			if ( wounds.needsRecovery() ) {
				const auto posture = activity.sample( actor, wounds, c.root.active(), arrivals, returns );
				c.rest.observe( book.recipients( entities, actor ), c.body, actor, posture );
			}
			work += wounds.awake();
		}
		// No ownership changes until join. Jobs advance disjoint rows.
		const auto advanceRow = [&]( size_t i ) {
			auto& w = pool[hot[i]].body.wounds;
			if ( w.awake() )
				w.advance( dt );
		};
		if ( work > 8 )
			jobs::parallelFor( hot.size(), 8, advanceRow );
		else if ( work )
			for ( size_t i = 0; i < hot.size(); ++i )
				advanceRow( i );
		size_t kept = 0;
		for ( size_t i = 0; i < hot.size(); ) {
			const uint32_t slot = hot[i];
			auto& c = pool[slot];
			const auto actor = order[c.index];
			auto& w = c.body.wounds;
			if ( c.root.active() || ( hasReturns && c.returnTick == returnTick ) )
				respond( actor, c.root );
			const bool surfaceOnly = w.onlyMarks();
			if ( c.root.active() || ( w.awake() && !surfaceOnly ) || ( c.body.owner && w.needsRecovery() ) ) {
				hot[kept] = slot;
				c.hotIndex = uint32_t( kept );
				++kept;
				++i;
				continue;
			}
			if ( !w.active() ) {
				// As in the original journal, a live tail filling this
				// hole runs here, not after a later simultaneous expiry.
				const bool tail = i + 1 < hot.size() && pool[hot.back()].index + 1 == order.size();
				if ( tail ) {
					const uint32_t movedSlot = hot.back();
					hot[i] = movedSlot;
					pool[movedSlot].hotIndex = uint32_t( i );
					hot.pop_back();
				} else
					++i;
				book.forget( actor );
				recycle( actor, slot );
			} else {
				if ( surfaceOnly ) {
					arm( actor, c, *markTime + w.remainingAge() );
					w.suspendMarks( *markTime );
				}
				parked ^= term( actor, c );
				c.running = false;
				c.hotIndex = kNotHot;
				if ( w.needsRecovery() )
					++withdrawn;
				++i;
			}
		}
		hot.resize( kept );
	}
	void dismiss( uint32_t actor ) {
		if ( !actor )
			return;
		auto it = slotByActor.find( actor );
		if ( it == slotByActor.end() )
			return;
		const uint32_t slot = it->second;
		if ( pool[slot].running ) {
			const uint32_t pos = pool[slot].hotIndex;
			assert( pos < hot.size() && hot[pos] == slot );
			const uint32_t lastSlot = hot.back();
			hot[pos] = lastSlot;
			pool[lastSlot].hotIndex = pos;
			hot.pop_back();
			pool[slot].hotIndex = kNotHot;
		}
		recycle( actor, slot );
		reorder = hot.size() > 1;
	}
	size_t size() const noexcept { return order.size(); }
	size_t pending() const noexcept { return hot.size(); }
	uint64_t digest() const {
		if ( order.empty() )
			return 0;
		uint64_t active = parked;
		if ( !expiry.empty() )
			active ^= std::rotl( std::bit_cast<uint64_t>( *markTime ), 27 );
		for ( uint32_t slot : hot )
			active ^= term( order[pool[slot].index], pool[slot] );
		return std::rotl( uint64_t( order.size() ), rotation( order.size() ) ) ^
			   std::rotl( active, rotation( order.size() - 1 ) );
	}
};
} // namespace orra::impact
