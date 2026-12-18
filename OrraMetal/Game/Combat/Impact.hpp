#pragma once
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Combat/Carrier.hpp"
#include "Game/Combat/Vitality.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace orra::impact {
inline constexpr uint32_t nell = 0xffffffffu;
inline constexpr uint32_t environmentSource = 0xfffffffeu;
// The encounter supplies geometry. No anatomy, response animation or
// rendering code is needed to solve one moving pair.
enum class Object : uint8_t {
	Palm,
	Knuckle,
	Sword,
	Guard,
	Claw,
	Beak,
	Stone,
	Glass,
	Steel,
	Swarm,
	Water,
	Shade,
	Porcelain,
	Wing,
	Tooth,
	Skull,
	Wood,
	Count
};
enum class Action : uint8_t { Strike, Sweep, Pin, Pierce, Slice, Graze, Deflect, Count };

// Detached effects must never create a reciprocal wound on their emitter.
enum class Delivery : uint8_t { Contact, Projectile, Firearm, Spell, Hex, Environmental, Count };
constexpr bool turnable( Delivery d ) {
	return d == Delivery::Contact || d == Delivery::Projectile || d == Delivery::Spell;
}
struct Shape {
	Object object{};
	Action action{};
	float massKg = 0; // effective moving mass, not total character mass
	V2 diameterCm{};  // full major and minor axes of the patch
	combat::Effect effect = combat::Effect::None;
	Delivery delivery = Delivery::Contact;
	bool valid() const {
		auto extent = []( float x ) { return x > .001f && x <= 2000.f; };
		if ( object >= Object::Count || action >= Action::Count || effect >= combat::Effect::Count ||
			 delivery >= Delivery::Count )
			return false;
		if ( delivery != Delivery::Contact &&
			 ( action == Action::Pin || action == Action::Graze || action == Action::Deflect ) )
			return false;
		if ( delivery == Delivery::Environmental )
			return action == Action::Strike && massKg == 0.f && simd_all( diameterCm == V2{} ) &&
				   effect == combat::Effect::None &&
				   ( object == Object::Stone || object == Object::Glass || object == Object::Steel ||
					 object == Object::Wood || object == Object::Water );
		if ( delivery == Delivery::Hex )
			return effect != combat::Effect::None && massKg == 0.f && simd_all( diameterCm == V2{} );
		return massKg > 0.f && massKg <= 1.e5f && extent( diameterCm.x ) && extent( diameterCm.y );
	}
};

// normal points from the arriving feature INTO the receiving body.
// Both derivatives belong to the same pair of features, before constraint
// correction. An actor origin or a frame-to-frame draw delta will not do.
struct Contact {
	V3 pointCm{}, normal{}, velocityMps{}, accelerationMps2{};
	float fraction = 0;
	// A centered difference requires two consecutive completed spans.
	bool measuredAcceleration = false;
	bool valid() const {
		return fraction >= 0.f && fraction <= 1.f && simd_length_squared( pointCm ) <= 1.e14f &&
			   std::abs( simd_length_squared( normal ) - 1.f ) <= .001f &&
			   simd_length_squared( velocityMps ) <= 1.e8f && simd_length_squared( accelerationMps2 ) <= 1.e14f;
	}
};

inline V3 unitOr( V3 a, V3 fallback ) {
	const float d2 = simd_length_squared( a );
	return d2 > 1.e-10f ? a / sqrtf( d2 ) : fallback;
}

// Consecutive source minus receiver offsets in cm, all in the same axes.
// The centered second difference uses no invented pre-spawn sample.
inline Contact movingPair( V3 pointCm, V3 inward, V3 lastOffset, V3 offset, float entry, float seconds,
						   const V3* earlier = nullptr ) {
	if ( !( seconds > 0.f && seconds <= 1.f ) )
		throw std::invalid_argument( "Invalid contact interval" );
	const float scale = .01f / seconds;
	const auto velocity = ( offset - lastOffset ) * scale;
	const auto a =
		earlier ? ( ( offset - lastOffset ) - ( lastOffset - *earlier ) ) * ( scale / seconds ) : V3{};
	return { pointCm, unitOr( inward, unitOr( velocity, V3{} ) ), velocity, a, entry, earlier != nullptr };
}

