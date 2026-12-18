#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
#include <memory>
#include <new>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
#include <arm_acle.h>
#endif

namespace engine::core {

// Hardware-accelerated default hash for flat open-addressing containers.
// Uses single-instruction ARMv8 CRC32C (__crc32cd / __crc32cw) on Apple Silicon
// with Fibonacci multiply-shift fallback on non-ARM targets.
template <class T> struct FlatHash {
	size_t operator()( const T& value ) const noexcept {
		if constexpr ( std::is_integral_v<T> || std::is_enum_v<T> ) {
			if constexpr ( sizeof( T ) <= 4 ) {
				const uint32_t x = static_cast<uint32_t>( value );
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
				return size_t( __crc32cw( 0x9e3779b9u, x ) );
#else
				uint64_t h = uint64_t( x ) * 0x9e3779b97f4a7c15ULL;
				h ^= h >> 32;
				return size_t( h );
#endif
			} else {
				const uint64_t x = static_cast<uint64_t>( value );
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
				return size_t( __crc32cd( 0x9e3779b9u, x ) );
#else
				uint64_t h = x * 0x9e3779b97f4a7c15ULL;
				h ^= h >> 32;
				return size_t( h );
#endif
			}
		} else if constexpr ( std::is_pointer_v<T> ) {
			const uint64_t x = reinterpret_cast<uintptr_t>( value );
#if defined( __ARM_FEATURE_CRC32 ) && defined( __ARM_ACLE )
			return size_t( __crc32cd( 0x9e3779b9u, x ) );
#else
			uint64_t h = x * 0x9e3779b97f4a7c15ULL;
			h ^= h >> 32;
			return size_t( h );
#endif
		} else {
			return std::hash<T>{}( value );
		}
	}
};

// ============================================================================
// Zero-Node Open-Addressing FlatHashMap
// Power-of-two capacity, 1-byte Swiss-style metadata tags (128 slots per Apple
// Silicon cache line), linear probing, and tombstone-free backward-shift
// deletion. Zero per-entry heap allocations.
// ============================================================================
template <class Key, class Value, class Hash = FlatHash<Key>, class KeyEqual = std::equal_to<Key>>
class FlatHashMap {
public:
	using key_type = Key;
	using mapped_type = Value;
	using value_type = std::pair<Key, Value>;
	using size_type = std::size_t;
	using difference_type = std::ptrdiff_t;
	using hasher = Hash;
	using key_equal = KeyEqual;

private:
	struct alignas( value_type ) SlotStorage {
		std::byte raw[sizeof( value_type )];
	};

	static constexpr size_type kMinCapacity = 16;

	std::vector<uint8_t> ctrl;
	std::vector<SlotStorage> storage;
	size_type entryCount = 0;
	[[no_unique_address]] Hash hashFn{};
	[[no_unique_address]] KeyEqual eqFn{};

	static constexpr size_type maxLoad( size_type cap ) noexcept { return cap - ( cap >> 2 ); }

	static constexpr uint8_t makeTag( size_t h ) noexcept {
		const uint32_t folded = uint32_t( h ) ^ uint32_t( h >> 32 );
		return uint8_t( 0x80u | ( ( folded >> 25 ) & 0x7fu ) );
	}

	value_type* slotPtr( size_type i ) noexcept {
		return std::launder( reinterpret_cast<value_type*>( storage[i].raw ) );
	}
	const value_type* slotPtr( size_type i ) const noexcept {
		return std::launder( reinterpret_cast<const value_type*>( storage[i].raw ) );
	}

	static value_type* slotPtrIn( std::vector<SlotStorage>& buf, size_type i ) noexcept {
		return std::launder( reinterpret_cast<value_type*>( buf[i].raw ) );
	}

	void destroyAll() noexcept {
		if constexpr ( !std::is_trivially_destructible_v<value_type> ) {
			if ( entryCount != 0 ) {
				for ( size_type i = 0; i < ctrl.size(); ++i ) {
					if ( ctrl[i] != 0 )
						std::destroy_at( slotPtr( i ) );
				}
			}
		}
		entryCount = 0;
	}

