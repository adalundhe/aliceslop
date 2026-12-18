#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Effect.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <cstring>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace engine::ecs {
class Registry;

// An entity is a generational address. Neither names, transforms, update
// lists nor pointers to game objects live on it. Generation zero is invalid.
struct Entity {
	uint32_t index = 0, generation = 0;
	explicit operator bool() const noexcept { return generation != 0; }
	bool operator==( const Entity& ) const = default;
	template <class Request> [[nodiscard]] auto send( Request request ) const;
	// Open trait/handler-registered Decima message routing: dispatches only to
	// components attached to this entity that explicitly registered for Message.
	template <class Message> [[nodiscard]] auto dispatch( Message message ) const;
};
static_assert( sizeof( Entity ) == 8 );
enum class Delivery : uint8_t { Stale, Unhandled };
template <class Services> struct Context {
	const Registry& world;
	const Services& services;
};
template <class... T> struct Components {};

// Declarative component trait & open message-handler metadata.
// Components may declare:
//   using Traits = TraitsList<PhysicsTrait, RenderableTrait>;
//   using Handles = Messages<DamageMsg, QueryBoundsMsg>;
template <class... Tags> struct TraitsList {};
template <class... Msgs> struct Messages {};

template <class T> struct ComponentTraits {
	using Traits = TraitsList<>;
	using Handles = Messages<>;
};
template <class T>
	requires requires { typename T::Traits; } || requires { typename T::Handles; }
struct ComponentTraits<T> {
	static auto selectTraits() {
		if constexpr ( requires { typename T::Traits; } )
			return typename T::Traits{};
		else
			return TraitsList<>{};
	}
	static auto selectHandles() {
		if constexpr ( requires { typename T::Handles; } )
			return typename T::Handles{};
		else
			return Messages<>{};
	}
	using Traits = decltype( selectTraits() );
	using Handles = decltype( selectHandles() );
};

namespace detail {
template <class Tag, class List> struct HasTag : std::false_type {};
template <class Tag, class... Ts>
struct HasTag<Tag, TraitsList<Ts...>> : std::bool_constant<( std::is_same_v<Tag, Ts> || ... )> {};
} // namespace detail

template <class Component, class TraitTag>
concept HasTrait = detail::HasTag<TraitTag, typename ComponentTraits<Component>::Traits>::value;

// Configuration defaults for ECS Registry pool pre-reservation & revision batching.
// All fields are overridable via Engine/Config/Core/entity_config.json or partial
// ConfigRegistry overrides with zero artificial upper ceilings.
struct EntityConfig {
	uint32_t initialEntityCapacity = 256u;
	uint32_t initialComponentPoolCapacity = 256u;
	uint32_t initialBindingsCapacity = 64u;
	uint32_t initialMessageHandlerCapacity = 16u;
	uint32_t revisionBatchSize = 4096u;

	[[nodiscard]] static engine::core::ConfigResult<EntityConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		EntityConfig cfg{};
		cfg.initialEntityCapacity = r.requireUintAtLeast( "initial_entity_capacity", 0u );
		cfg.initialComponentPoolCapacity = r.requireUintAtLeast( "initial_component_pool_capacity", 0u );
		cfg.initialBindingsCapacity = r.requireUintAtLeast( "initial_bindings_capacity", 0u );
		cfg.initialMessageHandlerCapacity = r.requireUintAtLeast( "initial_message_handler_capacity", 0u );
		cfg.revisionBatchSize = r.requirePowerOfTwoUint( "revision_batch_size", 16u );
		if ( auto st = r.finishStrict(); !st )
			return engine::core::configErr<EntityConfig>( std::move( st ).error() );
		return engine::core::configOk<EntityConfig>( std::move( cfg ) );
	}

	[[nodiscard]] static engine::core::ConfigResult<const EntityConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<EntityConfig>( "Core/Entity" );
	}
};

namespace storage {
// Type slots affect lookup only, never the simulation order, save format or
// digest. They are acquired once per type, including across translation units.
inline std::atomic<size_t> nextType{};
template <class T> size_t slot() {
	static const auto id = nextType.fetch_add( 1, std::memory_order_relaxed );
	return id;
}

inline std::atomic<size_t> nextMessageType{};
template <class M> size_t messageSlot() {
	static const auto id = nextMessageType.fetch_add( 1, std::memory_order_relaxed );
	return id;
}

inline std::atomic<size_t> nextTraitType{};
template <class Tag> size_t traitSlot() {
	static const auto id = nextTraitType.fetch_add( 1, std::memory_order_relaxed );
	return id;
}

// Compact 32-byte component/trait archetype mask per entity slot:
// 255 inline component/trait bits (0..254) + bit 255 as overflow sentinel.
// Enables branchless O(1) has<T>(), single-word join fast path, O(owned) destroy(),
// exact O(owned) trait recomputation, and O(matching) open dispatch.
struct Bitmask {
	static constexpr size_t kWords = 4;
	static constexpr size_t kInlineBits = kWords * 64 - 1; // 255 inline bits; bit 255 = overflow
	static constexpr uint64_t kOverflowBitMask = uint64_t( 1 ) << 63u;
	std::array<uint64_t, kWords> words{};