// Sample the deformed chart only on a confirmed event. Translation
// cancels before inversion. This also handles non-rigid stretched wing
// panels, where rotating a normal does not recover a tangent direction.
// Supply actor-relative centimetres so distant origins lose no precision.
template <class Project> inline simd_float3x3 inverseChart( V3 bind, const Project& project ) {
	constexpr float width = .125f;
	simd_float3x3 basis{};
	for ( int i = 0; i < 3; ++i ) {
		V3 delta{};
		delta[i] = width;
		basis.columns[i] = ( project( bind + delta ) - project( bind - delta ) ) / ( 2.f * width );
	}
	const float det = simd_determinant( basis );
	if ( !std::isfinite( det ) || fabsf( det ) < 1.e-7f )
		throw std::logic_error( "Collapsed contact chart" );
	return simd_inverse( basis );
}

// A location names a part in the receiver's own anatomy. The same index
// can refer to a bellows, a forearm or a borrowed sleeve on different rigs.
// bindCm and facing are in that mesh's unanimated coordinate system.
struct Location {
	V3 bindCm{}, facing{};
	uint8_t part = 0;
	static constexpr int capacity = 24;
	bool valid() const {
		return part < capacity && simd_length_squared( bindCm ) < 1.e9f &&
			   std::abs( simd_length_squared( facing ) - 1.f ) <= .001f;
	}
};
// A connected pair carries one solved constraint across deferred delivery.
// Scalar magnitudes are shared. Each endpoint's own contact basis gives
// the sign. A standalone arrival stays on the ordinary single-body path.
struct ContactShare {
	float normalNs = 0, slideNs = 0, energyJ = 0, areaCm2 = 0;
	bool active() const { return normalNs > 0; }
	bool valid() const {
		return active() ? std::isfinite( normalNs ) && slideNs >= 0 && slideNs <= 2.f * normalNs &&
							  std::isfinite( slideNs ) && energyJ >= 0 && std::isfinite( energyJ ) &&
							  areaCm2 > 0 && std::isfinite( areaCm2 )
						: normalNs == 0 && slideNs == 0 && energyJ == 0 && areaCm2 == 0;
	}
};
// A world contact has already been solved. Keep the full source and
// station identity independent of the receiving journal's serial.
// This is the work left for this endpoint after fracture and partition.
struct WorldContact {
	uint64_t serial = 0, source = 0, site = 0;
	float recipientJ = 0, areaCm2 = 0;
	V3 impulseNs{};
	bool appliedToRecipient = false;
	bool valid( const Contact& c ) const {
		return serial && source && site && recipientJ > 0 && recipientJ <= 1.e14f && areaCm2 > 0 &&
			   std::isfinite( areaCm2 ) && std::isfinite( simd_length_squared( impulseNs ) ) &&
			   simd_dot( impulseNs, c.normal ) > 0 && simd_dot( c.velocityMps, c.normal ) > 0;
	}
	bool empty() const {
		return !( serial | source | site ) && !recipientJ && !areaCm2 && simd_all( impulseNs == V3{} ) &&
			   !appliedToRecipient;
	}
};
struct Hit {
	uint64_t serial = 0;
	uint32_t source = 0, recipient = 0;
	Shape shape{};
	Contact contact{};
	Location site{};
	V3 slideInBind{}; // Tangent motion in the recipient's rest coordinates, m/s.
	// Nonzero only for a deliberate, accepted stroke. A passive graze
	// or a timed return is not a second directed action.
	uint32_t stroke = 0;
	bool guarded = false;
	ContactShare share{};
	WorldContact external{};
	CarrierSource carrier{};
	explicit operator bool() const { return serial != 0; }
	bool valid() const {
		if ( carrier.id ? ( shape.delivery == Delivery::Contact || shape.delivery == Delivery::Environmental ||
							!carrier.valid() )
						: !carrier.empty() )
			return false;
		if ( shape.delivery == Delivery::Environmental ) {
			if ( source != environmentSource || stroke || guarded || share.active() ||
				 !external.valid( contact ) )
				return false;
		} else if ( !external.empty() || source == environmentSource )
			return false;
		return share.valid() &&
			   ( !share.active() ||
				 ( shape.delivery == Delivery::Contact &&
				   ( shape.action != Action::Deflect ||
					 ( source == nell && !guarded && !stroke && shape.effect == combat::Effect::None &&
					   ( shape.object == Object::Guard || shape.object == Object::Sword ) ) ) &&
				   ( !stroke || ( source == nell && !guarded && shape.object == Object::Sword &&
								  shape.effect == combat::Effect::None &&
								  ( shape.action == Action::Slice || shape.action == Action::Pierce ||
									shape.action == Action::Sweep ) ) ) ) ) &&
			   !( stroke && shape.action == Action::Graze ) &&
			   !( shape.delivery == Delivery::Hex && ( guarded || stroke ) ) &&
			   !( ( stroke || guarded ) && shape.action == Action::Deflect ) && serial && source && recipient &&
			   source != recipient && shape.valid() && contact.valid() && site.valid() &&
			   simd_length_squared( slideInBind ) <= 1.e8f;
	}
	uint64_t digest() const {
		if ( !serial )
			return 0;
		uint64_t hash = serial ^ ( uint64_t( source ) << 32 ) ^ recipient;
		auto mix = [&]( uint32_t x ) { hash = ( hash ^ x ) * 1099511628211ull; };
		mix( uint32_t( site.part ) | ( uint32_t( shape.action ) << 8 ) | ( uint32_t( shape.object ) << 16 ) );
		if ( contact.measuredAcceleration )
			mix( 0x53414d50u );
		if ( carrier.id ) {
			mix( uint32_t( carrier.id ) );
			mix( uint32_t( carrier.id >> 32 ) );
			for ( uint8_t byte : carrier.material.bytes )
				mix( byte );
			for ( float x : { carrier.radiusCm, carrier.areaCm2 } )
				mix( std::bit_cast<uint32_t>( x ) );
			for ( auto v : { carrier.velocityMps, carrier.emittedRGB } )
				for ( float x : { v.x, v.y, v.z } )
					mix( std::bit_cast<uint32_t>( x ) );
		}
		if ( external.serial ) {
			for ( uint64_t v : { external.serial, external.source, external.site } ) {
				mix( uint32_t( v ) );
				mix( uint32_t( v >> 32 ) );
			}
			for ( float v : { float( external.impulseNs.x ), float( external.impulseNs.y ),
							  float( external.impulseNs.z ), external.areaCm2, external.recipientJ } )
				mix( std::bit_cast<uint32_t>( v ) );
			mix( uint32_t( external.appliedToRecipient ) );
		}
		if ( share.active() )
			for ( float x : { share.normalNs, share.slideNs, share.energyJ, share.areaCm2 } )
				mix( std::bit_cast<uint32_t>( x ) );
		if ( shape.delivery != Delivery::Contact )
			mix( uint32_t( shape.delivery ) );
		if ( stroke || guarded || shape.effect != combat::Effect::None ) {
			mix( stroke );
			mix( uint32_t( guarded ) | ( uint32_t( shape.effect ) << 8 ) );
		}
		for ( auto v : { contact.pointCm, contact.normal, contact.velocityMps, contact.accelerationMps2,
						 site.bindCm, site.facing, slideInBind } )
			for ( float x : { v.x, v.y, v.z } )
				mix( std::bit_cast<uint32_t>( x ) );
		for ( float x : { shape.massKg, shape.diameterCm.x, shape.diameterCm.y, contact.fraction } )
			mix( std::bit_cast<uint32_t>( x ) );
		return hash;
	}
};