	size_type findSlot( const Key& key, size_t h, uint8_t tag ) const noexcept {
		const size_type mask = ctrl.size() - 1;
		size_type i = h & mask;
		while ( ctrl[i] != 0 ) {
			if ( ctrl[i] == tag && eqFn( slotPtr( i )->first, key ) )
				return i;
			i = ( i + 1 ) & mask;
		}
		return ctrl.size();
	}

	size_type findEmptySlot( const std::vector<uint8_t>& c, size_t h ) const noexcept {
		const size_type mask = c.size() - 1;
		size_type i = h & mask;
		while ( c[i] != 0 )
			i = ( i + 1 ) & mask;
		return i;
	}

	void rehash( size_type targetCap ) {
		size_type newCap = std::max( targetCap, kMinCapacity );
		newCap = std::bit_ceil( newCap );
		std::vector<uint8_t> newCtrl( newCap, 0 );
		std::vector<SlotStorage> newStorage( newCap );

		size_type movedCount = 0;
		try {
			for ( size_type i = 0; i < ctrl.size(); ++i ) {
				if ( ctrl[i] == 0 )
					continue;
				auto* src = slotPtr( i );
				const size_t h = hashFn( src->first );
				const size_type dst = findEmptySlot( newCtrl, h );
				std::construct_at( slotPtrIn( newStorage, dst ), std::move_if_noexcept( *src ) );
				newCtrl[dst] = ctrl[i];
				++movedCount;
			}
		} catch ( ... ) {
			if constexpr ( !std::is_trivially_destructible_v<value_type> ) {
				for ( size_type i = 0; i < newCtrl.size(); ++i ) {
					if ( newCtrl[i] != 0 )
						std::destroy_at( slotPtrIn( newStorage, i ) );
				}
			}
			throw;
		}

		destroyAll();
		ctrl.swap( newCtrl );
		storage.swap( newStorage );
		entryCount = movedCount;
	}

	void growFor( size_type neededEntries ) {
		size_type cap = ctrl.empty() ? kMinCapacity : ctrl.size();
		while ( maxLoad( cap ) < neededEntries )
			cap <<= 1;
		if ( cap != ctrl.size() )
			rehash( cap );
	}

	void eraseAtSlot( size_type vacant ) noexcept {
		const size_type mask = ctrl.size() - 1;
		for ( size_type i = ( vacant + 1 ) & mask; ctrl[i] != 0; i = ( i + 1 ) & mask ) {
			const size_type home = hashFn( slotPtr( i )->first ) & mask;
			if ( ( ( vacant - home ) & mask ) < ( ( i - home ) & mask ) ) {
				*slotPtr( vacant ) = std::move( *slotPtr( i ) );
				ctrl[vacant] = ctrl[i];
				vacant = i;
			}
		}
		std::destroy_at( slotPtr( vacant ) );
		ctrl[vacant] = 0;
		--entryCount;
	}

	template <bool IsConst> class IteratorBase {
		friend class FlatHashMap;
		friend class IteratorBase<true>;
		using Owner = std::conditional_t<IsConst, const FlatHashMap, FlatHashMap>;

		Owner* owner = nullptr;
		size_type idx = 0;

		void skipEmpty() noexcept {
			if ( !owner )
				return;
			while ( idx < owner->ctrl.size() && owner->ctrl[idx] == 0 )
				++idx;
		}

		IteratorBase( Owner* o, size_type i, bool advance ) noexcept : owner( o ), idx( i ) {
			if ( advance )
				skipEmpty();
		}

	public:
		using iterator_category = std::forward_iterator_tag;
		using value_type = FlatHashMap::value_type;
		using difference_type = std::ptrdiff_t;
		using pointer = std::conditional_t<IsConst, const value_type*, value_type*>;
		using reference = std::conditional_t<IsConst, const value_type&, value_type&>;

		IteratorBase() = default;
		template <bool OtherConst>
			requires( IsConst && !OtherConst )
		IteratorBase( const IteratorBase<OtherConst>& other ) noexcept
			: owner( other.owner ), idx( other.idx ) {}

		reference operator*() const noexcept { return *owner->slotPtr( idx ); }
		pointer operator->() const noexcept { return owner->slotPtr( idx ); }

		IteratorBase& operator++() noexcept {
			++idx;
			skipEmpty();
			return *this;
		}
		IteratorBase operator++( int ) noexcept {
			IteratorBase tmp = *this;
			++( *this );
			return tmp;
		}

		bool operator==( const IteratorBase& rhs ) const noexcept {
			return owner == rhs.owner && idx == rhs.idx;
		}
	};

public:
	using iterator = IteratorBase<false>;
	using const_iterator = IteratorBase<true>;

