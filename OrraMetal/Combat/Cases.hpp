#pragma once
#include "Combat/Recoil.hpp"
#include "Combat/MarkExpiry.hpp"
#include "Combat/ResidentRest.hpp"
#include "Jobs.hpp"
#include <algorithm>
#include <bit>
#include <map>
#include <memory>
#include <vector>
#include <utility>

namespace orra::impact {
// Receipt bandwidth and lifetime are independent. Each damaged encounter
// keeps one address until recovery or explicit dismissal. Only rows with
// unsettled motion, local clocks or a live rest decision are integrated.
class Cases {
	struct Case {
		ContactState body{};
		combat::AnchorResponse root{};
		ResidentRest rest{};
		MarkExpiry::Alarm until{};
		size_t index = 0;
		bool running = false;
	};
	using Records = std::map<uint32_t, Case>;
	// Addresses stay stable through growth and owner moves. Surface time
	// advances only while the expiry queue holds a sleeping inscription.
	std::unique_ptr<double> markTime;
	Records records;
	MarkExpiry expiry;
	std::vector<uint32_t> order;
	// Map nodes retain addresses across insert and swap. These pointers
	// never escape the owner or span a recycle. A copy rebuilds them.
	std::vector<Case*> hot;
	bool reorder = false;
	uint64_t parked = 0;
	size_t withdrawn = 0;
	std::pair<uint64_t, uint64_t> observed{};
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
			auto& c = records.at( id );
			parked ^= term( id, c );
			unschedule( c );
			parked ^= term( id, c );
		}
	}
	void running( uint32_t id, Case& c ) {
		if ( c.running )
			return;
		parked ^= term( id, c );
		unschedule( c );
		if ( c.body.wounds.needsRecovery() )
			--withdrawn;
		c.running = true;
		reorder |= !hot.empty() && hot.back()->index > c.index;
		hot.push_back( &c );
	}
	void resume( uint32_t id ) {
		if ( !id )
			return;
		if ( auto it = records.find( id ); it != records.end() )
			running( id, it->second );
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
					auto& c = records.at( id );
					if ( !c.running && c.body.wounds.needsRecovery() )
						running( id, c );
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
			auto it = records.find( id );
			if ( it != records.end() && !it->second.running && it->second.body.wounds.needsRecovery() )
				running( id, it->second );
		} );
	}
	void recycle( Records::iterator victim ) {
		auto& c = victim->second;
		if ( !c.running ) {
			parked ^= term( victim->first, c );
			unschedule( c );
			if ( c.body.wounds.needsRecovery() )
				--withdrawn;
		}
		if ( c.index + 1 != order.size() ) {
			auto last = order.back();
			auto& tail = records.at( last );
			if ( !tail.running )
				parked ^= term( last, tail );
			order[c.index] = last;
			tail.index = c.index;
			if ( !tail.running )
				parked ^= term( last, tail );
		}
		order.pop_back();
		if ( records.contains( 0 ) ) {
			records.erase( victim );
		} else {
			auto spare = records.extract( victim );
			spare.key() = 0;
			spare.mapped() = {};
			records.insert( std::move( spare ) );
		}
	}
	void reserveSlot() {
		if ( !markTime )
			markTime = std::make_unique<double>( 0. );
		if ( order.size() == order.capacity() || hot.capacity() <= order.size() ||
			 expiry.capacity() <= order.size() ) {
			const auto room = std::min( { order.max_size(), hot.max_size(), size_t( UINT32_MAX ) - 1 } );
			if ( order.size() >= room )
				throw std::length_error( "No remaining injury addresses" );
			const auto amount = std::min( room, std::max<size_t>( 8, 2 * order.size() ) );
			order.reserve( amount );
			hot.reserve( amount );
			expiry.reserve( amount );
		}
		// Zero is not a legal resident. Re-key this spare node on the
		// first effective receipt, including a post-solve support load.
		records.try_emplace( 0 );
	}
	void swap( Cases& other ) noexcept {
		records.swap( other.records );
		markTime.swap( other.markTime );
		expiry.swap( other.expiry );
		order.swap( other.order );
		hot.swap( other.hot );
		std::swap( reorder, other.reorder );
		std::swap( parked, other.parked );
		std::swap( withdrawn, other.withdrawn );
		std::swap( observed, other.observed );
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
		: records( src.records ), order( storage::snapshot( src.order ) ), reorder( src.reorder ),
		  parked( src.parked ), withdrawn( src.withdrawn ), observed( src.observed ), live( src.live ) {
		if ( src.markTime )
			markTime = std::make_unique<double>( *src.markTime );
		expiry.reserve( src.expiry.capacity() );
		if ( !src.expiry.empty() )
			for ( auto& [id, c] : records ) {
				if ( !c.until.id )
					continue;
				c.body.wounds.rebindMarks( *markTime, src.records.at( id ).body.wounds );
				arm( id, c, c.until.due );
			}
		hot.reserve( src.hot.capacity() );
		for ( const auto* row : src.hot )
			hot.push_back( &records.at( order[row->index] ) );
	}
	void prepare( uint32_t id ) {
		if ( id && id != nell && !records.contains( id ) )
			reserveSlot();
	}
	bool room( uint32_t id ) const {
		return id && id != nell && ( records.contains( id ) || records.contains( 0 ) );
	}
	const Injuries& get( uint32_t actor ) const {
		static const Injuries intact{};
		if ( !actor || order.empty() )
			return intact;
		const auto it = records.find( actor );
		return it == records.end() ? intact : it->second.body.wounds;
	}
	ContactState& open( uint32_t actor, Entity owner ) {
		if ( !actor || actor == nell )
			throw std::invalid_argument( "Missing injured actor" );
		auto it = records.find( actor );
		if ( it == records.end() ) {
			if ( !records.contains( 0 ) )
				reserveSlot();
			auto node = records.extract( 0 );
			node.key() = actor;
			it = records.insert( std::move( node ) ).position;
			it->second.index = order.size();
			it->second.running = true;
			order.push_back( actor );
			hot.push_back( &it->second );
		} else
			running( actor, it->second );
		it->second.body.owner = owner;
		return it->second.body;
	}
	V2 offset( uint32_t actor ) const {
		const auto it = records.find( actor );
		return it == records.end() ? V2{} : it->second.root.offsetCm();
	}
	void advance( float dt, const auto& respond, ContactBook& book, const Registry* entities,
				  const ResidentActivity& activity, const Batch& arrivals, const Events& returns ) {
		if ( order.empty() || dt == 0 )
			return;
		if ( !( dt > 0 && std::isfinite( dt ) ) )
			throw std::invalid_argument( "Invalid recipient interval" );
		rebound( entities );
		for ( const auto& h : returns )
			resume( h.hit.recipient );
		if ( returns.load().active() )
			resume( returns.load().recipient );
		advanceMarks( dt );
		if ( hot.empty() )
			return;
		// Component density is an implementation detail. A returning
		// group settles in original journal order on every machine.
		if ( reorder ) {
			std::sort( hot.begin(), hot.end(),
					   []( const Case* a, const Case* b ) { return a->index < b->index; } );
			reorder = false;
		}
		size_t work = 0;
		for ( auto* row : hot ) {
			auto& c = *row;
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
			auto& w = hot[i]->body.wounds;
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
			auto& c = *hot[i];
			const auto actor = order[c.index];
			auto& w = c.body.wounds;
			if ( c.root.active() ||
				 ( returns.loaded() && ( returns.load().recipient == actor ||
										 std::any_of( returns.begin(), returns.end(), [&]( const Event& e ) {
											 return e.hit.recipient == actor;
										 } ) ) ) )
				respond( actor, c.root );
			const bool surfaceOnly = w.onlyMarks();
			if ( c.root.active() || ( w.awake() && !surfaceOnly ) || ( c.body.owner && w.needsRecovery() ) ) {
				hot[kept++] = hot[i++];
				continue;
			}
			if ( !w.active() ) {
				// As in the original journal, a live tail filling this
				// hole runs here, not after a later simultaneous expiry.
				const bool tail = i + 1 < hot.size() && hot.back()->index + 1 == order.size();
				if ( tail ) {
					hot[i] = hot.back();
					hot.pop_back();
				} else
					++i;
				book.forget( actor );
				recycle( records.find( actor ) );
			} else {
				if ( surfaceOnly ) {
					arm( actor, c, *markTime + w.remainingAge() );
					w.suspendMarks( *markTime );
				}
				parked ^= term( actor, c );
				c.running = false;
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
		auto it = records.find( actor );
		if ( it == records.end() )
			return;
		if ( it->second.running ) {
			auto entry = std::find( hot.begin(), hot.end(), &it->second );
			*entry = hot.back();
			hot.pop_back();
		}
		recycle( it );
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
		for ( const auto* row : hot )
			active ^= term( order[row->index], *row );
		return std::rotl( uint64_t( order.size() ), rotation( order.size() ) ) ^
			   std::rotl( active, rotation( order.size() - 1 ) );
	}
};
} // namespace orra::impact
