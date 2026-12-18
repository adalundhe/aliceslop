#include "Engine/Core/Entity.hpp"
#include <cstdio>
#include <source_location>
#include <stdexcept>
#include <string>

namespace {
using namespace orra;
struct Watched {
	using TrackChanges = void;
	uint32_t id;
};
struct Label {
	uint32_t id;
};
struct OldLabel {
	Entity owner;
	Label value;
};
template <class T>
concept Observed = requires( const Registry& w, Entity e ) { w.revision<T>( e ); };
static_assert( Observed<Watched> && !Observed<Label> );
static_assert( sizeof( Entity ) == 8 );
// On the supported compiler, opting out preserves the old dense layout.
static_assert( sizeof( storage::Pool<Label>::Row ) == sizeof( OldLabel ) );
void check( bool ok, std::source_location line = std::source_location::current() ) {
	if ( !ok )
		throw std::logic_error( "Write revision line " + std::to_string( line.line() ) );
}
} // namespace
int main() {
	Registry r;
	const auto a = r.create(), b = r.create(), c = r.create();
	auto value = []( const Registry& r, Entity e ) { return r.revision<Watched>( e ); };
	check( !value( r, b ) && !r.replace( b, Watched{ 4 } ) && !r.remove<Watched>( b ) );
	for ( auto e : { a, b, c } )
		check( r.bind( 10 + e.index, e ) && r.attach( e, Watched{ e.index } ) );
	const auto before = value( r, b ), last = value( r, c );
	check( before && last && before != last );
	check( !r.attach( b, Watched{ 91 } ) && value( r, b ) == before );
	check( r.attach( b, Label{ 11 } ) && r.replace( b, Label{ 7 } ) && r.remove<Label>( b ) );
	check( r.replace( a, Watched{ 12 } ) && value( r, b ) == before );
	check( r.remove<Watched>( a ) && !value( r, a ) && value( r, c ) == last );
	r.reserve<Watched>( 8192 );
	check( value( r, b ) == before && value( r, c ) == last );
	Registry clone = r;
	check( value( clone, b ) == before && value( clone, c ) == last );
	check( r.replace( b, Watched{ b.index } ) && clone.replace( b, Watched{ b.index } ) );
	const auto first = value( r, b ), second = value( clone, b );
	check( first && second && first != before && second != before && first != second );
	std::swap( r, clone );
	check( value( r, b ) == second && value( clone, b ) == first );
	Registry pasted;
	pasted = clone;
	check( value( pasted, b ) == first && pasted.remove<Watched>( b ) && !value( pasted, b ) );
	check( pasted.attach( b, Watched{ b.index } ) && value( pasted, b ) != first &&
		   value( clone, b ) == first );
	Registry moved = std::move( pasted );
	check( !value( pasted, b ) && value( moved, c ) == last );
	check( moved.destroy( c ) && !value( moved, c ) && !moved.destroy( c ) );
	const auto next = moved.create();
	check( next.index == c.index && next.generation != c.generation );
	check( moved.bind( 10 + c.index, next ) && moved.attach( next, Watched{ c.index } ) );
	check( !value( moved, c ) && !moved.attach( c, Watched{ 1 } ) && !moved.replace( c, Watched{ 2 } ) );
	check( value( moved, next ) && value( moved, next ) != last && value( r, c ) == last &&
		   value( clone, c ) == last );
	std::printf( "Independent component revisions, failed edits, reorder, copy, assignment, move, swap and "
				 "rebinding passed. Row bytes %zu untracked, %zu tracked.\n",
				 sizeof( storage::Pool<Label>::Row ), sizeof( storage::Pool<Watched>::Row ) );
}
