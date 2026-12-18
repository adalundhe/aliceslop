#pragma once
#include "Game/Enemies/FerrySkin.h"
#include "Game/City/Exposure.hpp"
#include "Game/Combat/Injuries.hpp"

namespace orra::quay {
constexpr int channels = 7;
constexpr float quantum = 1.f / 120.f;
inline V3 world( V3 v ) {
	return { -v.x, -v.y, v.z };
}

// The call gives each stream a persistent identity. A deflection can
// extinguish a branch of this apparition on later crossings. Never turn
// the shoulder or a piece of timber into the victim of a distant splash.
inline impact::Part anatomy( unsigned site ) {
	if ( site >= channels )
		throw std::out_of_range( "Invalid Lost Ferry current" );
	const float rim = std::abs( float( site ) - 3.f ) / 3.f;
	return { impact::Medium::Water, 15.8f - 6.2f * rim, 1.58f + .6f * rim, 1.85f + .92f * rim };
}

class Current {
public:
	void bind( const impact::Injuries& damage, const weather::Coating& wet ) {
		if ( !( wet.water >= 0.f && wet.water <= 1.f && wet.drops >= 0.f && wet.drops <= 1.f ) ||
			 !wet.local.valid() )
			throw std::invalid_argument( "Invalid Lost Ferry exposure" );
		moisture = .59f * wet.water + .41f * wet.drops;
		breeze = std::clamp( -wet.local.windMps.y, -8.f, 8.f );
		for ( int i = 0; i < channels; ++i ) {
			const auto& state = damage.part( i );
			const float fatigue = .47f * state.inhibition + .58f * state.integrityLoss;
			target[i] = state.disabled ? 1.f : std::min( .76f, fatigue );
		}
	}

	// No movement on the hit tick. Disturb the local flow speed once,
	// and hold a reflected pulse until it has travelled back to the keel.
	void receive( int site, const impact::Transfer& transfer, bool turned, float travelCm ) {
		const float coupling = impact::rise( .084f * ( transfer.normalNs + .67f * transfer.slideNs ) );
		velocity.at( site ) += coupling * ( turned ? 47.f : 18.f );
		if ( turned ) {
			delay = std::max( .16f, ( travelCm - 92.f ) / 805.f );
			pulse = coupling * ( 1.f + .071f * float( site - 3 ) );
		}
	}

	void step( float dt ) {
		if ( !dt )
			return;
		if ( delay > 0.f ) {
			delay = std::max( 0.f, delay - dt );
			if ( delay <= 0.f ) {
				turnRate += 16.f * pulse;
				pulse = 0.f;
			}
		}
		turnRate -= dt * ( 15.f * turnRate + 126.f * recoil );
		recoil += dt * turnRate;
		// Damped cross-flow. Interior columns exchange equal and
		// opposite accelerations. Free edges have no outside neighbour.
		for ( int i = 0; i < channels; ++i ) {
			const float a = fall[i];
			const float pull = fall[i ? i - 1 : i] + fall[i + 1 < channels ? i + 1 : i] - 2.f * a;
			velocity[i] += dt * ( 183.f * ( target[i] - a ) + 29.f * pull - 18.f * velocity[i] );
		}
		for ( int i = 0; i < channels; ++i )
			fall[i] += dt * velocity[i];
	}

	void publish( BodyLoad& pose ) const {
		for ( int i = 0; i < channels; ++i ) {
			const float amount = impact::unit( fall[i] );
			if ( i < 4 )
				pose.impairment[i] = amount;
			else
				pose.loss[i - 4] = amount;
		}
		pose.loss.w = recoil;
	}
	float backwash() const { return recoil; }
	float wetness() const { return moisture; }
	float wind() const { return breeze; }
	uint64_t digest() const {
		uint64_t key = 0;
		auto add = [&]( float x ) { key = ( key ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull; };
		for ( int i = 0; i < channels; ++i ) {
			add( fall[i] );
			add( target[i] );
			add( velocity[i] );
		}
		for ( float x : { recoil, turnRate, pulse, delay, moisture, breeze } )
			add( x );
		return key;
	}

private:
	std::array<float, channels> target{}, velocity{}, fall{};
	float recoil = 0, turnRate = 0, pulse = 0, delay = 0, moisture = 0, breeze = 0;
};
} // namespace orra::quay
