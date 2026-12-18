#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <span>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

// Pure typed algebraic effect system.
// Descriptions are immutable values; only run() interprets the service boundary.
// Zero-allocation move-qualified combinators, compile-time capability environments
// (fx::Env), and inline SBO erased effects (fx::SmallEffect) let independent
// multi-rate systems, event pipelines, and Decima entities compose with zero heap
// traffic on hot paths.
namespace engine::fx {

struct Unit {
	bool operator==( const Unit& ) const = default;
};

// Uninhabited error type for infallible effects.
struct Never {
	Never() = delete;
	bool operator==( const Never& ) const = default;
};

// ============================================================================
// Composable Compile-Time Capability Environment (fx::Env<Services...>)
// ============================================================================
// Allows effects requiring distinct service slices to compose seamlessly without
// a monolithic god-object service locator.
template <class... Services> class Env {
	std::tuple<const Services*...> ptrs;

	template <class Target, size_t I = 0> constexpr const Target& find() const noexcept {
		static_assert( I < sizeof...( Services ), "Requested service capability not present in fx::Env" );
		using Elem = std::tuple_element_t<I, std::tuple<Services...>>;
		if constexpr ( std::is_same_v<Elem, Target> )
			return *std::get<I>( ptrs );
		else
			return find<Target, I + 1>();
	}

	template <class Arg, class Service>
	static constexpr bool kDirectLvalueBinding =
		std::is_lvalue_reference_v<Arg> &&
		std::is_convertible_v<std::remove_reference_t<Arg>*, const Service*>;

public:
	constexpr Env( const Env& ) noexcept = default;
	constexpr Env( Env&& ) noexcept = default;
	constexpr Env& operator=( const Env& ) noexcept = default;
	constexpr Env& operator=( Env&& ) noexcept = default;

	template <class... Args>
		requires( sizeof...( Args ) == sizeof...( Services ) &&
				  ( kDirectLvalueBinding<Args, Services> && ... ) )
	constexpr explicit Env( Args&&... svc ) noexcept : ptrs( std::addressof( svc )... ) {}

	template <class Target> constexpr const Target& get() const noexcept { return find<Target>(); }

	template <class Target> static constexpr bool has = ( std::is_same_v<Target, Services> || ... );
};

template <class... Services> Env( const Services&... ) -> Env<Services...>;

template <class... Args>
	requires( std::is_lvalue_reference_v<Args> && ... )
constexpr Env<std::remove_cvref_t<Args>...> makeEnv( Args&&... svc ) noexcept {
	return Env<std::remove_cvref_t<Args>...>( svc... );
}

template <class E, class Service>
concept HasCapability = requires( const E& env ) {
	{ env.template get<Service>() } -> std::convertible_to<const Service&>;
};

// ============================================================================
// Typed Result<T, E> (Zero-Overhead Compact Tagged Union)
// ============================================================================
namespace detail {
[[noreturn]] [[gnu::cold]] inline void throwBadResultAccess( const char* msg ) {
	throw std::logic_error( msg );
}

template <class T, class E,
		  bool TrivialDtor = std::is_trivially_destructible_v<T> && std::is_trivially_destructible_v<E>>
union ResultStorage {
	struct Empty {};
	Empty empty;
	T val;
	E err;

	constexpr ResultStorage() noexcept : empty{} {}
	template <class... Args>
	constexpr explicit ResultStorage( std::in_place_index_t<0>,
									  Args&&... args ) noexcept( std::is_nothrow_constructible_v<T, Args...> )
		: val( std::forward<Args>( args )... ) {}
	template <class... Args>
	constexpr explicit ResultStorage( std::in_place_index_t<1>,
									  Args&&... args ) noexcept( std::is_nothrow_constructible_v<E, Args...> )
		: err( std::forward<Args>( args )... ) {}

