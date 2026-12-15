#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace orra::ambience {
// One 48 kHz channel. RainVoice owns gain, stereo projection and acoustic transmission.
class RainTimbre {
	struct Ring {
		float x = 0, y = 0, sine = 0, cosine = 0;
		unsigned remaining = 0, wait = 0;
		void excite( float hz, float peak, unsigned decaySamples, unsigned delay = 0 ) noexcept {
			const float radians = hz * ( 6.28318530718f / 48000.f );
			const float radius = 1.f - 1.f / float( decaySamples );
			x = 0;
			y = peak;
			sine = radius * std::sin( radians );
			cosine = radius * std::cos( radians );
			remaining = 8 * decaySamples;
			wait = delay;
		}
		float next() noexcept {
			if ( !remaining )
				return 0;
			if ( wait ) {
				--wait;
				return 0;
			}
			--remaining;
			const float nextX = cosine * x + sine * y;
			y = cosine * y - sine * x;
			x = nextX;
			return x;
		}
	};
	uint32_t bits;
	Ring impact, answer;
	float rate = 0, wind = 0, roof = 0, scatter = 0;
	float fast = 0, mid = 0, slow = 0, last = 0;
	uint32_t randomBits() noexcept {
		bits ^= bits << 13;
		bits ^= bits >> 17;
		bits ^= bits << 5;
		return bits;
	}
	float draw() noexcept { return float( randomBits() >> 8 ) * ( 1.f / 16777216.f ); }
	static float unit( float x ) noexcept { return x > 0 ? std::min( x, 1.f ) : 0.f; }
	void strike( float edge, float water ) noexcept {
		const float size = draw();
		const float force = ( draw() < .5f ? -1.f : 1.f ) * ( .023f + .015f * size );
		impact.excite( 1100.f + 4150.f * edge * ( 1.f - size ) + 650.f * draw(), force * ( .42f + .64f * edge ),
					   32 + unsigned( 32 * size ) );
		// A drop can excite a second mode. Preserve its delay and decay across material changes.
		if ( answer.remaining )
			return;
		const float surface = draw();
		if ( surface < .64f * water ) {
			const float hz = 9600.f - 3600.f * size;
			const unsigned delay = 340 + unsigned( 800 * draw() );
			answer.excite( hz, .64f * force, 34 + unsigned( 30 * size ), delay );
		} else if ( surface < .64f * water + .80f * roof * ( 1.f - water ) ) {
			const float hz = 400.f + 890.f * draw();
			answer.excite( hz, .77f * force, 148 + unsigned( 188 * size ) );
		}
	}

public:
	explicit RainTimbre( uint32_t seed ) noexcept : bits( seed ? seed : 1u ) {}
	void resetTail() noexcept { *this = RainTimbre( bits ); }
	// Inputs in [0,1]. Edge and water arrive smoothed by RainVoice.
	float next( float density, float edge, float water, float gust, float eaves ) noexcept {
		density = unit( density );
		rate += .0025f * ( density - rate );
		if ( density == 0 && rate < .00001f ) {
			if ( rate > 0 )
				resetTail();
			return 0;
		}
		edge = unit( edge );
		water = unit( water );
		wind += .00055f * ( unit( gust ) - wind );
		roof += .00084f * ( unit( eaves ) - roof );

		// Separate bits drive the bipolar wash and the arrivals. Larger impacts also
		// start a short burst of fine splashes without replacing an active ring.
		const uint32_t sample = randomBits();
		const float white = float( sample >> 16 ) * ( 2.f / 65535.f ) - 1.f;
		const float arrival = float( sample & 65535u ) * ( 1.f / 65536.f );
		const float flux = rate * ( 1.f + .32f * wind );
		scatter *= .980f;
		if ( arrival < .016f * flux ) {
			scatter += .64f * ( 1.f - scatter );
			if ( !impact.remaining && arrival < .0046f * flux )
				strike( edge, water );
		}
		fast += ( white - fast ) * ( .25f + .50f * edge );
		mid += ( white - mid ) * .072f;
		slow += ( white - slow ) * .009f;
		const float flecks = ( fast - mid ) * ( .009f + .012f * scatter );
		const float wash = flecks * ( 1.f + .25f * water - .32f * roof ) + .015f * ( mid - slow );
		const float mix = wash * ( 1.f + .12f * wind ) + impact.next() + answer.next();
		// One code step is the quietest nonzero RainCue rate. Fade only below it.
		const float out = std::clamp( mix * std::min( 1.f, rate * 255.f ), -.043f, .043f );
		last += std::clamp( out - last, -.026f, .026f );
		return last;
	}
};
} // namespace orra::ambience
