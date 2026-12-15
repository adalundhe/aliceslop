#pragma once
#include "Effect.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace orra {
class Registry;

// An entity is a generational address. Neither names, transforms, update
// lists nor pointers to game objects live on it. Generation zero is invalid.
struct Entity {
	uint32_t index = 0, generation = 0;
	explicit operator bool() const noexcept { return generation != 0; }
	bool operator==( const Entity& ) const = default;
	template <class Request> [[nodiscard]] auto send( Request request ) const;
};
static_assert( sizeof( Entity ) == 8 );
enum class Delivery : uint8_t { Stale, Unhandled };
template <class Services> struct Context {
	const Registry& world;
	const Services& services;
};
template <class... T> struct Components {};

namespace storage {
// Type slots affect lookup only, never the simulation order, save format or
// digest. They are acquired once per type, including across translation units.
inline std::atomic<size_t> nextType{};
template <class T> size_t slot() {
	static const auto id = nextType.fetch_add( 1, std::memory_order_relaxed );
	return id;
}
// Opaque invalidation stamps. A copied world starts identical, but two
// copies receiving equally many different edits must never compare equal.
// Writers take blocks, so no shared counter is touched on ordinary writes.
// Equality is the only operation. Never sort, save or digest these tokens.
inline uint64_t newRevision() noexcept {
	constexpr uint64_t range = 4096;
	static std::atomic<uint64_t> next{ range };
	static thread_local uint64_t issued = 0;
	if ( !( issued & ( range - 1 ) ) ) {
		issued = next.fetch_add( range, std::memory_order_relaxed );
		if ( !issued )
			std::terminate();
	}
	return issued++;
}
// A persistent simulation ID is a lookup key, never an update order.
// Empty slots have key zero. The owner reserves once per residency set.
// No per-ID heap nodes and no tombstones in a repeatedly streamed district.
class Bindings {
	struct Entry {
		uint32_t id = 0;
		Entity target{};
	};
	std::vector<Entry> table;
	size_t used = 0;
	static size_t home( uint32_t key, size_t mask ) {
		// Fold the encounter class in the high bits into consecutive site IDs.
		key ^= key >> 16;
		key *= 0x9e3779b1u;
		key ^= key >> 16;
		return size_t( key ) & mask;
	}
	size_t locate( uint32_t id ) const {
		const auto mask = table.size() - 1;
		auto i = home( id, mask );
		while ( table[i].id && table[i].id != id )
			i = ( i + 1 ) & mask;
		return i;
	}

public:
	size_t capacity() const { return table.size() - table.size() / 4; }
	void clear() {
		table.clear();
		used = 0;
	}
	void reserve( size_t count ) {
		if ( count <= capacity() )
			return;
		if ( count > std::numeric_limits<uint32_t>::max() )
			throw std::length_error( "Too many instance names" );
		size_t size = table.empty() ? 8 : table.size();
		while ( size - size / 4 < count ) {
			if ( size > table.max_size() / 2 )
				throw std::length_error( "Instance table full" );
			size *= 2;
		}
		std::vector<Entry> bigger( size );
		table.swap( bigger );
		for ( const auto& item : bigger )
			if ( item.id )
				table[locate( item.id )] = item;
	}
	Entity get( uint32_t id ) const {
		if ( !id || !used )
			return {};
		return table[locate( id )].target;
	}
	bool bind( uint32_t id, Entity target ) {
		if ( !id || !target )
			return false;
		if ( used >= capacity() ) {
			if ( get( id ) )
				return false;
			reserve( used + 1 );
		}
		auto& item = table[locate( id )];
		if ( item.id )
			return false;
		item = { id, target };
		++used;
		return true;
	}
	bool erase( uint32_t id ) {
		if ( !id || !used )
			return false;
		size_t vacant = locate( id );
		if ( !table[vacant].id )
			return false;
		const auto mask = table.size() - 1;
		for ( size_t i = ( vacant + 1 ) & mask; table[i].id; i = ( i + 1 ) & mask ) {
			const size_t start = home( table[i].id, mask );
			// Close a gap only if that probe would have crossed it.
			// Distances are modulo the table size, including a wrapped run.
			if ( ( ( vacant - start ) & mask ) < ( ( i - start ) & mask ) ) {
				table[vacant] = table[i];
				vacant = i;
			}
		}
		table[vacant] = {};
		--used;
		return true;
	}
};

template <class T> std::vector<T> snapshot( const std::vector<T>& values ) {
	std::vector<T> result;
	result.reserve( values.capacity() );
	for ( const auto& v : values )
		result.emplace_back( v );
	return result;
}

struct Base {
	virtual ~Base() = default;
	virtual std::unique_ptr<Base> clone() const = 0;
	virtual bool erase( Entity e ) = 0;
};
inline constexpr uint32_t none = std::numeric_limits<uint32_t>::max();
// Opt in only for components whose continuous presence matters between
// observations. These tokens are opaque, local to this process and never
// serialized or included in a deterministic digest.
template <class T>
concept TracksWrites = requires { typename T::TrackChanges; };
struct Untracked {};
template <class T> struct Pool final : Base {
	struct Row {
		Entity owner;
		T value;
		[[no_unique_address]] std::conditional_t<TracksWrites<T>, uint64_t, Untracked> written{};
	};
	std::vector<Row> dense;
	std::vector<uint32_t> sparse;
	uint64_t revision = 0;
	std::unique_ptr<Base> clone() const override {
		auto next = std::make_unique<Pool<T>>();
		next->dense = snapshot( dense );
		next->sparse = snapshot( sparse );
		next->revision = revision;
		return next;
	}
	uint32_t position( Entity e ) const {
		if ( e.index >= sparse.size() )
			return none;
		uint32_t i = sparse[e.index];
		return i != none && dense[i].owner == e ? i : none;
	}
	bool add( Entity e, T value ) {
		if ( position( e ) != none )
			return false;
		if ( e.index >= sparse.size() )
			sparse.resize( size_t( e.index ) + 1, none );
		dense.push_back( { e, std::move( value ) } );
		sparse[e.index] = uint32_t( dense.size() - 1 );
		touch( dense.back() );
		return true;
	}
	void touch( Row& row ) noexcept {
		revision = newRevision();
		if constexpr ( TracksWrites<T> )
			row.written = revision;
	}
	bool erase( Entity e ) override {
		uint32_t i = position( e );
		if ( i == none )
			return false;
		if ( i != dense.size() - 1 ) {
			dense[i] = std::move( dense.back() );
			sparse[dense[i].owner.index] = i;
		}
		dense.pop_back();
		sparse[e.index] = none;
		revision = newRevision();
		return true;
	}
};
} // namespace storage