	constexpr ResultStorage( const ResultStorage& ) = default;
	constexpr ResultStorage( ResultStorage&& ) = default;
	constexpr ResultStorage& operator=( const ResultStorage& ) = default;
	constexpr ResultStorage& operator=( ResultStorage&& ) = default;
	~ResultStorage() = default;
};

template <class T, class E> union ResultStorage<T, E, false> {
	struct Empty {};
	Empty empty;
	T val;
	E err;

	constexpr ResultStorage() noexcept : empty{} {}
	template <class... Args>
	constexpr explicit ResultStorage( std::in_place_index_t<0>,
									  Args&&... args ) noexcept( std::is_nothrow_constructible_v<T, Args...> )
		: val( std::forward<Args>( args )... ) {}
	template <class... Args>
	constexpr explicit ResultStorage( std::in_place_index_t<1>,
									  Args&&... args ) noexcept( std::is_nothrow_constructible_v<E, Args...> )
		: err( std::forward<Args>( args )... ) {}

	ResultStorage( const ResultStorage& ) = delete;
	ResultStorage( ResultStorage&& ) = delete;
	ResultStorage& operator=( const ResultStorage& ) = delete;
	ResultStorage& operator=( ResultStorage&& ) = delete;
	constexpr ~ResultStorage() noexcept {}
};
} // namespace detail

template <class T, class E> class [[nodiscard]] Result {
	static constexpr bool kTrivDtor =
		std::is_trivially_destructible_v<T> && std::is_trivially_destructible_v<E>;
	static constexpr bool kTrivCopyCtor =
		kTrivDtor && std::is_trivially_copy_constructible_v<T> && std::is_trivially_copy_constructible_v<E>;
	static constexpr bool kTrivMoveCtor =
		kTrivDtor && std::is_trivially_move_constructible_v<T> && std::is_trivially_move_constructible_v<E>;
	static constexpr bool kTrivCopyAssign =
		kTrivCopyCtor && std::is_trivially_copy_assignable_v<T> && std::is_trivially_copy_assignable_v<E>;
	static constexpr bool kTrivMoveAssign =
		kTrivMoveCtor && std::is_trivially_move_assignable_v<T> && std::is_trivially_move_assignable_v<E>;

	detail::ResultStorage<T, E, kTrivDtor> storage;
	bool ok;

	template <std::size_t I, class V>
	constexpr explicit Result( std::in_place_index_t<I> k,
							   V&& v ) noexcept( I == 0 ? std::is_nothrow_constructible_v<T, V>
														: std::is_nothrow_constructible_v<E, V> )
		: storage( k, std::forward<V>( v ) ), ok( I == 0 ) {}

public:
	using Value = T;
	using Error = E;

	constexpr Result( const Result& )
		requires( kTrivCopyCtor )
	= default;
	constexpr Result( const Result& other ) noexcept( std::is_nothrow_copy_constructible_v<T> &&
													  std::is_nothrow_copy_constructible_v<E> )
		requires( !kTrivCopyCtor && std::is_copy_constructible_v<T> && std::is_copy_constructible_v<E> )
		: storage(), ok( other.ok ) {
		if ( ok )
			std::construct_at( std::addressof( storage.val ), other.storage.val );
		else
			std::construct_at( std::addressof( storage.err ), other.storage.err );
	}

	constexpr Result( Result&& )
		requires( kTrivMoveCtor )
	= default;
	constexpr Result( Result&& other ) noexcept( std::is_nothrow_move_constructible_v<T> &&
												 std::is_nothrow_move_constructible_v<E> )
		requires( !kTrivMoveCtor && std::is_move_constructible_v<T> && std::is_move_constructible_v<E> )
		: storage(), ok( other.ok ) {
		if ( ok )
			std::construct_at( std::addressof( storage.val ), std::move( other.storage.val ) );
		else
			std::construct_at( std::addressof( storage.err ), std::move( other.storage.err ) );
	}

	constexpr Result& operator=( const Result& )
		requires( kTrivCopyAssign )
	= default;
	constexpr Result& operator=( const Result& other ) noexcept( std::is_nothrow_copy_constructible_v<T> &&
																 std::is_nothrow_copy_assignable_v<T> &&
																 std::is_nothrow_copy_constructible_v<E> &&
																 std::is_nothrow_copy_assignable_v<E> )
		requires( !kTrivCopyAssign && std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T> &&
				  std::is_copy_constructible_v<E> && std::is_copy_assignable_v<E> )
	{
		if ( this == &other )
			return *this;
		if ( ok && other.ok ) {
			storage.val = other.storage.val;
		} else if ( !ok && !other.ok ) {
			storage.err = other.storage.err;
		} else if ( other.ok ) {
			if constexpr ( std::is_nothrow_copy_constructible_v<T> ) {
				std::destroy_at( std::addressof( storage.err ) );
				std::construct_at( std::addressof( storage.val ), other.storage.val );
			} else {
				T tmp( other.storage.val );
				std::destroy_at( std::addressof( storage.err ) );
				std::construct_at( std::addressof( storage.val ), std::move( tmp ) );
			}
			ok = true;
		} else {
			if constexpr ( std::is_nothrow_copy_constructible_v<E> ) {
				std::destroy_at( std::addressof( storage.val ) );
				std::construct_at( std::addressof( storage.err ), other.storage.err );
			} else {
				E tmp( other.storage.err );
				std::destroy_at( std::addressof( storage.val ) );
				std::construct_at( std::addressof( storage.err ), std::move( tmp ) );
			}
			ok = false;
		}
		return *this;
	}

	constexpr Result& operator=( Result&& )
		requires( kTrivMoveAssign )
	= default;
	constexpr Result& operator=( Result&& other ) noexcept( std::is_nothrow_move_constructible_v<T> &&
															std::is_nothrow_move_assignable_v<T> &&
															std::is_nothrow_move_constructible_v<E> &&
															std::is_nothrow_move_assignable_v<E> )
		requires( !kTrivMoveAssign && std::is_move_constructible_v<T> && std::is_move_assignable_v<T> &&
				  std::is_move_constructible_v<E> && std::is_move_assignable_v<E> )
	{
		if ( this == &other )
			return *this;
		if ( ok && other.ok ) {
			storage.val = std::move( other.storage.val );
		} else if ( !ok && !other.ok ) {
			storage.err = std::move( other.storage.err );
		} else if ( other.ok ) {
			std::destroy_at( std::addressof( storage.err ) );
			std::construct_at( std::addressof( storage.val ), std::move( other.storage.val ) );
			ok = true;
		} else {
			std::destroy_at( std::addressof( storage.val ) );
			std::construct_at( std::addressof( storage.err ), std::move( other.storage.err ) );
			ok = false;
		}
		return *this;
	}

	constexpr ~Result()
		requires( kTrivDtor )
	= default;
	constexpr ~Result() noexcept
		requires( !kTrivDtor )
	{
		if ( ok )
			std::destroy_at( std::addressof( storage.val ) );
		else
			std::destroy_at( std::addressof( storage.err ) );
	}

	static constexpr Result success( T v ) noexcept( std::is_nothrow_move_constructible_v<T> ) {
		return Result( std::in_place_index<0>, std::move( v ) );
	}
	static constexpr Result failure( E e ) noexcept( std::is_nothrow_move_constructible_v<E> ) {
		return Result( std::in_place_index<1>, std::move( e ) );
	}

	constexpr explicit operator bool() const noexcept { return ok; }

	constexpr const T& value() const& {
		if ( !ok ) [[unlikely]]
			detail::throwBadResultAccess( "fx::Result::value() called on failure" );
		return storage.val;
	}
	constexpr const E& error() const& {
		if ( ok ) [[unlikely]]
			detail::throwBadResultAccess( "fx::Result::error() called on success" );
		return storage.err;
	}
	constexpr T value() && {
		if ( !ok ) [[unlikely]]
			detail::throwBadResultAccess( "fx::Result::value() called on failure" );
		return std::move( storage.val );
	}
	constexpr E error() && {
		if ( ok ) [[unlikely]]
			detail::throwBadResultAccess( "fx::Result::error() called on success" );
		return std::move( storage.err );
	}
};

template <class T, class E, class R, class F> class Effect;

template <class T, class E, class R, class F> [[nodiscard]] constexpr auto defer( F plan ) {
	static_assert( std::is_same_v<std::invoke_result_t<const F&, const R&>, Result<T, E>>,
				   "An effect must return its declared Result from const services" );
	return Effect<T, E, R, F>( std::move( plan ) );
}

template <class E, class R, class T> [[nodiscard]] constexpr auto succeed( T value ) {
	using V = std::remove_cvref_t<T>;
	return defer<V, E, R>( [v = std::move( value )]( const R& ) { return Result<V, E>::success( v ); } );
}

template <class E, class R> [[nodiscard]] constexpr auto unit() {
	return succeed<E, R>( Unit{} );
}

template <class T, class R, class E> [[nodiscard]] constexpr auto fail( E error ) {
	using Err = std::remove_cvref_t<E>;
	return defer<T, Err, R>( [e = std::move( error )]( const R& ) { return Result<T, Err>::failure( e ); } );
}

// Read a service capability directly as a pure Effect.
template <class S, class E = Never> [[nodiscard]] constexpr auto ask() {
	return defer<S, E, S>( []( const S& s ) { return Result<S, E>::success( s ); } );
}

template <class T, class E, class R, class Fn> [[nodiscard]] constexpr auto fromService( Fn fn ) {
	return defer<T, E, R>(
		[f = std::move( fn )]( const R& r ) { return Result<T, E>::success( std::invoke( f, r ) ); } );
}

// ============================================================================
// Core Zero-Allocation Effect<T, E, R, F>
// ============================================================================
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

