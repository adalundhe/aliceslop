#pragma once
#include "Game/Enemies/GalleryAnatomy.hpp"
#include "Game/Enemies/GalleryMotion.hpp"
#include "Game/City/Exposure.hpp"

namespace orra::fall {
inline constexpr float period = 3.35f, window = 1.29f;
inline V3 world( V3 p ) {
	return V3{ -p.x, -p.y, p.z };
}

// The outstretched hand briefly checks its momentum against the struck
// station and then slips off. The lateral and vertical components travel
// through the shoulder and throat. A return spends the same approach.
struct Arrest {
	Impairment injury{};
	float water = 0;
	V3 air{}, travel{}, rate{}, yield{};
	float stopX = 0;
	bool spent = false, landed = false, falling = false;
	void bind( const impact::Injuries& body, const weather::Coating& wet ) {
		if ( !wet.local.valid() || !( wet.water >= 0 && wet.water <= 1 ) )
			throw std::invalid_argument( "Invalid Balcony exposure" );
		injury = impairment( body );
		water = wet.water;
		air = world( wet.local.windMps );
	}
	void receive( float phase, V3 recoilNs, V3 unspentCm, bool hit ) {
		if ( spent || !( std::isfinite( simd_length_squared( recoilNs ) ) &&
						 std::isfinite( simd_length_squared( unspentCm ) ) ) )
			throw std::logic_error( "Invalid Balcony arrest" );
		const auto k = targets( phase );
		spent = true;
		landed = hit;
		const float strength = simd_length( recoilNs );
		const float speed = 497.f * impact::rise( strength / 11.f );
		// Carry the unused fraction of the actual crossing back to the wrist.
		// A late grazing approach cannot stop the entire torso.
		const auto axis = impact::unitOr( world( recoilNs ), V3{ -1, 0, 0 } );
		stopX = k.palm[1].x - std::clamp( unspentCm.x, 0.f, 9.f );
		rate += speed * V3{ std::min( 0.f, axis.x ) - .39f, axis.y, .81f * axis.z };
		yield.x = stopX - k.palm[1].x;
		travel.z = -std::clamp( unspentCm.z, -6.f, 6.f );
		yield.z = travel.z;
	}
	void advance( const Targets& pose, float phase, float dt ) {
		falling = phase >= .406f && phase < 1.f;
		if ( !falling ) {
			spent = landed = false;
			travel = rate = yield = {};
			stopX = 0;
			return;
		}
		if ( !spent )
			return;
		// Lightly damped shoulder return. Axial motion is blocked only as
		// long as the wrist is travelling into the contact. Release at gather.
		const V3 strength{ 155.f, 191.f, 240.f }, damping{ 18.f, 16.f, 20.f };
		rate -= dt * ( strength * travel + damping * rate );
		travel += dt * rate;
		const float carry = 1.f - ease( ( phase - .691f ) / .048f );
		const float arrest = std::clamp( pose.palm[1].x - stopX, 0.f, 43.f );
		yield = { std::clamp( ( std::min( 0.f, travel.x ) - arrest ) * carry, -54.f, 0.f ),
				  std::clamp( travel.y, -24.f, 24.f ) * carry, std::clamp( travel.z, -13.f, 20.f ) * carry };
	}
	BodyLoad load( V4 pressure, V4 strain ) const {
		return { pressure, strain, injury.support, simd_make_float4( yield, float( injury.grip ) ) };
	}
	uint64_t digest() const {
		uint64_t key = unsigned( spent ) + 2u * landed + 4u * falling + 8u * injury.interrupted;
		auto add = [&]( float x ) { key = ( key ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull; };
		for ( auto v : { air, travel, rate, yield } )
			for ( float x : { v.x, v.y, v.z } )
				add( x );
		for ( int j = 0; j < 4; ++j )
			add( injury.support[j] );
		for ( float x : { water, stopX, injury.train, injury.tangle, injury.throat, float( injury.grip ),
						  float( injury.disabled ) } )
			add( x );
		return key;
	}
};
} // namespace orra::fall
