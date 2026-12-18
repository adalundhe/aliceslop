#pragma once
#include "Engine/Core/Entity.hpp"
#include "Game/Core/EngineBindings.hpp"
#include "Game/Characters/Nell/EyeStudy.hpp"
#include <cmath>
#include <stdexcept>
namespace orra {
struct FacialContact;
struct SeatMargins {
	using Receivers = Components<FacialContact>;
	using Reply = FacePose;
	enum class Error { MissingFit, MissingSample, InvalidLoad };
	struct Services {
		const LipContact& fit;
	};
	FacePose requested;
	unsigned sample;
	Reply initial() const { return requested; }
};
struct FacialContact {
	auto receive( const SeatMargins& request, const FacePose& prior ) const {
		using Services = SeatMargins::Services;
		using Error = SeatMargins::Error;
		using Reply = SeatMargins::Reply;
		using Outcome = fx::Result<Reply, Error>;
		return fx::defer<Reply, Error, Services>(
			[pose = prior, sample = request.sample]( const Services& services ) -> Outcome {
				if ( !services.fit.ready( ListeningTicks ) )
					return Outcome::failure( Error::MissingFit );
				if ( sample >= ListeningTicks )
					return Outcome::failure( Error::MissingSample );
				for ( int i = 0; i < ContactLead; ++i )
					if ( !std::isfinite( facialWeight( pose, i ) ) )
						return Outcome::failure( Error::InvalidLoad );
				return Outcome::success( services.fit.resolve( pose, sample ) );
			} );
	}
};
inline void attachFacialContact( Registry& world, Entity entity ) {
	if ( !world.attach( entity, FacialContact{} ) )
		throw std::logic_error( "FacialContact: missing entity or duplicate receiver" );
}
inline FacePose resolveFacialContact( const Registry& world, Entity player, const LipContact& fit,
									  const FacePose& input, unsigned sample ) {
	const SeatMargins::Services services{ fit };
	auto result =
		player.send( SeatMargins{ input, sample } ).run( Context<SeatMargins::Services>{ world, services } );
	if ( result )
		return std::move( result ).value();
	if ( auto e = std::get_if<Delivery>( &result.error() ) )
		throw std::logic_error( *e == Delivery::Stale ? "FacialContact: stale actor"
													  : "FacialContact: missing receiver" );
	switch ( std::get<SeatMargins::Error>( result.error() ) ) {
		case SeatMargins::Error::MissingFit:
			throw std::logic_error( "FacialContact: missing fitted margins" );
		case SeatMargins::Error::MissingSample:
			throw std::out_of_range( "FacialContact: bad take sample" );
		case SeatMargins::Error::InvalidLoad:
			throw std::domain_error( "FacialContact: non-finite control" );
	}
	throw std::logic_error( "FacialContact: invalid reply" );
}
} // namespace orra
