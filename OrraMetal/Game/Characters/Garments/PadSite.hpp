#pragma once
#include "Game/Runtime/Shared.h"
#include "Resources/Generated/PadProfile.hpp"
#include "Resources/Generated/PadResponse.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace orra {
// Nonnegative cubic basis. All four rows are present at each interior
// sample so adjacent pads interpolate smoothly in material
// coordinates. The middle two controls straddle the upper tubercle.
struct PadSite {
	static constexpr int count = ContactBands - 2;
	static constexpr float radius = ( count - 1 ) * .5f;
	struct Section {
		float lower, upper, base, top, depth0, depth1;
		V3 normal;
		float mid() const { return .5f * ( lower + upper ); }
	};
	static Section section( float u ) {
		using namespace resources::PadProfile;
		static_assert( all.size() == 23 );
		float w = std::clamp( std::abs( u ), 0.f, 21.f );
		unsigned k = w < 20.f ? unsigned( w ) : w < 20.5f ? 20 : 21;
		const auto& a = all[k].data;
		const auto& b = all[k + 1].data;
		float f = ( w - a.stationMm ) / ( b.stationMm - a.stationMm );
		auto at = [&]( float Data::* property ) { return a.*property + f * ( b.*property - a.*property ); };
		float x = at( &Data::depthCosine );
		return { at( &Data::sillMm ),
				 at( &Data::roofMm ),
				 at( &Data::lowerHeightMm ),
				 at( &Data::upperHeightMm ),
				 at( &Data::lowerDepthMm ),
				 at( &Data::upperDepthMm ),
				 V3{ x, at( &Data::acrossSlope ) * ( u < 0 ? -1.f : 1.f ), std::sqrt( 1.f - x * x ) } };
	}
	static void validate() {
		using namespace resources::PadProfile;
		for ( unsigned i = 0; i < all.size(); ++i ) {
			const auto& a = all[i].data;
			if ( !( a.stationMm == ( i <= 20   ? float( i )
									 : i == 21 ? 20.5f
											   : 21.f ) &&
					a.sillMm <= a.roofMm && a.sillMm >= -1 && a.roofMm <= 6 && a.lowerDepthMm > 72 &&
					a.upperDepthMm > 72 && a.lowerDepthMm < 89 && a.upperDepthMm < 89 &&
					a.lowerHeightMm <= a.upperHeightMm && std::abs( a.depthCosine ) < .9f &&
					std::abs( a.acrossSlope ) < 1.5f ) )
				throw std::runtime_error( "PadProfile: invalid or reordered mouth station" );
		}
		const auto& p = resources::PadResponse::Nell.data;
		if ( !( p.lowerShare > 0 && p.lowerShare < 1 && p.maxRadiusMm > radius && p.maxRadiusMm <= 21 &&
				p.frontDepthMm > 1 && p.edgeWidthMm > 0 && p.bodyHeightMm > 1 && p.innerMm >= 0 &&
				p.outerMm > p.innerMm && p.outerMm <= radius && p.fullPress > 0 && p.fullPress <= 1 &&
				p.cornerPress > 0 && p.cornerPress <= 1 && p.softRangeMm > 0 && p.clearanceMm > 0 &&
				p.edgeClearanceMm > 0 && p.engagement > 0 && p.engagement < p.cornerPress && p.padSlope >= 0 &&
				p.padSlope < .4f && p.cornerSlope >= 0 && p.cornerSlope < .55f && p.curvatureMm >= 0 ) )
			throw std::runtime_error( "PadResponse: invalid tissue response" );
	}
	static float plateau( float t ) {
		t = std::clamp( t, 0.f, 1.f );
		return 1.f - t * t * ( 3.f - 2.f * t );
	}
	// The central wet margins turn upward together when the lower pad
	// presses. The lateral fold turns down with the cheek. Rotate the
	// attached skin too, so there is no discontinuity at the material edge.
	static float turnCm( V3 bind, int mat ) {
		if ( ( mat != 13 && mat != 11 ) || bind.x < 7.f || bind.z < 148.f || bind.z > 150.f )
			return 0.f;
		const auto& p = resources::PadResponse::Nell.data;
		float w = std::abs( bind.y ) * 10.f;
		if ( w >= p.maxRadiusMm + 3.f )
			return 0.f;
		auto arc = section( w );
		float h = 10.f * ( bind.z - 148.8f ) - arc.mid();
		float x = bind.x - .05f * ( arc.depth0 + arc.depth1 );
		const float lift = p.padSlope * plateau( ( w - p.innerMm + 2.f ) / 4.f );
		const float corner = p.cornerSlope * ( 1.f - plateau( ( w - p.outerMm + 6.f ) / 5.f ) ) *
							 plateau( ( w - p.maxRadiusMm ) / 3.f );
		return x * ( lift - corner ) * plateau( ( std::abs( h ) - 1.35f ) / p.bodyHeightMm ) *
			   plateau( ( 10.f * std::abs( x ) - 1.f ) / p.frontDepthMm );
	}
	template <class Put> static void append( V3 bind, int mat, const Put& put ) {
		if ( ( mat != 13 && mat != 11 ) || bind.x < 6.8f || bind.z < 147.95f || bind.z > 150.f )
			return;
		const auto& p = resources::PadResponse::Nell.data;
		const float y = bind.y * 10, w = std::abs( y );
		if ( w >= p.maxRadiusMm )
			return;
		const auto row = section( w );
		const float h = ( bind.z - 148.8f ) * 10.f - row.mid();
		const float depth = 10.f * bind.x - .5f * ( row.depth0 + row.depth1 );
		const float influence = plateau( ( w - radius ) / ( p.maxRadiusMm - radius ) ) *
								plateau( ( std::abs( h ) - 1.65f ) / p.bodyHeightMm ) *
								plateau( ( std::abs( depth ) - .95f ) / p.frontDepthMm );
		if ( influence <= 0 )
			return;
		const float sign = h < 0 ? p.lowerShare : p.lowerShare - 1.f;
		const float reach = std::min( 1.f, std::abs( h ) / p.edgeWidthMm );
		const V3 cm = V3{ row.normal.x, 0, row.normal.z } * ( .1f * influence * reach * sign );
		float q = std::clamp( y + radius, 0.f, 2.f * radius );
		int first = std::min( count - 2, int( q ) );
		float t = q - first, u = 1.f - t;
		float weights[] = { u * u * u, 4 - 6 * t * t + 3 * t * t * t, 4 - 6 * u * u + 3 * u * u * u,
							t * t * t };
		for ( int k = 0; k < 4; ++k )
			put( short( ContactLead + first + k ), cm * ( weights[k] * ( 1.f / 6.f ) ) );
	}
};
} // namespace orra
