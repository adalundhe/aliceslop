#pragma once

// What the engine holds a struct's numbers to. It keeps its limits in the code that uses a number and says them
// nowhere else, so they are found by asking: a number far too small and one far too large go in, and what the
// engine made of each comes out.

#include "Stage.hpp"

#include <string_view>

namespace orra::stage {

// What is asked for. Anything the engine lets through as it is has no limit on that side.
inline constexpr float kFarTooMuch = 1.e6f;

// Writes the limits into the rules of a kind. `low` and `high` are what the engine made of a struct whose numbers
// were all asked to be as little, and as much, as that. A number is found by its own name, or by the name a
// performance records it under. One the engine made the same of both times was not asked about.
template <class Made> void limited( Kind& kind, const Made& low, const Made& high ) {
	const auto type = describe::typeOf<Made>();
	const auto at = []( const Made& made, const describe::Field& field ) {
		return describe::detail::realAt( reinterpret_cast<const std::byte*>( &made ) + field.offset, field.size );
	};
	// A copy, since each limit is written into what is being gone through.
	const Json fields = kind.rules.at( "properties" );
	for ( const auto& [name, rule] : fields.members() ) {
		const Json& recorded = rule.at( "x-recorded" );
		const describe::Field* field = type->find( recorded.isString() ? recorded.string() : std::string_view( name ) );
		if ( rule.at( "type" ).string() != "number" || !field || field->kind != describe::Kind::Real )
			continue;
		const double least = at( low, *field ), most = at( high, *field );
		if ( least < most )
			kind.within( name, least > -kFarTooMuch ? describe::detail::real( least, field->size ) : Json(),
						 most < kFarTooMuch ? describe::detail::real( most, field->size ) : Json() );
	}
}

} // namespace orra::stage
