#pragma once
#include "City.hpp"
#include "Cast.hpp"
#include "Procession.hpp"
#include "ActorHistory.hpp"
#include "FerryDrive.hpp"

namespace orra::weather {
// Walk the live simulation lists, never the visible draw calls. Keep the
// previous neighbourhood across a boundary, plus both releasing actors.
class Residents {
	struct Body {
		uint32_t id = 0;
		uint64_t last = 0;
		V3 root{};
		float phase = 0;
		Coating coat{};
	};
	std::array<Body, 2 * ActorHistory::capacity> body{};
	uint64_t serial = 0;
	Body& acquire( const Actor& actor ) {
		if ( !actor.instance )
			throw std::logic_error( "Missing actor weather identity" );
		auto* oldest = &body[0];
		for ( auto& b : body ) {
			if ( b.id == actor.instance )
				return b;
			if ( b.last < oldest->last )
				oldest = &b;
		}
		if ( oldest->last >= serial )
			throw std::length_error( "Resident surface budget" );
		*oldest = { actor.instance, 0, actor.pos, actor.phase, {} };
		return *oldest;
	}

public:
	void sample( const City& city, const Cast& cast, const Procession& procession, float dt ) {
		if ( !std::isfinite( dt ) || dt < 0 || dt > 1 )
			throw std::invalid_argument( "Surface step" );
		if ( dt == 0.f )
			return;
		++serial;
		auto actor = [&]( const Actor& a ) {
			auto& b = acquire( a );
			if ( b.last == serial )
				throw std::logic_error( "Duplicate actor weather update" );
			const bool continuous = b.last + 1 == serial;
			float dp = continuous ? std::abs( b.phase - a.phase ) : 0;
			if ( dp > .2f )
				dp = 0.f;
			V3 position = a.pos;
			if ( a.action == 31 ) {
				const bool second = a.phase > 1.f;
				position += rook::turn( rook::carriage( a.load, a.phase - float( second ), second ).origin );
			}
			// The ferryman's displacement is in centimetres. Sample the
			// moving keel, not the height of the elevated passenger seat.
			if ( a.action == 30 ) {
				position += quay::world( ferryWaterline( V3{ a.load.pressure.x, 0, a.load.pressure.y } ) );
			}
			const float speed = continuous ? simd_distance( position, b.root ) * .01f / dt : 0.f;
			// Target range in centimetres is not a rate of muscular work.
			const float load = a.action == 30
								   ? std::max( a.load.strain.x, a.load.strain.y >= 0.f ? a.load.strain.w : 0.f )
							   : a.action == 31 ? simd_length( a.load.strain )
							   : a.action == 4	? a.load.strain.x
												: simd_length( a.load.pressure );
			float agitation = .12f * speed + .28f * dp / dt + .48f * load;
			if ( a.action == 21 )
				agitation += .24f * simd_length( a.load.strain );
			auto local = city.exposure( position );
			// During departure this actor descends through the basin,
			// never through the city's underground passages.
			if ( a.action == 30 && local.surfaceCm > -100.f && quay::paid( a.load ) > 0.f ) {
				local.surfaceCm += quay::passageDepth( a.load );
				local.immersion = ramp( -1.f, 95.f, local.surfaceCm );
			}
			b.coat.advance( local, dt, agitation );
			b.phase = a.phase;
			b.root = position;
			b.last = serial;
		};
		for ( const auto& a : cast.visible )
			actor( a );
		for ( const auto& a : procession.visible )
			actor( a );
		if ( auto a = cast.afterimage() )
			actor( a->actor );
		if ( auto a = procession.afterimage() )
			actor( a->actor );
	}
	const Coating& surface( uint32_t id ) const {
		for ( auto& b : body )
			if ( b.id == id && id )
				return b.coat;
		// Spawn before the first step is dry. No elapsed rainfall credit.
		static constexpr Coating dry{};
		return dry;
	}
	uint64_t digest() const {
		auto key = serial;
		for ( auto& b : body )
			if ( b.id ) {
				key = std::rotl( key, 11 ) ^ b.id ^ b.last ^ b.coat.digest();
				for ( float x : { b.root.x, b.root.y, b.root.z, b.phase } )
					key = ( key ^ std::bit_cast<uint32_t>( x ) ) * 1099511628211ull;
			}
		return key;
	}
};
} // namespace orra::weather