	void set( size_t bit ) noexcept {
		const size_t idx = bit < kInlineBits ? bit : kInlineBits;
		words[idx >> 6] |= ( uint64_t( 1 ) << ( idx & 63u ) );
	}
	void clear( size_t bit ) noexcept {
		if ( bit < kInlineBits )
			words[bit >> 6] &= ~( uint64_t( 1 ) << ( bit & 63u ) );
	}
	bool test( size_t bit ) const noexcept {
		const size_t idx = bit < kInlineBits ? bit : kInlineBits;
		return ( ( words[idx >> 6] >> ( idx & 63u ) ) & 1u ) != 0;
	}
	bool overflow() const noexcept { return ( words[kWords - 1] & kOverflowBitMask ) != 0; }
	bool any() const noexcept { return ( words[0] | words[1] | words[2] | words[3] ) != 0; }
	bool singleWordOnly() const noexcept { return ( words[1] | words[2] | words[3] ) == 0; }
	void orWith( const Bitmask& other ) noexcept {
		words[0] |= other.words[0];
		words[1] |= other.words[1];
		words[2] |= other.words[2];
		words[3] |= other.words[3];
	}
	bool intersects( const Bitmask& other ) const noexcept {
		return ( ( words[0] & other.words[0] ) | ( words[1] & other.words[1] ) | ( words[2] & other.words[2] ) |
				 ( words[3] & other.words[3] ) ) != 0;
	}
	bool containsAll( const Bitmask& req ) const noexcept {
		return ( ( ( words[0] & req.words[0] ) ^ req.words[0] ) |
				 ( ( words[1] & req.words[1] ) ^ req.words[1] ) |
				 ( ( words[2] & req.words[2] ) ^ req.words[2] ) |
				 ( ( words[3] & req.words[3] ) ^ req.words[3] ) ) == 0;
	}
	template <class Fn> void forEachInlineBit( Fn&& fn ) const noexcept( noexcept( fn( size_t( 0 ) ) ) ) {
		for ( size_t w = 0; w < kWords; ++w ) {
			uint64_t bits = words[w];
			if ( w == kWords - 1 )
				bits &= ~kOverflowBitMask;
			while ( bits ) {
				const size_t bit = ( w << 6 ) + size_t( std::countr_zero( bits ) );
				bits &= bits - 1;
				fn( bit );
			}
		}
	}
	void reset() noexcept { words.fill( 0 ); }
};
static_assert( sizeof( Bitmask ) == 32 );

template <class... Tags> inline Bitmask makeTraitMask( TraitsList<Tags...> ) noexcept {
	Bitmask m{};
	( m.set( traitSlot<Tags>() ), ... );
	return m;
}

template <class... Tags> inline std::vector<size_t> makeOverflowTraitIds( TraitsList<Tags...> ) {
	std::vector<size_t> extra;
	auto maybeAdd = [&]( size_t id ) {
		if ( id >= Bitmask::kInlineBits )
			extra.push_back( id );
	};
	( maybeAdd( traitSlot<Tags>() ), ... );
	return extra;
}

// Opaque invalidation stamps. A copied world starts identical, but two
// copies receiving equally many different edits must never compare equal.
// Writers take blocks, so no shared counter is touched on ordinary writes.
// Equality is the only operation. Never sort, save or digest these tokens.
inline std::atomic<uint64_t> gRevisionBatchSize{ 4096ull };

inline void configureRevisionBatchSize( uint32_t batchSize ) noexcept {
	if ( batchSize >= 16u && ( batchSize & ( batchSize - 1u ) ) == 0u )
		gRevisionBatchSize.store( uint64_t( batchSize ), std::memory_order_relaxed );
}

inline uint64_t newRevision() noexcept {
	static std::atomic<uint64_t> next{ 4096ull };
	static thread_local uint64_t issued = 0;
	static thread_local uint64_t blockEnd = 0;
	if ( issued >= blockEnd ) {
		const uint64_t batch = gRevisionBatchSize.load( std::memory_order_relaxed );
		issued = next.fetch_add( batch, std::memory_order_relaxed );
		if ( !issued )
			std::terminate();
		blockEnd = issued + batch;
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
	if constexpr ( std::is_trivially_copyable_v<T> && std::is_trivially_default_constructible_v<T> ) {
		result.resize( values.size() );
		if ( !values.empty() )
			std::memcpy( result.data(), values.data(), values.size() * sizeof( T ) );
	} else {
		for ( const auto& value : values )
			result.emplace_back( value );
	}
	return result;
}

inline constexpr uint32_t none = std::numeric_limits<uint32_t>::max();

// Paged sparse index: allocates 1024-entry (4 KiB) pages on demand so sparse
// or singleton components never pay O(max_entity_index) memory while preserving
// O(1) direct indexing and pre-reserved capacity guarantees.
class PagedSparse {
	static constexpr size_t kPageShift = 10;
	static constexpr size_t kPageSize = size_t( 1 ) << kPageShift;
	static constexpr size_t kPageMask = kPageSize - 1;
	using Page = std::array<uint32_t, kPageSize>;
	std::vector<std::unique_ptr<Page>> pages;
	size_t reservedSlots = 0;

	static std::unique_ptr<Page> makePage() {
		auto p = std::make_unique<Page>();
		p->fill( none );
		return p;
	}

public:
	PagedSparse() = default;
	PagedSparse( const PagedSparse& src ) : pages( src.pages.size() ), reservedSlots( src.reservedSlots ) {
		for ( size_t i = 0; i < src.pages.size(); ++i ) {
			if ( src.pages[i] ) {
				pages[i] = std::make_unique<Page>();
				std::memcpy( pages[i]->data(), src.pages[i]->data(), sizeof( Page ) );
			}
		}
	}
	PagedSparse( PagedSparse&& ) noexcept = default;
	PagedSparse& operator=( const PagedSparse& src ) {
		if ( this != &src )
			*this = PagedSparse( src );
		return *this;
	}
	PagedSparse& operator=( PagedSparse&& ) noexcept = default;

	size_t capacity() const noexcept { return std::max( reservedSlots, pages.size() * kPageSize ); }

	void reserve( size_t count ) {
		if ( count <= reservedSlots )
			return;
		reservedSlots = count;
		const size_t neededPages = ( count + kPageSize - 1 ) >> kPageShift;
		if ( pages.size() < neededPages )
			pages.resize( neededPages );
	}

	uint32_t get( uint32_t entityIndex ) const noexcept {
		const size_t p = size_t( entityIndex ) >> kPageShift;
		if ( p >= pages.size() || !pages[p] )
			return none;
		return ( *pages[p] )[entityIndex & kPageMask];
	}

	// Fast lookup when entity presence is already proven by the entity's owned bitmask.
	uint32_t getPresent( uint32_t entityIndex ) const noexcept {
		const size_t p = size_t( entityIndex ) >> kPageShift;
		return ( *pages[p] )[entityIndex & kPageMask];
	}

	void set( uint32_t entityIndex, uint32_t denseIndex ) {
		const size_t p = size_t( entityIndex ) >> kPageShift;
		if ( p >= pages.size() )
			pages.resize( p + 1 );
		if ( !pages[p] )
			pages[p] = makePage();
		( *pages[p] )[entityIndex & kPageMask] = denseIndex;
	}

	void clear( uint32_t entityIndex ) noexcept {
		const size_t p = size_t( entityIndex ) >> kPageShift;
		if ( p < pages.size() && pages[p] )
			( *pages[p] )[entityIndex & kPageMask] = none;
	}
};

struct Base {
	Bitmask traitMask{};
	std::vector<size_t> overflowTraitIds{};
	virtual ~Base() = default;
	virtual std::unique_ptr<Base> clone() const = 0;
	virtual bool contains( Entity e ) const noexcept = 0;
	virtual bool erase( Entity e ) = 0;
	virtual bool eraseForDestroy( Entity e ) = 0;
	virtual size_t denseSize() const noexcept = 0;

	bool hasOverflowTrait( size_t traitId ) const noexcept {
		for ( size_t id : overflowTraitIds )
			if ( id == traitId )
				return true;
		return false;
	}
};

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
	PagedSparse sparse;
	uint64_t revision = 0;
	std::vector<std::function<void( Entity, const T& )>> onAttachHooks;
	std::vector<std::function<void( Entity, const T& )>> onRemoveHooks;
	std::vector<std::function<void( Entity, const T& )>> onDestroyHooks;

	Pool() {
		traitMask = makeTraitMask( typename ComponentTraits<T>::Traits{} );
		overflowTraitIds = makeOverflowTraitIds( typename ComponentTraits<T>::Traits{} );
	}

	std::unique_ptr<Base> clone() const override {
		auto next = std::make_unique<Pool<T>>();
		next->traitMask = traitMask;
		next->overflowTraitIds = overflowTraitIds;
		next->dense = snapshot( dense );
		next->sparse = sparse;
		next->revision = revision;
		next->onAttachHooks = onAttachHooks;
		next->onRemoveHooks = onRemoveHooks;
		next->onDestroyHooks = onDestroyHooks;
		return next;
	}
	bool contains( Entity e ) const noexcept override { return position( e ) != none; }
	size_t denseSize() const noexcept override { return dense.size(); }
	uint32_t position( Entity e ) const noexcept {
		const uint32_t i = sparse.get( e.index );
		return i != none && i < dense.size() && dense[i].owner == e ? i : none;
	}
	bool addRaw( Entity e, T value ) {
		if ( position( e ) != none )
			return false;
		dense.push_back( { e, std::move( value ) } );
		sparse.set( e.index, uint32_t( dense.size() - 1 ) );
		touch( dense.back() );
		return true;
	}
	void invokeOnAttach( Entity e ) {
		const size_t hookCount = onAttachHooks.size();
		for ( size_t h = 0; h < hookCount; ++h ) {
			const uint32_t i = position( e );
			if ( i == none )
				break;
			const auto hook = onAttachHooks[h];
			hook( e, dense[i].value );
		}
	}
	bool add( Entity e, T value ) {
		if ( !addRaw( e, std::move( value ) ) )
			return false;
		invokeOnAttach( e );
		return true;
	}
	void touch( Row& row ) noexcept {
		revision = newRevision();
		if constexpr ( TracksWrites<T> )
			row.written = revision;
	}
	bool eraseImpl( Entity e, bool destroying ) {
		uint32_t i = position( e );
		if ( i == none )
			return false;
		bool ranHook = false;
		if ( destroying && !onDestroyHooks.empty() ) {
			const size_t hookCount = onDestroyHooks.size();
			for ( size_t h = 0; h < hookCount; ++h ) {
				i = position( e );
				if ( i == none )
					return false;
				const auto hook = onDestroyHooks[h];
				ranHook = true;
				hook( e, dense[i].value );
			}
		}
		if ( !onRemoveHooks.empty() ) {
			const size_t hookCount = onRemoveHooks.size();
			for ( size_t h = 0; h < hookCount; ++h ) {
				i = position( e );
				if ( i == none )
					return false;
				const auto hook = onRemoveHooks[h];
				ranHook = true;
				hook( e, dense[i].value );
			}
		}
		if ( ranHook ) {
			i = position( e );
			if ( i == none )
				return false;
		}
		if ( i != dense.size() - 1 ) {
			dense[i] = std::move( dense.back() );
			sparse.set( dense[i].owner.index, i );
		}
		dense.pop_back();
		sparse.clear( e.index );
		revision = newRevision();
		return true;
	}
	bool erase( Entity e ) override { return eraseImpl( e, false ); }
	bool eraseForDestroy( Entity e ) override { return eraseImpl( e, true ); }
};

// Open Decima-style explicit message handler dispatch table per Message type.
struct HandlerTableBase {
	virtual ~HandlerTableBase() = default;
	virtual std::unique_ptr<HandlerTableBase> clone() const = 0;
};

template <class Message> struct HandlerTable final : HandlerTableBase {
	using Reply = typename Message::Reply;
	using Error = typename Message::Error;
	using Services = typename Message::Services;
	using StepFn = fx::Result<Reply, Error> ( * )( const Registry&, Entity, const Message&, const Reply&,
												   const Services& );
	struct Binding {
		size_t componentSlot = 0;
		int priority = 0;
		StepFn invoke = nullptr;
	};
	std::vector<Binding> bindings;
	Bitmask mask{};

	std::unique_ptr<HandlerTableBase> clone() const override {
		return std::make_unique<HandlerTable<Message>>( *this );
	}
	bool add( size_t compSlot, int priority, StepFn fn ) {
		for ( const auto& b : bindings )
			if ( b.componentSlot == compSlot )
				return false;
		bindings.push_back( { compSlot, priority, fn } );
		std::stable_sort( bindings.begin(), bindings.end(), []( const Binding& a, const Binding& b ) {
			return a.priority < b.priority || ( a.priority == b.priority && a.componentSlot < b.componentSlot );
		} );
		mask.set( compSlot );
		return true;
	}
};
} // namespace storage

