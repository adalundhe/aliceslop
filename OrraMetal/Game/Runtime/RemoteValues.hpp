#pragma once

// How the game's remote methods write numbers. The engine owns the forms, so a length or a speed reads
// the same from every method. This names them for the game's bindings and adds what only the game needs.

#include "Engine/Remote/Values.hpp"

#include <cmath>
#include <simd/simd.h>

namespace game::orra::runtime {

namespace remote = ::engine::remote;
using remote::centimetres;
using remote::Json;
using remote::rounded;

// A float tunable as the decimal it was written as, so a published limit reads -0.72 and not
// -0.7200000286102295.
[[nodiscard]] inline double bound( float value ) {
	return std::round( static_cast<double>( value ) * 1.e4 ) / 1.e4;
}

// Vectors are written as short arrays in x, y, z order.
[[nodiscard]] inline Json xy( simd_float2 v, double scale = 1.e4 ) {
	return remote::vector( v, scale );
}

[[nodiscard]] inline Json xyz( simd_float3 v, double scale = 1.e4 ) {
	return remote::vector( v, scale );
}

} // namespace game::orra::runtime