// A single owner changes the registry between joined read phases. A copy
// owns its own pools and free list. Component pointers expire at a write.
class Registry {
	struct Slot {
		uint32_t generation = 1, next = storage::none, instance = 0;
		uint32_t composition = 1;
		bool occupied = true;
	};
	std::vector<Slot> addresses;
	std::vector<std::unique_ptr<storage::Base>> pools;
	storage::Bindings instances;
	uint64_t nameRevision = 0;
	uint32_t freeHead = storage::none;
	size_t live = 0;
	void changed( Entity e ) {
		auto& revision = addresses[e.index].composition;
		if ( ++revision == 0 )
			++revision;
	}
	template <class T> const storage::Pool<T>* pool() const {
		const auto id = storage::slot<T>();
		return id < pools.size() ? static_cast<const storage::Pool<T>*>( pools[id].get() ) : nullptr;
	}
	template <class T> storage::Pool<T>* writable() { return const_cast<storage::Pool<T>*>( pool<T>() ); }

public:
	Registry() = default;
	Registry( const Registry& src )
		: addresses( storage::snapshot( src.addresses ) ), pools( src.pools.size() ),
		  instances( src.instances ), nameRevision( src.nameRevision ), freeHead( src.freeHead ),
		  live( src.live ) {
		for ( size_t i = 0; i < pools.size(); ++i )
			if ( src.pools[i] )
				pools[i] = src.pools[i]->clone();
	}
	Registry( Registry&& src ) noexcept { *this = std::move( src ); }
	Registry& operator=( Registry&& src ) noexcept {
		if ( this != &src ) {
			addresses = std::move( src.addresses );
			pools = std::move( src.pools );
			instances = std::move( src.instances );
			nameRevision = std::exchange( src.nameRevision, 0 );
			freeHead = std::exchange( src.freeHead, storage::none );
			live = std::exchange( src.live, 0 );
			src.addresses.clear();
			src.pools.clear();
			src.instances.clear();
		}
		return *this;
	}
	Registry& operator=( const Registry& src ) {
		if ( this != &src )
			*this = Registry( src );
		return *this;
	}
	size_t size() const noexcept { return live; }
	size_t capacity() const noexcept { return std::min( addresses.capacity(), instances.capacity() ); }
	template <class T> size_t capacity() const {
		const auto* p = pool<T>();
		return p ? std::min( p->sparse.capacity(), p->dense.capacity() ) : 0;
	}
	void reserve( size_t count ) {
		addresses.reserve( count );
		instances.reserve( count );
	}
	template <class T> void reserve( size_t count ) {
		auto id = storage::slot<T>();
		if ( pools.size() <= id )
			pools.resize( id + 1 );
		if ( !pools[id] )
			pools[id] = std::make_unique<storage::Pool<T>>();
		auto* p = writable<T>();
		p->dense.reserve( count );
		p->sparse.reserve( std::max( addresses.capacity(), count ) );
	}
	[[nodiscard]] Entity create() {
		uint32_t i = freeHead;
		if ( i != storage::none ) {
			auto& s = addresses[i];
			freeHead = s.next;
			s.next = storage::none;
			s.occupied = true;
		} else {
			if ( addresses.size() >= storage::none )
				throw std::length_error( "entity slots exhausted" );
			i = uint32_t( addresses.size() );
			addresses.emplace_back();
		}
		++live;
		return { i, addresses[i].generation };
	}
	bool alive( Entity e ) const noexcept {
		return e.index < addresses.size() && addresses[e.index].occupied &&
			   addresses[e.index].generation == e.generation;
	}
	// A cache keeps the handle as well as this revision. Only a change
	// to the attached set invalidates an immutable routing decision.
	uint32_t composition( Entity e ) const noexcept { return alive( e ) ? addresses[e.index].composition : 0; }
	// A read cache may skip finding newly bound components while both
	// the name map and this component pool are unchanged. Component
	// pointers are still transient, even across a simple reserve.
	template <class T> std::pair<uint64_t, uint64_t> routing() const {
		const auto* p = pool<T>();
		return { nameRevision, p ? p->revision : 0 };
	}
	bool bind( uint32_t instance, Entity e ) {
		if ( !instance || !alive( e ) )
			return false;
		auto& name = addresses[e.index].instance;
		if ( name )
			return name == instance;
		if ( !instances.bind( instance, e ) )
			return false;
		name = instance;
		nameRevision = storage::newRevision();
		return true;
	}
	Entity resolve( uint32_t instance ) const { return instances.get( instance ); }
	bool destroy( Entity e ) {
		if ( !alive( e ) )
			return false;
		for ( auto& p : pools )
			if ( p )
				p->erase( e );
		auto& s = addresses[e.index];
		if ( s.instance && instances.erase( s.instance ) )
			nameRevision = storage::newRevision();
		s.instance = 0;
		s.occupied = false;
		--live;
		// Retire a slot on overflow, never resurrect an old address.
		if ( ++s.generation ) {
			s.next = freeHead;
			freeHead = e.index;
		}
		return true;
	}
	template <class T> bool attach( Entity e, T value ) {
		if ( !alive( e ) )
			return false;
		auto id = storage::slot<T>();
		if ( pools.size() <= id )
			pools.resize( id + 1 );
		if ( !pools[id] )
			pools[id] = std::make_unique<storage::Pool<T>>();
		if ( !writable<T>()->add( e, std::move( value ) ) )
			return false;
		changed( e );
		return true;
	}
	template <class T> bool remove( Entity e ) {
		auto* p = writable<T>();
		if ( !p || !p->erase( e ) )
			return false;
		changed( e );
		return true;
	}
	template <class T> bool replace( Entity e, T value ) {
		auto* p = writable<T>();
		if ( !p )
			return false;
		auto i = p->position( e );
		if ( i == storage::none )
			return false;
		p->dense[i].value = std::move( value );
		p->touch( p->dense[i] );
		return true;
	}
	// Zero means absent. A copy inherits this token. Only a successful
	// write to this component on this entity changes its live value.
	template <storage::TracksWrites T> uint64_t revision( Entity e ) const {
		const auto* p = pool<T>();
		if ( !p )
			return 0;
		const auto i = p->position( e );
		return i == storage::none ? 0 : p->dense[i].written;
	}
	template <class T> const T* get( Entity e ) const {
		auto* p = pool<T>();
		if ( !p )
			return nullptr;
		auto i = p->position( e );
		return i == storage::none ? nullptr : &p->dense[i].value;
	}
	template <class T, class Fn> void each( Fn&& visit ) const {
		if ( const auto* p = pool<T>() )
			for ( const auto& row : p->dense )
				visit( row.owner, row.value );
	}
};

