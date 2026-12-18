#pragma once
// The City power is the *transmitted* lamp strength. Give each
// filtered emitter the photopic luminance of the reference lamp.
// Apply its chroma to authored glass exactly once, before meshing.
#ifdef __METAL_VERSION__
namespace fixture {
using RGB = float3;
inline float luminance( RGB c ) {
	return dot( c, RGB{ .2126390059f, .7151686788f, .0721923154f } );
}
#else
#include "Game/Lighting/Bake/Bounce.h"
#include "Game/Lighting/Incandescence.h"
#include "Resources/Generated/Fixture.hpp"
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
namespace orra::fixture {
using RGB = V3;
inline float luminance( RGB c ) {
	return simd_dot( c, RGB{ .2126390059f, .7151686788f, .0721923154f } );
}
#endif
// Keep an existing material's luminance and filter relative to the
// original lamp. A physically dark filter cannot generate light.
inline RGB response( RGB source, RGB original ) {
	const RGB filtered = original * ( source / bake::GasColour );
	const float energy = luminance( filtered );
	return energy > 0.f ? filtered * ( luminance( original ) / energy ) : RGB{};
}

#ifdef __METAL_VERSION__
// The leading float4 records remain position and gain. The trailing
// half4 records are transmitted RGB and equivalent source radius in cm.
inline float4 read( const device float4* lamps, uint count, uint slot ) {
	if ( slot >= count )
		return float4( 0.f );
	const device half4* optical = reinterpret_cast<const device half4*>( lamps + count );
	return float4( optical[slot] );
}
#else
using Source = Resource<resources::Fixture::Data>;
using Packed = _Float16 __attribute__( ( ext_vector_type( 4 ) ) );
static_assert( sizeof( Packed ) == 8 && alignof( Packed ) == 8 && sizeof( V4 ) == 16 );

inline V4 calibrated( const resources::Fixture::Data& d ) {
	if ( !( d.kelvin >= 800.f && d.kelvin <= 8000.f ) || !simd_all( d.transmission >= 0.f ) ||
		 !simd_all( d.transmission <= 1.f ) || d.shape > 1 || !d.openings ||
		 !( d.widthCm > 0.f && d.heightCm > 0.f ) )
		throw std::invalid_argument( "Invalid fixture spectrum or aperture" );
	const RGB light = field_light::chromaticity( d.kelvin ) * d.transmission;
	const float y = luminance( light );
	// The projected areas of the glowing openings add. A lantern
	// housing can be much wider than the effective luminous mantle.
	const double extent = double( d.widthCm ) * d.heightCm * d.openings;
	const double radius = std::sqrt( d.shape == 0 ? extent * .25 : extent / std::numbers::pi );
	if ( !( radius >= 0x1p-14 && radius <= 65504. && y >= 0x1p-126f ) )
		throw std::invalid_argument( "Unrepresentable fixture output" );
	return simd_make_float4( light * ( luminance( bake::GasColour ) / y ), float( radius ) );
}

namespace detail {
inline uint16_t slot( const Source& source ) {
	static_assert( resources::Fixture::all.size() <= 65535u );
	if ( resources::Fixture::find( source.uuid ) != &source )
		throw std::invalid_argument( "Expected a compiled fixture resource" );
	return uint16_t( &source - resources::Fixture::all.data() );
}
inline const auto& table() {
	static const auto values = [] {
		std::array<Packed, resources::Fixture::all.size()> result{};
		for ( size_t i = 0; i < result.size(); ++i )
			result[i] = __builtin_convertvector( calibrated( resources::Fixture::all[i].data ), Packed );
		return result;
	}();
	return values;
}
} // namespace detail
// Use the identical half-rounded value in the authoring tool, bake
// and shader. The lookup is immutable for the resource catalog's life.
inline V4 optics( const Source& source ) {
	return __builtin_convertvector( detail::table()[detail::slot( source )], V4 );
}
#endif
} // namespace fixture
