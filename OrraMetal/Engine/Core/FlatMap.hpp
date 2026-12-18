#pragma once

#include <algorithm>
#include <compare>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <span>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace engine::core {

// Cache-contiguous SoA sorted flat map replacing std::map red-black tree nodes.
// Separates keys[] and values[] so 16-32 keys pack per Apple Silicon 128B cache
// line, and performs branchless binary search (ARM64 CSEL) with zero branch
// misprediction penalties while preserving deterministic sorted iteration order.
template <class Key, class Value, class Compare = std::less<Key>> class FlatMap {
public:
	using key_type = Key;
	using mapped_type = Value;
	using value_type = std::pair<Key, Value>;
	using size_type = std::size_t;
	using difference_type = std::ptrdiff_t;

private:
	std::vector<Key> keys_;
	std::vector<Value> values_;
	[[no_unique_address]] Compare comp{};

	// Branchless lower_bound over contiguous keys_ (compiles to CSEL on ARM64).
	size_type lowerBoundIndex( const Key& k ) const {
		size_type n = keys_.size();
		if ( n == 0 )
			return 0;
		const Key* base = keys_.data();
		while ( n > 1 ) {
			const size_type half = n >> 1;
			base = comp( base[half], k ) ? ( base + half ) : base;
			n -= half;
		}
		base += comp( *base, k ) ? size_type( 1 ) : size_type( 0 );
		return size_type( base - keys_.data() );
	}

	bool matchesAt( size_type idx, const Key& k ) const { return idx < keys_.size() && !comp( k, keys_[idx] ); }

	template <bool IsConst> class IteratorBase {
		friend class FlatMap;
		friend class IteratorBase<true>;
		using KeysVec = std::conditional_t<IsConst, const std::vector<Key>, std::vector<Key>>;
		using ValsVec = std::conditional_t<IsConst, const std::vector<Value>, std::vector<Value>>;

		KeysVec* keysPtr = nullptr;
		ValsVec* valsPtr = nullptr;
		size_type idx = 0;

		IteratorBase( KeysVec* kp, ValsVec* vp, size_type i ) noexcept
			: keysPtr( kp ), valsPtr( vp ), idx( i ) {}

	public:
		using iterator_category = std::random_access_iterator_tag;
		using value_type = std::pair<Key, Value>;
		using difference_type = std::ptrdiff_t;
		using reference =
			std::conditional_t<IsConst, std::pair<const Key&, const Value&>, std::pair<const Key&, Value&>>;

		struct ArrowProxy {
			reference ref;
			reference* operator->() noexcept { return &ref; }
			const reference* operator->() const noexcept { return &ref; }
		};
		using pointer = ArrowProxy;

		IteratorBase() = default;
		template <bool OtherConst>
			requires( IsConst && !OtherConst )
		IteratorBase( const IteratorBase<OtherConst>& other ) noexcept
			: keysPtr( other.keysPtr ), valsPtr( other.valsPtr ), idx( other.idx ) {}

		reference operator*() const noexcept { return { ( *keysPtr )[idx], ( *valsPtr )[idx] }; }
		ArrowProxy operator->() const noexcept { return { { ( *keysPtr )[idx], ( *valsPtr )[idx] } }; }
		reference operator[]( difference_type n ) const noexcept {
			const size_type target = size_type( difference_type( idx ) + n );
			return { ( *keysPtr )[target], ( *valsPtr )[target] };
		}

		IteratorBase& operator++() noexcept {
			++idx;
			return *this;
		}
		IteratorBase operator++( int ) noexcept {
			IteratorBase tmp = *this;
			++idx;
			return tmp;
		}
		IteratorBase& operator--() noexcept {
			--idx;
			return *this;
		}
		IteratorBase operator--( int ) noexcept {
			IteratorBase tmp = *this;
			--idx;
			return tmp;
		}

		IteratorBase& operator+=( difference_type n ) noexcept {
			idx = size_type( difference_type( idx ) + n );
			return *this;
		}
		IteratorBase& operator-=( difference_type n ) noexcept {
			idx = size_type( difference_type( idx ) - n );
			return *this;
		}
		IteratorBase operator+( difference_type n ) const noexcept {
			return IteratorBase( keysPtr, valsPtr, size_type( difference_type( idx ) + n ) );
		}
		IteratorBase operator-( difference_type n ) const noexcept {
			return IteratorBase( keysPtr, valsPtr, size_type( difference_type( idx ) - n ) );
		}
		friend IteratorBase operator+( difference_type n, const IteratorBase& it ) noexcept { return it + n; }

		difference_type operator-( const IteratorBase& rhs ) const noexcept {
			return difference_type( idx ) - difference_type( rhs.idx );
		}
		bool operator==( const IteratorBase& rhs ) const noexcept {
			return idx == rhs.idx && keysPtr == rhs.keysPtr;
		}
		auto operator<=>( const IteratorBase& rhs ) const noexcept { return idx <=> rhs.idx; }
	};

public:
	using iterator = IteratorBase<false>;
	using const_iterator = IteratorBase<true>;

private:
	template <class... Args> iterator emplaceAt( size_type idx, const Key& k, Args&&... args ) {
		if ( keys_.size() == keys_.capacity() || values_.size() == values_.capacity() ) {
			const size_type nextCap = std::max<size_type>( 8, keys_.size() * 2 );
			keys_.reserve( nextCap );
			values_.reserve( nextCap );
		}
		keys_.insert( keys_.begin() + difference_type( idx ), k );
		try {
			values_.emplace( values_.begin() + difference_type( idx ), std::forward<Args>( args )... );
		} catch ( ... ) {
			keys_.erase( keys_.begin() + difference_type( idx ) );
			throw;
		}
		return iterator( &keys_, &values_, idx );
	}

public:
	friend bool operator==( const iterator& a, const const_iterator& b ) noexcept {
		return const_iterator( a ) == b;
	}
	friend auto operator<=>( const iterator& a, const const_iterator& b ) noexcept {
		return const_iterator( a ) <=> b;
	}
	friend difference_type operator-( const iterator& a, const const_iterator& b ) noexcept {
		return const_iterator( a ) - b;
	}
	friend difference_type operator-( const const_iterator& a, const iterator& b ) noexcept {
		return a - const_iterator( b );
	}

	FlatMap() = default;
	explicit FlatMap( const Compare& c ) : comp( c ) {}
	FlatMap( std::initializer_list<value_type> init ) {
		reserve( init.size() );
		for ( const auto& kv : init )
			insert_or_assign( kv.first, kv.second );
	}

	bool empty() const noexcept { return keys_.empty(); }
	size_type size() const noexcept { return keys_.size(); }
	size_type capacity() const noexcept { return std::min( keys_.capacity(), values_.capacity() ); }
	void reserve( size_type n ) {
		keys_.reserve( n );
		values_.reserve( n );
	}
	void clear() noexcept {
		keys_.clear();
		values_.clear();
	}

	std::span<const Key> keys() const noexcept { return keys_; }
	std::span<Value> values() noexcept { return values_; }
	std::span<const Value> values() const noexcept { return values_; }

	iterator begin() noexcept { return iterator( &keys_, &values_, 0 ); }
	iterator end() noexcept { return iterator( &keys_, &values_, keys_.size() ); }
	const_iterator begin() const noexcept { return const_iterator( &keys_, &values_, 0 ); }
	const_iterator end() const noexcept { return const_iterator( &keys_, &values_, keys_.size() ); }
	const_iterator cbegin() const noexcept { return begin(); }
	const_iterator cend() const noexcept { return end(); }

	iterator lower_bound( const Key& k ) { return iterator( &keys_, &values_, lowerBoundIndex( k ) ); }
	const_iterator lower_bound( const Key& k ) const {
		return const_iterator( &keys_, &values_, lowerBoundIndex( k ) );
	}

	Value* findPtr( const Key& k ) {
		const size_type idx = lowerBoundIndex( k );
		return matchesAt( idx, k ) ? &values_[idx] : nullptr;
	}
	const Value* findPtr( const Key& k ) const {
		const size_type idx = lowerBoundIndex( k );
		return matchesAt( idx, k ) ? &values_[idx] : nullptr;
	}

	iterator find( const Key& k ) {
		const size_type idx = lowerBoundIndex( k );
		return matchesAt( idx, k ) ? iterator( &keys_, &values_, idx ) : end();
	}
	const_iterator find( const Key& k ) const {
		const size_type idx = lowerBoundIndex( k );
		return matchesAt( idx, k ) ? const_iterator( &keys_, &values_, idx ) : end();
	}
	bool contains( const Key& k ) const {
		const size_type idx = lowerBoundIndex( k );
		return matchesAt( idx, k );
	}
	size_type count( const Key& k ) const { return contains( k ) ? 1u : 0u; }

	Value& at( const Key& k ) {
		Value* p = findPtr( k );
		if ( !p )
			throw std::out_of_range( "FlatMap::at key not found" );
		return *p;
	}
	const Value& at( const Key& k ) const {
		const Value* p = findPtr( k );
		if ( !p )
			throw std::out_of_range( "FlatMap::at key not found" );
		return *p;
	}

	Value& operator[]( const Key& k ) {
		const size_type idx = lowerBoundIndex( k );
		if ( matchesAt( idx, k ) )
			return values_[idx];
		emplaceAt( idx, k );
		return values_[idx];
	}

	template <class... Args> std::pair<iterator, bool> emplace( const Key& k, Args&&... args ) {
		const size_type idx = lowerBoundIndex( k );
		if ( matchesAt( idx, k ) )
			return { iterator( &keys_, &values_, idx ), false };
		return { emplaceAt( idx, k, std::forward<Args>( args )... ), true };
	}

	template <class... Args> std::pair<iterator, bool> try_emplace( const Key& k, Args&&... args ) {
		return emplace( k, std::forward<Args>( args )... );
	}

	std::pair<iterator, bool> insert( const value_type& kv ) { return emplace( kv.first, kv.second ); }
	std::pair<iterator, bool> insert( value_type&& kv ) { return emplace( kv.first, std::move( kv.second ) ); }

	template <class M> std::pair<iterator, bool> insert_or_assign( const Key& k, M&& obj ) {
		const size_type idx = lowerBoundIndex( k );
		if ( matchesAt( idx, k ) ) {
			values_[idx] = std::forward<M>( obj );
			return { iterator( &keys_, &values_, idx ), false };
		}
		return { emplaceAt( idx, k, std::forward<M>( obj ) ), true };
	}

	iterator erase( const_iterator pos ) {
		const size_type idx = pos.idx;
		keys_.erase( keys_.begin() + difference_type( idx ) );
		values_.erase( values_.begin() + difference_type( idx ) );
		return iterator( &keys_, &values_, idx );
	}
	iterator erase( iterator pos ) { return erase( const_iterator( pos ) ); }
	size_type erase( const Key& k ) {
		const size_type idx = lowerBoundIndex( k );
		if ( !matchesAt( idx, k ) )
			return 0;
		keys_.erase( keys_.begin() + difference_type( idx ) );
		values_.erase( values_.begin() + difference_type( idx ) );
		return 1;
	}

	bool operator==( const FlatMap& rhs ) const { return keys_ == rhs.keys_ && values_ == rhs.values_; }
};

} // namespace engine::core