namespace delivery {
template <class...> struct Distinct : std::true_type {};
template <class T, class... Tail>
struct Distinct<T, Tail...>
	: std::bool_constant<( !std::is_same_v<T, Tail> && ... ) && Distinct<Tail...>::value> {};

// A message declares the ordered types that can contribute, never a global
// subscriber list. A missing optional component is skipped. Each contribution
// is an effect, evaluated only when the enclosing description is run.
template <class M, class... C> auto forward( Entity e, M msg, Components<C...> ) {
	static_assert( sizeof...( C ) > 0 && Distinct<C...>::value, "use distinct component receivers" );
	using A = typename M::Reply;
	using E = typename M::Error;
	using S = typename M::Services;
	using Failure = std::variant<Delivery, E>;
	using Outcome = fx::Result<A, Failure>;
	return fx::defer<A, Failure, Context<S>>( [e, msg = std::move( msg )]( const Context<S>& ctx ) -> Outcome {
		if ( !ctx.world.alive( e ) )
			return Outcome::failure( Failure( std::in_place_index<0>, Delivery::Stale ) );
		if constexpr ( requires { M::requireAll; } ) {
			if constexpr ( M::requireAll ) {
				if ( !( ctx.world.template get<C>( e ) && ... ) )
					return Outcome::failure( Failure( std::in_place_index<0>, Delivery::Unhandled ) );
			}
		}
		bool handled = false;
		std::optional<Outcome> reply{ Outcome::success( msg.initial() ) };
		auto contribute = [&]<class Part>() {
			const Part* part = ctx.world.template get<Part>( e );
			if ( !part )
				return true;
			handled = true;
			const auto step = part->receive( msg, reply->value() );
			static_assert( std::is_same_v<typename decltype( step )::Services, S> );
			fx::Result<A, E> value = step.run( ctx.services );
			if ( !value ) {
				reply.emplace(
					Outcome::failure( Failure( std::in_place_index<1>, std::move( value ).error() ) ) );
				return false;
			}
			reply.emplace( Outcome::success( std::move( value ).value() ) );
			return true;
		};
		(void)( contribute.template operator()<C>() && ... );
		if ( !handled )
			return Outcome::failure( Failure( std::in_place_index<0>, Delivery::Unhandled ) );
		return std::move( *reply );
	} );
}
} // namespace delivery
template <class Request> auto Entity::send( Request request ) const {
	return delivery::forward( *this, std::move( request ), typename Request::Receivers{} );
}
} // namespace orra