// A single owner changes the registry between joined read phases. A copy
// owns its own pools and free list. Component pointers expire at a write.
class Registry {
	// Compact 56 B Slot (vs 88 B): trait bitmasks live in demand-allocated `slotTraits`
	// so entities without declared Traits pay zero per-entity trait mask overhead!
	struct Slot {
		uint32_t generation = 1, next = storage::none, instance = 0;
		uint32_t composition = 1;
		bool occupied = true;
		storage::Bitmask owned{};
	};
	std::vector<Slot> addresses;
	std::vector<storage::Bitmask> slotTraits;
	std::vector<std::unique_ptr<storage::Base>> pools;
	std::vector<std::unique_ptr<storage::HandlerTableBase>> messageHandlers;
	storage::Bindings instances;
	uint64_t nameRevision = 0;
	uint32_t freeHead = storage::none;
	size_t live = 0;
	size_t defaultPoolCapacity = 0;

	void changed( Entity e ) noexcept {
		auto& revision = addresses[e.index].composition;
		if ( ++revision == 0 )
			++revision;
	}
	template <class T> const storage::Pool<T>* pool() const noexcept {
		const auto id = storage::slot<T>();
		return id < pools.size() ? static_cast<const storage::Pool<T>*>( pools[id].get() ) : nullptr;
	}
	template <class T> storage::Pool<T>* writable() noexcept {
		return const_cast<storage::Pool<T>*>( pool<T>() );
	}
	template <class T> storage::Pool<T>& ensurePool() {
		const auto id = storage::slot<T>();
		if ( pools.size() <= id )
			pools.resize( id + 1 );
		if ( !pools[id] ) {
			auto created = std::make_unique<storage::Pool<T>>();
			if ( defaultPoolCapacity > 0u ) {
				created->dense.reserve( defaultPoolCapacity );
				created->sparse.reserve( std::max( addresses.capacity(), defaultPoolCapacity ) );
			}
			pools[id] = std::move( created );
		}
		return *static_cast<storage::Pool<T>*>( pools[id].get() );
	}

