#pragma once
#include "Engine/Core/Config.hpp"
#include "Engine/Graph/Spring.hpp"
#include "Game/Combat/ContactEvents.hpp"
#include <span>
#include <string_view>

namespace game::orra::combat {

struct RecoilConfig {
	float anchorReturnRate = 7.f;
	float anchorMaxTravelCm = 18.f;
	float maxAdvanceSeconds = 60.f;
	float minBodyMassKg = 0.01f;
	float maxBodyMassKg = 1.e6f;
	float maxRecoilSpeedCmps = 1.e4f;
	float settleOffsetSqCm2 = 1.e-6f;
	float settleVelocitySqCmps2 = 1.e-4f;

	[[nodiscard]] static constexpr RecoilConfig defaults() noexcept { return {}; }

	[[nodiscard]] static ::engine::core::ConfigResult<RecoilConfig>
	fromConfig( const ::engine::core::ConfigObject& obj, std::string_view filePath ) {
		::engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		RecoilConfig cfg{};
		cfg.anchorReturnRate = r.requireFloat( "anchor_return_rate", 0.01f, 200.f );
		cfg.anchorMaxTravelCm = r.requireFloat( "anchor_max_travel_cm", 0.1f, 500.f );
		cfg.maxAdvanceSeconds = r.requireFloat( "max_advance_seconds", 0.1f, 3600.f );
		cfg.minBodyMassKg = r.requireFloat( "min_body_mass_kg", 1.e-4f, 100.f );
		cfg.maxBodyMassKg = r.requireFloat( "max_body_mass_kg", 10.f, 1.e8f );
		cfg.maxRecoilSpeedCmps = r.requireFloat( "max_recoil_speed_cmps", 1.f, 1.e6f );
		cfg.settleOffsetSqCm2 = r.requireFloat( "settle_offset_sq_cm2", 1.e-10f, 1.f );
		cfg.settleVelocitySqCmps2 = r.requireFloat( "settle_velocity_sq_cmps2", 1.e-10f, 1.f );
		if ( auto status = r.finishStrict(); !status )
			return ::engine::core::configErr<RecoilConfig>( std::move( status ).error() );
		return ::engine::core::configOk<RecoilConfig>( cfg );
	}
};

} // namespace game::orra::combat

namespace orra::combat {
// These are root motion limits for a game body. They are independent of
// the effective mass of a single contact patch.
struct Mobility {
	float massKg = 0, speedCmps = 0;
};

enum class Footing : uint8_t { Airborne, Grounded };
// One set of source identities for the motion actually passed to
// the body. Material receipts that already moved it do not enter
// this set, even if they advance the journal cursor.
struct MotionOrigin {
	enum class Kind : uint8_t { Direct, Held, Return, Support };
	struct Entry {
		uint64_t serial{}, first{}, supportKey{};
		uint32_t actor{};
		Kind kind{};
	};
	std::array<Entry, impact::Batch::capacity + 2> rows{};
	unsigned count = 0;
	void add( Entry e ) {
		if ( !e.first || e.serial < e.first || count >= rows.size() )
			throw std::logic_error( "Invalid motion origin" );
		auto i = count++;
		while ( i && rows[i - 1].serial > e.serial ) {
			rows[i] = rows[i - 1];
			--i;
		}
		rows[i] = e;
	}
	std::span<const Entry> entries() const { return { rows.data(), count }; }
};
struct Momentum {
	V3 impulseNs{}, constrainedNs{}, limitedNs{}, deltaCmps{};
	MotionOrigin origin{};
};
class Recoil {
public:
	// The mobile body can lose support on this very sample. Only the
	// floor and the movement solver may remove components of this load.
	Momentum transport( const impact::Events& events, uint32_t who, float massKg, Footing footing,
						const GuardImpact& guard = {} ) {
		if ( !who || !( massKg >= .01f && massKg <= 1.e6f ) ||
			 ( footing != Footing::Grounded && footing != Footing::Airborne ) )
			throw std::invalid_argument( "Invalid mobile combat body" );
		Momentum out{};
		const auto prior = serial;
		// The return can precede or follow another contact in the same
		// interval. Consume both against the old cursor before advancing.
		if ( who == impact::nell && guard.serial > prior ) {
			if ( !std::isfinite( simd_length_squared( guard.impulseNs ) ) )
				throw std::invalid_argument( "Invalid support impulse" );
			out.impulseNs = guard.impulseNs;
			if ( simd_any( guard.impulseNs != V3{} ) )
				out.origin.add(
					{ guard.serial, guard.serial, 0, guard.drive.source, MotionOrigin::Kind::Return } );
			serial = guard.serial;
		}
		// Body-only transfers can be interleaved with material arrivals.
		// Compare each stream to the cursor at the start of the interval.
		const auto& support = events.load();
		if ( support.recipient == who && support.first > prior ) {
			out.impulseNs += support.impulseNs;
			if ( simd_any( support.impulseNs != V3{} ) )
				out.origin.add( { support.serial, support.first, support.provenance, impact::environmentSource,
								  MotionOrigin::Kind::Support } );
			serial = std::max( serial, support.serial );
		}
		uint64_t last = prior;
		for ( const auto& e : events ) {
			const auto& h = e.hit;
			if ( h.recipient != who || h.serial <= last || ( who == impact::nell && h.serial == guard.serial ) )
				continue;
			last = h.serial;
			if ( !h.external.appliedToRecipient ) {
				out.impulseNs += e.response.transfer.impulseNs;
				if ( simd_any( e.response.transfer.impulseNs != V3{} ) )
					out.origin.add( { h.serial, h.serial, 0, h.source,
									  h.guarded ? MotionOrigin::Kind::Held : MotionOrigin::Kind::Direct } );
			}
		}
		serial = std::max( serial, last );
		// A brace or pin is not an instruction to erase motion. Only
		// a ground support can absorb the net downward component.
		if ( footing == Footing::Grounded )
			out.constrainedNs.z = std::min( 0.f, float( out.impulseNs.z ) );
		out.deltaCmps = ( out.impulseNs - out.constrainedNs ) * ( 100.f / massKg );
		return out;
	}

