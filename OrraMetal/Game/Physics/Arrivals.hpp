#pragma once
#include "Game/Physics/Environmental.hpp"
#include "Game/Physics/Touchdown.hpp"
#include <algorithm>
#include <stdexcept>

namespace orra::physics {
// A single solver publication. One immutable value per committed pair,
// after impulse iterations, independent of how many contact rows were used.
// Callers may consume a completed interval at the owner barrier. A skipped
// interval expires at the next publication and is observable in Report.
class Arrivals {
	std::array<Arrival, maxPairEvents + 1> values{};
	uint64_t serial{};
	unsigned size{};
	bool sending{};
	void add( Arrival a ) {
		if ( size == values.size() || serial == 0x0fffffffffffffffULL )
			throw std::length_error( "Physical arrival limit" );
		a.serial = ( uint64_t( 6 ) << 60 ) | ++serial;
		values[size++] = a;
	}

public:
	uint64_t sequence() const { return serial; }
	void restoreSequence( uint64_t value ) {
		if ( size || sending || serial || value > 0x0fffffffffffffffULL )
			throw std::logic_error( "Invalid arrival sequence restore" );
		serial = value;
	}
	unsigned begin() {
		if ( sending )
			throw std::logic_error( "Nested physical solve during arrival handoff" );
		auto expired = size;
		size = 0;
		return expired;
	}
	template <class Sites, class Bodies>
	void contact( const Collision& c, const Sites& driven, const Bodies& bodies, V3 origin, V3 gravity,
				  float reservedJ ) {
		if ( !c.b || simd_length_squared( c.impulseNs ) == 0 )
			return;
		const auto* site = driven.get( c.b );
		if ( !site || !site->instance )
			return;
		// Gravity accumulated by an already supported body is not
		// an arrival. Preserve a glancing slip that did real work.
		const auto closing = -simd_dot( c.normal, c.relativeMps );
		const auto preload = std::max( 0.f, -simd_dot( c.normal, gravity ) ) / SimulationHz;
		if ( closing <= preload + 1.e-5f && c.slidingJ <= 1.e-7f )
			return;
		const auto* source = bodies.find( c.a );
		if ( !source || !( c.dissipatedJ >= 0 && c.slidingJ >= 0 && c.slidingJ <= c.dissipatedJ ) )
			throw std::logic_error( "Arrival without a committed contact" );
		Arrival a;
		a.source = c.a;
		a.site = c.b;
		a.instance = site->instance;
		a.part = site->part;
		a.worldCm = origin + c.pointCm;
		a.normal = -c.normal;
		a.impulseNs = -c.impulseNs;
		a.relativeMps = -c.relativeMps;
		a.dissipatedJ = c.dissipatedJ;
		a.slidingJ = c.slidingJ;
		a.recipientJ = .5 * std::max( 0.f, c.dissipatedJ - reservedJ );
		// Driven surfaces have translation only. B's first local anchor is
		// expressed in the identity frame, independent of post-event travel.
		a.receiverCentreCm = origin + ( c.pointCm - c.localPointBCm );
		// Tangent sphere at the actual witness. This leaves the contact
		// and recipient unchanged even for a long rounded support.
		if constexpr ( requires { site->spineStation( c.localPointBCm ); } )
			a.receiverCentreCm += site->spineStation( c.localPointBCm );
		a.receiverRadiusCm = site->radiusCm;
		a.sourceShape = source->shape;
		a.sourceRotation = c.firstRotationA;
		a.sourceCentreCm =
			origin + ( c.pointCm - simd_act( simd_quaternion( c.firstRotationA ), c.localPointACm ) );
		a.fraction = c.fraction;
		a.material = source->material;
		add( a );
	}
	void landing( uint32_t who, uint64_t site, uint64_t surface, Material material, const Touchdown& hit ) {
		if ( !hit || !( hit.relativeMps.z < 0 ) )
			return;
		if ( !who || !site || !surface ||
			 !( hit.massKg > 0 && hit.massKg < 1.e7f && hit.fraction >= 0 && hit.fraction <= 1 &&
				simd_length_squared( hit.relativeMps ) < 1.e16f &&
				simd_length_squared( hit.pointCm ) < 1.e16f ) )
			throw std::invalid_argument( "Invalid support arrival" );
		Arrival a;
		a.cause = Arrival::Cause::Landing;
		a.appliedToRecipient = true;
		a.source = surface;
		a.site = site;
		a.instance = who;
		a.fraction = hit.fraction;
		a.material = material;
		a.worldCm = hit.pointCm;
		a.normal = { 0, 0, 1 };
		a.relativeMps = hit.relativeMps;
		const double speed = -double( hit.relativeMps.z );
		a.impulseNs.z = float( hit.massKg * speed );
		a.dissipatedJ = .5 * hit.massKg * speed * speed;
		// The translational work of an inelastic catch is an upper bound
		// on arrest work. No impact area or anatomical damage is inferred.
		a.recipientJ = a.dissipatedJ;
		add( a );
	}
	unsigned deliver( auto&& visit ) {
		if ( !size || sending )
			return 0;
		sending = true;
		struct Finish {
			bool& flag;
			~Finish() { flag = false; }
		} finish{ sending };
		// Consume before invoking the callback. An exception delivered to
		// the application must never replay an already applied impulse.
		const unsigned n = size;
		size = 0;
		for ( unsigned i = 0; i < n; ++i ) {
			try {
				visit( static_cast<const Arrival&>( values[i] ) );
			} catch ( ... ) {
				for ( unsigned j = i + 1; j < n; ++j )
					values[size++] = values[j];
				throw;
			}
		}
		return n;
	}
};
} // namespace orra::physics
