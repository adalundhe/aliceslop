#include "Game/Combat/Exchange.hpp"
#include <source_location>
#include <stdexcept>
#include <string>

using namespace orra;
using enum combat::Command;
namespace {
void check( bool value, std::source_location line = std::source_location::current() ) {
	if ( !value )
		throw std::logic_error( "Presented side line " + std::to_string( line.line() ) );
}
uint64_t digest( const applause::Receipt& body ) {
	uint64_t hash = 0;
	body.visit( [&]( uint32_t word ) { hash = ( hash ^ word ) * 1099511628211ull; } );
	return hash;
}
} // namespace
int main() {
	Receiver r{};
	r.parryTarget = 17;
	auto& body = r.gloves.body;
	body.put( applause::Receipt::Occupied, {}, 1, anatomy::HandR );
	body.put( applause::Receipt::Edging, {}, 1, anatomy::Carried );
	const auto baseline = digest( body );
	for ( auto move : { Return, HighReturn, SideReturn, None, Cut } ) {
		r.action.move = move;
		body.presentedSides = combat::Authority::presented( move );
		check( ( digest( body ) == baseline ) == ( move == Return ) );
		for ( unsigned station : { 0u, 1u, Receiver::equipment, Receiver::equipment + 1u } ) {
			const auto site = r.part( station );
			const unsigned side = site == anatomy::CuffL ? 1u : site == anatomy::HandR ? 0u : 2u;
			const bool match = side && ( move == Return || ( move == HighReturn && side == 1 ) ||
										 ( move == SideReturn && side == 2 ) );
			for ( unsigned held = 0; held <= 3; ++held ) {
				r.action.guard = uint8_t( held );
				for ( auto disabled : { 0u, 1u << anatomy::Carried, 1u << site } ) {
					body.unavailable = disabled;
					const bool intact = !( disabled & ( 1u << site ) );
					check( body.intercepts( 17, 17, station ) == ( intact && match ) );
					check( r.intercepts( 17, station ) == ( intact && match ) );
					check( impact::held( r, site ) == ( intact && ( held & side ) ) );
					check( !r.intercepts( 18, station ) && !body.intercepts( 0, 0, station ) );
				}
			}
			body.unavailable = 0;
		}
	}
}