	constexpr Result<T, E> run( const R& r ) const { return std::invoke( plan, r ); }

	template <class Fn> [[nodiscard]] auto map( Fn f ) const& {
		using U = std::remove_cvref_t<std::invoke_result_t<const Fn&, const T&>>;
		return defer<U, E, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<U, E>::failure( std::move( a ).error() );
			return Result<U, E>::success( std::invoke( f, a.value() ) );
		} );
	}
	template <class Fn> [[nodiscard]] auto map( Fn f ) && {
		using U = std::remove_cvref_t<std::invoke_result_t<const Fn&, const T&>>;
		return defer<U, E, R>( [self = std::move( *this ), f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<U, E>::failure( std::move( a ).error() );
			return Result<U, E>::success( std::invoke( f, a.value() ) );
		} );
	}

	template <class U> [[nodiscard]] auto as( U replacement ) const& {
		return map( [v = std::move( replacement )]( const T& ) { return v; } );
	}
	template <class U> [[nodiscard]] auto as( U replacement ) && {
		return std::move( *this ).map( [v = std::move( replacement )]( const T& ) { return v; } );
	}

	template <class Fn> [[nodiscard]] auto mapError( Fn f ) const& {
		using B = std::remove_cvref_t<std::invoke_result_t<const Fn&, const E&>>;
		return defer<T, B, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<T, B>::failure( std::invoke( f, a.error() ) );
			return Result<T, B>::success( std::move( a ).value() );
		} );
	}
	template <class Fn> [[nodiscard]] auto mapError( Fn f ) && {
		using B = std::remove_cvref_t<std::invoke_result_t<const Fn&, const E&>>;
		return defer<T, B, R>( [self = std::move( *this ), f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<T, B>::failure( std::invoke( f, a.error() ) );
			return Result<T, B>::success( std::move( a ).value() );
		} );
	}

	// Project a narrower capability out of a larger environment.
	template <class S, class Fn> [[nodiscard]] auto provide( Fn f ) const& {
		return defer<T, E, S>(
			[self = *this, f = std::move( f )]( const S& s ) { return self.run( std::invoke( f, s ) ); } );
	}
	template <class S, class Fn> [[nodiscard]] auto provide( Fn f ) && {
		return defer<T, E, S>( [self = std::move( *this ), f = std::move( f )]( const S& s ) {
			return self.run( std::invoke( f, s ) );
		} );
	}

	// Automatically lift an Effect requiring capability R into any fx::Env superset.
	template <class BigEnv>
		requires HasCapability<BigEnv, R>
	[[nodiscard]] auto lift() const& {
		return provide<BigEnv>( []( const BigEnv& env ) -> const R& { return env.template get<R>(); } );
	}
	template <class BigEnv>
		requires HasCapability<BigEnv, R>
	[[nodiscard]] auto lift() && {
		return std::move( *this ).template provide<BigEnv>(
			[]( const BigEnv& env ) -> const R& { return env.template get<R>(); } );
	}

	template <class Fn> [[nodiscard]] auto flatMap( Fn f ) const& {
		using Next = std::remove_cvref_t<std::invoke_result_t<const Fn&, const T&>>;
		using U = typename Next::Value;
		static_assert( std::is_same_v<E, typename Next::Error>, "unify error types with mapError" );
		static_assert( std::is_same_v<R, typename Next::Services>, "unify service types with provide or lift" );
		return defer<U, E, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<U, E>::failure( std::move( a ).error() );
			return std::invoke( f, a.value() ).run( r );
		} );
	}
	template <class Fn> [[nodiscard]] auto flatMap( Fn f ) && {
		using Next = std::remove_cvref_t<std::invoke_result_t<const Fn&, const T&>>;
		using U = typename Next::Value;
		static_assert( std::is_same_v<E, typename Next::Error>, "unify error types with mapError" );
		static_assert( std::is_same_v<R, typename Next::Services>, "unify service types with provide or lift" );
		return defer<U, E, R>( [self = std::move( *this ), f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return Result<U, E>::failure( std::move( a ).error() );
			return std::invoke( f, a.value() ).run( r );
		} );
	}

	template <class Fn> [[nodiscard]] auto andThen( Fn f ) const& { return flatMap( std::move( f ) ); }
	template <class Fn> [[nodiscard]] auto andThen( Fn f ) && {
		return std::move( *this ).flatMap( std::move( f ) );
	}

	template <class Fn> [[nodiscard]] auto recover( Fn f ) const& {
		using Next = std::remove_cvref_t<std::invoke_result_t<const Fn&, const E&>>;
		using B = typename Next::Error;
		return defer<T, B, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return std::invoke( f, a.error() ).run( r );
			return Result<T, B>::success( std::move( a ).value() );
		} );
	}
	template <class Fn> [[nodiscard]] auto recover( Fn f ) && {
		using Next = std::remove_cvref_t<std::invoke_result_t<const Fn&, const E&>>;
		using B = typename Next::Error;
		return defer<T, B, R>( [self = std::move( *this ), f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				return std::invoke( f, a.error() ).run( r );
			return Result<T, B>::success( std::move( a ).value() );
		} );
	}

	template <class U, class G> [[nodiscard]] auto zip( Effect<U, E, R, G> b ) const& {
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
	template <class U, class G> [[nodiscard]] auto zip( Effect<U, E, R, G> b ) && {
		using Pair = std::pair<T, U>;
		return defer<Pair, E, R>( [self = std::move( *this ), b = std::move( b )]( const R& r ) {
			auto x = self.run( r );
			if ( !x )
				return Result<Pair, E>::failure( std::move( x ).error() );
			auto y = b.run( r );
			if ( !y )
				return Result<Pair, E>::failure( std::move( y ).error() );
			return Result<Pair, E>::success( { std::move( x ).value(), std::move( y ).value() } );
		} );
	}

	template <class Pred> [[nodiscard]] auto ensure( Pred pred, E error ) const& {
		return defer<T, E, R>(
			[self = *this, pred = std::move( pred ), err = std::move( error )]( const R& r ) {
				auto a = self.run( r );
				if ( !a )
					return a;
				if ( !std::invoke( pred, a.value() ) )
					return Result<T, E>::failure( err );
				return a;
			} );
	}
	template <class Pred> [[nodiscard]] auto ensure( Pred pred, E error ) && {
		return defer<T, E, R>(
			[self = std::move( *this ), pred = std::move( pred ), err = std::move( error )]( const R& r ) {
				auto a = self.run( r );
				if ( !a )
					return a;
				if ( !std::invoke( pred, a.value() ) )
					return Result<T, E>::failure( err );
				return a;
			} );
	}

	template <class Fn> [[nodiscard]] auto tap( Fn f ) const& {
		return defer<T, E, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( a )
				std::invoke( f, a.value() );
			return a;
		} );
	}
	template <class Fn> [[nodiscard]] auto tap( Fn f ) && {
		return defer<T, E, R>( [self = std::move( *this ), f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( a )
				std::invoke( f, a.value() );
			return a;
		} );
	}

	template <class Fn> [[nodiscard]] auto tapError( Fn f ) const& {
		return defer<T, E, R>( [self = *this, f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				std::invoke( f, a.error() );
			return a;
		} );
	}
	template <class Fn> [[nodiscard]] auto tapError( Fn f ) && {
		return defer<T, E, R>( [self = std::move( *this ), f = std::move( f )]( const R& r ) {
			auto a = self.run( r );
			if ( !a )
				std::invoke( f, a.error() );
			return a;
		} );
	}
};