	void recomputeTraits( const Slot& s, Entity e ) noexcept {
		if ( e.index >= slotTraits.size() )
			return;
		auto& t = slotTraits[e.index];
		t.reset();
		s.owned.forEachInlineBit( [&]( size_t bit ) noexcept {
			if ( bit < pools.size() && pools[bit] )
				t.orWith( pools[bit]->traitMask );
		} );
		if ( s.owned.overflow() ) [[unlikely]] {
			for ( size_t id = storage::Bitmask::kInlineBits; id < pools.size(); ++id )
				if ( pools[id] && pools[id]->contains( e ) )
					t.orWith( pools[id]->traitMask );
		}
	}

	template <class Component, class... Msgs> void registerDeclaredMessages( Messages<Msgs...>, int priority ) {
		( registerHandler<Component, Msgs>( priority ), ... );
	}

	template <class M> const storage::HandlerTable<M>* handlerTable() const noexcept {
		const auto id = storage::messageSlot<M>();
		return id < messageHandlers.size()
				   ? static_cast<const storage::HandlerTable<M>*>( messageHandlers[id].get() )
				   : nullptr;
	}

	template <class... Ts, size_t... Is>
	static bool allPoolsNonEmpty( const std::tuple<const storage::Pool<Ts>*...>& pTuple,
								  std::index_sequence<Is...> ) noexcept {
		return ( ( std::get<Is>( pTuple ) != nullptr && !std::get<Is>( pTuple )->dense.empty() ) && ... );
	}

