#pragma once
#ifndef __METAL_VERSION__
#include <bit>
#include <stdexcept>
namespace orra {
#endif
namespace threadSurface {
// One rail runs along the cord through the same point in each radial
// section. A second coordinate distinguishes its side from an end cap.
// Elsewhere roughness is a positive scalar with both labels implicitly 0.
struct Sample {
	float roughness;
	unsigned rail, band;
};
#ifndef __METAL_VERSION__
inline float pack( float roughness, unsigned rail, unsigned band ) {
	if ( !( roughness >= .125f && roughness < 1.f ) || !rail || rail > 8 || band > 2 )
		throw std::invalid_argument( "Invalid thread coordinate or roughness" );
	// Bias exponents 124..126 leave one spare exponent every four.
	// Shift by whole groups. Every significand bit survives and even
	// the smallest encoded value remains a normalized float.
	unsigned group = ( rail - 1 ) * 3 + band;
	return -std::bit_cast<float>( std::bit_cast<unsigned>( roughness ) - ( group << 25 ) );
}
#endif
inline Sample read( float source ) {
	if ( source >= 0.f )
		return { source, 0, 0 };
#ifdef __METAL_VERSION__
	unsigned bits = as_type<unsigned>( -source );
#else
	unsigned bits = std::bit_cast<unsigned>( -source );
#endif
	unsigned group = ( 126u - ( bits >> 23 ) ) >> 2;
	unsigned base = bits + ( group << 25 );
#ifdef __METAL_VERSION__
	float roughness = as_type<float>( base );
#else
	if ( group >= 24 || ( base >> 23 ) < 124 || ( base >> 23 ) > 126 )
		throw std::invalid_argument( "Invalid packed thread" );
	float roughness = std::bit_cast<float>( base );
#endif
	return { roughness, group / 3 + 1, group % 3 };
}
} // namespace threadSurface
#ifndef __METAL_VERSION__
} // namespace orra
#endif