// ============================================================================
// Structured Effect Combinators: when, all, bracket, runBatch
// ============================================================================
template <class E, class R, class F>
[[nodiscard]] constexpr auto when( bool condition, Effect<Unit, E, R, F> eff ) {
	return defer<Unit, E, R>( [condition, eff = std::move( eff )]( const R& r ) {
		if ( !condition )
			return Result<Unit, E>::success( Unit{} );
		return eff.run( r );
	} );
}

// Deterministic resource-safe bracket: acquire -> use -> always release.
template <class T, class E, class R, class AcqF, class UseFn, class RelFn>
[[nodiscard]] auto bracket( Effect<T, E, R, AcqF> acquire, UseFn use, RelFn release ) {
	using UseEff = std::remove_cvref_t<std::invoke_result_t<const UseFn&, const T&>>;
	using U = typename UseEff::Value;
	static_assert( std::is_same_v<E, typename UseEff::Error>, "bracket use error must match acquire error" );
	static_assert( std::is_same_v<R, typename UseEff::Services>, "bracket services must match" );
	return defer<U, E, R>( [acquire = std::move( acquire ), use = std::move( use ),
							release = std::move( release )]( const R& r ) -> Result<U, E> {
		auto res = acquire.run( r );
		if ( !res )
			return Result<U, E>::failure( std::move( res ).error() );
		struct ReleaseGuard {
			const RelFn& rel;
			const T& resource;
			const R& services;
			~ReleaseGuard() { std::invoke( rel, resource, services ); }
		} guard{ release, res.value(), r };
		return std::invoke( use, res.value() ).run( r );
	} );
}

