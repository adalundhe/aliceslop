#pragma once
#include "Game/Physics/AirColumn.hpp"
#include "Game/Physics/FieldFrame.h"
#include "Engine/Core/Jobs.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Resources/Generated/FieldRange.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>

namespace orra::physics::field {
// CPU bins reject whole moving cells. The GPU resolves individual samples,
// velocity-dependent shutter extents and the active scene depth.
struct Observer {
	V3 originCm, eyeCm; // eye is relative to this origin
	M4 clip;
	bool cut{};
};
struct Frustum {
	std::array<V4, 5> plane;
	explicit Frustum( M4 clip ) {
		const auto m = simd_transpose( clip );
		plane = { m.columns[3] + m.columns[0], m.columns[3] - m.columns[0], m.columns[3] + m.columns[1],
				  m.columns[3] - m.columns[1], m.columns[3] };
		for ( auto& p : plane ) {
			const float length = simd_length( p.xyz );
			if ( !( length > 1.e-9f && length < 1.e6f ) )
				throw std::invalid_argument( "Invalid field projection" );
			p /= length;
		}
	}
	bool touches( V3 c, float r ) const {
		const V4 p = simd_make_float4( c, 1.f );
		for ( const V4 planeEq : plane )
			if ( simd_dot( p, planeEq ) < -r )
				return false;
		return true;
	}
};
inline constexpr auto ranges = std::array{ resources::FieldRange::Near.data, resources::FieldRange::Street.data,
										   resources::FieldRange::Distance.data };
inline constexpr unsigned lanes = 64;
static_assert( [] {
	float end = 0.f;
	for ( auto& r : ranges ) {
		if ( !( r.edgeM > 0.f && r.innerM == end && r.outerM > end && r.fadeM > 0 && r.samples == lanes &&
				( r.outerM + r.fadeM ) <= r.edgeM * 5.25f ) )
			return false;
		end = r.outerM;
	}
	return true;
}() );
inline constexpr unsigned weatherLimit = Column::total * ranges.size() * 12u * 12u * 12u;
// Use whole clear drops for the visible population. The remaining
// projected section belongs to the transport integral over the ray.
// An unresolved population must never concentrate onto a single lens.
struct Allocation {
	unsigned samples;
	float areaCm2, smoothPerM;
};
inline constexpr unsigned quota( unsigned bin, unsigned level ) {
	if ( bin >= rainBins.size() )
		return lanes;
	const auto& a = rainBins[bin];
	return level == 0 ? a.closeBudget : level == 1 ? a.middleBudget : a.remoteBudget;
}
inline Allocation allocate( const Band& band, unsigned bin, unsigned level ) {
	const float k = band.crossSectionM2M3();
	if ( !( k > 0.f ) )
		return {};
	if ( level == ranges.size() )
		return { 0, 0, k };
	const float edge = ranges[level].edgeM;
	const float volume = edge * edge * edge;
	if ( band.kind != FieldKind::Rain )
		return { lanes, 1.e4f * k * volume / lanes, 0 };
	const float actual = band.numberPerM3 * volume;
	const float resolved = std::min( actual, float( quota( bin, level ) ) );
	const unsigned slots = std::max( 1u, unsigned( std::ceil( resolved ) ) );
	const float area = std::numbers::pi_v<float> * band.radiusCm * band.radiusCm;
	return { slots, area * ( resolved / float( slots ) ), k * std::max( 0.f, 1.f - resolved / actual ) };
}
inline V4 smoothRain( const Column& field ) {
	V4 out{};
	if ( field.enabled )
		for ( unsigned i = 0; i < rainBins.size(); ++i )
			for ( unsigned j = 0; j <= ranges.size(); ++j )
				out[j] += allocate( field.bands[i], i, j ).smoothPerM;
	return out;
}
// One packed indirection per mesh workgroup. This also gives the GPU
// witness bitset a dense index, regardless of spectrum and LOD.
inline constexpr unsigned groupWidth = 32;
inline constexpr unsigned maxWeatherGroups = [] {
	unsigned limit = 0;
	for ( unsigned i = 0; i < Column::total; ++i )
		for ( unsigned j = 0; j < ranges.size(); ++j ) {
			unsigned n = quota( i, j );
			if ( n == 0 || n > 16384 )
				throw std::invalid_argument( "Invalid drop count" );
			limit += ( n + groupWidth - 1 ) / groupWidth;
		}
	return limit * 12u * 12u * 12u;
}();
inline unsigned schedule( std::span<const FieldBatch> blocks, std::span<unsigned> map ) {
	if ( blocks.size() > field_work::sourceCapacity )
		throw std::length_error( "Too many field sources" );
	unsigned n = 0;
	for ( unsigned row = 0; row < blocks.size(); ++row ) {
		unsigned count = blocks[row].lanes;
		if ( !count || count > 65535 || n + ( count + groupWidth - 1 ) / groupWidth > map.size() )
			throw std::length_error( "Field workgroup allocation" );
		for ( unsigned begin = 0; begin < count; begin += groupWidth )
			map[n++] = field_work::pack( row, begin );
	}
	return n;
}
struct WeatherHistory {
	Column last;
	V3 originCm{};
	bool valid{};
	unsigned write( const Column& sky, const Observer& eye, std::span<FieldBatch> rows ) {
		if ( !sky.enabled ) {
			valid = false;
			return 0;
		}
		if ( rows.size() < weatherLimit )
			throw std::length_error( "Weather submission capacity" );
		const Frustum visible( eye.clip );
		constexpr unsigned stride = weatherLimit / Column::total;
		std::array<unsigned, Column::total> count{};
		auto prepare = [&]( size_t i ) {
			const auto& b = sky.bands[i];
			if ( !( b.numberPerM3 > 0 ) )
				return;
			const auto& old = last.bands[i];
			const bool pair = valid && !eye.cut && old.generation == b.generation && old.kind == b.kind &&
							  old.numberPerM3 > 0 && old.seconds <= b.seconds && b.seconds - old.seconds <= .25;
			V3 translation{};
			if ( pair )
				for ( int k = 0; k < 3; ++k )
					translation[k] = float( 100. * ( old.driftM[k] - b.driftM[k] ) + double( eye.originCm[k] ) -
											originCm[k] );
			const float dt = pair ? float( b.seconds - old.seconds ) : 0;
			const float fraction = dt > 0 ? std::min( 1.f, fall::sample.sampleSeconds / dt ) : 0.f;
			float start = -1, full = 0;
			for ( const auto& r : ranges ) {
				const float outer = ( r.outerM + r.fadeM ) * 100.f;
				const V4 fade{ start, full, r.outerM * 100.f, outer };
				start = fade.z;
				full = fade.w;
				const float width = 100.f * r.edgeM;
				const auto budget = allocate( b, unsigned( i ), unsigned( &r - ranges.data() ) );
				if ( !budget.samples )
					continue;
				// Leave room for shutter and lens dilation. Inputs are
				// physical lengths, independent of current render resolution.
				const float bend = air_motion::marginCm * float( sky.eddy.amplitude );
				const float margin = bend + std::max( 20.f, .07f * width ) +
									 100.f * fall::sample.sampleSeconds * simd_length( b.velocityMps );
				const float radius = .866026f * width + margin;
				const float min2 = std::pow( std::max( 0.f, fade.y - radius - ( fade.y - fade.x ) ), 2.f );
				const float max2 = ( outer + radius ) * ( outer + radius );
				int64_t base[3]{};
				int bound[3]{};
				V3 first{};
				for ( int k = 0; k < 3; ++k ) {
					const double eyeM = ( double( eye.originCm[k] ) + eye.eyeCm[k] ) * .01 - b.driftM[k];
					const double reach = r.outerM + r.fadeM + ( k == 2 ? 0. : .01 * bend );
					const double lo = std::floor( ( eyeM - reach ) / r.edgeM );
					const double hi = std::floor( ( eyeM + reach ) / r.edgeM );
					if ( !( std::abs( lo ) < 9.e15 && hi - lo < 12 ) )
						throw std::out_of_range( "Field volume or location exceeds the registered lattice" );
					base[k] = int64_t( lo );
					bound[k] = int( hi - lo ) + 1;
					first[k] = float( 100. * ( ( lo + .5 ) * r.edgeM - eyeM ) );
				}
				const unsigned salt = r.offset ^ unsigned( i * 0x6accf553u );
				for ( int z = 0; z < bound[2]; ++z )
					for ( int y = 0; y < bound[1]; ++y )
						for ( int x = 0; x < bound[0]; ++x ) {
							const V3 d = first + V3{ float( x ), float( y ), float( z ) } * width;
							const float d2 = simd_length_squared( d );
							if ( d2 < min2 || d2 > max2 || !visible.touches( d + eye.eyeCm, radius ) )
								continue;
							const auto key =
								field_sample::cellKey( salt, unsigned( base[0] + x ), unsigned( base[1] + y ),
													   unsigned( base[2] + z ) );
							const V3 centre = d + eye.eyeCm;
							auto& packet = rows[i * stride + count[i]++];
							packet = {
								simd_make_float4( centre, .5f * width ),
								simd_make_float4( centre + translation, pair ? .5f * width : -.5f * width ),
								fade,
								V4{ b.radiusCm, budget.areaCm2, 0, fall::sample.sampleSeconds },
								simd_make_float4( 100.f * b.velocityMps, fraction ),
								key,
								unsigned( b.kind ),
								budget.samples,
								0 };
						}
			}
		};
		if ( !jobs::parallelFor( Column::total, 1, prepare ) )
			throw std::runtime_error( "Atmospheric visibility interrupted" );
		unsigned n = 0;
		for ( unsigned i = 0; i < Column::total; ++i ) {
			if ( count[i] && n != i * stride )
				std::memmove( rows.data() + n, rows.data() + i * stride, count[i] * sizeof( FieldBatch ) );
			n += count[i];
		}
		last = sky;
		originCm = eye.originCm;
		valid = true;
		return n;
	}
};
} // namespace orra::physics::field
