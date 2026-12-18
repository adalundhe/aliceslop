#include "Engine/Core/Entity.hpp"
#include <cstdio>
#include <source_location>
#include <stdexcept>
#include <string>
namespace {
using namespace orra;
struct Member {
	uint32_t identity;
};
struct Other {
	float value;
};
void require( bool granted, const std::source_location where = std::source_location::current() ) {
	if ( !granted )
		throw std::logic_error( "Routing revision line " + std::to_string( where.line() ) );
}
void ownership() {
	Registry w;
	const auto empty = w.routing<Member>();
	w.reserve( 16 );
	w.reserve<Member>( 16 );
	const auto e = w.create(), unused = w.create();
	require( w.destroy( unused ) && !w.destroy( unused ) );
	require( empty == w.routing<Member>() && !w.attach( unused, Member{ 17 } ) );
	require( w.bind( 17, e ) );
	const auto bound = w.routing<Member>();
	require( bound.first != empty.first && bound.second == empty.second );
	require( w.bind( 17, e ) && !w.bind( 18, e ) && !w.bind( 0, e ) && w.routing<Member>() == bound );
	auto duplicate = w.create();
	require( !w.bind( 17, duplicate ) && w.destroy( duplicate ) && w.routing<Member>() == bound );
	require( w.attach( e, Other{} ) && w.replace( e, Other{ 2 } ) && w.remove<Other>( e ) );
	require( !w.replace( e, Member{ 4 } ) && !w.remove<Member>( e ) && w.routing<Member>() == bound );
	const auto side = w.routing<Other>();
	require( w.attach( e, Member{ 17 } ) );
	const auto present = w.routing<Member>();
	require( present.first == bound.first && present.second != bound.second );
	require( w.routing<Other>() == side && !w.attach( e, Member{ 4 } ) && w.routing<Member>() == present );
	auto left = w, right = w;
	require( left.routing<Member>() == present && right.routing<Member>() == present );
	require( left.replace( e, Member{ 9 } ) && right.replace( e, Member{ 3 } ) );
	require( left.routing<Member>() != right.routing<Member>() && w.routing<Member>() == present );
	require( w.get<Member>( e )->identity == 17 && right.get<Member>( e )->identity == 3 );
	require( w.remove<Member>( e ) && !w.remove<Member>( e ) );
	const auto absent = w.routing<Member>();
	require( absent.second != present.second && absent.first == present.first );
	require( w.destroy( e ) && w.routing<Member>().first != absent.first &&
			 w.routing<Member>().second == absent.second );
	const auto again = w.create();
	require( again.index == e.index && again.generation != e.generation );
	require( w.attach( again, Member{ 17 } ) && w.bind( 17, again ) );
	const auto reused = w.routing<Member>();
	require( reused.second != present.second && reused.first != present.first );
	require( !w.remove<Member>( e ) && !w.replace( e, Member{ 1 } ) && !w.destroy( e ) &&
			 reused == w.routing<Member>() );
	Registry assigned;
	assigned = w;
	require( assigned.routing<Member>() == reused );
	Registry moved( std::move( assigned ) );
	require( moved.routing<Member>() == reused && assigned.routing<Member>() == empty );
	left = std::move( moved );
	require( left.resolve( 17 ) == again && left.routing<Member>() == reused &&
			 moved.routing<Member>() == empty );
	require( left.destroy( again ) && left.routing<Member>().second != reused.second &&
			 left.routing<Member>().first != reused.first );
	require( w.routing<Member>() == reused );
	// Unbound destruction mutates only pools that actually had members.
	const auto orphan = left.create();
	require( left.attach( orphan, Member{ 3 } ) );
	auto old = left.routing<Member>();
	require( left.destroy( orphan ) && old.first == left.routing<Member>().first &&
			 old.second != left.routing<Member>().second );
	for ( int i = 0; i < 8193; ++i ) {
		require( w.replace( again, Member{ uint32_t( i ) } ) );
		auto now = w.routing<Member>();
		require( now.first == reused.first && now.second != old.second && now.second != reused.second &&
				 now.second );
		old = now;
	}
}
} // namespace
int main() {
	ownership();
	std::puts( "Routing revisions, later attachment, unrelated writes, fork, copy, move, failed operations and "
			   "generation reuse passed." );
}