	friend bool operator==( const iterator& a, const const_iterator& b ) noexcept {
		return const_iterator( a ) == b;
	}

	FlatHashMap() = default;
	explicit FlatHashMap( size_type initialReserve ) {
		if ( initialReserve > 0 )
			reserve( initialReserve );
	}
	~FlatHashMap() { destroyAll(); }

	FlatHashMap( const FlatHashMap& other )
		: ctrl( other.ctrl.size(), 0 ), storage( other.storage.size() ), entryCount( 0 ),
		  hashFn( other.hashFn ), eqFn( other.eqFn ) {
		try {
			for ( size_type i = 0; i < other.ctrl.size(); ++i ) {
				if ( other.ctrl[i] != 0 ) {
					std::construct_at( slotPtr( i ), *other.slotPtr( i ) );
					ctrl[i] = other.ctrl[i];
					++entryCount;
				}
			}
		} catch ( ... ) {
			destroyAll();
			throw;
		}
	}

	FlatHashMap( FlatHashMap&& other ) noexcept
		: ctrl( std::move( other.ctrl ) ), storage( std::move( other.storage ) ),
		  entryCount( std::exchange( other.entryCount, 0 ) ), hashFn( std::move( other.hashFn ) ),
		  eqFn( std::move( other.eqFn ) ) {
		other.ctrl.clear();
		other.storage.clear();
	}

	FlatHashMap& operator=( const FlatHashMap& other ) {
		if ( this != &other ) {
			FlatHashMap tmp( other );
			swap( tmp );
		}
		return *this;
	}

	FlatHashMap& operator=( FlatHashMap&& other ) noexcept {
		if ( this != &other ) {
			destroyAll();
			ctrl = std::move( other.ctrl );
			storage = std::move( other.storage );
			entryCount = std::exchange( other.entryCount, 0 );
			hashFn = std::move( other.hashFn );
			eqFn = std::move( other.eqFn );
			other.ctrl.clear();
			other.storage.clear();
		}
		return *this;
	}

	void swap( FlatHashMap& other ) noexcept {
		ctrl.swap( other.ctrl );
		storage.swap( other.storage );
		std::swap( entryCount, other.entryCount );
		std::swap( hashFn, other.hashFn );
		std::swap( eqFn, other.eqFn );
	}

	bool empty() const noexcept { return entryCount == 0; }
	size_type size() const noexcept { return entryCount; }
	size_type bucket_count() const noexcept { return ctrl.size(); }
	size_type capacity() const noexcept { return ctrl.empty() ? 0 : maxLoad( ctrl.size() ); }

	void reserve( size_type n ) {
		if ( n > capacity() )
			growFor( n );
	}

	void clear() noexcept {
		destroyAll();
		if ( !ctrl.empty() )
			std::memset( ctrl.data(), 0, ctrl.size() );
	}

	iterator begin() noexcept { return iterator( this, 0, true ); }
	iterator end() noexcept { return iterator( this, ctrl.size(), false ); }
	const_iterator begin() const noexcept { return const_iterator( this, 0, true ); }
	const_iterator end() const noexcept { return const_iterator( this, ctrl.size(), false ); }
	const_iterator cbegin() const noexcept { return begin(); }
	const_iterator cend() const noexcept { return end(); }

	Value* findPtr( const Key& key ) noexcept {
		if ( entryCount == 0 )
			return nullptr;
		const size_t h = hashFn( key );
		const size_type i = findSlot( key, h, makeTag( h ) );
		return i < ctrl.size() ? &slotPtr( i )->second : nullptr;
	}
	const Value* findPtr( const Key& key ) const noexcept {
		if ( entryCount == 0 )
			return nullptr;
		const size_t h = hashFn( key );
		const size_type i = findSlot( key, h, makeTag( h ) );
		return i < ctrl.size() ? &slotPtr( i )->second : nullptr;
	}

