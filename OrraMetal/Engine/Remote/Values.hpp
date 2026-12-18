#pragma once

#include "Engine/Core/Resource.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Remote/Protocol.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace engine::remote {

// How engine values are written on the wire, kept in one place so the same quantity reads the same from
// every method.

// Floats are sent rounded. A value written as -0.72 should not arrive as -0.7200000286102295, and a
// position needs no more than a hundredth of a centimetre. JSON has no infinity or NaN, so those are null.
[[nodiscard]] inline Json rounded( double value, double scale = 1.e4 ) {
	return std::isfinite( value ) ? Json( std::round( value * scale ) / scale ) : Json();
}

// A vector is an array of its components. The scalar form keeps its own name: a whole number would
// convert to a vector as readily as to a double, and the call would be ambiguous.
[[nodiscard]] inline Json vector( core::V2 v, double scale = 1.e4 ) {
	return Json::array().push( rounded( v.x, scale ) ).push( rounded( v.y, scale ) );
}

[[nodiscard]] inline Json vector( core::V3 v, double scale = 1.e4 ) {
	return Json::array()
		.push( rounded( v.x, scale ) )
		.push( rounded( v.y, scale ) )
		.push( rounded( v.z, scale ) );
}

[[nodiscard]] inline Json vector( core::V4 v, double scale = 1.e4 ) {
	return Json::array()
		.push( rounded( v.x, scale ) )
		.push( rounded( v.y, scale ) )
		.push( rounded( v.z, scale ) )
		.push( rounded( v.w, scale ) );
}

[[nodiscard]] inline Json centimetres( core::V3 v ) {
	return vector( v, 100. );
}

// A 64-bit value goes as decimal text. Many clients hold every number as a double, which is exact only
// up to 2^53, and identities, seeds and serials use all 64 bits.
[[nodiscard]] inline Json wide( uint64_t value ) {
	return Json( std::to_string( value ) );
}

// A UUID as the authored resource tables write it, so a client can find the record by it.
[[nodiscard]] inline std::string uuidText( const core::Uuid& id ) {
	static constexpr char hex[] = "0123456789abcdef";
	std::string out;
	out.reserve( 36 );
	for ( size_t i = 0; i < id.bytes.size(); ++i ) {
		if ( i == 4 || i == 6 || i == 8 || i == 10 )
			out.push_back( '-' );
		out.push_back( hex[id.bytes[i] >> 4] );
		out.push_back( hex[id.bytes[i] & 0xf] );
	}
	return out;
}

// The schemas of the values above, so a field says what it sends in the same words everywhere.
namespace schema {

[[nodiscard]] inline Json wide( std::string_view description = {} ) {
	std::string full( description );
	if ( !full.empty() )
		full += ' ';
	full += "A 64-bit number, sent as decimal text.";
	return string( full );
}

[[nodiscard]] inline Json uuid( std::string_view description = {} ) {
	std::string full( description );
	if ( !full.empty() )
		full += ' ';
	full += "The UUID of a record in the resource tables.";
	return string( full );
}

[[nodiscard]] inline Json vector( int64_t length, std::string_view description = {} ) {
	return list( anyNumber(), description ).set( "minItems", length ).set( "maxItems", length );
}

} // namespace schema

} // namespace engine::remote