	template <class... Ts, size_t... Is>
	static size_t smallestPoolIndex( const std::tuple<const storage::Pool<Ts>*...>& pTuple,
									 std::index_sequence<Is...> ) noexcept {
		const size_t sizes[sizeof...( Ts )] = { std::get<Is>( pTuple )->dense.size()... };
		size_t best = 0;
		for ( size_t i = 1; i < sizeof...( Ts ); ++i )
			if ( sizes[i] < sizes[best] )
				best = i;
		return best;
	}

	template <size_t I, size_t DriverIdx, class DriverRow, class PoolTuple>
	static const auto& fetchJoined( const DriverRow& row, const PoolTuple& pTuple, Entity e ) noexcept {
		if constexpr ( I == DriverIdx ) {
			(void)pTuple;
			(void)e;
			return row.value;
		} else {
			(void)row;
			const auto* p = std::get<I>( pTuple );
			return p->dense[p->sparse.getPresent( e.index )].value;
		}
	}

	template <size_t DriverIdx, class... Ts, class Fn, size_t... Is>
	void joinFromDriver( const std::tuple<const storage::Pool<Ts>*...>& pTuple, const storage::Bitmask& reqMask,
						 bool allInline, Fn&& visit, std::index_sequence<Is...> ) const {
		const auto* driver = std::get<DriverIdx>( pTuple );
		const auto& rows = driver->dense;
		const Slot* slots = addresses.data();
		if ( allInline && reqMask.singleWordOnly() ) {
			const uint64_t reqWord0 = reqMask.words[0];
			for ( const auto& row : rows ) {
				const Entity e = row.owner;
				if ( ( slots[e.index].owned.words[0] & reqWord0 ) != reqWord0 )
					continue;
				visit( e, fetchJoined<Is, DriverIdx>( row, pTuple, e )... );
			}
		} else if ( allInline ) {
			for ( const auto& row : rows ) {
				const Entity e = row.owner;
				if ( !slots[e.index].owned.containsAll( reqMask ) )
					continue;
				visit( e, fetchJoined<Is, DriverIdx>( row, pTuple, e )... );
			}
		} else {
			for ( const auto& row : rows ) {
				const Entity e = row.owner;
				if ( !( ( Is == DriverIdx || std::get<Is>( pTuple )->position( e ) != storage::none ) && ... ) )
					continue;
				visit( e, fetchJoined<Is, DriverIdx>( row, pTuple, e )... );
			}
		}
	}

