#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Garments/FibreSweep.hpp"
#include "Game/Characters/Nell/TempleMotion.hpp"

namespace orra {
// The same, settled phalanges feed the short loose locks, the crown and
// the longer moving guides. No animation name enters this interface.
struct CombContact;
struct GatherContacts {
	using Receivers = Components<CombContact>;
	struct Reply {
		fibre::Touch touch{};
		TempleHand near{};
	};
	enum class Error { InvalidHand };
	struct Services {
		const TempleHand ( &hands )[2];
	};
	Reply initial() const { return {}; }
};

struct CombContact {
	auto receive( const GatherContacts&, const GatherContacts::Reply& ) const {
		using Services = GatherContacts::Services;
		using Error = GatherContacts::Error;
		using Reply = GatherContacts::Reply;
		using Result = fx::Result<Reply, Error>;
		return fx::defer<Reply, Error, Services>( []( const Services& input ) -> Result {
			Reply reply{};
			using Profile = NellGroom::Side;
			float closest = INFINITY;
			for ( unsigned side = 0; side < 2; side++ ) {
				const auto& h = input.hands[side];
				if ( h.owner != side + 1 )
					return Result::failure( Error::InvalidHand );
				float distance = INFINITY;
				for ( unsigned i = 0; i < 5; i++ ) {
					const auto v = h.joint[i] - h.tip[i];
					const auto len = simd_length( v );
					if ( !( len > .1f && len < 7.f && simd_length_squared( h.base[i] ) < 1.e8f &&
							simd_length_squared( h.root[i] ) < 1.e8f &&
							simd_length_squared( h.tip[i] ) < 1.e8f ) )
						return Result::failure( Error::InvalidHand );
					const unsigned id = 20 * side + 4 * i;
					const auto& fit = h.fit[i];
					if ( !fit.valid() )
						return Result::failure( Error::InvalidHand );
					const V3 p = fit.pad.xyz;
					distance = std::min( distance, h.proximity<Profile>( i ) );
					reply.touch.add( id, p, h.joint[i], .5f * ( fit.pad.w + fit.radii.z ) );
					reply.touch.add( id + 1, h.joint[i], h.base[i], fit.radii.y );
					if ( i != 4 )
						reply.touch.add( id + 2, h.base[i], h.root[i], .5f * ( fit.radii.y + fit.radii.x ) );
					const auto plate = h.plate( i );
					const auto link = [&]( unsigned key, const nail::Section& part ) {
						reply.touch.add( key, part.start.xyz, part.start.xyz + part.span.xyz, part.start.w );
					};
					link( id + 3, plate.bed );
					link( fibre::Touch::firstRim + 5 * side + i, plate.rim );
				}
				if ( distance < closest ) {
					closest = distance;
					reply.near = h;
				}
			}
			return Result::success( reply );
		} );
	}
};
inline GatherContacts::Reply gatherContacts( const Registry& world, Entity receiver,
											 const TempleHand ( &hands )[2] ) {
	const GatherContacts::Services services{ hands };
	auto result = receiver.send( GatherContacts{} ).run( Context<GatherContacts::Services>{ world, services } );
	if ( result )
		return std::move( result ).value();
	if ( auto e = std::get_if<Delivery>( &result.error() ) )
		throw std::logic_error( *e == Delivery::Stale ? "Groom contact on stale entity"
													  : "Missing groom contact component" );
	throw std::invalid_argument( "Invalid digit attachment" );
}
} // namespace orra