	// An encounter anchor has an authored travel budget. Keep its
	// reaction separate from the freely moving wearer's momentum.
	Momentum receive( const impact::Events& events, uint32_t who, Mobility body,
					  Footing footing = Footing::Grounded, const GuardImpact& guard = {} ) {
		if ( !( body.speedCmps > 0.f && body.speedCmps <= 1.e4f ) )
			throw std::invalid_argument( "Invalid recoil limit" );
		auto out = transport( events, who, body.massKg, footing, guard );
		if ( footing == Footing::Airborne )
			return out;
		const auto freeImpulse = out.impulseNs - out.constrainedNs;
		const float scale = 100.f / body.massKg;
		if ( simd_length_squared( out.deltaCmps.xy ) > body.speedCmps * body.speedCmps ) {
			out.deltaCmps.xy = capped( out.deltaCmps.xy, body.speedCmps );
			out.limitedNs.xy = freeImpulse.xy - out.deltaCmps.xy / scale;
		}
		return out;
	}
	V2 consume( const impact::Events& events, uint32_t who, Mobility body ) {
		return receive( events, who, body ).deltaCmps.xy;
	}
	uint64_t digest() const { return serial; }
	static V2 capped( V2 v, float limit ) {
		const float sq = simd_length_squared( v );
		return sq > limit * limit ? v * ( limit / sqrtf( sq ) ) : v;
	}

private:
	uint64_t serial = 0;
};

// Only a mobile base translates about an encounter anchor. The articulated
// response and the associated moving probes inherit the identical root.
class AnchorResponse {
public:
	V2 offsetCm() const { return offset; }
	bool active() const { return radius > 0; }
	void kick( const impact::Events& events, uint32_t who, Mobility body, V3 position, float radiusCm ) {
		if ( !body.massKg && !body.speedCmps )
			return;
		if ( !( radiusCm > 0.f && std::isfinite( radiusCm ) &&
				std::isfinite( simd_length_squared( position ) ) ) )
			throw std::invalid_argument( "Invalid recoil anchor" );
		const auto delta = receipt.consume( events, who, body );
		if ( simd_length_squared( delta ) == 0 )
			return;
		if ( !active() ) {
			anchor = position;
			radius = radiusCm;
		}
		velocity = Recoil::capped( velocity + delta, body.speedCmps );
	}
	void advance( float dt, const auto& collide ) {
		if ( !( dt >= 0.f && dt <= 60.f ) )
			throw std::invalid_argument( "Invalid recoil duration" );
		if ( !active() || !dt )
			return;
		// Closed form, critically damped. A release cannot overshoot
		// into the player or pull a held base through a wall.
		constexpr float rate = 7.f, travelCm = 18.f;
		const auto c = ::engine::graph::springMatrixExp( dt, rate, 1.f );
		V2 proposed = offset * c.p0 + velocity * c.p1;
		velocity = offset * c.v0 + velocity * c.v1;
		if ( simd_length_squared( proposed ) > travelCm * travelCm ) {
			const V2 normal = simd_normalize( proposed );
			proposed = travelCm * normal;
			velocity -= std::max( 0.f, simd_dot( normal, velocity ) ) * normal;
		}
		const auto from = anchor + simd_make_float3( offset, 0.f );
		const auto to = anchor + simd_make_float3( proposed, 0.f );
		const V3 clipped = collide( from, to, radius );
		// Retain the sub-centimetre residual at remote world positions.
		for ( int axis = 0; axis < 2; ++axis )
			if ( clipped[axis] != to[axis] ) {
				proposed[axis] = clipped[axis] - anchor[axis];
				velocity[axis] = 0.f;
			}
		offset = proposed;
		if ( simd_length_squared( offset ) < 1.e-6f && simd_length_squared( velocity ) < 1.e-4f ) {
			radius = 0;
			velocity = offset = {};
		}
	}
	uint64_t digest() const {
		uint64_t key = receipt.digest();
		if ( active() )
			for ( float value :
				  { anchor.x, anchor.y, anchor.z, radius, offset.x, offset.y, velocity.x, velocity.y } )
				key = ( key ^ std::bit_cast<uint32_t>( value ) ) * 1099511628211ull;
		return key;
	}

private:
	Recoil receipt;
	V3 anchor{};
	float radius = 0;
	V2 offset{}, velocity{};
};
} // namespace orra::combat
