#pragma once
#include <simd/simd.h>
#include <cmath>
#include <cstdint>

namespace orra::player {
// A measured separation from this support surface. City::landingFloor
// expects an in-bounds station and a finite previous floor. Never treat
// the default zero height or extrapolation over a ledge as a contact.
struct FloorCatch {
	using V = simd_float3;
	V position{};
	float height = 0;
	bool valid = false;
	float gap() const { return position.z - height; }

	static FloorCatch probe( const auto& city, V solved, V site ) {
		if ( !( std::isfinite( simd_length_squared( solved ) ) &&
				std::isfinite( simd_length_squared( site ) ) && std::abs( site.x ) <= .5f * city.width &&
				std::abs( site.y ) <= .5f * city.depth ) )
			return {};
		const float floor = city.landingFloor( solved, site.xy );
		if ( !std::isfinite( floor ) || std::abs( floor - solved.z ) > .05f )
			return {};
		return { site, floor, true };
	}
	// An incoming palm may compress farther vertically than the stable
	// three-dimensional allowance even though its tangential slip is small.
	// Measure entry at the receiving sample. The preceding sample may
	// still be clear. Its normal displacement is not a tangential slide.
	// Remember that approach for the following pair only. It supplies no
	// purchase until the same material station has actually settled.
	bool arrived( const FloorCatch& old ) const {
		return valid && old.valid && std::abs( height - old.height ) <= .05f && gap() <= .09f &&
			   gap() >= -.04f && gap() < old.gap() - .0005f &&
			   simd_distance( position.xy, old.position.xy ) <= .05f;
	}
	// Require approach on the normal of the solved horizontal plane.
	// Tiny floating point jitter may sustain an existing closure only.
	// A touching but separating point exerts no tensile reaction.
	bool closing( const FloorCatch& old, bool carrying, bool palm ) const {
		constexpr float noise = .0005f;
		const float tolerance = palm ? .09f : .10f;
		if ( !valid || !old.valid || !( std::abs( height - old.height ) <= .05f ) ||
			 !( gap() >= -.04f && gap() <= tolerance && old.gap() >= -.04f ) )
			return false;
		const float change = gap() - old.gap();
		if ( !( change < -noise || ( carrying && change <= noise ) ) )
			return false;
		if ( !palm )
			return true;
		return old.gap() <= tolerance && simd_distance( position, old.position ) <= .05f;
	}
	void visit( const auto& add ) const {
		add( valid );
		if ( valid ) {
			add( position.x );
			add( position.y );
			add( position.z );
			add( height );
		}
	}
};
} // namespace orra::player
