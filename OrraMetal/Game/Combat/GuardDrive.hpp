#pragma once
#include "Game/Combat/Impact.hpp"

namespace orra::combat {
// Immutable evidence of the defended endpoint. The impulse is stored
// once, on GuardImpact. A drive is neither an incoming Hit nor a credit.
struct GuardDrive {
	uint32_t source = 0;
	impact::Shape shape{};
	impact::Location site{};
	V3 normal{}, velocityMps{}, accelerationMps2{}, slideInBind{};
	impact::ContactShare share{};
	bool measuredAcceleration = false;

	static GuardDrive from( const impact::Hit& h, impact::ContactShare paid ) {
		return { h.source,
				 h.shape,
				 h.site,
				 h.contact.normal,
				 h.contact.velocityMps,
				 h.contact.accelerationMps2,
				 h.slideInBind,
				 paid,
				 h.contact.measuredAcceleration };
	}
	bool same( const GuardDrive& d ) const {
		return source == d.source && shape.action == d.shape.action && shape.object == d.shape.object &&
			   shape.delivery == d.shape.delivery && shape.effect == d.shape.effect &&
			   shape.massKg == d.shape.massKg && simd_all( shape.diameterCm == d.shape.diameterCm ) &&
			   site.part == d.site.part && simd_all( site.bindCm == d.site.bindCm ) &&
			   simd_all( site.facing == d.site.facing ) && simd_all( normal == d.normal ) &&
			   simd_all( velocityMps == d.velocityMps ) && simd_all( accelerationMps2 == d.accelerationMps2 ) &&
			   simd_all( slideInBind == d.slideInBind ) && share.normalNs == d.share.normalNs &&
			   share.slideNs == d.share.slideNs && share.energyJ == d.share.energyJ &&
			   share.areaCm2 == d.share.areaCm2 && measuredAcceleration == d.measuredAcceleration;
	}
	bool matches( uint8_t part, V3 impulseNs ) const {
		if ( !source )
			return same( {} );
		const impact::Contact c{ {}, normal, velocityMps, accelerationMps2, 0, measuredAcceleration };
		if ( source == impact::nell || source == impact::environmentSource || !shape.valid() ||
			 shape.delivery == impact::Delivery::Hex || shape.delivery == impact::Delivery::Environmental ||
			 shape.action == impact::Action::Deflect || !site.valid() || site.part != part || !c.valid() ||
			 !share.active() || !share.valid() || !( simd_length_squared( slideInBind ) <= 1.e8f ) ||
			 !std::isfinite( simd_length_squared( impulseNs ) ) )
			return false;
		const auto closing = simd_dot( normal, velocityMps );
		if ( !( closing > 0 ) )
			return false;
		const auto slip = velocityMps - closing * normal;
		const auto expected = share.normalNs * normal + share.slideNs * impact::unitOr( slip, V3{} );
		return simd_distance( expected, impulseNs ) <= 1.e-5f * std::max( 1.f, share.normalNs );
	}
	uint64_t digest() const {
		if ( !source )
			return 0;
		// The parent digests point, impulse, serial and fraction.
		impact::Hit stamp{ 1,
						   source,
						   impact::nell,
						   shape,
						   { {}, normal, velocityMps, accelerationMps2, 0, measuredAcceleration },
						   site,
						   slideInBind };
		stamp.share = share;
		return stamp.digest();
	}
};
} // namespace orra::combat
