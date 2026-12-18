#pragma once
#include "Game/Runtime/Shared.h"
#include "Game/Lighting/Transport.h"
#include "Game/Lighting/Weather/OpticalRain.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <type_traits>
#include <stdexcept>

// The local storm pulse illuminates a district, including broad sky and
// cloud scatter. Only the compact, high-radiance part of the channel is
// missing from the image refracted by a clear drop. Integrate that part
// over visible directions in units of E/pi. This is independent of the
// sensor resolution and is evaluated only on an active discharge.
namespace orra::lighting::channel {
struct Band {
	V3 moment{};
	float weight = 0;
};
// For P(t)=a+t(b-a), arc length on a unit sphere is
// |a cross b|/|P|^2 dt. A Gaussian of transverse width s contributes
// sqrt(2 pi) s / |P|. Integrate the inverse cube analytically, smoothing
// the radial singularity over one source width. No additional endpoint
// discs at shared nodes.
inline float integral( V3 a, V3 b, float crossLength, float aa, float bb, float sigmaCm ) {
	const float s2 = sigmaCm * sigmaCm;
	const float u = std::sqrt( aa + s2 ), v = std::sqrt( bb + s2 );
	const float product = u * v;
	const float uv = simd_dot( a, b ) + s2;
	const float sum =
		uv >= 0.f ? product + uv
				  : ( crossLength * crossLength + s2 * simd_length_squared( a - b ) ) / ( product - uv );
	return .7978845608028654f * sigmaCm * crossLength * ( u + v ) / ( product * sum );
}
inline void integrate( StrikeLight& light, V3 receiver, V4 rain, float fog ) {
	constexpr size_t count = std::extent_v<decltype( StrikeLight::angular )>;
	static_assert( count == 8 );
	std::array<Band, count> bins{};
	const float haze = precipitation::extinction( rain, 0.f, false ) + .000237f * fog;
	const V4 shape = light.shape;
	const V3 origin = light.source.xyz - receiver;
	if ( light.source.w <= 0.f ) {
		for ( auto& arc : light.angular )
			arc = {};
		return;
	}
	for ( size_t i = 0; i < std::size( light.branch ); ++i ) {
		const auto& branch = light.branch[i];
		for ( int j = 0; j < 8; ++j ) {
			const auto start = branch.node[j], end = branch.node[j + 1];
			const V3 a = origin + start.xyz, b = origin + end.xyz;
			const V3 mid = ( a + b ) * .5f;
			const float d = simd_length( mid );
			if ( d < .0001f )
				continue;
			const float crossLength = simd_length( simd_cross( a, b ) );
			const float aa = simd_length_squared( a ), bb = simd_length_squared( b );
			const float arc = shape.z * integral( a, b, crossLength, aa, bb, shape.x ) +
							  shape.w * integral( a, b, crossLength, aa, bb, shape.y );
			const float trans = transport::columnTransmission( d, receiver.z, receiver.z + mid.z, haze );
			const float flux = .5f * ( start.w + end.w ) * arc * trans;
			const float centre = .5f * ( start.z + end.z ) / light.source.w;
			auto& bin =
				bins[std::min( unsigned( count - 1 ), unsigned( std::max( 0.f, centre ) * float( count ) ) )];
			bin.weight += flux;
			bin.moment += ( flux / d ) * mid;
		}
	}
	float total = 0.f;
	for ( auto& q : bins )
		total += q.weight;
	if ( !std::isfinite( total ) )
		throw std::runtime_error( "Nonfinite discharge integral" );
	// At a strike within the channel footprint a narrow-line model is
	// outside its domain. The source cannot contribute more than its
	// entire incident budget, even for overlapping forks.
	const float bound = 1.f / std::max( 1.f, total );
	for ( size_t i = 0; i < count; ++i ) {
		const auto& q = bins[i];
		const float length = simd_length( q.moment );
		light.angular[i] = length > 0.f ? simd_make_float4( q.moment / length, q.weight * bound ) : V4{};
	}
}
} // namespace orra::lighting::channel
