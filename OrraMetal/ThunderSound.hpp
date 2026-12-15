#pragma once
#include "Graph/Generated/ThunderRoll.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

namespace orra::ambience {
// A projection of one arriving front. The weather field already accounted
// for propagation. Only listener-relative gains cross the device boundary.
struct ThunderCue {
	uint32_t id = 0, sample = 0, length = 0;
	float left = 0, right = 0, edge = 0;
	static constexpr unsigned sampleRate = 48000;
	bool operator==( const ThunderCue& ) const = default;

	static ThunderCue project( uint32_t id, float ageSeconds, float distanceM, float strength, float lateral,
							   bool covered, float windowSeconds ) {
		if ( !id || ageSeconds < 0 || strength == 0 )
			return {};
		if ( !( std::isfinite( ageSeconds ) && std::isfinite( distanceM ) && distanceM >= 0 && strength > 0 &&
				strength <= 1 && std::isfinite( lateral ) && windowSeconds > 0 && windowSeconds <= 60 ) )
			throw std::invalid_argument( "Invalid thunder observation" );
		const auto roll =
			graph::ThunderRoll::evaluate( { distanceM, strength, lateral, covered, windowSeconds } );
		if ( ageSeconds >= roll.duration )
			return {};
		const auto first = uint32_t( ageSeconds * sampleRate + .5f );
		const auto frames = uint32_t( roll.duration * sampleRate + .5f );
		if ( first >= frames )
			return {};
		return { id, first, frames, roll.left, roll.right, roll.edge };
	}
};

// Independent, addressable noise bands keep a take that starts mid-roll
// on the original waveform. No warming up a filter or replaying a crack.
class ThunderVoice {
	struct Band {
		uint32_t cell = UINT32_MAX;
		float a = 0, b = 0;
		static float knot( uint32_t seed, uint32_t i ) noexcept {
			uint32_t n = seed ^ ( i * 0x9e3779b9u );
			n = ( n ^ ( n >> 16 ) ) * 0x7feb352du;
			n = ( n ^ ( n >> 15 ) ) * 0x846ca68bu;
			return float( ( n ^ ( n >> 16 ) ) >> 8 ) * ( 1.f / 16777216.f );
		}
		// Interpolate first differences to suppress DC in every band.
		template <unsigned span> float at( uint32_t seed, uint32_t sample ) noexcept {
			const uint32_t i = sample / span;
			if ( i != cell ) {
				cell = i;
				const float mid = knot( seed, i );
				a = mid - knot( seed, i - 1 );
				b = knot( seed, i + 1 ) - mid;
			}
			const float t = float( sample % span ) * ( 1.f / span );
			return a + ( b - a ) * ( t * t * ( 3 - 2 * t ) );
		}
	};
	Band deep, body, hollow, grit, snap, swell;
	uint32_t id = 0, cursor = 0, length = 0;
	float left = 0, right = 0, edge = 0, inverse = 0, rise = 0, branchAt = 0, entrance = 0;

public:
	bool begin( const ThunderCue& cue ) noexcept {
		if ( !cue.id ) {
			id = 0;
			return false;
		}
		if ( cue.id != id ) {
			id = cue.id;
			cursor = cue.sample;
			length = cue.length;
			left = cue.left;
			right = cue.right;
			edge = cue.edge;
			inverse = 1.f / std::max( 1u, length );
			rise = 1.f / ( 72.f + 840.f * ( 1 - edge ) );
			branchAt = 2200.f + 6000.f * Band::knot( id, 317 );
			entrance = 0;
			deep = body = hollow = grit = snap = swell = {};
		}
		return cursor < length;
	}

	void add( const ThunderCue& cue, float& l, float& r ) noexcept {
		if ( cursor >= length )
			return;
		const auto n = cursor++;
		// Audio-rate smoothing on rotation and entering a covered passage.
		left += ( cue.left - left ) * .0015f;
		right += ( cue.right - right ) * .0015f;
		edge += ( cue.edge - edge ) * .0015f;
		entrance = std::min( 1.f, entrance + 1.f / 96 );
		const float t = float( n );
		const float tail = 1.f - t * inverse;
		const float attack = std::min( 1.f, t * rise );
		const float direct = std::max( 0.f, 1.f - t * ( 1.f / 5400 ) );
		const float branch = std::max( 0.f, 1.f - std::abs( t - branchAt ) * ( 1.f / 2100 ) );
		const float front = direct * direct + .71f * branch * branch;
		const float movement = .70f + .51f * swell.at<10429>( id ^ 0xa787u, n );
		const float bass = .66f * deep.at<343>( id ^ 0xc217u, n ) + .52f * body.at<159>( id ^ 0x5811u, n ) +
						   .29f * hollow.at<73>( id ^ 0xf393u, n );
		float wave = bass * ( movement + 1.13f * front );
		if ( front > 0 )
			wave +=
				edge * front * ( .45f * grit.at<17>( id ^ 0x4941u, n ) + .23f * snap.at<5>( id ^ 0xd8abu, n ) );
		const float v = wave * entrance * attack * tail * tail;
		l += v * left;
		r += v * right;
	}
};
} // namespace orra::ambience
