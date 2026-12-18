#pragma once
#include "Engine/Graph/Spring.hpp"
#include "Resources/Generated/FlexureProfile.hpp"
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::combat {
// The contact owner routes a committed transfer to one supported link.
// Both points are at arrival, in the same fixed axes as the signed impulse.
struct FlexLoad {
	const uint64_t serial;
	const V3 impulseNs, pointCm, pivotCm;
	const float massKg;
};

// Apply the rotation vector about the moving support, then translate.
// Keep the same sample for collision, deformation and submitted history.
struct FlexMotion {
	V3 shiftCm{}, turnRad{};
};
struct FlexVelocity {
	V3 linearCmps{}, angularRadps{};
};

static_assert( [] {
	for ( const auto& resource : resources::FlexureProfile::all ) {
		const auto& p = resource.data;
		if ( !( p.ratePerSec >= .1f && p.ratePerSec <= 200.f && p.gyrationCm >= 1.f && p.gyrationCm <= 1.e4f &&
				p.travelCm >= .01f && p.travelCm <= 1.e3f && p.angleRad >= .001f && p.angleRad <= 1.f ) )
			return false;
	}
	return true;
}() );

class Flexure {
public:
	Flexure() = default;
	explicit Flexure( Uuid id ) : profile( resources::FlexureProfile::find( id ) ) {
		if ( !profile )
			throw std::invalid_argument( "Unknown flexure profile" );
	}

	bool active() const { return awake; }
	FlexMotion motion() const { return offset; }
	FlexVelocity velocity() const { return { speedCmps, spinRadps }; }
	V3 velocityAt( V3 armCm ) const { return speedCmps + simd_cross( spinRadps, armCm ); }

	// Project the support's closing rate at a point. Other motion includes
	// the opposing surface and any kinematics outside this compliant mode.
	// Never accelerate the link to chase a surface, even one moving into it.
	float constrain( V3 armCm, V3 outwardUnit, float otherNormalCmps = 0.f ) {
		if ( !awake )
			return 0.f;
		const auto n = wide( outwardUnit );
		const double n2 = simd_length_squared( n );
		if ( !( std::abs( n2 - 1. ) < .002 && finite( armCm ) && std::isfinite( otherNormalCmps ) ) )
			throw std::invalid_argument( "Invalid flexure support plane" );
		const auto axis = simd_cross( wide( armCm ), n );
		const double closing = simd_dot( wide( speedCmps ), n ) + simd_dot( wide( spinRadps ), axis );
		const double correction = std::min( 0., -double( otherNormalCmps ) ) - closing;
		if ( correction <= 0. )
			return 0.f;
		const double radius = profile->data.gyrationCm;
		const double inv = 1. / ( radius * radius );
		const double dv = correction / ( n2 + inv * simd_length_squared( axis ) );
		speedCmps = narrow( wide( speedCmps ) + dv * n );
		spinRadps = narrow( wide( spinRadps ) + ( dv * inv ) * axis );
		return float( correction );
	}

	// Each owner publishes in serial order. A load changes velocity only.
	// Sleeping does not forget the latest receipt.
	bool apply( const FlexLoad& load, const FlexVelocity* incoming = nullptr ) {
		if ( load.serial <= last )
			return false;
		if ( !( load.massKg > 0.f && load.massKg <= 1.e6f && finite( load.impulseNs ) &&
				finite( load.pointCm ) && finite( load.pivotCm ) ) ||
			 ( incoming && !( finite( incoming->linearCmps ) && finite( incoming->angularRadps ) ) ) )
			throw std::invalid_argument( "Invalid flexure load" );
		last = load.serial;
		if ( !incoming && simd_all( load.impulseNs == V3{} ) )
			return false;

		// At an arrested drive the observed approach already contains any
		// previous flex. Admit what the support can carry before applying
		// the signed contact transfer. A free link keeps its own velocity.
		if ( incoming )
			setVelocity( wide( incoming->linearCmps ), wide( incoming->angularRadps ) );

		// Only the contact path widens the inputs. Preserve small lever arms
		// and bound extreme velocities before narrowing back to local state.
		const auto& p = profile->data;
		const auto deltaMps = wide( load.impulseNs ) / double( load.massKg );
		const auto armM = .01 * ( wide( load.pointCm ) - wide( load.pivotCm ) );
		const double radiusM = .01 * p.gyrationCm;
		const auto deltaSpin = simd_cross( armM, deltaMps ) / ( radiusM * radiusM );
		setVelocity( wide( speedCmps ) + 100. * deltaMps, wide( spinRadps ) + deltaSpin );
		awake = true;
		return true;
	}

	// The contact solver has already published the endpoint pose. Keep its
	// displacement, dissipating the new velocity over the unsampled remainder
	// without hiding extra travel behind the constraint until the next frame.
	void seat( const Flexure& endpoint ) {
		offset = endpoint.offset;
		setVelocity( wide( speedCmps ), wide( spinRadps ) );
		awake = awake || endpoint.awake;
	}

	// Advance only the unconsumed local interval. Both modes share one
	// exponential. A long absence needs no subdivisions or queued work.
	void advance( float dt ) {
		if ( !( dt >= 0.f && std::isfinite( dt ) ) )
			throw std::invalid_argument( "Invalid flexure interval" );
		if ( !awake || dt == 0.f )
			return;
		const float rate = profile->data.ratePerSec;
		if ( dt < 32.f / rate ) {
			const float u = rate * dt;
			const float decay = ::engine::graph::expAttenuate( 1.f, rate, dt );
			const auto solve = [&]( V3& position, V3& velocity ) {
				const V3 b = velocity + rate * position;
				position = ( position + dt * b ) * decay;
				velocity = ( velocity - u * b ) * decay;
			};
			solve( offset.shiftCm, speedCmps );
			solve( offset.turnRad, spinRadps );
			// A small displacement at a crossing or zero speed at an
			// extremum alone cannot put the link to sleep.
			if ( simd_length_squared( offset.shiftCm ) > 1.e-6f ||
				 simd_length_squared( speedCmps ) > rate * rate * 1.e-6f ||
				 simd_length_squared( offset.turnRad ) > 1.e-10f ||
				 simd_length_squared( spinRadps ) > rate * rate * 1.e-10f )
				return;
		}
		offset = {};
		speedCmps = spinRadps = {};
		awake = false;
	}

	uint64_t digest() const {
		if ( !last )
			return 0;
		uint64_t key = last;
		const auto add = [&]( uint32_t word ) { key = ( key ^ word ) * 1099511628211ull; };
		for ( auto byte : profile->uuid.bytes )
			add( byte );
		add( awake );
		if ( awake )
			for ( V3 v : { offset.shiftCm, offset.turnRad, speedCmps, spinRadps } )
				for ( int k = 0; k < 3; ++k )
					add( std::bit_cast<uint32_t>( v[k] ) );
		return key;
	}

private:
	static bool finite( V3 v ) { return std::isfinite( v.x ) && std::isfinite( v.y ) && std::isfinite( v.z ); }
	static simd_double3 wide( V3 v ) { return { v.x, v.y, v.z }; }
	static V3 narrow( simd_double3 v ) { return { float( v.x ), float( v.y ), float( v.z ) }; }
	void setVelocity( simd_double3 linear, simd_double3 angular ) {
		// With inertia m*k², translation and rotation share one energy
		// budget. A common scale preserves their ratio on long levers.
		const auto& p = profile->data;
		const double k = p.gyrationCm, rate = p.ratePerSec;
		const double limit = std::min( double( p.travelCm ), k * p.angleRad );
		const double position2 = simd_length_squared( wide( offset.shiftCm ) ) +
								 k * k * simd_length_squared( wide( offset.turnRad ) );
		const double room = rate * rate * std::max( 0., limit * limit - position2 );
		const double speed2 = simd_length_squared( linear ) + k * k * simd_length_squared( angular );
		if ( speed2 > room ) {
			const double scale = std::sqrt( room / speed2 );
			linear *= scale;
			angular *= scale;
		}
		speedCmps = narrow( linear );
		spinRadps = narrow( angular );
	}

	const Resource<resources::FlexureProfile::Data>* profile = &resources::FlexureProfile::FreeLink;
	uint64_t last = 0;
	FlexMotion offset{};
	V3 speedCmps{}, spinRadps{};
	bool awake = false;
};
} // namespace orra::combat