	iterator find( const Key& key ) noexcept {
		if ( entryCount == 0 )
			return end();
		const size_t h = hashFn( key );
		const size_type i = findSlot( key, h, makeTag( h ) );
		return iterator( this, i, false );
	}
	const_iterator find( const Key& key ) const noexcept {
		if ( entryCount == 0 )
			return end();
		const size_t h = hashFn( key );
		const size_type i = findSlot( key, h, makeTag( h ) );
		return const_iterator( this, i, false );
	}

	bool contains( const Key& key ) const noexcept { return findPtr( key ) != nullptr; }
	size_type count( const Key& key ) const noexcept { return contains( key ) ? 1u : 0u; }

	Value& at( const Key& key ) {
		Value* p = findPtr( key );
		if ( !p )
			throw std::out_of_range( "FlatHashMap::at key not found" );
		return *p;
	}
	const Value& at( const Key& key ) const {
		const Value* p = findPtr( key );
		if ( !p )
			throw std::out_of_range( "FlatHashMap::at key not found" );
		return *p;
	}

	template <class... Args> std::pair<iterator, bool> emplace( const Key& key, Args&&... args ) {
		const size_t h = hashFn( key );
		const uint8_t tag = makeTag( h );
		if ( !ctrl.empty() ) {
			const size_type existing = findSlot( key, h, tag );
			if ( existing < ctrl.size() )
				return { iterator( this, existing, false ), false };
		}
		if ( ctrl.empty() || entryCount + 1 > maxLoad( ctrl.size() ) )
			growFor( entryCount + 1 );
		const size_type dst = findEmptySlot( ctrl, h );
		std::construct_at( slotPtr( dst ), std::piecewise_construct, std::forward_as_tuple( key ),
						   std::forward_as_tuple( std::forward<Args>( args )... ) );
		ctrl[dst] = tag;
		++entryCount;
		return { iterator( this, dst, false ), true };
	}

	template <class... Args> std::pair<iterator, bool> try_emplace( const Key& key, Args&&... args ) {
		return emplace( key, std::forward<Args>( args )... );
	}

	template <class M> std::pair<iterator, bool> insert_or_assign( const Key& key, M&& value ) {
		const size_t h = hashFn( key );
		const uint8_t tag = makeTag( h );
		if ( !ctrl.empty() ) {
			const size_type existing = findSlot( key, h, tag );
			if ( existing < ctrl.size() ) {
				slotPtr( existing )->second = std::forward<M>( value );
				return { iterator( this, existing, false ), false };
			}
		}
		if ( ctrl.empty() || entryCount + 1 > maxLoad( ctrl.size() ) )
			growFor( entryCount + 1 );
		const size_type dst = findEmptySlot( ctrl, h );
		std::construct_at( slotPtr( dst ), key, std::forward<M>( value ) );
		ctrl[dst] = tag;
		++entryCount;
		return { iterator( this, dst, false ), true };
	}

	std::pair<iterator, bool> insert( const value_type& kv ) { return emplace( kv.first, kv.second ); }
	std::pair<iterator, bool> insert( value_type&& kv ) { return emplace( kv.first, std::move( kv.second ) ); }

	Value& operator[]( const Key& key ) { return emplace( key ).first->second; }

	size_type erase( const Key& key ) noexcept {
		if ( entryCount == 0 )
			return 0;
		const size_t h = hashFn( key );
		const size_type i = findSlot( key, h, makeTag( h ) );
		if ( i >= ctrl.size() )
			return 0;
		eraseAtSlot( i );
		return 1;
	}

