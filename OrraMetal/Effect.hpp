#pragma once

#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>

// Descriptions are values. Only run() interprets the service boundary. There
// is no scheduler, boxed callback, exception catch-all or world pointer here.
namespace orra::fx {
struct Unit {
	bool operator==( const Unit& ) const = default;
};

template <class T, class E> class [[nodiscard]] Result {
	std::variant<T, E> item;
	template <std::size_t I, class V>
	explicit Result( std::in_place_index_t<I> k, V&& v ) : item( k, std::forward<V>( v ) ) {}

public:
	using Value = T;
	using Error = E;
	static Result success( T v ) { return Result( std::in_place_index<0>, std::move( v ) ); }
	static Result failure( E e ) { return Result( std::in_place_index<1>, std::move( e ) ); }
	explicit operator bool() const noexcept { return item.index() == 0; }
	const T& value() const& { return std::get<0>( item ); }
	const E& error() const& { return std::get<1>( item ); }
	T value() && { return std::get<0>( std::move( item ) ); }
	E error() && { return std::get<1>( std::move( item ) ); }
};

template <class T, class E, class R, class F> class Effect;
template <class T, class E, class R, class F> [[nodiscard]] constexpr auto defer( F plan ) {
	static_assert( std::is_same_v<std::invoke_result_t<const F&, const R&>, Result<T, E>>,
				   "An effect must return its declared Result from const services" );
	return Effect<T, E, R, F>( std::move( plan ) );
}

template <class T, class E, class R, class F> class [[nodiscard]] Effect {
	[[no_unique_address]] F plan;

public:
	using Value = T;
	using Error = E;
	using Services = R;
	explicit constexpr Effect( F f ) : plan( std::move( f ) ) {}
	Effect( const Effect& ) = default;
	Effect( Effect&& ) = default;
	Effect& operator=( const Effect& ) = delete;
	Effect& operator=( Effect&& ) = delete;

	Result<T, E> run( const R& r ) const { return std::invoke( plan, r ); }
	template <class Fn> [[nodiscard]] auto map( Fn f ) const {
		using U = std::remove_cvref_t<std::invoke_result_t<const Fn&, const T&>>;
		return defer<U, E, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<U, E>::failure( std::move( a ).error() );
			return Result<U, E>::success( std::invoke( f, a.value() ) );
		} );
	}
	template <class Fn> [[nodiscard]] auto mapError( Fn f ) const {
		using B = std::remove_cvref_t<std::invoke_result_t<const Fn&, const E&>>;
		return defer<T, B, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<T, B>::failure( std::invoke( f, a.error() ) );
			return Result<T, B>::success( std::move( a ).value() );
		} );
	}
	// Project a narrower capability out of a larger environment. This lets
	// independently authored effects compose without a global service locator.
	template <class S, class Fn> [[nodiscard]] auto provide( Fn f ) const {
		return defer<T, E, S>(
			[self = *this, f = std::move( f )]( const S& s ) { return self.run( std::invoke( f, s ) ); } );
	}
	template <class Fn> [[nodiscard]] auto flatMap( Fn f ) const {
		using Next = std::remove_cvref_t<std::invoke_result_t<const Fn&, const T&>>;
		using U = typename Next::Value;
		static_assert( std::is_same_v<E, typename Next::Error>, "unify error types with mapError" );
		static_assert( std::is_same_v<R, typename Next::Services>, "unify service types with provide" );
		return defer<U, E, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<U, E>::failure( std::move( a ).error() );
			return std::invoke( f, a.value() ).run( r );
		} );
	}
	template <class Fn> [[nodiscard]] auto recover( Fn f ) const {
		using Next = std::remove_cvref_t<std::invoke_result_t<const Fn&, const E&>>;
		using B = typename Next::Error;
		return defer<T, B, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return std::invoke( f, a.error() ).run( r );
			return Result<T, B>::success( std::move( a ).value() );
		} );
	}
	template <class U, class G> [[nodiscard]] auto zip( Effect<U, E, R, G> b ) const {
		using Pair = std::pair<T, U>;
		return defer<Pair, E, R>( [self = *this, b = std::move( b )]( const R& r ) {
			auto x = self.run( r );
			if ( !x )
				return Result<Pair, E>::failure( std::move( x ).error() );
			auto y = b.run( r );
			if ( !y )
				return Result<Pair, E>::failure( std::move( y ).error() );
			return Result<Pair, E>::success( { std::move( x ).value(), std::move( y ).value() } );
		} );
	}
};
} // namespace orra::fx
