#pragma once
#include "Game/Enemies/Procession.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace orra {
using AshLevels = std::array<uint8_t, 4>;

// Gather the actual moving thoraces once per simulation tick. Keep each
// row's centre of acoustic energy distinct as the two rows cross.
class AshAcoustics {
	float lowLeft = 0, lowRight = 0, highLeft = 0, highRight = 0;
	static uint8_t level( float energy, float steps ) {
		const float a = .296f * std::sqrt( energy );
		return uint8_t( .5f + steps * a / std::sqrt( 1.f + a * a ) );
	}

public:
	void gather( V3 player, float yaw, const Actor& actor, float departure = 0.f ) {
		if ( actor.action != 4 )
			return;
		const V3 ear = player + V3{ 0, 0, 152 };
		const V2 right{ -sinf( yaw ), cosf( yaw ) };
		const float ca = cosf( actor.yaw ), sa = sinf( actor.yaw );
		const bool second = actor.load.pressure.w < 0.f;
		const auto flight = ashJoints( actor.load, actor.phase, departure );
		for ( int j = 0; j < carrion::companies; ++j ) {
			const auto& leader = flight.link[j];
			const bool above = carrion::upper( j ) != second;
			auto& left = above ? highLeft : lowLeft;
			auto& channel = above ? highRight : lowRight;
			const float effort = .71f + leader.pivot.y * .43f;
			for ( int slot = 0; slot < carrion::seats; ++slot ) {
				const auto site = leader.shift.xyz + ashSlide( j, slot, flight );
				const V3 delta =
					actor.pos + V3{ ca * site.x - sa * site.y, sa * site.x + ca * site.y, site.z } - ear;
				const float d2 = simd_length_squared( delta );
				if ( d2 >= 1300.f * 1300.f )
					continue;
				const float pan =
					std::clamp( simd_dot( delta.xy, right ) / std::sqrt( 55.f * 55.f + d2 ), -1.f, 1.f );
				const float fall = ( 1.f - d2 / ( 1300.f * 1300.f ) ) / ( 1.f + d2 / ( 264.f * 264.f ) );
				// A lost stroke weakens the closest source before the
				// group closes around it. Wet foil damps both harmonics.
				const auto fault = ashFault( j, flight );
				const bool local = int( fault.x ) == j * carrion::seats + slot;
				const float damping =
					( 1.f - .23f * flight.sheet[6].w ) * ( 1.f - ( local ? .74f : .11f ) * fault.z );
				const float amplitude = effort * ashScale( j, slot ) * flight.sheet[0].z * fall * damping;
				left += amplitude * amplitude * ( .5f - .453f * pan );
				channel += amplitude * amplitude * ( .5f + .453f * pan );
			}
		}
	}
	AshLevels levels() const {
		return { level( lowLeft, 15.f ), level( lowRight, 15.f ), level( highLeft, 7.f ),
				 level( highRight, 7.f ) };
	}
};

// Only the existing audio thread owns these phases. Fundamental plus
// second harmonic. Small pitch differences make visibly converging
// flights beat against one another without random starts or sample assets.
class AshBuzz {
	struct Tone {
		float phase, tremolo, hz, drift;
		float tick( float angular, float load ) noexcept {
			tremolo += drift * angular;
			if ( tremolo >= carrion::turn )
				tremolo -= carrion::turn;
			const float weight = sinf( tremolo );
			phase += ( hz * ( 1.f + .013f * weight ) + 9.8f * load ) * angular;
			if ( phase >= carrion::turn )
				phase -= carrion::turn;
			const float source = sinf( phase );
			return source * ( .0034f + .00329f * cosf( phase ) ) * ( .86f + .14f * weight );
		}
	};
	Tone lowerVoices[3] = {
		{ 1.21f, .47f, 138.1f, 2.92f }, { .38f, 2.91f, 147.6f, 1.76f }, { 2.5f, 3.74f, 164.1f, 3.14f } };
	Tone upperVoices[3] = {
		{ .37f, .75f, 170.9f, 3.44f }, { 4.36f, 1.6f, 179.7f, 2.89f }, { 1.58f, 2.71f, 191.6f, 2.51f } };
	std::array<float, 4> envelope{};
	bool sounding = false;

public:
	void mix( float angular, const AshLevels& levels, float& left, float& right ) noexcept {
		if ( !sounding && !( levels[0] | levels[1] | levels[2] | levels[3] ) )
			return;
		sounding = false;
		for ( int j = 0; j < 4; ++j ) {
			const float target = levels[j] / ( j < 2 ? 15.f : 7.f );
			auto& state = envelope[j];
			// Open in about 13 ms, let the trailing edge ring longer.
			state += ( target - state ) * ( target > state ? .0016f : .00049f );
			if ( state < .00001f )
				state = 0;
			else
				sounding = true;
		}
		float low = 0, high = 0;
		const float lower = .5f * ( envelope[0] + envelope[1] );
		const float upper = .5f * ( envelope[2] + envelope[3] );
		for ( auto& source : lowerVoices )
			low += source.tick( angular, lower );
		for ( auto& source : upperVoices )
			high += source.tick( angular, upper );
		left += low * envelope[0] + high * envelope[2];
		right += low * envelope[1] + high * envelope[3];
	}
};
} // namespace orra