// A moving point against a linearly changing combined radius over one tick.
inline float relativeEntry( V3 offset, V3 velocity, float radius, float growth ) {
	const float c = simd_length_squared( offset ) - radius * radius;
	if ( c <= 0 )
		return 0;
	const float f = simd_dot( offset, velocity ) - radius * growth;
	const float g = simd_length_squared( velocity ) - growth * growth;
	if ( f >= 0 && g >= 0 )
		return 2;
	const float disc = f * f - g * c;
	if ( disc < 0 )
		return 2;
	const float root = sqrtf( disc );
	return f > 0 ? ( f + root ) / ( -g ) : c / ( root - f );
}

// Entry for an impact query differs from persistent overlap for
// resting support. A separating pair must not mask a later arrival.
inline float closingEntry( V3 offset, V3 delta, float radius, float growth ) {
	float f = relativeEntry( offset, delta, radius, growth );
	if ( f < 0 || f > 1 )
		return 2.f;
	return simd_dot( offset + f * delta, delta ) < 0.f ? f : 2.f;
}

// The sphere is the moving origin. Each offset points from one
// moving end of a shared-radius capsule to its centre. Advance to the
// earliest arrival of either endpoint at the current supporting plane.
// Every point on the segment is a convex combination of the endpoints,
// so a rotation cannot jump the plane between iterations.
struct SpanEntry {
	float time = 2.f, along = 0.f;
};
inline SpanEntry closingSpan( V3 a, V3 b, V3 da, V3 db, float radius, float limit = 1.f ) {
	if ( !( radius > 0.f && std::isfinite( radius ) ) )
		throw std::invalid_argument( "Invalid capsule radius" );
	float t = 0;
	for ( int i = 0; i < 24; ++i ) {
		const V3 start = a + t * da, end = b + t * db, axis = end - start;
		const float d2 = simd_length_squared( axis );
		const float u = d2 > 1.e-9f ? std::clamp( -simd_dot( start, axis ) / d2, 0.f, 1.f ) : 0.f;
		const V3 nearest = start + axis * u;
		const float length = simd_length( nearest );
		if ( length <= radius + .00003f ) {
			if ( simd_dot( nearest, da + ( db - da ) * u ) >= 0.f )
				return {};
			return { t, u };
		}
		const float bound = -std::min( simd_dot( da, nearest ), simd_dot( db, nearest ) );
		if ( !( bound > 0 ) )
			return {};
		const float step = length * ( length - radius ) / bound;
		t += step;
		if ( t > limit || t > 1.f )
			return {};
	}
	return {};
}

