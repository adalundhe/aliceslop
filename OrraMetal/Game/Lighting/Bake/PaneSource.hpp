#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Lighting/Casement.h"
#include "Game/Lighting/Rays/Media.h"
#include "Game/Lighting/Transport.h"
#include <array>

namespace orra::casement {
// A pane is a low-frequency diffuse emitter for the probe solve.
// Integrate its directional room radiance over a triangle and a cosine
// hemisphere. Keep emission separate from the sky illuminating the room.
inline V3 power( const Vertex& a, const Vertex& b, const Vertex& c ) {
	const auto code = []( float z ) {
		if ( !( z <= -65536.f && z > -float( 13u << 16 ) && std::trunc( z ) == z ) )
			throw std::invalid_argument( "Invalid room chart" );
		return unsigned( -z ) >> 16u;
	};
	const unsigned type = code( a.uv.z );
	const float w = a.uv.w;
	if ( !( w > 0.f && w < 0x1p24f && std::trunc( w ) == w && a.p.w == 45.f && b.p.w == 45.f && c.p.w == 45.f &&
			w == b.uv.w && w == c.uv.w && code( b.uv.z ) == type && code( c.uv.z ) == type ) )
		throw std::invalid_argument( "Mismatched room vertices" );
	const auto pane = decode( type, w, true );
	if ( !( pane.width > 0.f && pane.spring > 0.f ) )
		throw std::invalid_argument( "Degenerate room measurements" );
	auto uv = []( float z ) {
		const auto tag = unsigned( -z );
		return V2{ float( ( tag >> 8 ) & 255u ), float( tag & 255u ) } / 254.f;
	};
	const V2 p = uv( a.uv.z ), q = uv( b.uv.z ), r = uv( c.uv.z );
	const auto& glass = resources::OpticalMedia::District.data;
	struct Sample {
		V3 rgb;
		V2 slope;
	};
	static const auto samples = [&] {
		std::array<Sample, 12> rays{};
		for ( unsigned i = 0; i < rays.size(); ++i ) {
			const float z = std::sqrt( ( i + .5f ) / rays.size() );
			const float a = i * 2.39996323f;
			const auto face = transport::dielectric( z, 1.f / glass.glassIor );
			const float chord = glass.paneThicknessCm / face.cosT;
			for ( unsigned k = 0; k < 3; ++k ) {
				const float t = std::exp( -glass.glassAbsorptionPerCm[k] * chord );
				rays[i].rgb[k] = transport::plate( face.reflection, t ).transmission;
			}
			rays[i].slope = std::sqrt( 1.f - z * z ) / z * V2{ std::cos( a ), std::sin( a ) };
		}
		return rays;
	}();
	const V2 pixel = V2{ pane.width, pane.height } * .29f *
					 ( simd_max( p, simd_max( q, r ) ) - simd_min( p, simd_min( q, r ) ) );
	V3 sum{};
	for ( unsigned i = 0; i < samples.size(); ++i ) {
		const auto& sample = samples[i];
		const V2 at = ( p + q + r ) * ( 1.f / 6.f ) + .5f * ( i % 3 == 0 ? p : i % 3 == 1 ? q : r );
		const auto light = through( pane, at.x, at.y, pixel.x, pixel.y, sample.slope.x, sample.slope.y );
		sum += sample.rgb * light.lamp;
	}
	return sum / float( samples.size() );
}
} // namespace orra::casement