	template <class... Ts, class Fn, size_t... Is>
	void dispatchSmallestDriver( size_t bestIdx, const std::tuple<const storage::Pool<Ts>*...>& pTuple,
								 const storage::Bitmask& reqMask, bool allInline, Fn&& visit,
								 std::index_sequence<Is...> seq ) const {
		(void)( ( Is == bestIdx
					  ? ( joinFromDriver<Is>( pTuple, reqMask, allInline, std::forward<Fn>( visit ), seq ),
						  true )
					  : false ) ||
				... );
	}

public:
	Registry() = default;
	explicit Registry( const EntityConfig& cfg ) : defaultPoolCapacity( cfg.initialComponentPoolCapacity ) {
		storage::configureRevisionBatchSize( cfg.revisionBatchSize );
		if ( cfg.initialEntityCapacity > 0u )
			addresses.reserve( cfg.initialEntityCapacity );
		if ( cfg.initialBindingsCapacity > 0u )
			instances.reserve( cfg.initialBindingsCapacity );
		if ( cfg.initialMessageHandlerCapacity > 0u )
			messageHandlers.reserve( cfg.initialMessageHandlerCapacity );
	}
	Registry( const Registry& src )
		: addresses( storage::snapshot( src.addresses ) ), slotTraits( storage::snapshot( src.slotTraits ) ),
		  pools( src.pools.size() ), messageHandlers( src.messageHandlers.size() ), instances( src.instances ),
		  nameRevision( src.nameRevision ), freeHead( src.freeHead ), live( src.live ),
		  defaultPoolCapacity( src.defaultPoolCapacity ) {
		for ( size_t i = 0; i < pools.size(); ++i )
			if ( src.pools[i] )
				pools[i] = src.pools[i]->clone();
		for ( size_t i = 0; i < messageHandlers.size(); ++i )
			if ( src.messageHandlers[i] )
				messageHandlers[i] = src.messageHandlers[i]->clone();
	}
	Registry( Registry&& src ) noexcept { *this = std::move( src ); }
	Registry& operator=( Registry&& src ) noexcept {
		if ( this != &src ) {
			addresses = std::move( src.addresses );
			slotTraits = std::move( src.slotTraits );
			pools = std::move( src.pools );
			messageHandlers = std::move( src.messageHandlers );
			instances = std::move( src.instances );
			nameRevision = std::exchange( src.nameRevision, 0 );
			freeHead = std::exchange( src.freeHead, storage::none );
			live = std::exchange( src.live, 0 );
			defaultPoolCapacity = std::exchange( src.defaultPoolCapacity, 0 );
			src.addresses.clear();
			src.slotTraits.clear();
			src.pools.clear();
			src.messageHandlers.clear();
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
		auto& p = ensurePool<T>();
		p.dense.reserve( count );
		p.sparse.reserve( std::max( addresses.capacity(), count ) );
	}

	[[nodiscard]] Entity create() {
		uint32_t i = freeHead;
		if ( i != storage::none ) {
			auto& s = addresses[i];
			freeHead = s.next;
			s.next = storage::none;
			s.owned.reset();
			if ( i < slotTraits.size() )
				slotTraits[i].reset();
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

	// O(1) component presence test via entity archetype bitmask.
	template <class T> bool has( Entity e ) const noexcept {
		if ( !alive( e ) )
			return false;
		const auto id = storage::slot<T>();
		if ( id < storage::Bitmask::kInlineBits )
			return addresses[e.index].owned.test( id );
		const auto* p = pool<T>();
		return p && p->position( e ) != storage::none;
	}

	// O(1) trait presence test via demand-allocated entity trait bitmask (with
	// exact non-aliasing fallback for >255 distinct TraitTag types).
	template <class TraitTag> bool hasTrait( Entity e ) const noexcept {
		if ( !alive( e ) || e.index >= slotTraits.size() )
			return false;
		const size_t traitId = storage::traitSlot<TraitTag>();
		if ( traitId < storage::Bitmask::kInlineBits )
			return slotTraits[e.index].test( traitId );
		if ( !slotTraits[e.index].overflow() )
			return false;
		bool found = false;
		const auto& owned = addresses[e.index].owned;
		owned.forEachInlineBit( [&]( size_t bit ) noexcept {
			if ( !found && bit < pools.size() && pools[bit] && pools[bit]->hasOverflowTrait( traitId ) )
				found = true;
		} );
		if ( !found && owned.overflow() ) {
			for ( size_t id = storage::Bitmask::kInlineBits; id < pools.size(); ++id ) {
				if ( pools[id] && pools[id]->hasOverflowTrait( traitId ) && pools[id]->contains( e ) )
					return true;
			}
		}
		return found;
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

	// O(owned components) destruction using entity bitmask — never scans
	// unrelated pools registered elsewhere in the engine!
	bool destroy( Entity e ) {
		if ( !alive( e ) )
			return false;
		const storage::Bitmask ownedSnapshot = addresses[e.index].owned;
		const uint32_t boundInstance = addresses[e.index].instance;
		addresses[e.index].owned.reset();
		if ( e.index < slotTraits.size() )
			slotTraits[e.index].reset();
		addresses[e.index].instance = 0;
		addresses[e.index].occupied = false;
		// Bump generation immediately before running hooks so re-entrant destroy/remove/attach/bind
		// see !alive(e). Delay linking onto freeHead until hooks complete so create() inside a hook
		// cannot recycle e.index mid-destruction.
		const uint32_t nextGeneration = ++addresses[e.index].generation;
		if ( boundInstance && instances.erase( boundInstance ) )
			nameRevision = storage::newRevision();

		ownedSnapshot.forEachInlineBit( [&]( size_t bit ) {
			if ( bit < pools.size() && pools[bit] )
				pools[bit]->eraseForDestroy( e );
		} );
		if ( ownedSnapshot.overflow() ) [[unlikely]] {
			for ( size_t id = storage::Bitmask::kInlineBits; id < pools.size(); ++id )
				if ( pools[id] )
					pools[id]->eraseForDestroy( e );
		}

		// Re-index addresses[e.index] AFTER hooks: a hook calling create() may reallocate addresses!
		auto& s = addresses[e.index];
		s.owned.reset();
		if ( e.index < slotTraits.size() )
			slotTraits[e.index].reset();
		--live;
		// Retire a slot on overflow, never resurrect an old address.
		if ( nextGeneration != 0u ) {
			s.next = freeHead;
			freeHead = e.index;
		}
		return true;
	}

	template <class T> bool attach( Entity e, T value ) {
		if ( !alive( e ) )
			return false;
		auto& p = ensurePool<T>();
		if ( !p.addRaw( e, std::move( value ) ) )
			return false;
		auto& s = addresses[e.index];
		s.owned.set( storage::slot<T>() );
		if ( p.traitMask.any() ) {
			if ( slotTraits.size() <= e.index )
				slotTraits.resize( std::max<size_t>( addresses.size(), size_t( e.index ) + 1u ) );
			slotTraits[e.index].orWith( p.traitMask );
		}
		changed( e );
		p.invokeOnAttach( e );
		return true;
	}

	template <class T> bool remove( Entity e ) {
		if ( !alive( e ) )
			return false;
		auto* p = writable<T>();
		if ( !p || !p->erase( e ) )
			return false;
		// Re-verify alive(e) AFTER hooks: an onRemove hook may have destroyed e (and even recycled e.index).
		if ( !alive( e ) )
			return true;
		auto& s = addresses[e.index];
		s.owned.clear( storage::slot<T>() );
		if ( p->traitMask.any() )
			recomputeTraits( s, e );
		changed( e );
		return true;
	}

	template <class T> bool replace( Entity e, T value ) {
		auto* p = writable<T>();
		if ( !p )
			return false;
		const auto i = p->position( e );
		if ( i == storage::none )
			return false;
		p->dense[i].value = std::move( value );
		p->touch( p->dense[i] );
		return true;
	}

	// Zero-copy in-place component mutation with automatic revision tracking.
	template <class T, class Fn> bool edit( Entity e, Fn&& mutate ) {
		auto* p = writable<T>();
		if ( !p )
			return false;
		const auto i = p->position( e );
		if ( i == storage::none )
			return false;
		mutate( p->dense[i].value );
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

	template <class T> const T* get( Entity e ) const noexcept {
		const auto* p = pool<T>();
		if ( !p )
			return nullptr;
		const auto i = p->position( e );
		return i == storage::none ? nullptr : &p->dense[i].value;
	}

	template <class T> const T* tryGet( Entity e ) const noexcept { return get<T>( e ); }

	template <class First, class... Rest, class Fn> void each( Fn&& visit ) const {
		view<First, Rest...>( std::forward<Fn>( visit ) );
	}

	// Multi-component join view: drives from the smallest dense pool to minimize
	// cache misses and skips non-matching entities in O(1) via single-word bitmask test.
	template <class First, class... Rest, class Fn> void view( Fn&& visit ) const {
		const auto* p0 = pool<First>();
		if ( !p0 || p0->dense.empty() )
			return;
		if constexpr ( sizeof...( Rest ) == 0 ) {
			for ( const auto& row : p0->dense )
				visit( row.owner, row.value );
		} else {
			const std::tuple<const storage::Pool<First>*, const storage::Pool<Rest>*...> pTuple{
				p0, pool<Rest>()... };
			constexpr auto seq = std::index_sequence_for<First, Rest...>{};
			if ( !allPoolsNonEmpty( pTuple, seq ) )
				return;
			const size_t bestIdx = smallestPoolIndex( pTuple, seq );
			storage::Bitmask reqMask{};
			const bool allInline = ( storage::slot<First>() < storage::Bitmask::kInlineBits ) &&
								   ( ( storage::slot<Rest>() < storage::Bitmask::kInlineBits ) && ... );
			if ( allInline ) {
				reqMask.set( storage::slot<First>() );
				( reqMask.set( storage::slot<Rest>() ), ... );
			}
			dispatchSmallestDriver( bestIdx, pTuple, reqMask, allInline, std::forward<Fn>( visit ), seq );
		}
	}

	// Component lifecycle hooks (onAttach / onRemove / onDestroy).
	template <class T> void onAttach( std::function<void( Entity, const T& )> cb ) {
		ensurePool<T>().onAttachHooks.push_back( std::move( cb ) );
	}
	template <class T> void onRemove( std::function<void( Entity, const T& )> cb ) {
		ensurePool<T>().onRemoveHooks.push_back( std::move( cb ) );
	}
	template <class T> void onDestroy( std::function<void( Entity, const T& )> cb ) {
		ensurePool<T>().onDestroyHooks.push_back( std::move( cb ) );
	}

	// Explicit open message-handler registration (Decima message passing).
	// Components declare `receive(const Message&, const Reply&) const` and
	// register without editing the Message definition.
	template <class Component, class Message> bool registerHandler( int priority = 0 ) {
		using Reply = typename Message::Reply;
		using Error = typename Message::Error;
		using Services = typename Message::Services;
		const auto msgId = storage::messageSlot<Message>();
		if ( messageHandlers.size() <= msgId )
			messageHandlers.resize( msgId + 1 );
		if ( !messageHandlers[msgId] )
			messageHandlers[msgId] = std::make_unique<storage::HandlerTable<Message>>();
		auto* table = static_cast<storage::HandlerTable<Message>*>( messageHandlers[msgId].get() );
		auto thunk = []( const Registry& w, Entity e, const Message& m, const Reply& prior,
						 const Services& svc ) -> fx::Result<Reply, Error> {
			const Component* part = w.get<Component>( e );
			if ( !part )
				return fx::Result<Reply, Error>::success( prior );
			auto step = part->receive( m, prior );
			static_assert( std::is_same_v<typename decltype( step )::Services, Services> );
			return step.run( svc );
		};
		return table->add( storage::slot<Component>(), priority, thunk );
	}

	// Automatically register all messages listed in Component::Handles.
	template <class Component> void registerComponent( int priority = 0 ) {
		ensurePool<Component>();
		registerDeclaredMessages<Component>( typename ComponentTraits<Component>::Handles{}, priority );
	}

	// Internal open dispatch entry used by Entity::dispatch().
	template <class Message>
	fx::Result<typename Message::Reply, std::variant<Delivery, typename Message::Error>>
	dispatchOpen( Entity e, const Message& msg, const typename Message::Services& services ) const {
		using A = typename Message::Reply;
		using E = typename Message::Error;
		using Failure = std::variant<Delivery, E>;
		using Outcome = fx::Result<A, Failure>;
		if ( !alive( e ) )
			return Outcome::failure( Failure( std::in_place_index<0>, Delivery::Stale ) );
		const auto* table = handlerTable<Message>();
		if ( !table || !addresses[e.index].owned.intersects( table->mask ) )
			return Outcome::failure( Failure( std::in_place_index<0>, Delivery::Unhandled ) );
		bool handled = false;
		std::optional<Outcome> reply{ Outcome::success( msg.initial() ) };
		// Re-fetch entity ownership mask and binding entry on every iteration because a handler
		// may call Registry::create()/destroy()/registerHandler(), reallocating `addresses` or
		// `table->bindings` and invalidating any cached references.
		for ( size_t bi = 0; bi < table->bindings.size(); ++bi ) {
			if ( !alive( e ) )
				break;
			const auto binding = table->bindings[bi];
			const auto& owned = addresses[e.index].owned;
			if ( binding.componentSlot < storage::Bitmask::kInlineBits ) {
				if ( !owned.test( binding.componentSlot ) )
					continue;
			} else {
				if ( !owned.overflow() || binding.componentSlot >= pools.size() ||
					 !pools[binding.componentSlot] || !pools[binding.componentSlot]->contains( e ) )
					continue;
			}
			handled = true;
			auto step = binding.invoke( *this, e, msg, reply->value(), services );
			if ( !step )
				return Outcome::failure( Failure( std::in_place_index<1>, std::move( step ).error() ) );
			reply.emplace( Outcome::success( std::move( step ).value() ) );
		}
		if ( !handled )
			return Outcome::failure( Failure( std::in_place_index<0>, Delivery::Unhandled ) );
		return std::move( *reply );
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
// Resolves all component pointers once (eliminating duplicate requireAll lookups).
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
		const std::tuple<const C*...> parts{ ctx.world.template get<C>( e )... };
		if constexpr ( requires { M::requireAll; } ) {
			if constexpr ( M::requireAll ) {
				if ( !( std::get<const C*>( parts ) && ... ) )
					return Outcome::failure( Failure( std::in_place_index<0>, Delivery::Unhandled ) );
			}
		}
		bool handled = false;
		std::optional<Outcome> reply{ Outcome::success( msg.initial() ) };
		auto contribute = [&]<class Part>() {
			const Part* part = std::get<const Part*>( parts );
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

template <class Message> auto Entity::dispatch( Message message ) const {
	using A = typename Message::Reply;
	using E = typename Message::Error;
	using S = typename Message::Services;
	using Failure = std::variant<Delivery, E>;
	return fx::defer<A, Failure, Context<S>>( [e = *this, msg = std::move( message )]( const Context<S>& ctx ) {
		return ctx.world.dispatchOpen( e, msg, ctx.services );
	} );
}
} // namespace engine::ecs