// Flat variadic applicative join: stores all effects in one single tuple closure,
// evaluates strictly left-to-right with zero intermediate pairs or tuple_cat copies,
// short-circuiting on the first error and returning a std::tuple of all values.
namespace detail {
template <class Tuple, class E, class R, std::size_t I, class EffTuple, class... Vals>
constexpr Result<Tuple, E> evalAll( const EffTuple& effs, const R& r, Vals&&... vals ) {
	if constexpr ( I == std::tuple_size_v<EffTuple> ) {
		(void)effs;
		(void)r;
		return Result<Tuple, E>::success( Tuple{ std::forward<Vals>( vals )... } );
	} else {
		auto res = std::get<I>( effs ).run( r );
		if ( !res )
			return Result<Tuple, E>::failure( std::move( res ).error() );
		return evalAll<Tuple, E, R, I + 1>( effs, r, std::forward<Vals>( vals )..., std::move( res ).value() );
	}
}
} // namespace detail

template <class First, class... Rest> [[nodiscard]] constexpr auto all( First first, Rest... rest ) {
	using E = typename First::Error;
	using R = typename First::Services;
	using Tuple = std::tuple<typename First::Value, typename Rest::Value...>;
	static_assert( ( std::is_same_v<E, typename Rest::Error> && ... ),
				   "fx::all requires matching error types" );
	static_assert( ( std::is_same_v<R, typename Rest::Services> && ... ),
				   "fx::all requires matching service types" );
	return defer<Tuple, E, R>( [effs = std::tuple<First, Rest...>( std::move( first ), std::move( rest )... )](
								   const R& r ) { return detail::evalAll<Tuple, E, R, 0>( effs, r ); } );
}