struct Transfer {
	V3 impulseNs{};
	float normalMps = 0, slipMps = 0, closingMps2 = 0, areaCm2 = 0;
	float energyJ = 0, normalNs = 0, slideNs = 0;
	bool moving() const { return normalNs > 0.f; }
};
inline Transfer resolve( const Hit& hit, float coupledKg, float friction, float restitution ) {
	if ( !hit.valid() || hit.shape.delivery == Delivery::Hex ||
		 !( coupledKg > 0.f && coupledKg <= 1.e6f && friction >= 0.f && friction <= 2.f && restitution >= 0.f &&
			restitution <= 1.f ) )
		throw std::invalid_argument( "Invalid impact or recipient" );
	const auto& q = hit.contact;
	Transfer t;
	t.areaCm2 = .78539816339f * hit.shape.diameterCm.x * hit.shape.diameterCm.y;
	float approach = simd_dot( q.velocityMps, q.normal );
	t.normalMps = std::max( 0.f, approach );
	t.closingMps2 = simd_dot( q.accelerationMps2, q.normal );
	const V3 slip = q.velocityMps - approach * q.normal;
	t.slipMps = simd_length( slip );
	// The contact gather can report an initial overlap. Separation is
	// never a second hit, even if the previous velocity was large.
	if ( approach <= 0.f )
		return t;
	if ( hit.shape.delivery == Delivery::Environmental ) {
		const auto& solved = hit.external;
		t.impulseNs = solved.impulseNs;
		t.normalNs = simd_dot( t.impulseNs, q.normal );
		t.slideNs = simd_length( t.impulseNs - t.normalNs * q.normal );
		t.energyJ = solved.recipientJ;
		t.areaCm2 = solved.areaCm2;
		return t;
	}
	if ( hit.share.active() ) {
		t.normalNs = hit.share.normalNs;
		t.slideNs = hit.share.slideNs;
		t.energyJ = hit.share.energyJ;
		t.areaCm2 = hit.share.areaCm2;
		t.impulseNs = t.normalNs * q.normal + t.slideNs * unitOr( slip, V3{} );
		return t;
	}
	const float reduced = 1.f / ( 1.f / hit.shape.massKg + 1.f / coupledKg );
	t.normalNs = reduced * ( 1.f + restitution ) * approach;
	t.slideNs = std::min( friction * t.normalNs, reduced * t.slipMps );
	t.impulseNs = t.normalNs * q.normal + t.slideNs * unitOr( slip, V3{} );
	t.energyJ = .5f * t.normalNs * approach * ( 1.f - restitution ) +
				t.slideNs * std::max( 0.f, t.slipMps - .5f * t.slideNs / reduced );
	return t;
}
} // namespace orra::impact