	iterator erase( iterator pos ) noexcept {
		if ( pos.owner != this || pos.idx >= ctrl.size() || ctrl[pos.idx] == 0 )
			return end();
		const size_type slot = pos.idx;
		eraseAtSlot( slot );
		return iterator( this, slot, true );
	}
};

// ============================================================================
// Zero-Node Open-Addressing FlatHashSet (no wasted value padding!)
// ============================================================================
template <class Key, class Hash = FlatHash<Key>, class KeyEqual = std::equal_to<Key>> class FlatHashSet {
public:
	using key_type = Key;
	using value_type = Key;
	using size_type = std::size_t;
	using hasher = Hash;
	using key_equal = KeyEqual;

private:
	struct alignas( Key ) SlotStorage {
		std::byte raw[sizeof( Key )];
	};

	static constexpr size_type kMinCapacity = 16;

	std::vector<uint8_t> ctrl;
	std::vector<SlotStorage> storage;
	size_type entryCount = 0;
	[[no_unique_address]] Hash hashFn{};
	[[no_unique_address]] KeyEqual eqFn{};

	static constexpr size_type maxLoad( size_type cap ) noexcept { return cap - ( cap >> 2 ); }

	static constexpr uint8_t makeTag( size_t h ) noexcept {
		const uint32_t folded = uint32_t( h ) ^ uint32_t( h >> 32 );
		return uint8_t( 0x80u | ( ( folded >> 25 ) & 0x7fu ) );
	}

	Key* slotPtr( size_type i ) noexcept { return std::launder( reinterpret_cast<Key*>( storage[i].raw ) ); }
	const Key* slotPtr( size_type i ) const noexcept {
		return std::launder( reinterpret_cast<const Key*>( storage[i].raw ) );
	}
	static Key* slotPtrIn( std::vector<SlotStorage>& buf, size_type i ) noexcept {
		return std::launder( reinterpret_cast<Key*>( buf[i].raw ) );
	}

	void destroyAll() noexcept {
		if constexpr ( !std::is_trivially_destructible_v<Key> ) {
			if ( entryCount != 0 ) {
				for ( size_type i = 0; i < ctrl.size(); ++i ) {
					if ( ctrl[i] != 0 )
						std::destroy_at( slotPtr( i ) );
				}
			}
		}
		entryCount = 0;
	}

	size_type findSlot( const Key& key, size_t h, uint8_t tag ) const noexcept {
		const size_type mask = ctrl.size() - 1;
		size_type i = h & mask;
		while ( ctrl[i] != 0 ) {
			if ( ctrl[i] == tag && eqFn( *slotPtr( i ), key ) )
				return i;
			i = ( i + 1 ) & mask;
		}
		return ctrl.size();
	}

	size_type findEmptySlot( const std::vector<uint8_t>& c, size_t h ) const noexcept {
		const size_type mask = c.size() - 1;
		size_type i = h & mask;
		while ( c[i] != 0 )
			i = ( i + 1 ) & mask;
		return i;
	}

	void rehash( size_type targetCap ) {
		const size_type newCap = std::bit_ceil( std::max( targetCap, kMinCapacity ) );
		std::vector<uint8_t> newCtrl( newCap, 0 );
		std::vector<SlotStorage> newStorage( newCap );
		size_type movedCount = 0;
		try {
			for ( size_type i = 0; i < ctrl.size(); ++i ) {
				if ( ctrl[i] == 0 )
					continue;
				auto* src = slotPtr( i );
				const size_t h = hashFn( *src );
				const size_type dst = findEmptySlot( newCtrl, h );
				std::construct_at( slotPtrIn( newStorage, dst ), std::move_if_noexcept( *src ) );
				newCtrl[dst] = ctrl[i];
				++movedCount;
			}
		} catch ( ... ) {
			if constexpr ( !std::is_trivially_destructible_v<Key> ) {
				for ( size_type i = 0; i < newCtrl.size(); ++i ) {
					if ( newCtrl[i] != 0 )
						std::destroy_at( slotPtrIn( newStorage, i ) );
				}
			}
			throw;
		}
		destroyAll();
		ctrl.swap( newCtrl );
		storage.swap( newStorage );
		entryCount = movedCount;
	}

	void growFor( size_type needed ) {
		size_type cap = ctrl.empty() ? kMinCapacity : ctrl.size();
		while ( maxLoad( cap ) < needed )
			cap <<= 1;
		if ( cap != ctrl.size() )
			rehash( cap );
	}

public:
	FlatHashSet() = default;
	explicit FlatHashSet( size_type initialReserve ) {
		if ( initialReserve > 0 )
			reserve( initialReserve );
	}
	~FlatHashSet() { destroyAll(); }

	FlatHashSet( const FlatHashSet& other )
		: ctrl( other.ctrl.size(), 0 ), storage( other.storage.size() ), entryCount( 0 ),
		  hashFn( other.hashFn ), eqFn( other.eqFn ) {
		try {
			for ( size_type i = 0; i < other.ctrl.size(); ++i ) {
				if ( other.ctrl[i] != 0 ) {
					std::construct_at( slotPtr( i ), *other.slotPtr( i ) );
					ctrl[i] = other.ctrl[i];
					++entryCount;
				}
			}
		} catch ( ... ) {
			destroyAll();
			throw;
		}
	}

	FlatHashSet( FlatHashSet&& other ) noexcept
		: ctrl( std::move( other.ctrl ) ), storage( std::move( other.storage ) ),
		  entryCount( std::exchange( other.entryCount, 0 ) ), hashFn( std::move( other.hashFn ) ),
		  eqFn( std::move( other.eqFn ) ) {
		other.ctrl.clear();
		other.storage.clear();
	}

	FlatHashSet& operator=( const FlatHashSet& other ) {
		if ( this != &other ) {
			FlatHashSet tmp( other );
			swap( tmp );
		}
		return *this;
	}

	FlatHashSet& operator=( FlatHashSet&& other ) noexcept {
		if ( this != &other ) {
			destroyAll();
			ctrl = std::move( other.ctrl );
			storage = std::move( other.storage );
			entryCount = std::exchange( other.entryCount, 0 );
			hashFn = std::move( other.hashFn );
			eqFn = std::move( other.eqFn );
			other.ctrl.clear();
			other.storage.clear();
		}
		return *this;
	}

	void swap( FlatHashSet& other ) noexcept {
		ctrl.swap( other.ctrl );
		storage.swap( other.storage );
		std::swap( entryCount, other.entryCount );
		std::swap( hashFn, other.hashFn );
		std::swap( eqFn, other.eqFn );
	}

	bool empty() const noexcept { return entryCount == 0; }
	size_type size() const noexcept { return entryCount; }
	size_type capacity() const noexcept { return ctrl.empty() ? 0 : maxLoad( ctrl.size() ); }

	void reserve( size_type n ) {
		if ( n > capacity() )
			growFor( n );
	}

	void clear() noexcept {
		destroyAll();
		if ( !ctrl.empty() )
			std::memset( ctrl.data(), 0, ctrl.size() );
	}

	bool contains( const Key& key ) const noexcept {
		if ( entryCount == 0 )
			return false;
		const size_t h = hashFn( key );
		return findSlot( key, h, makeTag( h ) ) < ctrl.size();
	}
	size_type count( const Key& key ) const noexcept { return contains( key ) ? 1u : 0u; }

	bool insert( const Key& key ) {
		const size_t h = hashFn( key );
		const uint8_t tag = makeTag( h );
		if ( !ctrl.empty() && findSlot( key, h, tag ) < ctrl.size() )
			return false;
		if ( ctrl.empty() || entryCount + 1 > maxLoad( ctrl.size() ) )
			growFor( entryCount + 1 );
		const size_type dst = findEmptySlot( ctrl, h );
		std::construct_at( slotPtr( dst ), key );
		ctrl[dst] = tag;
		++entryCount;
		return true;
	}

	size_type erase( const Key& key ) noexcept {
		if ( entryCount == 0 )
			return 0;
		const size_t h = hashFn( key );
		size_type vacant = findSlot( key, h, makeTag( h ) );
		if ( vacant >= ctrl.size() )
			return 0;
		const size_type mask = ctrl.size() - 1;
		for ( size_type i = ( vacant + 1 ) & mask; ctrl[i] != 0; i = ( i + 1 ) & mask ) {
			const size_type home = hashFn( *slotPtr( i ) ) & mask;
			if ( ( ( vacant - home ) & mask ) < ( ( i - home ) & mask ) ) {
				*slotPtr( vacant ) = std::move( *slotPtr( i ) );
				ctrl[vacant] = ctrl[i];
				vacant = i;
			}
		}
		std::destroy_at( slotPtr( vacant ) );
		ctrl[vacant] = 0;
		--entryCount;
		return 1;
	}
};

} // namespace engine::core