// ============================================================================
// Zero-Allocation SBO Type-Erased Effect (SmallEffect<T, E, R, kBuffer>)
// ============================================================================
// Stores arbitrary composed Effect values inline in an aligned stack buffer
// (no heap allocation for closures <= kBuffer bytes) so schedulers and event
// pipelines store heterogeneous typed effects with zero dynamic allocation.
template <class T, class E, class R, std::size_t kBuffer = 96> class SmallEffect {
	static_assert( kBuffer >= sizeof( void* ) * 2 );
	alignas( std::max_align_t ) std::array<std::byte, kBuffer> storage{};
	struct Ops {
		Result<T, E> ( *invoke )( const void*, const R& );
		void ( *copy )( void*, const void* );
		void ( *moveDestroy )( void*, void* ) noexcept;
		void ( *destroy )( void* ) noexcept;
	};
	const Ops* ops = nullptr;

	template <class F> static const Ops* makeOps() noexcept {
		static constexpr Ops kOps{
			[]( const void* p, const R& r ) -> Result<T, E> {
				return std::invoke( *std::launder( static_cast<const F*>( p ) ), r );
			},
			[]( void* dst, const void* src ) {
				::new ( dst ) F( *std::launder( static_cast<const F*>( src ) ) );
			},
			[]( void* dst, void* src ) noexcept {
				auto* s = std::launder( static_cast<F*>( src ) );
				::new ( dst ) F( std::move( *s ) );
				s->~F();
			},
			[]( void* p ) noexcept { std::launder( static_cast<F*>( p ) )->~F(); },
		};
		return &kOps;
	}

	template <class F> void emplaceCallable( F&& fn ) {
		using Fn = std::decay_t<F>;
		static_assert( sizeof( Fn ) <= kBuffer,
					   "Callable exceeds SmallEffect inline buffer (increase kBuffer or shrink captures)" );
		static_assert( alignof( Fn ) <= alignof( std::max_align_t ) );
		::new ( storage.data() ) Fn( std::forward<F>( fn ) );
		ops = makeOps<Fn>();
	}

public:
	using Value = T;
	using Error = E;
	using Services = R;

	SmallEffect() = default;

	template <class F> SmallEffect( Effect<T, E, R, F> eff ) {
		emplaceCallable( [e = std::move( eff )]( const R& r ) -> Result<T, E> { return e.run( r ); } );
	}

	template <class Fn>
		requires( !std::is_same_v<std::remove_cvref_t<Fn>, SmallEffect> &&
				  std::is_same_v<std::invoke_result_t<const std::decay_t<Fn>&, const R&>, Result<T, E>> )
	SmallEffect( Fn&& fn ) {
		emplaceCallable( std::forward<Fn>( fn ) );
	}

	SmallEffect( const SmallEffect& src ) {
		if ( src.ops ) {
			src.ops->copy( storage.data(), src.storage.data() );
			ops = src.ops;
		}
	}
	SmallEffect( SmallEffect&& src ) noexcept {
		if ( src.ops ) {
			src.ops->moveDestroy( storage.data(), src.storage.data() );
			ops = src.ops;
			src.ops = nullptr;
		}
	}
	SmallEffect& operator=( const SmallEffect& src ) {
		if ( this != &src ) {
			reset();
			if ( src.ops ) {
				src.ops->copy( storage.data(), src.storage.data() );
				ops = src.ops;
			}
		}
		return *this;
	}
	SmallEffect& operator=( SmallEffect&& src ) noexcept {
		if ( this != &src ) {
			reset();
			if ( src.ops ) {
				src.ops->moveDestroy( storage.data(), src.storage.data() );
				ops = src.ops;
				src.ops = nullptr;
			}
		}
		return *this;
	}
	~SmallEffect() { reset(); }

	void reset() noexcept {
		if ( ops ) {
			ops->destroy( storage.data() );
			ops = nullptr;
		}
	}

	explicit operator bool() const noexcept { return ops != nullptr; }

	Result<T, E> run( const R& r ) const {
		if ( !ops )
			throw std::logic_error( "Invoked empty SmallEffect" );
		return ops->invoke( storage.data(), r );
	}
};

// Execute a homogeneous span of effects into a pre-allocated output span with
// zero heap allocations. Returns the count of successful evaluations.
template <class Eff, class R, class Out>
inline std::size_t runBatch( std::span<const Eff> effects, const R& services, std::span<Out> out ) {
	const std::size_t n = effects.size() < out.size() ? effects.size() : out.size();
	std::size_t ok = 0;
	for ( std::size_t i = 0; i < n; ++i ) {
		out[i] = effects[i].run( services );
		ok += static_cast<bool>( out[i] );
	}
	return ok;
}
} // namespace engine::fx
