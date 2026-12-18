#pragma once
#include "Resources/Generated/DigitFit.hpp"
#include "Game/Characters/Nell/HandSkin.h"
namespace orra::fibre {
struct Digit {
	V4 pad{}, nail{};
	V3 radii{};
	bool fitted() const { return pad.w > 0.f; }
	bool valid() const {
		return simd_length_squared( pad ) < 1.e8f && simd_length_squared( nail ) < 1.e8f &&
			   simd_length_squared( radii ) < 16.f && simd_reduce_min( radii ) > 0.f && pad.w > 0 &&
			   pad.w < 2.f && nail.w > 0 && nail.w < 1.f;
	}
	static Digit sample( const M4& inverse, const HandBasis& basis, unsigned side, unsigned phalanx ) {
		using namespace resources::DigitFit;
		// Named resources keep the binding independent of asset order.
		constexpr const Resource<Data>* rows[2][5] = {
			{ &LeftThumb, &LeftIndex, &LeftMiddle, &LeftRing, &LeftLittle },
			{ &RightThumb, &RightIndex, &RightMiddle, &RightRing, &RightLittle } };
		if ( side >= 2 || phalanx >= 5 )
			throw std::out_of_range( "Groom finger address" );
		const auto& fit = rows[side][phalanx]->data;
		const auto transform = [&]( V3 p, float radius ) {
			const auto tip = handPoint( basis.bone[4 * phalanx + 3], p );
			return simd_make_float4( simd_mul( inverse, simd_make_float4( tip, 1.f ) ).xyz, radius );
		};
		Digit d{ transform( fit.pulpCm, fit.pulpRadiusCm ), transform( fit.nailCm, fit.nailRadiusCm ),
				 fit.jointCm };
		if ( !d.valid() )
			throw std::invalid_argument( "Invalid posed finger profile" );
		return d;
	}
};
} // namespace orra::fibre
